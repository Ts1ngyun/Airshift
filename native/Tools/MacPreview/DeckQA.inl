// Only included in the isolated integration-test executable. Screenshots
// are limited to its own NSWindow, not the desktop or any other application.
-(DeckJson)qa:(const DeckJson&)cmd{
    using namespace air_deck;
    auto op=text(cmd,"op",32);
    auto& r=live->host;
    if(op=="shot"){
        auto name=text(cmd,"name",60);require(shop::slug(name),"invalid screenshot name");
        auto ref=CGWindowListCreateImage(CGRectNull,kCGWindowListOptionIncludingWindow,
                    CGWindowID(web.window.windowNumber),kCGWindowImageBoundsIgnoreFraming);
        require(ref,"window capture failed");
        NSBitmapImageRep* rep=[[NSBitmapImageRep alloc]initWithCGImage:ref];CGImageRelease(ref);
        auto png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        require([png writeToFile:NS((qaHome/(name+".png")).string()) atomically:YES],"write failed");
    }else if(op=="resize"){
        int width=integer(cmd,"width",900,3200),height=integer(cmd,"height",520,1700);
        [web.window setContentSize:NSMakeSize(width,height)];
    }else if(op=="return"){r.OpenHangar();}
    else if(op=="status"){
        return {{"page",int(r.Page)},{"flying",r.Page==Page::Fly},{"hangar",r.Page==Page::Hangar},
                {"demo",r.Demonstrate},{"playing",r.Playing},{"course",r.Game.opt.course},{"overlay",live->deckVisible},
                {"craft",r.Game.opt.aircraft},{"map",r.MapSlot},{"takeover",r.Game.drill.autopilot},
                {"sight",r.Game.drill.leadMode},{"external",r.Playing&&!r.ReplayingSaved},{"lesson",r.Game.opt.lesson},
                {"aa",r.Game.drill.aa()},{"pict",r.Game.jet.pilot},{"sheet",bool(web.window.attachedSheet)},{"zoom",r.Showroom.scale},
                {"yaw",r.Showroom.yaw},{"ready",ready},{"w",web.bounds.size.width},{"h",web.bounds.size.height}};
    }else if(op=="print")std::cerr<<"DECK "<<cmd.at("value").dump()<<"\n"<<std::flush;
    else if(op=="fail"||op=="done"){
        failed=op=="fail";std::cerr<<(failed?"FAIL ":"PASS ")<<cmd.at("value").dump()<<"\n"<<std::flush;
        dispatch_async(dispatch_get_main_queue(),^{[NSApp terminate:nil];});
    }else if(op=="sample"){
        auto file=qaHome/"Fixtures"/text(cmd,"file");
        require(file.parent_path()==qaHome/"Fixtures"&&plain(file),"sample missing");
        [self dropFiles:@[[NSURL fileURLWithPath:NS(file.string())]] apply:YES];
    }else if(op=="desktopKey"){
        const auto code=integer(cmd,"code",0,127);
        auto chars=NS(text(cmd,"chars",12));
        for(auto type:{NSEventTypeKeyDown,NSEventTypeKeyUp}){
            auto key=[NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
                windowNumber:web.window.windowNumber context:nil characters:chars charactersIgnoringModifiers:chars isARepeat:NO keyCode:code];
            [web.window sendEvent:key];
        }
    }else if(op=="sendKey"){
        int key=integer(cmd,"key",1,255);r.Input.key(key,true);r.Input.key(key,false);
    }else require(false,"unrecognized QA request");
    return {{"ok",true}};
}
