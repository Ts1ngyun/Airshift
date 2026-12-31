// Airshift material inspection. Uses the actual portable simulation, meshes,
// shadow data and custom material equations. Does not require the UE editor.
#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>
#include "Sim/RangeSession.h"
#include "DeckLanguage.h"
#include "Sim/Panel.h"
#include "Sim/AirShadow.h"
#include "Sim/Showroom.h"
#include "../Desktop/MapPacks.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <map>
#include <vector>
#include <set>
#include <stdexcept>
using namespace air;
using std::string;
namespace fs=std::filesystem;
using F4=simd_float4;
using Tex=id<MTLTexture>;
using Pipe=id<MTLRenderPipelineState>;
static F4 vec(Vec3 v,double w=0){return {float(v.x),float(v.y),float(v.z),float(w)};}
static NSString* NS(const string& s){return [NSString stringWithUTF8String:s.c_str()];}
static void check(bool flag,const string& msg){if(!flag)throw std::runtime_error(msg);}
static void errorIf(NSError* e){if(e)throw std::runtime_error([[e localizedDescription] UTF8String]);}
#define AIRSHIFT_MAC_INSPECT 1
#include "Interface.inl"
#include "Livery.h"
#include "OpticalGlass.h"
struct Uniforms {F4 eye,forward,right,up,lens,origin,x,y,z,anchor,eyeOffset,flash0,flash1;};
static constexpr auto colour=MTLPixelFormatRGBA16Float;
static constexpr auto output=MTLPixelFormatRGBA8Unorm_sRGB;
static constexpr auto depth=MTLPixelFormatDepth32Float;
#include "DeckFraming.h"
struct Preview {
    DeckFraming deckFrame;
    OpticalGlass glass;
    Pilot pilot;
    RangeSession game;
    FlightModels models;
    air_livery::Bank livery;
    AirShadow mask;
    air::showroom::Scene hall;
    std::vector<Surface> world;
    int worldVariant=0;
    fs::path content,folder,mapHome;
    id<MTLDevice> gpu;
    id<MTLLibrary> lib;
    id<MTLCommandQueue> queue;
    id<MTLCommandBuffer> batch;
    id<MTLRenderCommandEncoder> pass;
    id<MTLDepthStencilState> zRead,zWrite;
    MTKTextureLoader* textures;
    std::map<string,Pipe> programs;
    std::map<string,Tex> maps;
    std::map<const Surface*,std::pair<id<MTLBuffer>,id<MTLBuffer>>> buffers;
    Uniforms u{};
    Camera c;
    int w=1600,h=900;
    string scene;
    int samples=1;
    Pipe pipeline(const string& s){
        bool post=s=="finish"||s=="present";
        const string key=(post||samples==1)?s:s+std::to_string(samples);
        if(programs.contains(key))return programs.at(key);
        auto* desc=[MTLRenderPipelineDescriptor new];
        desc.vertexFunction=[lib newFunctionWithName:post?@"display":s=="PracticeMapped"?@"mappedFrame":@"frame"];
        desc.fragmentFunction=[lib newFunctionWithName:NS(post?s:"p"+s)];
        auto* target=desc.colorAttachments[0];
        target.pixelFormat=s=="present"?MTLPixelFormatBGRA8Unorm:post?output:colour;
        if(!post){
            desc.depthAttachmentPixelFormat=depth;desc.rasterSampleCount=samples;
            if([gpu supportsVertexAmplificationCount:2])desc.maxVertexAmplificationCount=2;
        }
        if(s=="Glass"||s=="Flame"||s=="Vapor"){
            target.blendingEnabled=true;
            target.sourceRGBBlendFactor=MTLBlendFactorSourceAlpha;
            target.destinationRGBBlendFactor=s=="Flame"?MTLBlendFactorOne:MTLBlendFactorOneMinusSourceAlpha;
        }
        NSError* e=nil;
        auto program=[gpu newRenderPipelineStateWithDescriptor:desc error:&e];errorIf(e);
        check(program!=nil,"could not compile "+s);programs[key]=program;return program;
    }
    Tex texture(int x,int y,MTLPixelFormat fmt=output,bool mip=false,bool rendered=false) {
        auto* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:x height:y mipmapped:mip];
        d.storageMode=MTLStorageModeShared;
        d.usage=rendered?MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead:MTLTextureUsageShaderRead;
        auto t=[gpu newTextureWithDescriptor:d];check(t!=nil,"texture allocation");return t;
    }
    Tex pixels(int x,int y,const std::vector<std::uint32_t>& values,bool linear=false){
        auto t=texture(x,y,linear?MTLPixelFormatRGBA8Unorm:output);check(values.size()==size_t(x*y),"pixel length");
        [t replaceRegion:MTLRegionMake2D(0,0,x,y) mipmapLevel:0 withBytes:values.data() bytesPerRow:x*4];return t;
    }
    Tex get(const string& s) {
        if(maps.contains(s))return maps[s];
        const auto file=content/"Flight"/"Textures"/(s+".png");
        NSError* e=nil;
        auto t=[textures newTextureWithContentsOfURL:[NSURL fileURLWithPath:NS(file.string())]
                   options:@{MTKTextureLoaderOptionSRGB:@(!s.starts_with("Finish")&&s!="Drop936Normal"&&s!="Drop936MRA"&&s!="Drop936Dust"),
                             MTKTextureLoaderOptionGenerateMipmaps:@(YES)} error:&e];errorIf(e);
        check(t!=nil,"paint "+s);maps[s]=t;return t;
    }
#ifdef AIRSHIFT_MAP_CHECK
    double lastGPUms=0.;
