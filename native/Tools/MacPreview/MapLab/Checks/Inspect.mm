// Compile this separate executable only. No editor events reach other windows.
#include "../MapLab.mm"
#include "TestSample.inl"
#include <iostream>

namespace test {
using namespace air_maplab;
using namespace air_maplab::ui;
void check(bool result,const char* label){
    if(!result)throw std::runtime_error(string("FAILED ")+label);
}
template<typename Callable> void rejected(Callable test,const char* label){
    try {test();}
    catch(const std::exception& err){std::cout<<"refused "<<label<<"    "<<err.what()<<"\n";return;}
    check(false,label);
}
void writePNG(NSBitmapImageRep* bitmap,const fs::path& file){
    auto data=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    check(data&&data.length>1000,"screenshot");
    atomicSave(file,data);
}
void waitUI(ASMapWorkshop* view){
    double start=CFAbsoluteTimeGetCurrent();
    while(view->editor->busy&&CFAbsoluteTimeGetCurrent()-start<12.){
        @autoreleasepool {
            [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.02]];
        }
    }
    if(!view->editor->note.empty())std::cout<<"editor "<<view->editor->note<<"\n";
    check(!view->editor->busy&&!view->editor->warning,"UI worker");
}
void capture(ASMapWorkshop* view,fs::path file={}){
    @autoreleasepool {
        [view layoutSubtreeIfNeeded];
        auto b=[view bitmapImageRepForCachingDisplayInRect:view.bounds];check(b!=nil,"create view image");
        [view cacheDisplayInRect:view.bounds toBitmapImageRep:b];
        if(!file.empty())writePNG(b,file);
    }
}
void orbitCapture(ASMapWorkshop* view,const fs::path& file){
    [view activate:Hit{{},Key::Orbit,1}];
    check(view->orbit&&view->orbit.scene&&view->orbit.allowsCameraControl,"3D scene");
    auto image=view->orbit.snapshot;
    auto rep=[NSBitmapImageRep imageRepWithData:image.TIFFRepresentation];
    writePNG(rep,file);
    [view activate:Hit{{},Key::Orbit,0}];
    check(!view->orbit&&!view->editor->orbit,"leave 3D");
}
void point(ASMapWorkshop* view,P p,NSEventType kind){
    P q=[view convertPoint:p toView:nil];
    NSEvent* event=[NSEvent mouseEventWithType:kind location:q modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
       windowNumber:view.window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1.];
    if(kind==NSEventTypeLeftMouseDown)[view mouseDown:event];
    else if(kind==NSEventTypeLeftMouseUp)[view mouseUp:event];
    else if(kind==NSEventTypeRightMouseDown)[view rightMouseDown:event];
    else [view mouseDragged:event];
}
void click(ASMapWorkshop* view,P p){
    point(view,p,NSEventTypeLeftMouseDown);
    point(view,p,NSEventTypeLeftMouseUp);
    capture(view);
}
void drag(ASMapWorkshop* view,P a,P b){
    point(view,a,NSEventTypeLeftMouseDown);
    point(view,b,NSEventTypeLeftMouseDragged);
    point(view,b,NSEventTypeLeftMouseUp);
    capture(view);
}
void push(ASMapWorkshop* view,Key key,int arg=0,double percent=.5){
    auto& e=*view->editor;
    for(auto h:e.hits)if(h.key==key&&h.arg==arg){
        auto p=xy(NSMinX(h.bounds)+percent*h.bounds.size.width,NSMidY(h.bounds));
        check(e.pick(p).key==key,"button overlap");
        click(view,p);return;
    }
    std::cerr<<"missing key "<<int(key)<<" arg "<<arg<<" hits "<<e.hits.size()<<"\n";
    check(false,"missing button");
}
void inputChecks(const fs::path& fixtures){
    for(string suffix:{"fbx","gltf","glb","obj"}){
        ImportSummary s;
        auto m=importMesh(fixtures/("场地."+suffix),{},&s);
        check(s.faces==2&&std::abs(s.depth-300.)<.001&&std::abs(s.width-80.)<.001&&std::abs(s.height-10.)<.001,"mesh bounds");
        std::cout<<suffix<<"   vertices "<<m->meshes.front().vertices.size()<<"\n";
        check(m->meshes.size()==1&&m->meshes.front().vertices.size()==4,"mesh compaction");
        if(suffix!="fbx"){
            check(m->textures.size()==1&&m->textures[0].rgba.size()==16&&m->textures[0].rgba[0]==255,"texture");
        }
        auto restored=decodeProject(encodeProject(*m));check(fingerprint(m.get())==fingerprint(restored.get()),"project identity");
        std::cout<<"import "<<suffix<<"  "<<s.depth<<" x "<<s.width<<"  h "<<s.height<<"  surfaces "<<m->meshes.size()<<"  textures "<<m->textures.size()<<"\n";
    }
    for(string bad:{"bad.glb","invalid.obj","overflow.gltf","cycle.gltf","alias.gltf","escape.gltf","url.gltf","raw.umap"})
        rejected([&]{importMesh(fixtures/bad,{});},bad.c_str());
    auto a=importMesh(fixtures/"inline.gltf",{});
    check(a->textures.size()==1,"inline glTF");
    auto b=importMesh(fixtures/"traversal.obj",{});
    check(b->textures.empty(),"no OBJ path escape");
    auto off=importMesh(fixtures/"场地.obj",{2,1,1,true});
    auto preview=edited(off,nullptr);
    check(std::abs(preview->ground->halfX-.5)<1.e-5&&std::abs(preview->ground->halfY-1.5)<1.e-5,"turn scale");
    check(allowedFiles(@[@"fbx",@"obj",@"gltf",@"glb",@"json",@"airmap"]).count==6,"UTType");
    double v=0.;check(parseCoordinate(@" -77.125 ",v)&&v==-77.125&&!parseCoordinate(@"43m",v)&&!parseCoordinate(@"nan",v),"coordinates");
}
void sampleChecks(const fs::path& source,const fs::path& work,const fs::path& folder,const fs::path& flight){
    auto draft=sampleDocument(source);
    auto& p=draft->plan;
    auto& g=*draft->ground;
    check(g.custom()&&g.triangleCount>20000&&g.mesh->textures.size()==1,"sample import");
    check(std::abs(g.sample(-6.,92.)-43.)<.001&&std::abs(g.sample(64.,-371.)-38.)<.001,"top surfaces");
    check(routeWarning(*draft).empty(),"nominal route advisory");
    auto m=draft->publish();
    auto data=encodeProject(*m);
    check(mapIdentity(*decodeProject(data))==mapIdentity(*m),"replay identity after save");
    {
        auto editedPlan=p;
        editedPlan.yaw=-1.028371222134;
        editedPlan.routes[0].yaw=-.5*air::pi;
        editedPlan.routes[1].yaw=2.*air::pi;
        auto oriented=std::make_shared<air::MapLayout>(*m);
        editedPlan.set(*oriented);
        auto restored=decodeProject(encodeProject(*oriented));
        check(air::mapIdentity(*restored)==air::mapIdentity(*oriented),"negative and wrapped heading replay");
        check(restored->routes[1].yaw==0.&&restored->routes[0].yaw>4.7,"normalized unit orientation");
    }
    auto reserved=*m;
    reserved.textures.front().name="MapLab_Base";
    reserved.meshes.front().texture="MapLab_Base";
    rejected([&]{validateGeometry(reserved);},"reserved texture name");
    NSMutableData* corrupt=[data mutableCopy];
    static_cast<uint8_t*>([corrupt mutableBytes])[data.length/2]^=0x80;
    rejected([&]{decodeProject(corrupt);},"damaged map");
    auto mdl=metadata(p,g.modelId);
    check([jsonOf(mdl) length]<4096,"compact JSON");
    rejected([&]{parsePlan(mdl,"frost-bay");},"wrong model");
    auto more=p;
    more.routes[0].points.push_back(more.routes[0].points.back());
    rejected([&]{validate(more,true);},"overlap");
    more=p;more.routes[1].kph=60.;
    rejected([&]{validate(more,true);},"infantry speed");
    more=p;more.routes[0].kind=Unit::Laser;
    rejected([&]{validate(more,true);},"moving laser");
    std::cout<<"sample "<<g.triangleCount<<" triangles  height "<<g.height<<"  full "<<data.length<<"  JSON "<<jsonOf(mdl).length<<"\n";
    exportDocument(folder/"霁岚机场.airmap",*draft,true);
    exportDocument(folder/"霁岚机场.json",*draft,false);
    auto reopened=openDocument(folder/"霁岚机场.airmap",nullptr,nullptr);
    auto adjusted=openDocument(folder/"霁岚机场.json",nullptr,reopened->ground);
    check(adjusted->plan.routes.size()==p.routes.size()&&adjusted->ground->modelId==g.modelId,"full and JSON");
    rejected([&]{openDocument(folder/"霁岚机场.json",nullptr,nullptr);},"missing model");
    persist(work,m);auto restored=load(work);check(restored&&restored->name==m->name,"enabled project");
    persist(work,nullptr);check(!load(work),"default map persists");
    auto last=openDocument(storage(work)/"project.airmap",nullptr,nullptr);
    check(last->plan.routes.size()==p.routes.size(),"inactive project retained");
    air::Terrain terrain;
    check(terrain.load(flight),"runtime terrain load");
    terrain.setExercise(0,m);
    check(terrain.imported()&&terrain.personal()==m,"runtime map load");
    for(const auto& r:p.routes)for(auto v:r.points)
        check(std::abs(v.z-terrain.wheelSurface(v.x,v.y))<.01,"runtime height");
    std::cout<<"runtime surface and placements agree\n";
}
void editorChecks(const fs::path& home,const fs::path& out,const fs::path& flight,char** fixtures){
    fs::create_directories(home);
    auto win=[[NSPanel alloc]initWithContentRect:NSMakeRect(-4000.,-4000.,1220.,752.) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskResizable|NSWindowStyleMaskFullSizeContentView
        backing:NSBackingStoreBuffered defer:NO];
    win.releasedWhenClosed=NO;win.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    win.titlebarAppearsTransparent=YES;win.titleVisibility=NSWindowTitleHidden;
    auto view=[[ASMapWorkshop alloc]initWithFrame:NSMakeRect(0.,0.,1220.,752.)];
    MapLayoutPtr received;int applies=0;
    auto callback=[&](MapLayoutPtr m){++applies;received=std::move(m);};
    view->editor=std::make_unique<Editor>(home,flight,callback);
    win.contentView=view;
    auto& e=*view->editor;
    [view prepare:nullptr];waitUI(view);capture(view,out/"01-stock.png");
    check(e.doc&&e.doc->original&&e.plan().routes.size()==3,"stock template");
    std::cout<<"stock "<<e.plan().routes.size()<<" routes   advisory "<<routeWarning(*e.doc)<<"\n";
    check(routeWarning(*e.doc).empty(),"stock advisory");
    auto presets=[&](){
        int n=0;for(auto hit:e.hits)if(hit.key==Key::Preset)++n;
        return n;
    };
    check(presets()==0,"preset must be hidden before installation");
    for(int choice:{0,1}){
        auto loaded=air_packs::install(home,fs::path(fixtures[choice]),[](const auto& file,int slot){
            air_packs::verify(readChecked,file,slot);
        });
        check(loaded.slot==choice+1,"matched installed package");
        [view redraw];capture(view);
        check(presets()==choice+1,"only installed presets should appear");
        const auto name=choice?"SpaceCenter":"Iceland";
        const auto source=flight/"Maps"/(string(name)+".airmap");
        check(std::filesystem::is_regular_file(source),"missing built-in map");
        push(view,Key::Preset,choice);waitUI(view);capture(view,out/(string(name)+".png"));
        check(e.ground().custom()&&e.plan().name==(choice?"航天基地":"攀升")&&!e.dirty,"map preset selection");
        check(e.plan().routes.size()>=6&&e.ground().mesh->textures.size()>=1,"map preset deployment");
        auto advisory=routeWarning(*e.doc);
        std::cout<<"MAP "<<name<<" faces "<<e.ground().triangleCount<<" routes "<<e.plan().routes.size()<<" "<<advisory<<"\n";
        check(advisory.empty(),"preset path advisory");
        const auto config=out/(string(name)+".json");
        rejected([&]{exportDocument(out/"private.airmap",*e.doc,true);},"no re-export of third-party terrain");
        exportDocument(config,*e.doc,false);
        auto same=openDocument(config,e.stock,e.doc->ground);
        check(same->plan.name==e.plan().name&&same->plan.routes.size()==e.plan().routes.size(),"round trip preset deployment");
        orbitCapture(view,out/(string(name)+"-3D.png"));
    }
    push(view,Key::NewStock);waitUI(view);capture(view);
    check(e.doc->original&&e.plan().routes.size()==3,"return from presets");
    auto simulated=e.plan();simulated.routes.front().points.push_back({-2880.,2200.,0.});simulated.routes.front().kph=20.;
    auto invalid=*e.doc;invalid.plan=simulated;
    check(!routeWarning(invalid).empty(),"stock water advisory");
    push(view,Key::Fit);capture(view,out/"02-overview.png");
    orbitCapture(view,out/"03-stock-orbit.png");
    [view openFile:out/"霁岚机场.airmap"];waitUI(view);capture(view);
    push(view,Key::Select,0);capture(view,out/"04-airport.png");
    orbitCapture(view,out/"05-airport-orbit.png");
    capture(view);
    push(view,Key::Add,7);
    click(view,e.screen({330.,-276.,0.}));
    check(e.plan().routes.size()==5&&e.route()->kind==Unit::Laser&&e.tool==Tool::Pick&&!e.route()->kph,"static laser");
    exportDocument(out/"霁岚机场-镭射.json",*e.doc,false);
    capture(view,out/"06-laser.png");
    auto before=e.scale;
    e.zoom(3.,e.screen({3.,50.,0.}));capture(view,out/"06-airport-detail.png");
    e.fit();check(std::abs(e.scale-before)<.005,"fit after zoom");
    push(view,Key::Add,3);check(e.tool==Tool::Spawn,"new vehicle");
    click(view,e.screen({-293.,-434.,0.}));
    check(e.tool==Tool::Path&&e.route()->kind==Unit::Hauler,"first point placement");
    for(Vec3 v:vector<Vec3>{{180.,-388.,0.},{491.,-440.,0.},{26.,-693.,0.}})click(view,e.screen(v));
    check(e.route()->points.size()==4&&e.route()->kph>0.,"route creation");
    point(view,e.mouse,NSEventTypeRightMouseDown);
    check(e.tool==Tool::Pick,"finish route");
    push(view,Key::Loop,1);push(view,Key::Speed,0,.37);push(view,Key::Delay,0,.10);push(view,Key::Heading,0,.5);
    check(e.route()->loop&&std::abs(e.route()->kph-37.)<.01&&std::abs(e.route()->respawn-30.)<.01,"settings");
    auto old=e.point();
    drag(view,e.screen(old),e.screen(old+Vec3{-125.,60.,0.}));
    check(std::abs(e.point().x-old.x+125.)<.01,"move waypoint");
    push(view,Key::Undo);check((e.point()-old).length()<.01,"undo");
    push(view,Key::Redo);check(std::abs(e.point().x-old.x+125.)<.01,"redo");
    push(view,Key::RemovePoint);check(e.route()->points.size()==3,"delete point");
    push(view,Key::Duplicate);check(e.plan().routes.size()==7,"duplicate route");
    push(view,Key::Delete);check(e.plan().routes.size()==6,"delete route");
    push(view,Key::Play);check(e.playing,"preview on");
    [win setContentSize:NSMakeSize(960.,620.)];[view setFrameSize:NSMakeSize(960.,620.)];
    [view layoutSubtreeIfNeeded];e.fit();capture(view,out/"07-compact.png");
    push(view,Key::Play);check(!e.playing,"preview off");
    push(view,Key::Select,-1);push(view,Key::Height,0,.5);
    check(e.plan().altitude==575.,"player AGL");
    capture(view,out/"08-compact-start.png");
    [view openFile:out/"霁岚机场-镭射.json"];waitUI(view);
    check(e.plan().routes.size()==5&&e.plan().routes.back().kind==Unit::Laser,"load lightweight JSON");
    view->mapName.stringValue=@"试飞档 · 04";[view controlTextDidEndEditing:[NSNotification notificationWithName:NSControlTextDidEndEditingNotification object:view->mapName]];
    check(e.plan().name=="试飞档 · 04","name edit");
    [view saveActive];waitUI(view);
    check(applies==1&&received&&received->name=="试飞档 · 04"&&e.closing,"save callback");
    auto stored=load(home);check(stored&&stored->name==received->name,"autosave on apply");
    std::cout<<"interactive edit and save OK\n";
}
#include "TestSheet.inl"
}
int main(int argc,char** argv){@autoreleasepool{
    try{
        [NSApplication sharedApplication];
        if(argc!=8)throw std::runtime_error("expected paths to fixtures, sample.obj, test-home, review, flight");
        fs::path home(argv[3]),out(argv[4]);fs::create_directories(out);
        test::inputChecks(argv[1]);
        test::sampleChecks(argv[2],home/"data",out,argv[5]);
        test::editorChecks(home/"ui",out,argv[5],argv+6);
        test::sheetChecks(home/"ui",out,argv[5]);
        std::cout<<"PASS  map workshop\n";
        return 0;
    }catch(const std::exception& err){std::cerr<<err.what()<<std::endl;return 1;}
}}
