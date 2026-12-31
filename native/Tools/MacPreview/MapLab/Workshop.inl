#include "Tools.inl"
#include "Painter.inl"
#include "Orbit.inl"
#include "Workspace.inl"

// All AppKit interactions and draft mutation take place on the main thread.
// Background jobs receive an immutable snapshot or their own scratch document.
@interface ASMapWorkshop : NSView <NSTextFieldDelegate, NSWindowDelegate> {
@public
    std::unique_ptr<air_maplab::ui::Editor> editor;
    NSImage* chart;
    NSTextField* mapName;
    SCNView* orbit;
    NSTimer* animation;
    NSTrackingArea* tracking;
}
- (void)prepare:(air::MapLayoutPtr)current;
- (void)accept:(std::shared_ptr<air_maplab::ui::Outcome>)result;
- (void)activate:(air_maplab::ui::Hit)hit;
- (void)requestClose;
- (void)leaveOrbit;
- (void)stopPreview;
- (void)beginWork:(air_maplab::ui::Job)task note:(NSString*)status;
- (void)confirm:(NSString*)label action:(void (^)(void))proceed;
- (void)showError:(NSString*)message;
- (void)redraw;
@end

using namespace air_maplab;
using namespace air_maplab::ui;

@implementation ASMapWorkshop
- (BOOL)isFlipped{return YES;}
- (BOOL)isOpaque{return YES;}
- (BOOL)acceptsFirstResponder{return YES;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
- (void)updateTrackingAreas {
    if(tracking)[self removeTrackingArea:tracking];
    tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|
        NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:tracking];[super updateTrackingAreas];
}
- (void)prepare:(MapLayoutPtr)current {
    auto& e=*editor;
    mapName=[NSTextField textFieldWithString:@""];
    mapName.placeholderString=@"地图名称";
    mapName.bordered=NO;mapName.bezeled=NO;mapName.drawsBackground=NO;
    mapName.textColor=color(white);mapName.font=[NSFont systemFontOfSize:14. weight:NSFontWeightMedium];
    mapName.focusRingType=NSFocusRingTypeNone;mapName.lineBreakMode=NSLineBreakByTruncatingTail;
    mapName.usesSingleLineMode=YES;mapName.delegate=self;
    mapName.accessibilityLabel=@"地图名称";mapName.hidden=YES;
    [self addSubview:mapName];
    std::error_code ec;e.active=bool(current);
    e.canRestore=fs::is_regular_file(storage(e.home)/"project.airmap",ec);
    const auto root=e.content;
    [self beginWork:[root,current](Outcome& response){initialize(response,root,current);} note:@"正在绘制地形…"];
}
- (void)closeWindow {
    auto& e=*editor;
    if(e.closing)return;
    e.closing=true;
    [self stopPreview];[self leaveOrbit];
    [self.window makeFirstResponder:nil];mapName.delegate=nil;
    NSWindow* parent=self.window.sheetParent;
    if(parent)[parent endSheet:self.window];else [self.window orderOut:nil];
}
- (BOOL)windowShouldClose:(NSWindow*)sender {[self requestClose];return NO;}
- (void)requestClose {
    if(editor->busy||editor->closing)return;
    [self confirm:@"放弃草稿并退出" action:^{[self closeWindow];}];
}
- (void)confirm:(NSString*)label action:(void (^)(void))proceed {
    auto& e=*editor;
    if(e.closing||e.busy)return;
    if(!e.dirty){proceed();return;}
    auto prompt=[NSAlert new];prompt.messageText=air_copy::label(@"有尚未启用的更改");
    prompt.informativeText=air_copy::label(@"继续会替换当前草稿。可先取消，再用「导出方案」另存。");
    [prompt addButtonWithTitle:@"取消"];[prompt addButtonWithTitle:label];
    [prompt beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result){
        if(result==NSAlertSecondButtonReturn&&!self->editor->closing)proceed();
    }];
}
- (void)showError:(NSString*)message {
    auto& e=*editor;
    if(e.closing)return;
    e.message(utf(message),true,12.);
    auto alert=[NSAlert new];alert.messageText=@"地图工坊";
    alert.informativeText=air_copy::label(message);[alert addButtonWithTitle:@"知道了"];
    [alert beginSheetModalForWindow:self.window completionHandler:nil];
    [self redraw];
}
- (void)beginWork:(Job)task note:(NSString*)status {
    auto& e=*editor;
    if(e.closing||e.busy||!task)return;
    [self stopPreview];[self leaveOrbit];[self.window makeFirstResponder:self];
    e.clearGesture();e.busy=true;e.note=utf(status);[self redraw];
    auto result=std::make_shared<Outcome>();
    __weak ASMapWorkshop* weakView=self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool {
            try{task(*result);}
            catch(const std::bad_alloc&){result->error="内存不足。请降低模型面数或贴图分辨率。";}
            catch(const std::exception& err){result->error=err.what();}
            catch(...){result->error="地图处理失败，请检查模型、素材和目录权限。";}
        }
        dispatch_async(dispatch_get_main_queue(),^{[weakView accept:result];});
    });
}
- (void)accept:(std::shared_ptr<Outcome>)result {
    auto& e=*editor;
    if(e.closing)return;
    e.busy=false;
    if(result->stock)e.stock=std::move(result->stock);
    if(!result->error.empty()){[self showError:ns(result->error)];return;}
    if(result->apply){
        if(e.apply)e.apply(std::move(result->active));
        [self closeWindow];return;
    }
    if(result->next){
        try {
            Painter layout(e,self.bounds.size,chart);
            if(!e.doc||result->next->ground!=e.doc->ground){
                const auto& pixels=result->next->ground->atlas;
                chart=makeImage(pixels.color.data(),pixels.w,pixels.h);
            }
            e.replace(std::move(result->next),result->changed);
            mapName.stringValue=ns(e.plan().name);
        }catch(const std::exception& err){[self showError:ns(err.what())];return;}
    }
    if(!result->message.empty())e.message(std::move(result->message));
    [self redraw];
}
- (void)layout {
    [super layout];
    if(!editor)return;
    auto& e=*editor;Painter layout(e,self.bounds.size,chart);
    auto a=e.editName;
    mapName.frame=box(a.origin.x+9.,a.origin.y+5.,a.size.width-36.,22.);
    if(orbit)orbit.frame=e.map;
}
- (void)redraw {
    auto& e=*editor;
    if(e.closing)return;
    mapName.hidden=e.busy||!e.doc;
    if(e.doc&&!mapName.currentEditor&&![mapName.stringValue isEqualToString:ns(e.plan().name)])mapName.stringValue=ns(e.plan().name);
    self.needsLayout=YES;self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)dirtyRect {
    if(!editor){rect(self.bounds,ink);return;}
    Painter(*editor,self.bounds.size,chart).draw();
}
- (void)controlTextDidEndEditing:(NSNotification*)notification {
    auto& e=*editor;
    if(!e.doc||e.busy||e.closing)return;
    NSString* v=trim(mapName.stringValue);
    if(!goodName(v)){
        mapName.stringValue=ns(e.plan().name);e.message("请用 1 至 48 个字符命名，已保留原名。",true);
    }else{
        auto next=utf(v);
        if(next!=e.plan().name){e.checkpoint();e.plan().name=std::move(next);}
        mapName.stringValue=v;
    }
    [self redraw];
}
- (void)leaveOrbit {
    if(orbit){
        orbit.allowsCameraControl=NO;orbit.scene=nil;
        [orbit removeFromSuperview];orbit=nil;
    }
    editor->orbit=false;
}
- (void)stopPreview {
    editor->playing=false;[animation invalidate];animation=nil;
}
- (void)togglePreview {
    auto& e=*editor;
    if(e.playing){[self stopPreview];return;}
    [self leaveOrbit];e.tool=Tool::Pick;
    bool mobile=false;
    for(auto& r:e.plan().routes)if(r.kph>0.&&r.points.size()>1)mobile=true;
    if(!mobile){e.message("场上只有驻守单位。请续画路线，并设置大于 0 的速度。");return;}
    e.playing=true;e.startTime=CFAbsoluteTimeGetCurrent();
    __weak ASMapWorkshop* weakView=self;
    animation=[NSTimer timerWithTimeInterval:1./30. repeats:YES block:^(NSTimer* timer){
        auto view=weakView;
        if(!view){[timer invalidate];return;}
        [view setNeedsDisplayInRect:view->editor->map];
    }];
    [NSRunLoop.mainRunLoop addTimer:animation forMode:NSRunLoopCommonModes];
}

