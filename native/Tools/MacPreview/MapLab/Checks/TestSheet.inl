// A hidden parent exercises the real beginSheet/endSheet path. AppKit never
// receives a system-wide event or an instruction to activate the application.
void allowDismissal(NSWindow* parent){
    auto limit=CFAbsoluteTimeGetCurrent()+3.;
    while(parent.attachedSheet&&CFAbsoluteTimeGetCurrent()<limit){
        @autoreleasepool{
            [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.02]];
        }
    }
    check(!parent.attachedSheet,"sheet dismissal");
}
void sheetChecks(const fs::path& home,const fs::path& out,const fs::path& flight){
    NSWindow* parent=[[NSWindow alloc]initWithContentRect:NSMakeRect(-6300.,-6300.,1200.,740.) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    parent.releasedWhenClosed=NO;
    parent.alphaValue=0.;parent.ignoresMouseEvents=YES;
    int applied=0;
    auto callback=[&](MapLayoutPtr result){
        check(!result,"restore callback");++applied;
    };
    auto attach=[&](){
        auto active=load(home);
        check(active!=nullptr,"restore source");
        air_maplab::open(parent,home,active,callback,flight);
        auto pane=parent.attachedSheet;
        check(pane&&[pane.contentView isKindOfClass:ASMapWorkshop.class],"sheet attached");
        auto view=(ASMapWorkshop*)pane.contentView;
        waitUI(view);capture(view,out/"09-window.png");
        check(view->editor->active&&view->editor->canRestore&&!view->editor->dirty,"restore state");
        for(auto hit:view->editor->hits)if(hit.key==Key::Import||hit.key==Key::Open||hit.key==Key::Export||hit.key==Key::Preset){
            auto q=xy(NSMidX(hit.bounds),NSMidY(hit.bounds));
            NSView* top=view;while(top.superview)top=top.superview;
            auto point=[view convertPoint:q toView:top];
            auto result=[top hitTest:point];
            if(result!=view)std::cerr<<"intercepted "<<int(hit.key)<<" "<<result.description.UTF8String<<"\n";
            check(result==view,"titlebar hit");
        }
        return view;
    };
    auto view=attach();
    push(view,Key::Cancel);allowDismissal(parent);check(applied==0&&load(home),"cancel untouched");
    view=attach();
    push(view,Key::DefaultMap);waitUI(view);allowDismissal(parent);
    check(applied==1&&!load(home)&&fs::exists(storage(home)/"project.airmap"),"disable without erasure");
    [parent orderOut:nil];
    std::cout<<"sheet, header hit testing, cancel and restore OK\n";
}
