// Offline Metal / AppKit tests. Markings are synthetic validation images,
// never installed as skins. Inputs are sent to this test's controls only.
#define AIRSHIFT_COMPONENT_TEST 1
#include "Player.mm"
#undef AIRSHIFT_COMPONENT_TEST
#include <iomanip>
namespace livery_test {
using namespace air_livery;
using namespace air_studio;
int tests=0;
inline void verify(bool truth,const string& name){++tests;check(truth,name);}
struct Image {
    int width=0,height=0;
    std::vector<unsigned char> data;
    explicit Image(NSBitmapImageRep* bitmap){
        check(bitmap&&bitmap.samplesPerPixel==4&&bitmap.bitsPerSample==8,"four-channel image required");
        width=int(bitmap.pixelsWide);height=int(bitmap.pixelsHigh);
        data.resize(width*height*4);
        for(int y=0;y<height;++y)std::memcpy(data.data()+y*width*4,bitmap.bitmapData+y*bitmap.bytesPerRow,width*4);
    }
    explicit Image(const fs::path& p):Image([NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfURL:url(p)]]){}
    size_t difference(const Image& b,int threshold=1)const{
        check(width==b.width&&height==b.height,"matching frame dimensions");
        size_t count=0;
        for(size_t i=0;i<data.size();i+=4){
            int diff=0;
            for(int c=0;c<3;++c)diff+=std::abs(int(data[i+c])-int(b.data[i+c]));
            count+=diff>threshold;
        }
        return count;
    }
};
inline NSBitmapImageRep* bitmap(int w,int h){
    auto* b=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:w pixelsHigh:h
            bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
            bytesPerRow:w*4 bitsPerPixel:32];
    std::memset(b.bitmapData,0,w*h*4);
    return b;
}
template<class Fn>NSData* sample(int w,int h,Fn fn){
    auto* b=bitmap(w,h);
    [NSGraphicsContext saveGraphicsState];
    auto* ctx=[NSGraphicsContext graphicsContextWithBitmapImageRep:b];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx.CGContext flipped:YES];
    auto* mat=[NSAffineTransform transform];[mat translateXBy:0 yBy:h];[mat scaleXBy:1. yBy:-1.];[mat concat];
    fn();[NSGraphicsContext restoreGraphicsState];
    return [b representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
}
inline NSData* logo(){
    return sample(1000,326,[]{
        for(int k=0;k<3;++k){
            double edge=54.+k*76.;
            segment(edge,24.,edge+143.,161.,k==2?0xf4fdff:0x05e2c2,56.);
            segment(edge+143.,161.,edge,299.,k==2?0xf4fdff:0x05e2c2,56.);
        }
        auto* font=[NSFont fontWithName:@"HelveticaNeue-Bold" size:287.];
        [@"027" drawAtPoint:NSMakePoint(383.,-14.) withAttributes:@{NSFontAttributeName:font,
                                                                   NSForegroundColorAttributeName:ink(0xffffff)}];
        fill(rect(403.,276.,456.,22.),0x06e3bb);
        fill(rect(877.,276.,86.,22.),0xff9234);
    });
}
inline NSData* checker(){
    return sample(540,300,[]{
        fill(rect(0,0,540,300),0xffffff);
        fill(rect(12,12,258,138),0xff1000);
        fill(rect(270,12,258,138),0x0022f0);
        fill(rect(12,150,258,138),0xff9b00);
        fill(rect(270,150,258,138),0x009efa);
    });
}
inline void write(NSData* bytes,const fs::path& p){
    check([bytes writeToURL:url(p) options:NSDataWritingAtomic error:nil],"cannot write test result");
}
inline void fixture(Preview& v,const fs::path& folder){
    auto* source=[NSBitmapImageRep imageRepWithData:logo()];
    auto* small=[source representationUsingType:NSBitmapImageFileTypeJPEG properties:@{}];
    auto jpeg=decode(v,small);
    verify(jpeg->pixels.width==1000&&jpeg->pixels.height==326,"JPEG import");
    NSMutableData* rotated=[NSMutableData data];
    Owner<CGImageDestinationRef> writer(CGImageDestinationCreateWithData((__bridge CFMutableDataRef)rotated,
                                                                    CFSTR("public.jpeg"),1,nullptr));
    auto props=@{(__bridge NSString*)kCGImagePropertyOrientation:@6,
                 (__bridge NSString*)kCGImagePropertyTIFFDictionary:@{(__bridge NSString*)kCGImagePropertyTIFFArtist:@"QA-record"}};
    CGImageDestinationAddImage(writer,source.CGImage,(__bridge CFDictionaryRef)props);
    verify(CGImageDestinationFinalize(writer),"test orientation fixture");
    auto upright=decode(v,rotated);
    verify(upright->pixels.width==326&&upright->pixels.height==1000,"EXIF orientation");
    Owner<CGImageSourceRef> clean(CGImageSourceCreateWithData((__bridge CFDataRef)upright->png,nullptr));
    NSDictionary* meta=CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(clean,0,nullptr));
    verify(!meta[(__bridge NSString*)kCGImagePropertyTIFFDictionary][(__bridge NSString*)kCGImagePropertyTIFFArtist],
           "camera metadata removed");
    auto png=decode(v,checker());
    verify(png->pixels.width==540&&png->pixels.height==300,"PNG import");
    auto big=decode(v,sample(4608,800,[]{fill(rect(0,0,4608,800),mint);}));
    verify(big->pixels.width==2048&&big->pixels.height<=356,"large image resampling");
    auto expectFailure=[&](NSData* data){
        bool failed=false;try{(void)decode(v,data);}catch(const std::exception&){failed=true;}
        verify(failed,"invalid image rejected");
    };
    expectFailure([NSData data]);expectFailure([@"not an image" dataUsingEncoding:NSUTF8StringEncoding]);
    expectFailure(sample(256,256,[]{}));
    auto scope=folder/"bad";fs::create_directories(scope/"Liveries");
    Design ok;ok.art=jpeg;ok.layer[0].active=true;ok.sync(0);
    save(v,scope,7,ok);write(checker(),document(scope,8));write(encode(ok,7),document(scope,9));
    load(v,scope);
    verify(!v.livery.issue[7]&&v.livery.active[7].design.painted()&&v.livery.issue[8]&&v.livery.issue[9],
           "bad and cross-vehicle documents are isolated");
    auto* bytes=encode(ok,7);
    NSMutableDictionary* invalid=[NSPropertyListSerialization propertyListWithData:bytes
                        options:NSPropertyListMutableContainersAndLeaves format:nil error:nil];
    invalid[@"faces"][2][3]=@(INFINITY);
    NSData* bad=[NSPropertyListSerialization dataWithPropertyList:invalid format:NSPropertyListBinaryFormat_v1_0
                     options:0 error:nil];
    bool rejected=false;try{(void)parse(v,bad,7);}catch(const std::exception&){rejected=true;}
    verify(rejected,"nonfinite transforms rejected");
    load(v,folder/"fresh");
}
inline void geometry(Preview& v,const fs::path& folder){
    Stage s;
    auto* encoded=checker();Design d;d.art=decode(v,encoded);d.link=false;
    auto output=std::ofstream(folder/"screens.csv");
    output<<"unit,face,active_pixels,opposite_pixels,flip_uv_pixels,opacity_zero_pixels,serialized_reload_difference\n";
    int n=0;
    const auto shot=[&](int k,int f,const Design& mark){
        s.face(f);s.draw(v,k,mark,730,420);
        return Image((NSBitmapImageRep*)s.picture.representations.firstObject);
    };
    for(int k=0;k<fleet;++k)for(int f=0;f<sides;++f)@autoreleasepool{
        d.layer={};auto& l=d.layer[f];l.active=true;l.size=.72;
        const auto original=shot(k,f,{});
        auto edited=shot(k,f,d);
        auto hidden=shot(k,f^1,{});
        const size_t active=original.difference(edited,9);
        const size_t through=hidden.difference(shot(k,f^1,d),9);
        l.uFlip=l.vFlip=true;
        const size_t flipped=edited.difference(shot(k,f,d),9);
        l.opacity=0.;
        const size_t faded=original.difference(shot(k,f,d),0);
        l.opacity=1.;l.uFlip=l.vFlip=false;
        auto reopened=parse(v,encode(d,k),k);
        size_t reload=edited.difference(shot(k,f,reopened),1);
        output<<keys[k]<<','<<faceNames[f]<<','<<active<<','<<through<<','<<flipped<<','<<faded<<','<<reload<<std::endl;
        verify(active>40&&flipped>30,"no projected change on "+string(keys[k])+" "+faceNames[f]);
        verify(!through,"marking on hidden surface "+string(keys[k])+" "+faceNames[f]);
        verify(!faded&&!reload,"non-deterministic layer or zero opacity");
        verify(!v.livery.active[k].design.art,"studio modified installed marking");
        ++n;
    }
    std::cout<<"PASS "<<n<<" surface projections on ten exteriors\n";
}
inline void page(ASLiveryCanvas* view,const fs::path& folder,const char* name=nullptr){
    auto image=sample(1168,696,[=]{[view drawRect:view.bounds];});
    if(name)write(image,folder/(string(name)+".png"));
}
inline void studio(Preview& v,const fs::path& folder){
    const auto home=folder/"local";fs::create_directories(home);
    auto* window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,1210.,785.)
                      styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    window.releasedWhenClosed=NO;window.alphaValue=0.;
    auto* view=[ASLiveryWindow openFor:&v home:home parent:window];
    verify(view&&[view.window isKindOfClass:ASLiveryWindow.class]&&view.window.sheetParent==window,
           "integrated editor sheet");
    auto& st=view->studio;
    st.select(4,0);
    page(view,folder,"empty");
    const auto run=[&](int id){
        auto p=std::find_if(st.buttons.begin(),st.buttons.end(),[&](auto h){return h.id==id;});
        verify(p!=st.buttons.end(),"missing interactive control "+std::to_string(id));
        auto centre=NSMakePoint(NSMidX(p->r),NSMidY(p->r));
        verify(st.hit(centre)==id,"overlapping controls");
        [view selectAction:id];page(view,folder);
    };
    auto file=home/"test.png";write(logo(),file);
    [view useFile:url(file)];verify(st.design().painted()&&st.count()==1,"live file import");
    fs::remove(file);
    page(view,folder);
    run(Undo);verify(!st.design().painted()&&!st.count(),"undo import");
    run(Redo);verify(st.design().painted(),"redo import");
    const auto key=[&](unsigned short code,NSEventModifierFlags flags=0){
        auto* e=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:flags timestamp:42.
                                    windowNumber:view.window.windowNumber context:nil characters:@" " charactersIgnoringModifiers:@" "
                                    isARepeat:NO keyCode:code];
        [view keyDown:e];page(view,folder);
    };
    const auto nativeDrag=[&](NSPoint p,NSPoint q){
        const auto event=[&](NSPoint at,NSEventType type){
            return [NSEvent mouseEventWithType:type location:[view convertPoint:at toView:nil] modifierFlags:0 timestamp:42.
                                windowNumber:view.window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1.];
        };
        [view mouseDown:event(p,NSEventTypeLeftMouseDown)];
        [view mouseDragged:event(q,NSEventTypeLeftMouseDragged)];
        [view mouseUp:event(q,NSEventTypeLeftMouseUp)];
        page(view,folder);
    };
    auto prior=st.layer();
    auto mid=st.imageCentre();
    nativeDrag(mid,NSMakePoint(mid.x+32.,mid.y+7.));
    verify(st.layer().dx>prior.dx&&st.layer().dy>prior.dy,"native drag at display scale");
    key(6,NSEventModifierFlagCommand);verify(st.layer()==prior,"keyboard undo");
    key(123,NSEventModifierFlagShift);verify(st.layer().dx<prior.dx,"keyboard nudge");
    key(6,NSEventModifierFlagCommand);
    st.scroll(.04,5.,false);st.scroll(.07,5.2,false);verify(st.layer().size>prior.size,"wheel scaling");
    key(6,NSEventModifierFlagCommand);verify(st.layer()==prior,"one undo per wheel gesture");
    run(Centre);
    run(FlipX);run(FlipY);verify(st.layer().uFlip&&st.layer().vFlip,"button flips");
    run(FaceDefault);
    auto drag=[&](int id,double proportion){
        const auto r=railRect(id);
        st.start(NSMakePoint(NSMidX(r),NSMidY(r)),false,false);
        verify(st.drag==Param+id,"slider hit detection");
        st.move(NSMakePoint(NSMinX(r)+proportion*r.size.width,NSMidY(r)));st.end();
        page(view,folder);
    };
    drag(0,.055);drag(1,.52);drag(2,.544);drag(3,.5);drag(4,.95);
    verify(std::abs(st.layer().angle)<.001&&std::abs(st.layer().opacity-.95)<.001,"slider values");
    st.start(st.imageCentre(),false,false);verify(st.drag==Viewport,"sticker drag");
    st.move(NSMakePoint(st.imageCentre().x-24.,st.imageCentre().y+.9));st.end();page(view,folder);
    verify(st.design().layer[1]==st.layer().opposite(),"linked sides");
    auto handle=[&](int id,double dx,double dy){
        auto p=std::find_if(st.buttons.begin(),st.buttons.end(),[&](auto h){return h.id==id;});
        verify(p!=st.buttons.end(),"missing handle");
        auto q=NSMakePoint(NSMidX(p->r),NSMidY(p->r));
        st.start(q,false,false);verify(st.drag==id,"handle hit");
        st.move(NSMakePoint(q.x+dx,q.y+dy));st.end();page(view,folder);
    };
    auto a=st.layer().size;handle(Resize,-15.,-12.);verify(st.layer().size>a,"corner scaling");
    handle(Spin,33.,5.);verify(std::abs(st.layer().angle)>10.,"rotation handle");
    run(Undo);
    page(view,folder,"side");
    run(Mirror);const auto original=st.layer();
    run(Face+1);run(FlipX);verify(st.design().layer[0]==original&&st.layer().uFlip,"independent opposite side");
    run(FlipX);verify(!st.layer().uFlip,"restore readable type on the starboard side");
    run(Face+2);run(Centre);run(Fit);run(FaceDefault);
    page(view,folder,"roof");
    run(ThreeD);page(view,folder,"orbit");
    run(ResetCamera);run(ZoomIn);run(ZoomOut);
    st.start(NSMakePoint(444.,350.),true,false);st.move(NSMakePoint(385.,289.));st.end();
    verify(st.stage.orbit,"right drag orbit");
    run(Face+5);run(FaceDefault);page(view,folder,"tail");
    run(Face);
    const auto pending=st.design();
    run(Apply);verify(!st.count()&&v.livery.active[4].design==pending&&fs::exists(document(home,4)),"apply to bank and filesystem");
    st.start(NSMakePoint(755.,106.),false,false);page(view,folder);
    verify(st.comparing&&v.livery.active[4].design==pending,"compare without mutation");st.end();
    run(Slot);run(Reuse);run(Face+2);run(FaceDefault);
    page(view,folder,"jet");
    run(Apply);
    run(Slot+4);run(Restore);verify(st.count()==1&&!st.design().painted(),"factory preview");
    run(Close);verify(st.confirm,"unsaved confirmation");
    page(view,folder,"confirm");
    run(Cancel);run(Undo);verify(!st.count(),"restore undo");
    run(Restore);run(Apply);
    verify(!fs::exists(document(home,4))&&fs::exists(document(home,0)),"per-vehicle reset");
    run(Undo);run(Apply);
    air_livery::load(v,home);
    const auto& restored=v.livery.active[4].design;
    verify(restored.painted()&&restored.layer==pending.layer&&restored.link==pending.link,"load without original image");
    verify(v.livery.active[0].design.painted(),"reuse original art");
    for(int i=0;i<fleet;++i)if(i!=0&&i!=4)verify(!v.livery.active[i].design.painted(),"vehicle isolation");
    [view selectAction:Close];
    [window orderOut:nil];
    std::cout<<"PASS editor interactions, undo, comparison, local save, restore, reload and isolation\n";
}
inline void host(Live& state){
    auto& r=state.host;
    double tick=1.;
    auto frame=[&]{state.update(1440,810,tick+=1./60.,1./60.);state.canvas(true);};
    auto press=[&](int key){r.Input.key(key,true);r.Input.key(key,false);frame();};
    frame();verify(r.Page==Page::Notice,"notice before paint entry");
    press('L');verify(!r.RequestLivery,"notice blocks editor");
    press(13);frame();verify(r.Page==Page::Hangar,"enter hangar");
    press(virtualKey(37));verify(r.RequestLivery&&!r.RequestMap,"L reaches editor");
    r.RequestLivery=false;frame();
    auto hot=std::find_if(r.Hot.begin(),r.Hot.end(),[](auto& h){return h.Action==inspection::EHot::Livery;});
    verify(hot!=r.Hot.end(),"livery button");
    r.Input.pointerX=int(hot->X+hot->W*.5);r.Input.pointerY=int(hot->Y+hot->H*.5);
    press(1);verify(r.RequestLivery&&!r.RequestMap&&r.Page==Page::Hangar,"livery click");
    std::cout<<"PASS keyboard and pointer hangar launch\n";
}
inline void compare(Preview& v,const fs::path& folder){
    auto home=folder/"local";
    auto output=std::ofstream(folder/"game.csv");
    output<<"scene,changed_pixels\n";
    for(string tag:{"hangar","hangardefence","strikequietmovingtruckconvoytick120","jetrail","defence","seat"}){
        @autoreleasepool {
            air_livery::load(v,folder/"fresh");v.shot("baseline"+tag);
            air_livery::load(v,home);v.shot("marked"+tag);
            const auto a=Image(folder/("baseline"+tag+".png")),b=Image(folder/("marked"+tag+".png"));
            auto count=a.difference(b,tag=="seat"?0:15);
            output<<tag<<','<<count<<std::endl;
            if(tag=="seat")verify(!count,"exterior art leaked into instruments");
            else verify(count>5,"missing in-game marking "+tag);
        }
    }
}
} // namespace livery_test
int main(int argc,char** argv){
    if(argc!=3)return 2;
    @autoreleasepool{
        try{
            [NSApplication sharedApplication];
            [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
            const auto destination=fs::path(argv[2]);
            auto state=std::make_unique<Live>();
            state->init(argv[1],destination,destination/"profile",true);
            auto& v=state->video;
            livery_test::host(*state);
            livery_test::fixture(v,destination);
            livery_test::geometry(v,destination);
            livery_test::studio(v,destination);
            livery_test::compare(v,destination);
            std::cout<<"PASS Airshift Livery "<<livery_test::tests<<" checks\n";
        }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
    }
}