#include "FilePanels.inl"
#include "Events.inl"
@end

namespace air_maplab {
void open(NSWindow* parent,const fs::path& home,MapLayoutPtr active,ApplyCallback callback,const fs::path& flightContent){
    if(!parent||parent.attachedSheet)return;
    const auto frame=(parent.screen?:NSScreen.mainScreen).visibleFrame;
    const double width=std::clamp(std::min(frame.size.width-42.,parent.frame.size.width-24.),960.,1220.);
    const double height=std::clamp(std::min(frame.size.height-84.,parent.frame.size.height-30.),620.,752.);
    auto modal=[[NSPanel alloc]initWithContentRect:NSMakeRect(0.,0.,width,height)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskResizable|NSWindowStyleMaskFullSizeContentView
        backing:NSBackingStoreBuffered defer:NO];
    modal.title=@"Airshift · 地图工坊";modal.titleVisibility=NSWindowTitleHidden;
    modal.titlebarAppearsTransparent=YES;modal.movableByWindowBackground=NO;modal.movable=NO;
    modal.contentMinSize=NSMakeSize(960.,620.);modal.releasedWhenClosed=NO;modal.hidesOnDeactivate=NO;
    modal.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    modal.acceptsMouseMovedEvents=YES;modal.backgroundColor=ui::color(ui::ink);
    auto view=[[ASMapWorkshop alloc]initWithFrame:NSMakeRect(0.,0.,width,height)];
    view->editor=std::make_unique<ui::Editor>(home,flightContent,std::move(callback));
    view.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    modal.contentView=view;modal.delegate=view;
    [parent beginSheet:modal completionHandler:^(NSModalResponse code){
        [view stopPreview];[view leaveOrbit];modal.delegate=nil;[modal orderOut:nil];
    }];
    [modal makeFirstResponder:view];[view prepare:std::move(active)];
}
} // namespace air_maplab
