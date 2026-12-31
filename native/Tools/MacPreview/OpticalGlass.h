#pragma once
#include <array>
#include <memory>
#include "OpticalSight.h"
// One-way, asynchronous colour readback. A busy GPU drops a sample instead of
// blocking drawing. Sample times are simulation times for slow play and replay.
struct OpticalGlass {
    struct Exposure {
        id<MTLBuffer> mono=nil;
        id<MTLCommandBuffer> fence=nil;
        air::GlassView view{};
        bool cockpit=false;
    };
    id<MTLComputePipelineState> pipeline=nil;
    std::array<Exposure,3> ring{};
    air::OpticalSight track;
    int read=0,used=0;
    double sent=-1.;
    bool wasPilot=false;
    int sampled=0;
    static bool enabled(const air::RangeSession& g){
        return g.drill.aa()&&!g.opt.legacyFlight&&g.drill.leadMode==1&&
            (g.selected()==air::Weapon::AA20||g.selected()==air::Weapon::AA30);
    }
    void reset(){
        if(sent<0.&&!used)return;
        for(auto& s:ring)s={};
        read=used=0;sent=-1.;track.clear();
    }
    // Wide views can lose a whole silhouette between adjacent pixel centres.
    // Rasterise a small, denser colour tile beside the normal image using the
    // exact same draw calls, clipping, materials, smoke and camera. Only the
    // viewport transform differs. Never render past the original frustum.
    static constexpr double tileFocal=1800.;
    static int tileSize(id<MTLDevice> gpu,const air::Camera& c,int height){
        const double f=.5*height/std::tan(.5*c.vfov*air::rad);
        return f<1450.&&[gpu supportsVertexAmplificationCount:2]?std::min(768,height/8*8):0;
    }
    bool due(double time,bool cockpit)const{
        return time<sent-.001||wasPilot!=cockpit||(time-sent>=1./30.-.0001&&used<int(ring.size()));
    }
    void viewports(id<MTLRenderCommandEncoder> pass,const air::Camera& c,int w,int h,int side,double time)const{
        const double scale=tileFocal*2.*std::tan(.5*c.vfov*air::rad)/h;
        const MTLViewport views[]={{0.,0.,double(w),double(h),0.,1.},
            {w+.5*side-(.5*w+c.sightX*h)*scale,.5*side-(.5-c.sightY)*h*scale,w*scale,h*scale,0.,1.}};
        const MTLScissorRect clips[]={{0,0,NSUInteger(w),NSUInteger(h)},
            {NSUInteger(w),0,NSUInteger(side),NSUInteger(side)}};
        const MTLVertexAmplificationViewMapping mapping[]={{0,0},{1,0}};
        const NSUInteger count=due(time,c.pilot)?2:1;
        [pass setViewports:views count:count];
        [pass setScissorRects:clips count:count];
        [pass setVertexAmplificationCount:count viewMappings:mapping];
    }
    static void display(id<MTLCommandBuffer> cmd,id<MTLTexture> world,id<MTLTexture> scene){
        auto blit=[cmd blitCommandEncoder];
        [blit copyFromTexture:world sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
              sourceSize:MTLSizeMake(scene.width,scene.height,1) toTexture:scene destinationSlice:0
              destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];
        [blit endEncoding];
    }
    void record(id<MTLDevice> gpu,id<MTLLibrary> lib,id<MTLCommandBuffer> cmd,id<MTLTexture> scene,
                const air::Camera& camera,double time,int tile,int samples){
        if(time<sent-.001||wasPilot!=camera.pilot)reset();
        wasPilot=camera.pilot;
        if(!due(time,camera.pilot))return;
        if(!pipeline){
            auto fn=[lib newFunctionWithName:@"glassImage"];
            check(fn!=nil,"AA optical camera program");
            NSError* e=nil;
            pipeline=[gpu newComputePipelineStateWithFunction:fn error:&e];errorIf(e);
        }
        const int width=int(scene.width),height=int(scene.height);
        const double native=.5*height/std::tan(.5*camera.vfov*air::rad);
        const double f=tile?tileFocal:native;
        // Keep a crossing silhouette inside the sample when the pilot is
        // looking at the lead marker in the narrow-field 2.8x sight.
        // A diving helicopter can approach the top of the glass when
        // the barrel reaches its 80 degree stop.
        const double crop=.61+.39*air::smooth(1.80,3.05,f/height);
        // Keep small patches at native resolution. Downsample only when
        // the crop itself exceeds the read-back budget, including 4K zoom.
        constexpr int limit=1840;
        const double region=tile?tile:std::min(width,height)*crop;
        const double scale=std::max(1.,region/limit);
        const int side=std::min(limit,(int(region/scale)/8)*8);
        if(side<48)return;
        auto& sample=ring[(read+used)%ring.size()];
        const auto bytes=size_t(side*side);
        if(!sample.mono||sample.mono.length<bytes)sample.mono=[gpu newBufferWithLength:bytes options:MTLResourceStorageModeShared];
        if(!sample.mono)return;
        const double span=height*f/(native*scale);
        const double dx=camera.offsetX-(tile?camera.sightX:0.);
        const double dy=camera.offsetY-(tile?camera.sightY:0.);
        sample.view={camera.pos,camera.rot,time,f/scale,side*.5+dx*span,
                     side*.5-dy*span,side,side};
        sample.view.boreOffsetY=(camera.offsetY-camera.sightY)*span;
        const simd_float4 regionInfo={tile?width-.5f*tile:.5f*width,tile?.5f*tile:.5f*height,
                                      float(tile),samples>1||scale>1.?1.f:0.f};
        sample.cockpit=camera.pilot;
        const simd_float4 info={float(side),float(scale),float(std::max(6.,f*.009)),track.active(time)?1.f:0.f};
        auto encoder=[cmd computeCommandEncoder];
        [encoder setComputePipelineState:pipeline];
        [encoder setTexture:scene atIndex:0];
        [encoder setBuffer:sample.mono offset:0 atIndex:0];
        [encoder setBytes:&info length:sizeof(info) atIndex:1];
        [encoder setBytes:&regionInfo length:sizeof(regionInfo) atIndex:2];
        [encoder dispatchThreadgroups:MTLSizeMake(side/8,side/8,1) threadsPerThreadgroup:MTLSizeMake(8,8,1)];
        [encoder endEncoding];
        sample.fence=cmd;++used;sent=time;
    }
    void poll(air::RangeSession& g,const air::Camera& camera){
        if(!enabled(g)){reset();return;}
        if(g.ord.time<sent-.001||wasPilot!=camera.pilot)reset();
        while(used){
            auto& frame=ring[read];
            const auto status=frame.fence.status;
            if(status<MTLCommandBufferStatusCompleted)break;
            if(status==MTLCommandBufferStatusCompleted&&frame.cockpit==camera.pilot&&g.ord.time-frame.view.time<.15){
                track.ingest(frame.view,{static_cast<const uint8_t*>(frame.mono.contents),
                             size_t(frame.view.width)*frame.view.height});
                ++sampled;
            }
            frame.fence=nil;
            read=(read+1)%int(ring.size());--used;
        }
        g.drill.visual(track,camera,g.jet,g.ord.spec(g.selected()),g.ord.time);
    }
};
