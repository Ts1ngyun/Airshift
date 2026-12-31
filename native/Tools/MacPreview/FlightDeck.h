// Airshift | MIT. First-party local views above MTKView. No navigation or
// network from WebKit. Hold no path originating in a JavaScript message.
#pragma once
#import <WebKit/WebKit.h>
#include "DeckWorkshop.h"

@interface ASDeckSurface:WKWebView
@property(nonatomic,copy) BOOL (^drop)(NSArray<NSURL*>*,BOOL);
@end
@implementation ASDeckSurface
-(NSDragOperation)draggingEntered:(id<NSDraggingInfo>)info{
    NSArray* files=[info.draggingPasteboard readObjectsForClasses:@[NSURL.class]
       options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
    return self.drop&&self.drop(files,NO)?NSDragOperationCopy:NSDragOperationNone;
}
-(NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)info{return [self draggingEntered:info];}
-(BOOL)prepareForDragOperation:(id<NSDraggingInfo>)info{return [self draggingEntered:info]!=NSDragOperationNone;}
-(BOOL)performDragOperation:(id<NSDraggingInfo>)info{
    NSArray* files=[info.draggingPasteboard readObjectsForClasses:@[NSURL.class]
       options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
    return self.drop&&self.drop(files,YES);
}
-(void)concludeDragOperation:(id<NSDraggingInfo>)info{}
-(NSMenu*)menuForEvent:(NSEvent*)event{return nil;}
@end

@interface ASFlightDeck:NSObject<WKScriptMessageHandlerWithReply,WKNavigationDelegate>{
@public
    ASDeckSurface* web;
    Live* live;
    air_deck::Editor editor;
    air_deck::Market market;
    bool ready,showing,hadSheet,online,awaitMap;
    double sentAt,attachedAt;
    int reloads;
    std::vector<fs::path> pending;
    fs::path folder;
    NSURL* indexURL;
}
-(void)attach:(NSView*)view live:(Live*)game folder:(const fs::path&)bundle;
-(void)detach;
-(BOOL)tick;
-(BOOL)dropFiles:(NSArray<NSURL*>*)urls apply:(BOOL)apply;
-(void)emit:(const air_deck::Json&)event;
@end
@implementation ASFlightDeck
using DeckJson=air_deck::Json;
using DeckJob=air_deck::Job;
using DeckHot=inspection::EHot;
-(void)attach:(NSView*)view live:(Live*)game folder:(const fs::path&)bundle{
    live=game;folder=bundle;attachedAt=NSProcessInfo.processInfo.systemUptime;
    auto config=[WKWebViewConfiguration new];
    config.websiteDataStore=WKWebsiteDataStore.nonPersistentDataStore;
    config.preferences.javaScriptCanOpenWindowsAutomatically=NO;
    config.preferences.tabFocusesLinks=YES;
#ifdef AIRSHIFT_DECK_QA
    // The integration harness also checks playback with the menu hidden.
    config.preferences.inactiveSchedulingPolicy=WKInactiveSchedulingPolicyNone;
#endif
    [config.userContentController addScriptMessageHandlerWithReply:self contentWorld:WKContentWorld.pageWorld name:@"airshift"];
    web=[[ASDeckSurface alloc]initWithFrame:view.bounds configuration:config];
    web.hidden=YES;web.navigationDelegate=self;
    web.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    web.allowsBackForwardNavigationGestures=NO;web.allowsMagnification=NO;
    web.underPageBackgroundColor=NSColor.clearColor;
    // macOS WebKit otherwise paints a white rectangle over the Metal layer.
    // Older/future WebKit builds can retain the original native menu.
    if(![web respondsToSelector:NSSelectorFromString(@"_setDrawsBackground:")]){
        [self detach];return;
    }
    [web setValue:@NO forKey:@"drawsBackground"];
    __weak ASFlightDeck* weak=self;
    web.drop=^BOOL(NSArray<NSURL*>* urls,BOOL apply){return [weak dropFiles:urls apply:apply];};
    [web registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
    [view addSubview:web];
    auto root=[NSURL fileURLWithPath:NS((folder/"Deck").string()) isDirectory:YES];
    indexURL=[root URLByAppendingPathComponent:@"index.html"];
    [web loadFileURL:indexURL allowingReadAccessToURL:root];
}
-(BOOL)dropFiles:(NSArray<NSURL*>*)urls apply:(BOOL)apply{
    if(!live||!showing||live->host.Page!=Page::Hangar||market.busy()||editor.draft||
       web.window.attachedSheet||!urls.count||urls.count>8)return NO;
    if(urls.count==1&&[urls[0].pathExtension.lowercaseString isEqual:@"flight"]){
        if(apply&&urls[0].fileURL&&urls[0].fileSystemRepresentation)
            live->host.LoadFilm(urls[0].fileSystemRepresentation,false,true);
        return YES;
    }
    std::vector<fs::path> paths;
    for(NSURL* url in urls){
        if(!url.fileURL||!url.fileSystemRepresentation||
            ![@[@"zip",@"airpaint",@"airmap"] containsObject:url.pathExtension.lowercaseString])return NO;
        paths.emplace_back(url.fileSystemRepresentation);
    }
    if(apply){
        pending=std::move(paths);
        DeckJson names=DeckJson::array();
        for(auto& path:pending)names.push_back(path.filename().string());
        [self emit:DeckJson{{"files",names}}];
    }
    return YES;
}
-(void)detach{
    [web.configuration.userContentController removeScriptMessageHandlerForName:@"airshift" contentWorld:WKContentWorld.pageWorld];
    web.navigationDelegate=nil;web.drop=nil;[web stopLoading];[web removeFromSuperview];
    live=nullptr;web=nil;ready=showing=false;market.requestStop();
}
-(void)webView:(WKWebView*)source decidePolicyForNavigationAction:(WKNavigationAction*)action
 decisionHandler:(void (^)(WKNavigationActionPolicy))complete{
    bool local=source==web&&action.targetFrame.mainFrame&&[action.request.URL isEqual:indexURL];
    complete(local?WKNavigationActionPolicyAllow:WKNavigationActionPolicyCancel);
}
-(void)webViewWebContentProcessDidTerminate:(WKWebView*)source{
    ready=false;showing=false;web.hidden=YES;editor.end();pending.clear();
    if(live){
        [web.window makeFirstResponder:web.superview];
        live->host.Input={};
        if(++reloads<3)[web loadFileURL:indexURL allowingReadAccessToURL:indexURL.URLByDeletingLastPathComponent];
        else live->host.Toast("未能载入新机库，已切回原生菜单。");
    }
}
-(void)emit:(const DeckJson&)event{
    if(!ready||!live)return;
    NSString* payload=NS(event.dump(-1,' ',false,DeckJson::error_handler_t::replace));
    [web callAsyncJavaScript:@"window.receiveAirshift(JSON.parse(payload))"
        arguments:@{@"payload":payload} inFrame:nil inContentWorld:WKContentWorld.pageWorld
        completionHandler:^(id result,NSError* error){
            if(error)NSLog(@"Airshift view: %@",error.localizedDescription);
        }];
}
-(void)openPicker{
    auto panel=[NSOpenPanel openPanel];panel.canChooseDirectories=NO;panel.allowsMultipleSelection=YES;
    panel.allowedContentTypes=@[UTTypeZIP,[UTType typeWithFilenameExtension:@"airmap"],[UTType typeWithFilenameExtension:@"airpaint"]];
    panel.title=@"导入到创意工坊";panel.prompt=@"检查文件";
    panel.message=@"可选地图 ZIP、.airmap 或 .airpaint。下一步核对来源和使用许可。";
    [panel beginSheetModalForWindow:web.window completionHandler:^(NSModalResponse response){
        if(!self->live)return;
        if(response==NSModalResponseOK&&![self dropFiles:panel.URLs apply:YES])
            [self emit:DeckJson{{"error","请选择 1 至 8 个地图或涂装文件。"}}];
    }];
}
-(void)savePanel:(const DeckJob&)request{
    auto& r=live->host;
    auto home=r.Home;auto job=request;
    bool submit=job.action=="submit";
    bool skin=job.id.starts_with("vehicle-")||job.id.starts_with("paint-");
    string ext=job.action=="plan"?"json":skin?"airpaint":"airmap";
#ifdef AIRSHIFT_DECK_QA
    fs::create_directories(qaHome/"Exports");
    job.destination=qaHome/"Exports";
    if(!submit)job.destination/=("Airshift-"+job.id+"."+ext);
    market.start(home,folder/"WorkshopCatalog.json",job);
    [self emit:DeckJson{{"job",market.status()}}];return;
#endif
    NSSavePanel* panel;
    if(submit){
        auto* pick=[NSOpenPanel openPanel];pick.canChooseFiles=NO;pick.canChooseDirectories=YES;
        pick.canCreateDirectories=YES;pick.allowsMultipleSelection=NO;
        pick.title=@"选择新投稿文件夹的保存位置";pick.prompt=@"在这里生成";
        pick.message=@"仅在本机生成作品和 submission.json。此步不会公开作品。";panel=pick;
    }else{
        panel=[NSSavePanel savePanel];panel.nameFieldStringValue=NS("Airshift-"+job.id+"."+ext);
        panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:NS(ext)]];
        panel.title=job.action=="plan"?@"导出部署配置":@"导出个人作品";
        panel.message=@"选择新文件名。工坊导出不会替换已有文件。";panel.prompt=@"导出";
    }
    [panel beginSheetModalForWindow:web.window completionHandler:^(NSModalResponse result){
        if(!self->live||result!=NSModalResponseOK||!panel.URL.fileSystemRepresentation)return;
        try{
            auto run=job;run.destination=panel.URL.fileSystemRepresentation;
            self->market.start(home,self->folder/"WorkshopCatalog.json",run);
            [self emit:DeckJson{{"job",self->market.status()}}];
        }catch(const std::exception& e){[self emit:DeckJson{{"error",e.what()}}];}
    }];
}
#ifdef AIRSHIFT_DECK_QA
#include "DeckQA.inl"
#endif
-(DeckJson)command:(const DeckJson&)a{
    using namespace air_deck;
    require(live&&web,"机库已关闭。");
    auto& r=live->host;
    auto action=text(a,"action",32);
#ifdef AIRSHIFT_DECK_QA
    if(action=="test")return [self qa:a];
#endif
    if(action=="ready"){
        ready=true;return {{"ok",true},{"language",air_copy::book.source}};
    }
    require(ready&&showing&&!web.window.attachedSheet,"机库暂时不可用。");
    if(action=="layout"){
        auto& frame=live->video.deckFrame;
        const auto l=real(a,"l",0.,.7),rgt=real(a,"r",.3,1.);
        const auto top=real(a,"top",0.,.78),bottom=real(a,"bottom",.2,1.);
        if(rgt-l>.16&&bottom-top>.17){
            frame.left=l;frame.right=rgt;frame.top=top;frame.bottom=bottom;
            frame.inspect=yes(a,"inspect");
        }
        return {{"ok",true}};
    }
    if(action=="cancel"){market.requestStop();return {{"ok",true}};}
    require(!market.busy()&&!live->installer.busy(),"请等待当前工坊任务结束。");
    if(action=="lesson"&&r.Page==Page::LessonNotice){
        if(yes(a,"continue")){
            r.HideLessonNotice=yes(a,"skip");r.Activate(DeckHot::Resume);
        }else r.Activate(DeckHot::Cancel);
    }else{
        require(r.Page==Page::Hangar,"请先返回机库。");
        if(action=="editor"){
            auto value=editor.edit(r,a);
            if(!value.is_null())return {{"editor",std::move(value)}};
            return {{"state",snapshot(r)},{"closed",true}};
        }
        require(!editor.draft,"请先保存或放弃修改。");
        if(action=="pick"){
            pick(r,a);
            if(r.RequestPreset>=0){awaitMap=true;return {{"busyMap",true}};}
            if(r.RequestZip)r.RequestZip=false;
        }else if(action=="orbit"){
            auto& rig=r.Showroom;
            if(yes(a,"reset"))rig={};
            else{
                if(rig.time<0.)rig.time=r.UISeconds;
                rig.yaw=std::remainder(rig.yaw+real(a,"x",-4000.,4000.)*.0055,2.*air::pi);
                rig.height=std::clamp(rig.height+real(a,"y",-4000.,4000.)*.043,-8.5,10.5);
                rig.zoom(integer(a,"wheel",-5,5));
            }
            return {{"ok",true}};
        }else if(action=="launch"){
            require(!awaitMap,"请等地图准备好。");r.Input={};r.Activate(DeckHot::Launch,int(yes(a,"demo")&&r.Pilot.opt.course==4));
        }else if(action=="quit"){r.Exit();}
        else if(action=="paint"){r.Activate(DeckHot::Livery);}
        else if(action=="maplab"){r.Activate(DeckHot::MapLab);}
        else if(action=="film"){r.Activate(DeckHot::OpenFilm);}
        else if(action=="observe"){r.Activate(DeckHot::Observe);}
        else if(action=="last"){r.Activate(DeckHot::Replay);}
        else if(action=="manual"){r.PlayTape(true);}
        else if(action=="clearFiles"){pending.clear();return {{"ok",true}};}
        else if(action=="terms"){
            if(yes(a,"accept"))accept(r.Home);
            return {{"legal",legal()},{"accepted",consented(r.Home)}};
        }else if(action=="reveal"){
            const auto& b=market.current;
            require(b.valid()&&plain(b.folder,true),"未找到刚刚导出的投稿目录。");
            [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[[NSURL fileURLWithPath:NS(b.folder.string()) isDirectory:YES]]];
            return {{"ok",true}};
        }else if(action=="contact"){
            auto link=[NSURLComponents componentsWithString:NS(shop::contact)];
            if(yes(a,"submit")){
                link.path=[link.path stringByAppendingString:@"/new"];
                const auto& b=market.current;
                require(b.valid(),"请先准备投稿。");
                string body=(b.live?b.link():"请在这里填写你已公开的 GitHub Release 链接。")+
                    "\n\nSHA-256 "+text(b.entry,"sha256")+"\n\n"+text(b.entry,"license")+
                    "\n\n请在提交前核实公开权限、检查文件和链接，并说明你有权发布和授权工坊收录。";
                link.queryItems=@[[NSURLQueryItem queryItemWithName:@"title" value:NS("[工坊投稿] "+text(b.entry,"id"))],
                    [NSURLQueryItem queryItemWithName:@"body" value:NS(body)]];
            }else if(yes(a,"upload")){
                const auto& b=market.current;
                require(b.valid(),"请先准备投稿。");
                auto repo=publishing::repository(text(b.entry,"author"),text(a,"repository",81));
                link.path=NS("/"+repo+"/releases/new");
                link.queryItems=@[[NSURLQueryItem queryItemWithName:@"tag" value:NS(text(b.entry,"tag"))],
                    [NSURLQueryItem queryItemWithName:@"title" value:NS(text(b.entry,"title")+" "+text(b.entry,"version"))],
                    [NSURLQueryItem queryItemWithName:@"body" value:NS(text(b.entry,"license")+" · SHA-256 "+text(b.entry,"sha256"))]];
            }else if(yes(a,"releases")){
                auto& b=market.current;require(b.valid()&&!b.repo.empty(),"请先上传草稿。");
                link.path=NS("/"+b.repo+"/releases");
            }
            require([NSWorkspace.sharedWorkspace openURL:link.URL],"无法打开 GitHub。");
            return {{"ok",true}};
        }else if(action=="workshop"){
            require(consented(r.Home),"请先阅读本版工坊须知。");
            auto op=text(a,"op",24);
            DeckJob j;j.action=op;j.body=a;j.online=online;
            if(a.contains("id")){j.id=text(a,"id",64);require(shop::slug(j.id),"作品编号无效。");}
            if(op=="pick"){[self openPicker];return {{"ok",true}};}
            if(op=="import")j.files=std::exchange(pending,{});
            if(op=="export"||op=="plan"||op=="submit"){
                require(yes(a,"rights"),"请先确认分享权利。");[self savePanel:j];return {{"ok",true}};
            }
            market.start(r.Home,folder/"WorkshopCatalog.json",j);
            return {{"job",market.status()}};
        }else if(action!="state")require(false,"不支持的机库操作。");
    }
    if(r.Page!=Page::Hangar&&r.Page!=Page::LessonNotice)return {{"flight",true}};
    return {{"state",snapshot(r)}};
}
-(void)userContentController:(WKUserContentController*)source didReceiveScriptMessage:(WKScriptMessage*)message
 replyHandler:(void (^)(id,NSString*))reply{
    try{
        air_packs::require(message.webView==web&&message.frameInfo.mainFrame&&
            [web.URL isEqual:indexURL]&&[message.body isKindOfClass:NSString.class],"只允许本地机库。");
        NSString* payload=message.body;
        air_packs::require(payload.length<=8192,"消息过长。");
        auto body=DeckJson::parse(payload.UTF8String,[](int depth,DeckJson::parse_event_t,DeckJson&){
            air_packs::require(depth<6,"消息格式无效。");return true;
        });
        auto result=[self command:body];
        reply(NS(result.dump(-1,' ',false,DeckJson::error_handler_t::replace)),nil);
    }catch(const DeckJson::exception&){reply(nil,@"机库消息格式不正确。");}
    catch(const std::exception& e){reply(nil,NS(e.what()));}
}
-(void)applyMarket{
    using namespace air_deck;
    auto& r=live->host;
    try{
        auto result=market.task.get();
        if(result.post.valid())market.current=std::move(result.post);
        pkg::refresh(r);
        if(result.slot<0&&r.PersonalMap){
            int n=baseIndex(r.PersonalMap->geometryKey);
            if(n&&!r.Installed[n]){
                result.slot=0;
                pkg::doc::choose(r.Home,0);
            }
        }
        if(result.slot<0&&((r.MapSlot==1&&!r.Installed[1])||(r.MapSlot==2&&!r.Installed[2])||
            (r.MapSlot==4&&!r.HasImport)))result.slot=0;
        if(!r.Installed[1])r.Pilot.opt.training.iceland=false;
        if(!r.Installed[2])r.Pilot.opt.spaceSwarm=false;
        if(result.slot>=0){
            r.MapSlot=result.slot;r.PersonalMap=std::move(result.map);
            if(result.slot>0){
                if(r.Pilot.opt.course==9&&result.slot==1)r.Pick(Choice::DropMap,1);
                else if(r.Pilot.opt.course==5&&result.slot==2)r.Pick(Choice::SwarmMap,2);
                else r.Pick(Choice::Course,2);
            }
            r.SelectionAt=r.UISeconds;r.SaveProfile();
        }
        if(result.refreshPaint)air_livery::load(live->video,r.Home);
        online=result.meta.at("market").value("online",false);
        result.meta["state"]=snapshot(r);result.meta["finished"]=true;
        [self emit:result.meta];
    }catch(const std::exception& e){
        pkg::refresh(r);
        auto event=DeckJson{{"finished",true},{"state",snapshot(r)}};
        if(market.stop)event["message"]="操作已取消，原有内容已保留。";
        else event["error"]=e.what();
        [self emit:event];
    }
}
-(BOOL)tick{
    if(!web||!live)return NO;
    auto& r=live->host;
    if(market.ready())[self applyMarket];
    const bool display=ready&&(r.Page==Page::Hangar||r.Page==Page::LessonNotice)&&!live->installer.busy();
    if(display!=showing){
        web.hidden=!display;showing=display;r.Input={};r.Pilot.detachPad();
        if(display){
            [self emit:DeckJson{{"state",air_deck::snapshot(r)},{"enter",true}}];
            [web.window makeFirstResponder:web];
        }else{
            pending.clear();editor.end();
            [web.window makeFirstResponder:web.superview];
        }
    }
    if(!display){
        // Avoid briefly drawing two overlapping generations of controls at launch.
        // If the embedded view fails, keep the native hangar usable.
        return !ready&&!live->installer.busy()&&r.Page==Page::Hangar&&
            NSProcessInfo.processInfo.systemUptime-attachedAt<2.;
    }
    if(web.window.attachedSheet){hadSheet=true;return YES;}
    if(hadSheet||(awaitMap&&r.RequestPreset<0)||r.MessageUntil>r.UISeconds){
        bool sheet=std::exchange(hadSheet,false);awaitMap=false;
        [self emit:DeckJson{{"state",air_deck::snapshot(r)},{"afterSheet",sheet}}];
        if(sheet)[web.window makeFirstResponder:web];
    }
    if(market.busy()&&r.UISeconds>sentAt+.075){
        sentAt=r.UISeconds;[self emit:DeckJson{{"job",market.status()}}];
    }
    return YES;
}
@end