#endif
    void init(){
        gpu=MTLCreateSystemDefaultDevice();check(gpu!=nil,"No Metal device available");
        textures=[[MTKTextureLoader alloc] initWithDevice:gpu];
        NSError* e=nil;
        NSString* shader=[NSString stringWithContentsOfFile:NS((folder/"Flight.metal").string()) encoding:NSUTF8StringEncoding error:&e];errorIf(e);
        lib=[gpu newLibraryWithSource:shader options:nil error:&e];
        if(!lib)errorIf(e);
        check(lib!=nil,"Metal compilation failed");
        queue=[gpu newCommandQueue];
        auto* z=[MTLDepthStencilDescriptor new];z.depthCompareFunction=MTLCompareFunctionGreaterEqual;
        z.depthWriteEnabled=YES;zWrite=[gpu newDepthStencilStateWithDescriptor:z];
        z.depthWriteEnabled=NO;zRead=[gpu newDepthStencilStateWithDescriptor:z];
        std::cout<<"Metal inspection on "<<gpu.name.UTF8String<<": "<<lib.functionNames.count<<" programs\n";
        for(const char* s:{"Showroom","Sky","Ground","Cliff","Water","Road","Runway","Trees","Scenery","Metal",
                             "Practice","PracticeGround","PracticeRock","PracticeArid","PracticeNormal","PracticeCampus","PracticeCampusNormal","PracticeStructure","Hull","Alloy","Glass","Screen","Shell","Flame","Vapor","Gauge","finish","present"})pipeline(s);
        if(gpu.argumentBuffersSupport==MTLArgumentBuffersTier2)pipeline("PracticeMapped");
        string err;
        if(!game.load(content/"Flight",err)||!models.load(content/"Flight",err))throw std::runtime_error(err);
        livery.setup(gpu,models);
        check(pilot.load(content/"Flight",{}),"pilot input");
        air::hangar::firstFlight(pilot.opt);
        initial=pilot;
        hall.build();
        world=game.terrain.build(0);
        Surface sky;sky.texture="Sky";
        for(int k=0;k<8;k++)sky.vertices.push_back({k&1?25000.f:-25000.f,k&2?25000.f:-25000.f,k&4?25000.f:-25000.f});
        sky.indices={0,1,2,2,1,3,4,6,5,6,7,5,0,4,1,4,5,1,2,3,6,3,7,6,0,2,4,2,6,4,1,5,3,3,5,7};
        world.push_back(std::move(sky));
        auto cmd=[queue commandBuffer];auto blit=[cmd blitCommandEncoder];
        for(string name:{"Cumulus","Granite","Meadow","Drift","Tide","Asphalt","Slope","SolarMask"}){
            std::ifstream fp(content/"HDInputs"/(name+".tga"),std::ios::binary);
            unsigned char b[18]{};fp.read((char*)b,18);
            const int x=b[12]+(b[13]<<8),y=b[14]+(b[15]<<8);
            check(b[2]==2&&b[16]==32&&(b[17]&32)&&x>0&&y>0&&x<=8192&&y<=8192,"field format "+name);
            std::vector<unsigned char> data(size_t(x)*y*4);
            check(bool(fp.read((char*)data.data(),data.size())),"truncated field "+name);
            auto t=texture(x,y,MTLPixelFormatBGRA8Unorm,name!="SolarMask");
            [t replaceRegion:MTLRegionMake2D(0,0,x,y) mipmapLevel:0 withBytes:data.data() bytesPerRow:x*4];
            if(name!="SolarMask")[blit generateMipmapsForTexture:t];
            maps[name]=t;
        }
        [blit endEncoding];[cmd commit];[cmd waitUntilCompleted];errorIf(cmd.error);
    }
