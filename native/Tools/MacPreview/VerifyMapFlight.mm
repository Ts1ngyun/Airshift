// A real flight on the supplied example. The only input paths are local
// test controls or recorded Commands. No read/write of user profiles.
#define AIRSHIFT_MAP_CHECK 1
#define AIRSHIFT_COMPONENT_TEST 1
#include "Player.mm"
#undef AIRSHIFT_COMPONENT_TEST
#include "../../Tests/TurretGuide.h"
namespace map_flight {
void picture(Live& state,const fs::path& out,int width,int height,const Camera* view=nullptr){
    @autoreleasepool{
        auto& v=state.video;auto& r=state.host;
        r.ViewWidth=v.w=width;r.ViewHeight=v.h=height;
        if(view)r.Eye=*view;
        else if(!r.Preview())r.Eye=r.Game.displayCamera(r.Fraction,height,width,r.ObserverSeat);
        v.viewer.update(v.c,v.game,v.content);
        state.canvas(!view);
        if(view)memset(state.layer.bitmapData,0,size_t(width)*height*4);
        auto target=v.texture(width,height,MTLPixelFormatBGRA8Unorm,false,true);
        v.draw(r.Preview(),nil,state.upload(),r.Fraction,target);
        auto* bitmap=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:width pixelsHigh:height
            bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:width*4 bitsPerPixel:32];
        [target getBytes:bitmap.bitmapData bytesPerRow:width*4 fromRegion:MTLRegionMake2D(0,0,width,height) mipmapLevel:0];
        unsigned long sum=0;
        for(int i=0;i<width*height;++i){
            auto* p=bitmap.bitmapData+4*i;std::swap(p[0],p[2]);sum+=p[0]+p[1]+p[2];
        }
        check(sum>static_cast<unsigned long>(width)*height*20,"empty frame");
        auto* file=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        check([file writeToFile:NS(out.string()) atomically:YES],"frame write");
    }
}
#include "VerifyPresets.inl"
#include "VerifyOptics.inl"
#include "VerifyCoach.inl"
void run(const fs::path& content,const fs::path& dest,const fs::path& sample){
    if(sample=="--coach"){coachShots(content,dest);return;}
    if(sample=="--optics"){opticalShots(content,dest);return;}
    if(sample=="--presets"){
        const auto* root=std::getenv("AIRSHIFT_TEST_MAPS");
        for(int i=0;i<2;++i) @autoreleasepool{verifyPreset(content,dest,root?fs::path(root):content/"Flight"/"Maps",i);}
        return;
    }
    const auto home=dest/"profile";
    fs::create_directories(home/"MapLab");
    fs::copy_file(sample,home/"MapLab/project.airmap");
    auto live=std::make_unique<Live>();
    live->init(content,dest,home,true);
    auto& v=live->video;auto& r=live->host;auto& g=v.game;
    check(r.PersonalMap&&r.PersonalMap->routes.size()==4&&r.PersonalMap->textures.size()>0,"sample selected");
    double tick=1.;
    auto frame=[&]{live->update(1600,900,tick+=1./60.,1./60.);};
    auto press=[&](int key){r.Input.key(key,true);r.Input.key(key,false);frame();frame();};
    frame();check(r.Page==Page::Notice,"notice");
    press('M');check(!r.RequestMap,"notice before map workshop");
    press(13);press('1');check(r.Page==Page::Hangar,"hangar");
    r.Pick(hangar::Pick::Aircraft,2);r.Pick(hangar::Pick::Fire,0);frame();
    picture(*live,dest/"apron.png",1600,900);
    auto hot=std::find_if(r.Hot.begin(),r.Hot.end(),[](auto& h){return h.Action==inspection::EHot::MapLab;});
    check(hot!=r.Hot.end(),"map click available");
    r.Input.pointerX=int(hot->X+hot->W*.5);r.Input.pointerY=int(hot->Y+hot->H*.5);
    press(1);check(r.RequestMap&&!r.RequestLivery,"hangar click");r.RequestMap=false;
    press(13);
    check(g.terrain.imported()&&g.traffic.targets.size()==4&&v.personalSun&&v.userTextures.size()>2,"mesh materials");
    check(g.jet.pos.x< -770&&g.agl>329.,"sample starting point");
    picture(*live,dest/"inbound.png",1600,900);
    r.Input.key('M',true);frame();frame();check(g.mapOpen,"map overlay");
    picture(*live,dest/"chart.png",1600,900);
    r.Input.key('M',false);frame();
    auto* aa=&g.traffic.targets.at(0);
    double peak=0.,speed=0.,minY=0.,back=0.;
    std::ofstream trail(dest/"traffic.csv");trail<<"t,x,y,z,kph,travel,active\n";
    for(int i=0;i<120*83&&!g.finished();++i){
        Command input;input.flight.throttle=clamp(.17+.027*(330.-g.jet.pos.z)-.06*g.jet.vel.z,-.72,1.);
        r.ClockStep(input);
        peak=std::max(peak,aa->pos.z);minY=std::min(minY,aa->pos.y);
        speed=std::max(speed,-aa->vel.y*3.6);
        if(aa->vel.y>0)back=std::max(back,aa->pos.y-minY);
        if(i%12==0)trail<<g.ord.time<<','<<aa->pos.x<<','<<aa->pos.y<<','<<aa->pos.z<<','<<aa->vel.length()*3.6<<','<<aa->travel<<','<<aa->transit<<'\n';
    }
    std::cout<<"Driving AA: highest "<<peak<<", speed "<<speed<<", furthest "<<minY<<", reverse distance "<<back<<"\n";
    check(g.alive()&&peak>=41.7&&minY< -364.&&back>93.&&speed>22.&&speed<24.01,"road and return");
    air::Tape tape;
    check(r.SaveTape(true)&&tape.load(home/"manual.flight")&&tape.mapKey==mapIdentity(*r.PersonalMap),"saved");
    auto final=g.jet.pos;auto end=aa->pos;
    r.PlayTape(true);while(r.Playing&&r.Page==Page::Fly&&r.PlayingTick<tape.data.size())r.HandleControls(.25);
    check((g.jet.pos-final).length()<.0001&&(g.traffic.targets.front().pos-end).length()<.0001,"reload trajectory");
    std::cout<<"Replay: "<<tape.data.size()<<" samples, exact player and route\n";
    r.OpenHangar();r.Pick(hangar::Pick::Aircraft,2);r.StartRound();
    Command down;down.flight.pitch=-1.;
    for(int i=0;i<160&&g.jet.rot.forward().z>-.36;i++)r.ClockStep(down);
    r.Fraction=1.;
    picture(*live,dest/"field.png",1920,1080);
    r.ClockStep({});Command view;view.flight.view=true;r.ClockStep(view);r.ClockStep({});
    picture(*live,dest/"cabin.png",1920,1080);
    auto d=std::make_shared<MapLayout>(*r.PersonalMap);
    d->start={-360.,14.,0.};d->playerAGL=89.;d->yaw=0.;
    r.PersonalMap=d;
    r.OpenHangar();r.Pick(hangar::Pick::Aircraft,1);r.StartRound();frame();
    for(int i=0;i<160&&g.jet.rot.forward().z>-.27;++i)r.ClockStep(down);
    r.Fraction=1.;picture(*live,dest/"tower.png",1920,1080);
    r.OpenHangar();frame();
    check(!g.terrain.imported()&&v.userTextures.empty()&&!v.personalSun,"returned to stock");
    r.PlayTape(true);check(!r.Playing&&r.Page==Page::Hangar,"replay identity");
    std::cout<<"PASS Workshop Metal: 6 real frames, ramp, return, activation, replay, mismatch and stock map\n";
}
}
int main(int argc,char** argv){
    if(argc!=4)return 2;
    @autoreleasepool {
        try{[NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
            map_flight::run(argv[1],argv[2],argv[3]);}
        catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
    }
}