#include "MapDetail.inl"
#include "PracticeSurface.inl"
    void render(const Surface& m,const Transform& root={},bool transient=false,int decal=-1){
        if(m.indices.empty()||m.vertices.empty())return;
        string label=m.texture;
        if(label=="Shell"){
            [pass setFragmentTexture:get("Drop936Color") atIndex:9];
            [pass setFragmentTexture:get("Drop936Normal") atIndex:10];
            [pass setFragmentTexture:get("Drop936MRA") atIndex:11];
        }else if(label=="Vapor"){
            [pass setFragmentTexture:get("Drop936Dust") atIndex:9];
        }else if(label=="MapLab_Base")label=aridRange?"PracticeArid":"Ground";
        else if(label.starts_with("MapLab_")){
            const auto it=userTextures.find(label);
            if(it==userTextures.end())return;
            [pass setFragmentTexture:it->second atIndex:9];
            const bool campus=aridRange&&fine.active()&&m.name.starts_with("World.HLOD0");
            if(!fine.normal.empty()&&fine.normal.contains(m.name)){
                [pass setFragmentTexture:fine.normal.at(m.name) atIndex:10];
                label=campus?"PracticeCampusNormal":"PracticeNormal";
            }else label=campus?"PracticeCampus":m.name=="Airshift.Landscape.v1"?"PracticeGround":
                        (m.name=="RockClad"||m.name=="Airshift.Rock.v1")?"PracticeRock":"Practice";
        }else if(!programs.contains(label)){
            if(label=="Panel"){label="Screen";[pass setFragmentTexture:maps["Panel"] atIndex:9];}
            else{
                const bool alloy=label=="F35N_0"||label=="F35N_2";
                [pass setFragmentTexture:get(label) atIndex:9];
                if(alloy){
                    string base=label=="F35N_0"?"Finish0_":"Finish2_";
                    [pass setFragmentTexture:get(base+"normal") atIndex:10];
                    [pass setFragmentTexture:get(base+"specular") atIndex:11];
                }
                label=alloy?"Alloy":"Hull";
                livery.bind(pass,decal);
            }
        }
        const auto& tv=transient?nullptr:&m;
        if(!buffers.contains(tv)||transient)uploadSurface(m,tv);
        // Subtract in double before converting to the GPU basis. A large
        // world origin must not cause the nearby instrument panel to wobble.
        u.eyeOffset=vec(root.pos-c.pos);
        u.origin=vec(root.pos,root.scale);u.x=vec(root.rot.forward());u.y=vec(root.rot.right());u.z=vec(root.rot.up());
        auto program=pipeline(label);
        [pass setRenderPipelineState:program];
        [pass setDepthStencilState:label=="Glass"||label=="Flame"||label=="Vapor"?zRead:zWrite];
        [pass setVertexBuffer:buffers[tv].first offset:0 atIndex:0];
        [pass setVertexBytes:&u length:sizeof(u) atIndex:1];
        [pass drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:m.indices.size() indexType:MTLIndexTypeUInt32
                         indexBuffer:buffers[tv].second indexBufferOffset:0];
    }
    void body(const Model* m,Transform origin,Motion motion,bool inside=false,const Vec3* target=nullptr){
        if(!m)return;
        const int id=inside?-1:livery.vehicle(models,m);
        const auto* turret=target?m->find("turret"):nullptr;
        Transform base;
        double elevation=0.;
        const auto pivot=[](const Part& part,double angle){
            const auto t=Quat::axis(part.axis,angle);
            return Transform{part.pivot-t.rotate(part.pivot),t};
        };
        if(turret){
            const auto dir=origin.rot.conj().rotate(*target-origin.pos)-turret->pivot;
            base=pivot(*turret,std::atan2(dir.y,dir.x));
            elevation=clamp(std::atan2(dir.z,std::hypot(dir.x,dir.y)),-.14,1.42);
            if((game.drill.aa()||game.drill.dropCrew())&&m==models.airframe(Unit::AA))
                elevation=clamp(std::atan2(dir.z,std::hypot(dir.x,dir.y)),-25.*rad,80.*rad);
        }
        for(bool glass:{false,true})for(const auto& piece:m->parts) {
            if((piece.geo.texture=="Glass")!=glass||(glass&&inside))continue;
            auto local=m->pose(piece,motion);
            if(turret&&piece.geo.name.starts_with("turret"))local=base;
            if(turret&&piece.geo.name=="barrel")local=base*pivot(piece,elevation);
            auto pose=origin*local;
            const bool struck=!inside&&!target&&game.showingCrash()&&m==models.airframe(game.craft());
            const int paint=id>=0&&air_livery::paintable(air_livery::units[id],piece.geo)?id:-1;
            if(piece.flex.empty()&&!struck)render(piece.geo,pose,false,paint);
            else {
                Surface part=piece.geo;
                if(!piece.flex.empty())piece.deform(part.vertices,piece.track(motion));
                if(struck)game.crush(part.vertices,local);
                render(part,pose,true,paint);
            }
        }
    }
    // Tile-local storage. Only the resolved HDR buffer survives the world
    // pass. HUD glyphs and sight remain single-sampled, at display resolution.
    Tex multisampled(MTLPixelFormat format,int width){
        auto* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:width height:h mipmapped:NO];
        d.textureType=MTLTextureType2DMultisample;
        d.storageMode=MTLStorageModeMemoryless;
        d.sampleCount=samples;
        d.usage=MTLTextureUsageRenderTarget;
        return [gpu newTextureWithDescriptor:d];
    }
    Tex sceneTexture,worldColour,depthTexture,edges;
    int requestedSamples=0;
    // Both stills and live flight use the same mesh and material program.
    void draw(bool hangar,id<CAMetalDrawable> screen=nil,Tex layer=nil,double fraction=1.,Tex capture=nil){
        const bool live=screen!=nil||capture!=nil;
        batch=[queue commandBuffer];
        const int requested=!pilot.fxaa||game.opt.quality==0?1:game.opt.quality==1?2:4;
        const bool observing=!hangar&&live&&OpticalGlass::enabled(game);
        const int detail=observing?OpticalGlass::tileSize(gpu,c,h):0;
        const int width=w+detail;
        if(!sceneTexture||int(sceneTexture.width)!=w||int(worldColour.width)!=width||
           int(sceneTexture.height)!=h||requestedSamples!=requested){
            requestedSamples=requested;
            samples=requested;
            sceneTexture=texture(w,h,colour,false,true);
            worldColour=detail?texture(width,h,colour,false,true):sceneTexture;
            edges=nil;depthTexture=nil;
            while(samples>1){
                if([gpu supportsTextureSampleCount:samples]){
                    edges=multisampled(colour,width);depthTexture=multisampled(depth,width);
                    if(edges&&depthTexture)break;
                }
                samples/=2;
            }
            if(samples==1){edges=nil;depthTexture=texture(width,h,depth,false,true);}
        }
        Tex finalImage=capture?capture:live?screen.texture:texture(w,h,output,false,true);
        auto* target=[MTLRenderPassDescriptor renderPassDescriptor];
        auto* a=target.colorAttachments[0];a.texture=edges?edges:worldColour;a.loadAction=MTLLoadActionClear;
        a.storeAction=edges?MTLStoreActionMultisampleResolve:MTLStoreActionStore;
        if(edges)a.resolveTexture=worldColour;
        const bool cutout=!live&&has("miniature");
        a.clearColor=cutout?MTLClearColorMake(0.,0.,0.,0.):MTLClearColorMake(.12,.12,.12,1.);
        auto* b=target.depthAttachment;b.texture=depthTexture;b.loadAction=MTLLoadActionClear;b.clearDepth=0;b.storeAction=MTLStoreActionDontCare;
        pass=[batch renderCommandEncoderWithDescriptor:target];
        const double exposure=std::max(0.,game.ord.time+(fraction-1.)*dt);
        if(detail)glass.viewports(pass,c,w,h,detail,exposure);
        const bool indoor=hangar&&!cutout&&!has("poster");
        const Unit displayed=cutout&&has("roster")?Drills::type(scene.back()-'0'):
                             indoor&&pilot.opt.course==Training::defence?Unit::AA:game.craft();
        const Camera unposed=c;
        const double aspect=double(w)/h;
        if(indoor){c=air::showroom::view(c,displayed,aspect,game.craft());deckFrame.place(c,models,displayed,aspect);}
        const double focal=1./std::tan(c.vfov*.5*rad);
        const auto motion=indoor?air::showroom::pose(displayed):game.animation(c,fraction);
        u.eye=vec(c.pos,motion.seconds);u.forward=vec(c.rot.forward(),c.pilot?.015:mix(.35,.07,c.zoom));
        u.right=vec(c.rot.right());u.up=vec(c.rot.up());
        u.lens={float(focal/aspect),float(focal),float(2.*c.offsetX/aspect),float(2.*c.offsetY)};
        if(!maps.contains("Panel"))
            maps["Panel"]=pixels(Panel::Width,Panel::Height,Panel::blankGlass());
        const double span=displayed==Unit::Transport?55.:displayed==Unit::Heavy?35.:displayed==Unit::AA?22.:27.;
        if(mask.update(*models.airframe(displayed),c.bodyRot,motion,span))
            maps["AircraftMask"]=pixels(AirShadow::side,AirShadow::side,mask.data(),true);
        u.anchor=vec(AirShadow::footprint(c.bodyPos),1./span);
        const air::Effects::Surroundings environment{game.terrain,models,game.traffic.targets,game.previous};
        game.fx.build(c,game.ord,fraction,game.opt.quality,game.nozzle(c,models),game.opt.effects&&!hangar,hangar?nullptr:&environment);
        if(!hangar&&game.arcade.race())game.arcade.guide(game.fx.solid,game.fx.additive,c.pos,motion.seconds);
        u.flash0=vec(game.fx.lights[0].pos,game.fx.lights[0].energy);
        u.flash1=vec(game.fx.lights[1].pos,hangar||(cutout&&!has("roster"))?-1.:game.fx.lights[1].energy);
        [pass setFragmentBytes:&u length:sizeof(u) atIndex:0];
        int slot=0;
        for(const char* key:{"Cumulus","Granite","Meadow","Drift","Tide","Asphalt","Slope","SolarMask","AircraftMask"})
            [pass setFragmentTexture:maps[key] atIndex:slot++];
        if(personalSun&&!indoor)[pass setFragmentTexture:personalSun atIndex:7];
        if(indoor){render(hall.room);render(hall.stands[air::showroom::index(displayed)]);}
        if(!cutout){
            for(auto& piece:world)render(piece,piece.texture=="Sky"?Transform{c.pos}:Transform{});
            if(!indoor)renderCells();
        }
        if(c.pilot){
            if(game.opt.cockpit&&!game.drill.aa())body(models.airframe(game.craft(),true),{c.cabinOrigin(),c.bodyRot*c.cabinRotation},motion,true);
        }else{
            if(displayed==Unit::Jet&&!game.showingCrash())body(models.airframe(Unit::Jet,true),{c.bodyPos+c.bodyRot.rotate({4.8613633,0,.83875435}),c.bodyRot},motion,true);
            const auto lookAt=c.bodyPos+c.bodyRot.rotate(Drills::pivot)+c.aimDir*1400.;
            body(models.airframe(displayed),{c.bodyPos,c.bodyRot},motion,false,
                 game.drill.aa()&&!indoor?&lookAt:nullptr);
        }
        if(!hangar&&!cutout)for(size_t n=0;n<game.traffic.targets.size();++n){
            const auto& t=game.traffic.targets[n];
            if(t.hp<=0||(!(c.spectator&&n==0)&&(t.pos-c.pos).length()>1600.+game.opt.quality*800.)||dot(t.pos-c.pos,c.rot.forward())< -28.)continue;
            const auto& prev=n<game.previous.size()?game.previous[n]:t;
            bool blend=prev.id==t.id&&prev.hp>0&&(t.pos-prev.pos).length()<12.;
            auto at=blend?mix(prev.pos,t.pos,fraction):t.pos;
            auto rot=blend?slerp(prev.rot,t.rot,fraction):t.rot;
            if(game.drill.suspended())
                air::drawDelivery(game.fx.solid,game.fx.additive,at,rot,t.kind,game.drill.cargoTime,
                                  game.drill.canopy,game.drill.braking);
            else if(game.drill.delivery()&&game.drill.landed&&game.opt.effects&&t.id==Drills::vehicleId)
                air::drawLandingDust(game.fx.smoke,game.drill.pad,c.pos,c.rot,game.drill.landingAge);
            Motion actorMotion{motion.seconds,t.kind==Unit::Transport?1.:0.,
                 game.arcade.elevation(int(n),at,c.bodyPos)};
            const auto& rival=game.traffic.rivalPilot;
            if(rival.thinking&&rival.source==t.id&&rival.body.loaded()){
                actorMotion.blend=rival.body.blend;
                actorMotion.pitch=air::clamp(rival.body.pitchRate/1.3,-1.,1.);
                actorMotion.roll=air::clamp(rival.body.rollRate/2.,-1.,1.);
                actorMotion.yaw=air::clamp(rival.body.yawRate/.85,-1.,1.);
            }
            if(game.drill.rollingAA())game.drill.chassisMotion(actorMotion,fraction);
            const bool localAA=t.kind==Unit::AA&&bool(game.terrain.personal());
            if(localAA){
                actorMotion.rollMetres=blend?mix(prev.travel,t.travel,fraction):t.travel;
                const auto forward=prev.rot.conj().rotate(t.rot.forward());
                actorMotion.roll=t.transit?clamp(forward.y*98.,-1.,1.):0.;
            }
            body(game.drill.rollingAA()||game.drill.dropCrew()||localAA?models.airframe(Unit::AA):models.actor(t),{at,rot},actorMotion,
                 false,game.drill.dropCrew()?&game.drill.dropAxis:game.drill.delivery()?nullptr:&c.bodyPos);
        }
        if(!hangar&&!cutout){
            if(game.opt.effects)game.fx.glints(c,game.ord,game.warning,game.traffic.targets,game.jet.pos,fraction,game.opt.quality);
            for(auto& [kind,pose]:game.fx.rounds)body(models.munition(kind),pose,{});
            for(auto [shape,mat]:{std::pair(&game.fx.solid,"Shell"),std::pair(&game.fx.smoke,"Vapor"),std::pair(&game.fx.additive,"Flame")}){
                shape->texture=mat;render(*shape,{},true);
            }
        }
        [pass endEncoding];
        c=unposed;
        if(detail)OpticalGlass::display(batch,worldColour,sceneTexture);
        if(observing)glass.record(gpu,lib,batch,worldColour,c,exposure,detail,samples);
        else glass.reset();
        target=[MTLRenderPassDescriptor renderPassDescriptor];
        a=target.colorAttachments[0];a.texture=finalImage;a.loadAction=MTLLoadActionDontCare;a.storeAction=MTLStoreActionStore;
        pass=[batch renderCommandEncoderWithDescriptor:target];
        [pass setRenderPipelineState:pipeline(live?"present":"finish")];
        [pass setFragmentTexture:sceneTexture atIndex:0];
        const uint32_t aa=(pilot.fxaa?1u:0u)|(samples>1?2u:0u)|(game.opt.effects?4u:0u)|(cutout?8u:0u)|((fine.active()&&!hangar)?16u:0u);
        [pass setFragmentBytes:&aa length:sizeof(aa) atIndex:0];
        if(live)[pass setFragmentTexture:layer atIndex:1];
        [pass drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [pass endEncoding];
        if(screen){[batch presentDrawable:screen];[batch commit];return;}
        [batch commit];[batch waitUntilCompleted];errorIf(batch.error);
#ifdef AIRSHIFT_MAP_CHECK
        lastGPUms=1000.*(batch.GPUEndTime-batch.GPUStartTime);
#endif
        if(capture)return;
        auto* bitmap=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:w pixelsHigh:h bitsPerSample:8
            samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w*4 bitsPerPixel:32];
        [finalImage getBytes:bitmap.bitmapData bytesPerRow:w*4 fromRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0];
        overlay(bitmap,hangar);
        auto* png=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        check([png writeToFile:NS((folder/(scene+".png")).string()) atomically:YES],"preview write");
        std::cout<<scene<<" "<<w<<" x "<<h<<" vfov "<<c.vfov<<"\n"<<std::flush;
    }
    inspection::FWorld viewer;
    Pilot initial;
    bool has(const char* token)const{return scene.find(token)!=string::npos;}
    void overlay(NSBitmapImageRep* bitmap,bool hangar){
        if(has("raw")||has("miniature")||has("poster"))return;
        using Page=inspection::EFlightPage;
        viewer.update(c,game,content);
        inspection::FAirshiftRun run(game,pilot,c,viewer);
        run.ViewWidth=w;run.ViewHeight=h;run.UISeconds=1.21;
        if(has("best"))for(auto& entry:run.Book.entries)entry={5825,2};
        run.Demonstrate=has("lesson");
        if(hangar)run.Page=Page::Hangar;
        if(has("notice"))run.Page=Page::Notice;
        if(has("menu")){
            run.Page=Page::Settings;
            run.Menu.tab=has("plans")?8:has("sens")?7:has("key")?4:has("threat")?1:has("flight")?2:0;
            run.Menu.planGroup=has("vehicle")?2:has("key")?1:0;
            if(has("plans")&&has("user")){
                run.Draft.storePlan(run.Menu.group(),2,"龙卷机动 · 低敏");
                run.Draft.storePlan(run.Menu.group(),3,"武直测试第三人称切换方案");
            }
            run.Menu.saveFailed=has("writefail");
            if(has("confirm"))run.Menu.confirm=int(inspection::EPlanClick::Store);
            if(has("last"))run.Menu.row=100;
            // Record the actual help text for a selected weapon in the same
            // layout as a live pilot. Keep row numbers out of capture scripts.
            if(has("distrow")){
                const std::string item=has("stinger")?"毒刺速度":has("atfour")?"镭射 AT4":
                    has("aaradar")?"AA 雷达":has("airpair")?"空空导弹":
                    has("javelin")?"标枪":has("secondary")?"副武器":"主武器";
                const auto rows=run.Menu.rows(run.Draft);
                const auto it=std::find_if(rows.begin(),rows.end(),[&](const auto& row){return row.name==item;});
                check(it!=rows.end(),"missing distance row");
                run.Menu.row=int(it-rows.begin());
            }
            if(has("sensroll"))run.Menu.row=has("scout")?2:7;
            if(has("sensyaw"))run.Menu.row=6;
            if(has("hover"))run.Menu.probeAlternate=true;
            if(has("flick"))run.Menu.probeCounts=360;
        }
        if(has("standview")||has("detailview")){
            run.Playing=true;run.ObserverSeat=has("detailview")?3:2;
            run.PlayingTick=game.ticks;run.Playback.data.resize(1200);
        }
        if(has("debrief"))run.Page=Page::Debrief;
        if(has("pause"))run.Page=Page::Pause;
        if(has("guide"))run.Page=Page::Guide;
        inspection::AAirshiftHUD target(bitmap);
        inspection::air_ui::Paint brush(run,&target);
        if(run.Page==Page::Fly)brush.Flight();else brush.Overlay();
        target.audit(scene);
        std::cout<<"draw "<<target.items<<", interactive "<<run.Hot.Num()<<", ";
    }
    void shot(const string& key){
        scene=key;
        w=1440;h=810;
        if(has("wide")){w=2560;h=720;}
        if(has("ultra")){w=2520;h=1080;}
        if(has("small")){w=1024;h=768;}
        if(has("tiny")){w=960;h=540;}
        if(has("hd")){w=1920;h=1080;}
        if(has("4k")){w=3840;h=2160;}
        if(has("miniature")){w=440;h=176;}
        if(has("poster")){w=750;h=300;}
        pilot=initial;
        auto& opt=pilot.opt;
        opt.setAircraft(has("scout")?1:has("heavy")?2:has("transport")?3:0);
        opt.quality=has("high")?2:has("medium")?1:0;
        if(has("noaa"))pilot.fxaa=false;
        opt.stingerFree=has("unlimited");
        if(has("rapid"))opt.wavePace=180;
        opt.course=has("swarm")?5:has("coast")?6:has("block")?7:has("lesson")?4:has("duel")?3:2;
        opt.challengeTier=has("elite")?2:has("easy")?0:1;
        opt.lesson=has("loop")?7:has("flare")?5:8;
        if(has("author"))pilot.setPreset(1);
        air::hangar::apply(opt,1);
        opt.enemyFire=true;
        if(has("telemetry"))opt.telemetry=true;
        if(has("rotate"))opt.mapNorth=false;
        if(has("cannon"))opt.primary[1]=1;
        if(has("missile"))opt.secondary[opt.aircraft]=1;
        if(has("radar"))opt.secondary[opt.aircraft]=2;
        const bool hangar=has("hangar")||has("notice");
        if(has("defence"))opt.course=Training::defence;
        if(has("strike"))opt.course=Training::strike;
        if(has("cargo"))opt.course=Training::delivery;
        if(has("agm"))opt.secondary[opt.aircraft]=secondaryCount(opt.aircraft)-1;
        opt.training.location=has("cave")?0:has("cliff")?2:1;
        opt.training.target=opt.training.airdrop=has("tank")?1:has("hauler")?2:has("runner")?4:has("rover")?5:0;
        opt.training.manual=has("call");
        opt.training.returnFire=!has("quiet");opt.training.moving=has("moving");
        opt.training.gun=has("biggun");opt.training.missile=has("radar");
        opt.training.evasive=!has("linear");
        opt.training.leadMode=has("prooptic")?2:has("nooptic")?0:1;
        if(has("endless")){opt.training.aaHealth=0;opt.training.heavyHealth=0;}
        opt.normalize();
        auto liveOpt=opt;
        if(hangar)liveOpt.course=2;
        game.reset(liveOpt);
        if(worldVariant!=game.terrain.variant()){
            worldVariant=game.terrain.variant();
            auto sky=std::move(world.back());buffers.clear();
            world=game.terrain.build(opt.quality);world.push_back(std::move(sky));syncMap();
        }
        if(has("second"))game.second=true;
        if(game.drill.active()){
            int n=has("initial")?0:has("debrief")?3000:game.drill.delivery()?473:game.drill.aa()?50:12;
            const auto token=key.find("tick");
            if(token!=string::npos)n=std::stoi(key.substr(token+4));
            for(int i=0;i<n&&!game.finished();++i){
                Command action;
                action.flight.view=has("seat")&&i==0;
                action.flight.zoom=has("scope");
                action.flight.throttle=has("ramp")&&i<310?1.:0.;
                action.flight.brake=has("ramp")&&i>=310;
                action.flight.dy=has("ramp")&&i==70?-600.:0.;
                action.fire=has("shoot");
#ifndef AIRSHIFT_MAC_PLAYER
                // Inspection-only cursor movements follow the last displayed
                // solution. Never built into the player or used by the AI.
                if(has("trackpoint")&&game.drill.aa()){
                    const auto& d=game.drill;
                    const auto t=game.traffic.targets.front().pos;
                    const auto view=game.camera();
                    const auto look=d.lead.visible?d.lead.bore:(t-view.aimOrigin).unit();
                    const auto f=game.jet.rot.conj().rotate(look);
                    const auto gain=.108*rad*opt.training.sensitivity*.01*mix(1.,opt.training.scopeSensitivity*.01,d.zoom);
                    action.flight.dx=clamp(std::remainder(std::atan2(f.y,f.x)-d.demandYaw,2.*air::pi)/gain,-12.,12.);
                    action.flight.dy=clamp((std::atan2(f.z,std::hypot(f.x,f.y))-d.demandPitch)/gain*(game.jet.cfg.invertY?1.:-1.),-12.,12.);
                    action.fire=has("shoot")&&d.lead.aligned;
                }
#endif
                game.step(action);
            }
        }
        if(game.arcade.active()){
            int ticks=has("initial")?0:has("fatal")?1200:has("early")?646:has("fired")?788:has("late")?926:has("jam")?907:has("pick")?775:858;
            if(opt.course==6&&!has("initial"))ticks=has("late")?484:has("early")?220:104;
            if(opt.course==7&&!has("initial"))ticks=has("late")?1170:has("early")?690:930;
            auto n=key.find("tick");
            if(n!=string::npos)ticks=std::stoi(key.substr(n+4));
            for(int k=0;k<ticks&&!game.finished();++k){
                Command action;
                if(has("jam"))action.flare=k==849;
                if(has("brake"))action.flight.brake=true;
                if(has("manual"))action.flight.throttle=k<400?.16:0.;
                game.step(action);
            }
        }
        if(has("limit")&&!has("unlimited"))game.jet.reset({2880.,-2240.,912.},Quat::euler(2.44,-.32,.69));
        else if(has("low")&&!has("lowangle"))game.jet.reset({-324,132,47},Quat::euler(.145,-.024,.12));
        else if(has("water"))game.jet.reset({-1412,807,320},Quat::euler(-.35,-.28,-.25));
        else if(has("climb"))game.jet.reset({-690,0,610},Quat::euler(0,.34,0));
        else if(has("roll"))game.jet.reset({-708,-88,590},Quat::euler(.08,-.19,.85));
        else if(has("over")&&!has("rover"))game.jet.reset({-699,0,590},Quat::euler(.3,air::pi/2.,.69));
        if(has("lesson")&&!hangar){
            Command cmd;cmd.demo=1;
            for(int i=0;i<(has("loop")?330:has("flare")?790:143);++i)game.step(cmd);
        }
        game.jet.pilot=has("seat")||has("climb");
        game.agl=game.jet.pos.z-game.terrain.floor(game.jet.pos.x,game.jet.pos.y);
        game.mapOpen=has("chart");
        // Deliberate presentation fixtures: no synthetic alert, damage or input
        // is injected into the playable build or used as simulation evidence.
        if(has("alert")||has("pending")||has("laser")){
            const auto phase=has("laser")?AlertStage::Laser:has("pending")?AlertStage::Pending:AlertStage::Incoming;
            game.ord.alerts={{phase,Weapon::Stinger,game.jet.pos+Vec3{170,-184,-120},.72,1}};
            if(has("alert")){
                game.ord.alerts.push_back({AlertStage::Incoming,Weapon::AAPair,game.jet.pos+Vec3{-94,160,-134},1.,2});
                game.markedLeft=21.7;game.high=true;
            }
        }
        if(has("debrief")&&!game.arcade.active()&&!game.drill.active()){
            const bool aa=!has("lock");
            game.ord.time=66.;game.ord.hp=0;
            game.ord.losses={{21.2,14,86,Weapon::AA30,Unit::AA,1,false},
                {37.2,40,46,Weapon::Stinger,Unit::Infantry,2,true},
                {66.,46,0,aa?Weapon::AAPair:Weapon::Javelin,aa?Unit::AA:Unit::Infantry,3,true}};
        }
        // These inspection cases exercise the same RangeSession, swept contacts
        // and emitters as the player. The tracking camera is inspection-only.
        std::optional<Vec3> lastSurface;
        if(has("volley")||has("splash")||has("tarmac")||has("fxtower")||has("ditch")){
            auto& j=game.jet;
            auto field=[](double u,double v,double height) {
                return Vec3{225,222,18}+Quat::euler(8.*rad,0,0).rotate({u,v,height});
            };
            game.ord.invulnerable=0.;
            game.opt.enemyFire=false;
            game.opt.quality=has("high")?2:has("medium")?1:0;
            if(has("fxtower"))j.reset(field(-208,203.,20.),Quat::euler(98.*rad,0,0),106.);
            else if(has("ditch")) {
                j.reset({-760.,-635.,3.2},Quat::euler(.07,-.29,0),0.);
                j.vel={6.,0.,-27.};
            }else if(has("splash"))j.reset({-760.,-669.,48.},Quat::euler(.16,-.49,0.),0.);
            else if(has("tarmac"))j.reset(field(-248.,0,66.),Quat::euler(8.*rad,-.43,.075),0.);
            else j.reset(field(-168.,0,125.),Quat::euler(.13,-.11,.18),opt.aircraft?25.:94.);
            j.observerSeat(has("seat"));
            game.agl=j.pos.z-game.terrain.floor(j.pos.x,j.pos.y);
            int steps=has("early")?2:has("late")?74:has("splash")?37:has("tarmac")?43:29;
            if(has("scorch"))steps=263;
            if(has("fxtower")||has("ditch"))steps=has("early")?12:has("late")?91:34;
            for(int i=0;i<steps;++i) {
                if(game.releasing())game.advanceCrash();
                else {
                    Command cmd;
                    cmd.fire=!has("fxtower")&&!has("ditch")&&(!has("scorch")||i<4);
                    game.step(cmd);
                    for(auto& event:game.ord.events)if(event.kind==EventKind::Impact)lastSurface=event.pos;
                }
            }
        }
        if(has("peek"))game.jet.lookYaw=has("left")?-1.15:1.15;
        if(has("scope"))game.jet.zoom=1.;
        if(has("narrow"))game.jet.cfg.fov=45.;
        if(has("openlens"))game.jet.cfg.fov=110.;
        c=game.displayCamera(1.,h,w,has("detailview")?3:has("standview")?2:0);
        if(hangar){
            air::hangar::Orbit rig;
            if(has("turntable")){rig.time=0.;rig.yaw=1.75;rig.height=4.;rig.scale=.94;}
            c=air::hangar::preview(c,opt.aircraft,double(w)/h,1.,rig,opt.course>=5);
        }
        if(has("convoy")||has("ridgecam")){
            const bool wantAA=has("truck");
            for(auto& t:game.traffic.targets)if(t.kind==(wantAA?Unit::AA:Unit::Light)){
                const auto aim=t.pos;
                Vec3 off=Vec3{9.,-14.,6.}*(has("far")?7.:1.);
                if(has("ridgecam"))off={4.,-19.,1.1};
                c.pos=aim+off;
                c.rot=Quat::euler(std::atan2(-off.y,-off.x),std::atan2(-off.z,std::hypot(off.x,off.y)),0.);
                c.offsetX=c.offsetY=0.;c.pilot=false;c.vfov=45.;
                break;
            }
        }
        if(has("rail")||has("chasefx")){
            Vec3 aim=c.bodyPos,side=c.bodyRot.right(),dir=c.bodyRot.forward();
            Vec3 offset=side*(has("left")?-13.:13.)+dir*6.+Vec3{0,0,4.};
            if(has("chasefx")&&!game.ord.shots.empty()){
                const auto& shot=game.ord.shots.front();aim=shot.pos;
                offset=side*6.-dir*4.+Vec3{0,0,1.2};
            } else if(has("tarmac")||has("splash")){
                if(lastSurface)aim=*lastSurface;
                aim.z=game.terrain.floor(aim.x,aim.y);
                offset={5.,-8.,3.5};
            }
            c.pos=aim+offset;
            c.rot=Quat::euler(std::atan2(-offset.y,-offset.x),std::atan2(-offset.z,std::hypot(offset.x,offset.y)),0.);
            c.offsetX=c.offsetY=0.;c.pilot=false;c.vfov=45.;
        }
        auto frame=[&](Vec3 position,Vec3 aim,double fov,double roll=0.,double offset=0.,double top=0.){
            const auto d=aim-position;
            c.pos=position;c.rot=Quat::euler(std::atan2(d.y,d.x),std::atan2(d.z,std::hypot(d.x,d.y)),roll);
            c.offsetX=offset;c.offsetY=top;c.pilot=false;c.vfov=fov;c.zoom=0.;
        };
        // Native, single-pass camera poses for the practice drill cards.
        // This branch only runs in shot(), never during live training.
        if(has("roster")&&has("miniature")){
            const auto unit=Drills::type(key.back()-'0');
            c.bodyPos={0.,0.,250.};c.bodyRot={};
            frame(c.bodyPos+Vec3{16.,51.,8.7},c.bodyPos,12.);
            double l=1.,r=-1.,b=1.,t=-1.;
            for(const auto& p:models.airframe(unit)->parts)for(const auto& v:p.geo.vertices){
                const auto d=c.bodyPos+Vec3{v.x,v.y,v.z}-c.pos;
                const double f=dot(d,c.rot.forward()),x=dot(d,c.rot.right())/f,y=dot(d,c.rot.up())/f;
                l=std::min(l,x);r=std::max(r,x);b=std::min(b,y);t=std::max(t,y);
            }
            const double extent=std::max((r-l)/(2.5*.858),(t-b)/.81);
            c.vfov=2.*std::atan(extent*.5)/rad;
            c.offsetX=-(r+l)*.5/extent;c.offsetY=-(t+b)*.5/extent;
        }else if(game.drill.active()&&has("poster")&&has("pack")&&!game.traffic.targets.empty()){
            auto& target=game.traffic.targets.at(0);
            const auto screen=[&](double x,double y,double metres){
                const double f=metres*2.*std::tan(c.vfov*.5*rad);
                return c.pos+c.rot.forward()*metres+c.rot.right()*(((x-.5)*2.5-c.offsetX)*f)
                            +c.rot.up()*((.5-y-c.offsetY)*f);
            };
            auto rack=game.ord;
            rack.shots.clear();rack.events.clear();
            auto spark=[&](EventKind kind,Weapon weapon,Vec3 pos,Vec3 dir,int age){
                rack.events={{kind,weapon,pos,dir,0,0,1239+age}};
                for(int i=0;i<age;i++){
                    game.fx.tick(game.jet,rack,nullptr,&game.terrain);
                    rack.events.clear();
                }
            };
            if(game.drill.strike()){
                const Vec3 p=target.pos;
                frame(p+Vec3{8.4,17.9,-.38},p,24.,-.068,.501,-.008);
                c.bodyPos=screen(.199,.402,46.1);
                c.bodyRot=Quat::euler(.165,-.133,.552);
                const Vec3 hit=p+Vec3{-6.8,1.3,-2.29};
                spark(EventKind::Impact,Weapon::Rocket70,hit,(hit-c.bodyPos).unit(),15);
                spark(EventKind::Hit,Weapon::Cannon30,p+Vec3{-4.,1.88,-.17},c.bodyRot.forward(),4);
            }else if(game.drill.delivery()){
                const Vec3 p=target.pos;
                frame(p+Vec3{34.,32.,64.},p+Vec3{0.,0.,21.5},40.2,.084,.478,.015);
                c.bodyPos=screen(.309,.467,22.3);
                c.bodyRot=Quat::euler(-.138,-.128,.22);
            }else{
                const auto p=c.bodyPos;
                c.bodyRot=Quat::euler(1.946,0.,0.);
                frame(p+Vec3{11.1,18.4,-1.03},p,26.8,.07,.455,.104);
                target.pos=screen(.246,.393,37.);
                target.rot=Quat::euler(-.11,-.173,-.37);
                c.aimDir=(target.pos-p-c.bodyRot.rotate(Drills::pivot)).unit();
                const auto axis=c.bodyRot.conj().rotate(c.aimDir);
                const auto yaw=std::atan2(axis.y,axis.x);
                const auto tube=game.drill.barrelPivot(p,c.bodyRot,yaw)+c.aimDir*2.73;
                const auto flash=game.jet.pos+game.jet.rot.rotate(c.bodyRot.conj().rotate(tube-p));
                spark(EventKind::Launch,Weapon::AA30,flash,game.jet.rot.rotate(axis),2);
                Shot tracer;
                tracer.id=442;tracer.weapon=Weapon::AA30;tracer.owner=Unit::AA;
                tracer.speed=game.ord.spec(tracer.weapon).speed;
                tracer.origin=tube;tracer.dir=c.aimDir;tracer.travel=(target.pos-tube).length()*.57;
                tracer.pos=tube+tracer.dir*tracer.travel;
                tracer.prev=tracer.pos-tracer.dir*(tracer.speed*dt);
                game.ord.shots.push_back(tracer);
            }
        }else if(game.drill.active()&&has("survey")){
            const auto centre=game.drill.pad;
            if(has("upclose")&&!game.traffic.targets.empty()){
                const auto at=game.traffic.targets.front().pos;
                const bool shaft=game.terrain.variant()==1;
                if(game.drill.suspended()&&game.drill.canopy>.001){
                    const double extent=smooth(.02,.60,game.drill.canopy);
                    // Keep the camera inside the rock rim at this drop site.
                    if(shaft)frame(at+Vec3{13.,12.,60.},at+Vec3{0,0,18.*extent},60.);
                    else frame(at+Vec3{27.,54.,47.},at+Vec3{0,0,18.6*extent},45.);
                }else if(game.drill.delivery()){
                    const auto sight=at+Vec3{0,0,game.drill.landed?0.:-1.};
                    if(shaft)frame(at+Vec3{7.,11.,9.},sight,53.);
                    else frame(at+Vec3{12.,21.,8.},sight,42.);
                }
                else frame(at+Vec3{-45.,-30.,13.},at+Vec3{0,0,game.drill.braking>0.?0.:8.},36.);
            }else if(game.drill.aa())frame(centre+Vec3{65.,53.,47.},centre,50.);
            else if(has("cave"))frame(centre+Vec3{-29.,-78.,675.},centre+Vec3{0,0,220.},59.);
            else frame(centre+Vec3{-355.,-350.,141.},centre+Vec3{0,0,20.},56.);
        }else if(has("miniature")){
            const double ratio[]={1.02,.94,1.27,1.89};
            const auto origin=c.bodyPos;
            frame(origin+Vec3{14.5,36.,6.5}*ratio[opt.aircraft],origin,11.9);
        }else if(has("swarm")&&has("squad")){
            const auto anchor=game.traffic.targets[has("first")?game.arcade.cameraPost:has("right")?3:0].pos;
            if(has("lowangle"))frame(anchor+Vec3{1.75,6.9,-.74},anchor+Vec3{-.33,0,.11},20.,.025,.39);
            else if(has("cinema"))frame(anchor+Vec3{.74,4.05,-.58},anchor+Vec3{-.06,0,.16},29.5,.035,.37);
            else if(has("lineup"))frame(anchor+Vec3{4.,-50.,1.3},anchor+Vec3{0,38,0},7.4,0,.15);
            else if(has("ranks"))frame(anchor+Vec3{-65.,-50.,4.},anchor+Vec3{24.,35.,7.8},12.7,-.06);
            else if(has("column"))frame(anchor+Vec3{-106.,12.,3.},anchor+Vec3{60.,0,3.1},4.7,-.02);
            else frame(anchor+Vec3{-2.7,2.94,-.48},anchor+Vec3{-.17,0,.04},31.,-.09,.36,.02);
        }else if(has("swarm")&&has("rush")){
            const auto origin=game.arcade.focus;
            frame(origin+Vec3{132.,17.,9.},origin+Vec3{-30.,-2.,23.},22.,-.07);
        }else if(has("swarm")&&has("salvo")){
            const auto origin=game.arcade.focus;
            frame(origin+Vec3{-83.,-115.,25.},origin+Vec3{12.,20.,24.},25.,.03);
        }else if(has("block")&&has("cage")){
            auto anchor=game.traffic.targets[has("radar")?1:0].pos;
            frame(anchor+Vec3{-5.2,-7.8,.29},anchor+Vec3{0.,0.,.34},29.,.065,.43);
        }else if(has("coast")&&has("pursuit")){
            auto p=c.bodyPos;
            frame(p+Vec3{-14.4,4.1,2.45},p+Vec3{5.,0,.68},34.,-.095,.13);
        }else if(has("poster")){
            auto pos=c.bodyPos;
            if(has("bay"))frame({-878.,-84.,311.},{-105.,223.,30.},23.,.11);
            else {
                const double sc=opt.aircraft==2?1.35:opt.aircraft==0?1.43:1.07;
                frame(pos+Vec3{7.3,14.,2.96}*sc,pos,25.,has("heavy")?.11:-.16,.36,.06);
            }
        }
        draw(hangar);
    }
};
#ifndef AIRSHIFT_MAC_PLAYER
int main(int argc,char**argv){
    if(argc<4)return 2;
    @autoreleasepool {
        try {
            auto r=std::make_unique<Preview>();r->content=argv[1];r->folder=argv[2];r->init();
            for(int i=3;i<argc;++i)@autoreleasepool{r->shot(argv[i]);}
        }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
    }
    return 0;
}
#endif
