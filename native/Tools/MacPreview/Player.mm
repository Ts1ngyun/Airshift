// Airshift: development player on Apple Silicon. All scene data remains
// local. Use the same portable physics and generated HUD as the UE project.
#define AIRSHIFT_MAC_PLAYER 1
#include "Preview.mm"
#include "LiveryStudio.h"
#include "ProfileImport.h"
#include "../../Tests/TurretGuide.h"
#include "MapLab/MapLab.h"
#include "../Desktop/PackSession.h"
#ifndef AIRSHIFT_COMPONENT_TEST
#include "../Workshop/Apple.h"
#include "../Workshop/Seal.h"
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#endif
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <AudioToolbox/AudioToolbox.h>
#import <QuartzCore/CAMetalLayer.h>
#import <GameController/GameController.h>
#include <atomic>
#include <chrono>
#include <utility>
#include <cstdlib>
#include <memory>

namespace {
using Page=inspection::EFlightPage;
using Host=inspection::FAirshiftRun;

// A one-way ring: the simulation produces fixed 400-frame blocks, and the
// device thread only ever reads complete samples, or fills gaps with silence.
class PCM {
    static constexpr uint64_t Capacity=1<<15;
    static constexpr UInt32 Bytes=480*2*2;
    std::array<int16_t,Capacity> data{};
    std::atomic<uint64_t> first{0},end{0},skip{0};
    AudioQueueRef device=nullptr;
    static void fill(void* context,AudioQueueRef queue,AudioQueueBufferRef block){
        auto& p=*static_cast<PCM*>(context);
        auto lo=std::max(p.first.load(std::memory_order_relaxed),p.skip.load(std::memory_order_acquire));
        const auto hi=p.end.load(std::memory_order_acquire);
        if(hi>lo+12800)lo=hi-4000;
        auto* dest=static_cast<int16_t*>(block->mAudioData);
        for(size_t k=0;k<Bytes/sizeof(int16_t);++k)dest[k]=lo<hi?p.data[lo++&(Capacity-1)]:0;
        p.first.store(lo,std::memory_order_release);
        block->mAudioDataByteSize=Bytes;
        AudioQueueEnqueueBuffer(queue,block,0,nullptr);
    }
public:
    bool start(){
        AudioStreamBasicDescription d{};
        d.mSampleRate=FlightAudio::sampleRate;
        d.mFormatID=kAudioFormatLinearPCM;
        d.mFormatFlags=kAudioFormatFlagIsSignedInteger|kAudioFormatFlagIsPacked;
        d.mBytesPerPacket=d.mBytesPerFrame=4;
        d.mFramesPerPacket=1;d.mChannelsPerFrame=2;d.mBitsPerChannel=16;
        if(AudioQueueNewOutput(&d,fill,this,nullptr,nullptr,0,&device))return false;
        for(int i=0;i<3;i++){
            AudioQueueBufferRef block=nullptr;
            if(AudioQueueAllocateBuffer(device,Bytes,&block))return false;
            fill(this,device,block);
        }
        return !AudioQueueStart(device,nullptr);
    }
    void push(const int16_t* samples,size_t count){
        const auto tail=end.load(std::memory_order_relaxed);
        if(tail+count>first.load(std::memory_order_acquire)+Capacity)return;
        for(size_t i=0;i<count;i++)data[(tail+i)&(Capacity-1)]=samples[i];
        end.store(tail+count,std::memory_order_release);
    }
    void flush(){skip.store(end.load(std::memory_order_acquire),std::memory_order_release);}
    ~PCM(){if(device){AudioQueueStop(device,true);AudioQueueDispose(device,true);}}
};

// Hardware positions intentionally match the game's saved VK codes. Use
// the same key names for PC tape compatibility. Option is Alt, Control is Ctrl.
int virtualKey(unsigned code){
    static constexpr int table[128]={
        'A','S','D','F','H','G','Z','X','C','V',0,'B','Q','W','E','R',
        'Y','T','1','2','3','4','6','5',187,'9','7',189,'8','0',221,'O',
        'U',219,'I','P',13,'L','J',222,'K',186,220,188,191,'N','M',190,
        9,32,192,8,0,27,0,0,160,20,164,162,161,165,163,0,
        128,110,0,106,0,107,0,144,0,0,0,111,13,0,109,129,
        130,187,96,97,98,99,100,101,102,103,0,104,105,0,0,0,
        116,117,118,114,119,120,0,122,0,124,127,125,0,121,0,123,
        0,126,45,36,33,46,115,35,113,34,112,37,39,40,38,0};
    return code<128?table[code]:0;
}
int mouseKey(NSInteger n){return n==0?1:n==1?2:n>=2&&n<5?int(n+2):0;}

struct Live {
    Preview video;
    Host host;
    PCM sound;
    air_packs::Task installer;
    NSBitmapImageRep* layer=nil;
    GCController* pad=nil;
    int device=0,surfaces=0;
    bool silent=false,deckVisible=false;
    Tex blank=nil;
    double stamp=0;
    Live():host(video.game,video.pilot,video.c,video.viewer){}
    void init(const fs::path& content,const fs::path& shaders,const fs::path& profile,bool muted){
        video.content=content;video.folder=shaders;video.mapHome=profile;video.init();
        check(video.pilot.load(content/"Flight",profile/"settings.cfg"),"Unable to load control profile");
        video.pilot.languageMenu=air_copy::book.load(shaders/"Deck"/"zh-cat.json");
        air_copy::book.selected=video.pilot.catChinese;
        video.viewer.update(video.c,video.game,content);
        auto picked=air_maplab::choose(profile,content/"Flight");
        host.PersonalMap=std::move(picked.map);
        host.MapSlot=picked.index;host.HasDraft=picked.saved;
        host.IcelandDrop=[profile,root=content/"Flight",cache=std::weak_ptr<const air::MapLayout>{}]()mutable{
            auto map=cache.lock();
            if(!map){map=air_maplab::builtin(root,1,profile);cache=map;}
            return map;
        };
        host.SpaceField=[profile,root=content/"Flight",cache=std::weak_ptr<const air::MapLayout>{}]()mutable{
            auto map=cache.lock();
            if(!map){map=air_maplab::builtin(root,2,profile);cache=map;}
            return map;
        };
        host.begin(profile);
        air_packs::refresh(host);
        if(!host.Installed[1])host.Pilot.opt.training.iceland=false;
        if(!host.Installed[2])host.Pilot.opt.spaceSwarm=false;
        if(picked.failed){
            auto fallback=air_maplab::choose(profile,content/"Flight",0);
            host.Toast(fallback.failed?"已临时使用霜湾，请检查地图及本机存档。":"已切回霜湾。旧部署已保留，按 G 安装所需地图。");
        }
        air_livery::load(video,profile);
        silent=muted;
        if(!muted){
            if(sound.start()){
                host.audio=[this](const int16_t* p,size_t n){sound.push(p,n);};
                host.flush=[this]{sound.flush();};
            }else host.Toast("音频输出不可用，已进入静音试飞");
        }
    }
    void controllers(){
        if(silent||host.Page!=Page::Fly)return;
        auto* current=GCController.current?:GCController.controllers.firstObject;
        auto* ctl=current.extendedGamepad;
        if(!ctl){
            if(pad){pad=nil;host.Input.connected=false;host.Pilot.detachPad();}
            return;
        }
        if(pad!=current){pad=current;++device;}
        auto& in=host.Input;
        in.padDevice(device);
        in.lx=ctl.leftThumbstick.xAxis.value;in.ly=ctl.leftThumbstick.yAxis.value;
        in.rx=ctl.rightThumbstick.xAxis.value;in.ry=ctl.rightThumbstick.yAxis.value;
        in.lt=ctl.leftTrigger.value;in.rt=ctl.rightTrigger.value;
        unsigned m=0;
        auto bind=[&](GCControllerButtonInput* button,unsigned mask){if(button.pressed)m|=mask;};
        bind(ctl.dpad.up,1);bind(ctl.dpad.down,2);bind(ctl.dpad.left,4);bind(ctl.dpad.right,8);
        bind(ctl.buttonMenu,16);bind(ctl.buttonOptions,32);bind(ctl.leftThumbstickButton,64);bind(ctl.rightThumbstickButton,128);
        bind(ctl.leftShoulder,256);bind(ctl.rightShoulder,512);bind(ctl.buttonA,4096);bind(ctl.buttonB,8192);
        bind(ctl.buttonX,16384);bind(ctl.buttonY,32768);
        in.padPressed|=m&~in.pad;
        in.pad=m;
    }
    void surfacesAt(int quality){
        const int variant=quality+video.game.terrain.variant()*8+
            (video.game.terrain.imported()&&video.game.opt.highMaps?4:0);
        if(variant==surfaces)return;
        auto sky=std::move(video.world.back());
        video.buffers.clear();video.world=video.game.terrain.build(quality);
        video.world.push_back(std::move(sky));video.syncMap();surfaces=variant;
    }
    void startMaps(const std::vector<fs::path>& files){
        if(host.Page!=Page::Hangar||installer.busy()||files.empty())return;
        host.Input={};host.Showroom.held=false;host.Pilot.detachPad();stamp=0.;host.MessageUntil=0.;
        installer.launch(host.Home,files,air_maplab::readChecked,host.Pilot.opt.course==air::Training::delivery?1:host.Pilot.opt.course==air::Arcade::swarm?2:0);
    }
    void update(int w,int h,double now,double delta){
        controllers();host.frame(now,delta,w,h);
        if(host.RequestPreset>=0){
            const int slot=std::exchange(host.RequestPreset,-1);
            if(host.Page==Page::Hangar&&host.Pilot.opt.course==2){
                auto picked=air_maplab::choose(host.Home,video.content/"Flight",slot);
                if(picked.failed)host.Toast("切换失败，当前地图和已存部署均已保留");
                else{
                    host.PersonalMap=std::move(picked.map);
                    host.MapSlot=picked.index;host.HasDraft=picked.saved;
                    host.Input={};host.Showroom.held=false;host.SelectionAt=host.UISeconds;
                    host.MessageUntil=0;stamp=0.;
                }
            }
        }
        video.w=w;video.h=h;
        surfacesAt(video.game.opt.quality);
        if(host.Page==Page::Fly)video.viewer.update(video.c,video.game,video.content);
    }
    void canvas(bool inspect=false){
        air_copy::book.selected=(host.Page==Page::Settings?host.Draft:host.Pilot).catChinese;
        if(host.Page==Page::Fly)video.glass.poll(host.Game,host.Eye);else video.glass.reset();
        const int w=video.w,h=video.h;
        if(!layer||w!=layer.pixelsWide||h!=layer.pixelsHigh)
            layer=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:w pixelsHigh:h bitsPerSample:8
                samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w*4 bitsPerPixel:32];
        memset(layer.bitmapData,0,size_t(w)*h*4);
        host.Hot.clear();
        inspection::AAirshiftHUD target(layer);
        inspection::air_ui::Paint brush(host,&target);
        if(host.Page==Page::Fly)brush.Flight();else brush.Overlay();
        if(host.MessageUntil>host.UISeconds){
            const double top=host.Eye.pilot?brush.Y-273.:brush.H-323.;
            brush.Box(brush.X-242,top,484,49,inspection::air_ui::Dim(inspection::air_ui::Dark,.86));
            brush.Center(host.Message,brush.X,top+12,19,inspection::air_ui::White,true);
        }
        if(installer.busy())air_packs::drawProgress(brush,installer.progress(),inspection::air_ui::Ink);
        if(inspect)target.audit("player");
    }
    Tex upload(){
        auto hud=video.texture(video.w,video.h,MTLPixelFormatRGBA8Unorm);
        [hud replaceRegion:MTLRegionMake2D(0,0,video.w,video.h) mipmapLevel:0 withBytes:layer.bitmapData bytesPerRow:video.w*4];
        return hud;
    }
    void render(id<CAMetalDrawable> d){
        if(deckVisible&&!installer.busy()&&(host.Page==Page::Hangar||host.Page==Page::LessonNotice)){
            host.Hot.clear();video.glass.reset();
            if(!blank){
                blank=video.texture(1,1,MTLPixelFormatRGBA8Unorm);uint32_t zero=0;
                [blank replaceRegion:MTLRegionMake2D(0,0,1,1) mipmapLevel:0 withBytes:&zero bytesPerRow:4];
            }
            video.draw(true,d,blank,host.Fraction);return;
        }
        @autoreleasepool {canvas();}
        video.draw(host.Preview(),d,upload(),host.Fraction);
    }
};
#ifdef AIRSHIFT_DECK_QA
static bool deckQA=true;
static fs::path qaHome;
#else
static constexpr bool deckQA=false;
#endif
static bool automation=false;
static bool openArcade=false,openDrills=false,openGunner=false,openDuel=false;
static bool failed=false;
static fs::path automationFolder,exerciseMap,exercisePacks;
static std::string lastFailure;
}

#include "../../Tests/ArcadeChecks.h"
#include "Script.h"
#ifndef AIRSHIFT_COMPONENT_TEST
#include "Reel.h"
#include "FlightDeck.h"
#endif

@interface FlightView : MTKView<MTKViewDelegate,NSWindowDelegate> {
@public
    std::unique_ptr<Live> game;
#ifndef AIRSHIFT_COMPONENT_TEST
    ASFlightDeck* deck;
#endif
    bool grabbed;
    int frames;
    double startTime;
    double worst;
    int lastLimit;
}
- (void)grab:(BOOL)active;
@end

@implementation FlightView
- (NSArray<NSURL*>*)mapURLs:(id<NSDraggingInfo>)sender{
    if(!game||game->host.Page!=Page::Hangar||game->installer.busy()||self.window.attachedSheet)return nil;
    NSArray* files=[sender.draggingPasteboard readObjectsForClasses:@[NSURL.class]
        options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
#ifndef AIRSHIFT_COMPONENT_TEST
    if(deck&&deck->showing)return [deck dropFiles:files apply:NO]?files:nil;
#endif
    if(files.count==1&&[[[files.firstObject pathExtension] lowercaseString] isEqualToString:@"flight"])return files;
    for(NSURL* file in files)if(![file.pathExtension.lowercaseString isEqualToString:@"zip"])return nil;
    return files;
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender{
    return [self mapURLs:sender].count?NSDragOperationCopy:NSDragOperationNone;
}
- (void)startURLs:(NSArray<NSURL*>*)urls{
    std::vector<fs::path> files;
    for(NSURL* url in urls)if(url.fileURL&&url.fileSystemRepresentation)files.emplace_back(url.fileSystemRepresentation);
    if(game&&urls.count==1&&files.size()==1&&[urls.firstObject.pathExtension.lowercaseString isEqualToString:@"flight"]){
        if(game->host.Page!=Page::Hangar||game->installer.busy())return;
        game->host.Input={};game->stamp=0.;
        game->host.LoadFilm(files.front(),false,true);
    }else if(game)game->startMaps(files);
}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender{
    auto* urls=[self mapURLs:sender];if(!urls.count)return NO;
#ifndef AIRSHIFT_COMPONENT_TEST
    if(deck&&deck->showing)return [deck dropFiles:urls apply:YES];
#endif
    [self startURLs:urls];return YES;
}
- (void)pickFilm{
    if(!game||game->host.Page!=Page::Hangar||self.window.attachedSheet||game->installer.busy())return;
    game->host.Input={};game->host.Showroom.held=false;game->stamp=0.;
    auto* panel=[NSOpenPanel openPanel];
    if(UTType* type=[UTType typeWithFilenameExtension:@"flight"])panel.allowedContentTypes=@[type];
    panel.canChooseDirectories=NO;panel.allowsMultipleSelection=NO;
    panel.title=@"打开 Airshift 回放";panel.prompt=@"回放";
    panel.message=air_copy::label(@"选择 .flight 记录。狗斗自动进入双机观察，文件不会覆盖上局或手动存档。");
    auto* movies=[NSFileManager.defaultManager URLsForDirectory:NSMoviesDirectory inDomains:NSUserDomainMask].firstObject;
    auto* archive=[movies URLByAppendingPathComponent:@"Airshift 回放" isDirectory:YES];
    if([NSFileManager.defaultManager fileExistsAtPath:archive.path])panel.directoryURL=archive;
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response){
        if(!self->game)return;
        self->game->host.Input={};self->game->stamp=0.;
        if(response==NSModalResponseOK&&panel.URL)[self startURLs:@[panel.URL]];
    }];
}
- (void)pickZip{
    if(!game||game->host.Page!=Page::Hangar||self.window.attachedSheet)return;
    game->host.Input={};game->host.Showroom.held=false;game->stamp=0.;
    if(automation){
        std::vector<fs::path> files(2);
        for(const auto& entry:fs::directory_iterator(exercisePacks)){
            if(entry.path().extension()!=".zip"||entry.path().filename().string().starts_with("."))continue;
            const auto name=entry.path().filename().string();
            if(!name.starts_with("Airshift-地图-")&&!name.starts_with("Airshift-Iceland-")&&
               !name.starts_with("Airshift-SpaceCenter-"))continue;
            air_packs::Archive package(entry.path());
            int id=0;
#ifndef AIRSHIFT_COMPONENT_TEST
            if(package.envelope()){
                const auto meta=air_seal::verified(package.storedText("AirshiftWorkshop.json",32768));
                id=air_packs::identify(meta.at("base").get<std::string>());
            }else
#endif
                id=package.identifyMap();
            if(id==1||id==2)files[id-1]=entry.path();
        }
        check(!files[0].empty()&&!files[1].empty(),"exercise requires both map ZIPs");
        game->startMaps(files);return;
    }
    auto* panel=[NSOpenPanel openPanel];
    panel.allowedContentTypes=@[UTTypeZIP];panel.canChooseDirectories=NO;panel.allowsMultipleSelection=YES;
    panel.title=@"导入地图 ZIP";panel.prompt=@"导入";
    panel.message=@"可同时选择两张地图。请先确认来源和使用许可。工坊作品由提交者负责，作者在法律允许范围内免责。";
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response){
        if(response==NSModalResponseOK)[self startURLs:panel.URLs];
        if(self->game){self->game->host.Input={};self->game->stamp=0.;}
    }];
}
- (BOOL)acceptsFirstResponder{return YES;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
- (void)grab:(BOOL)active{
    if(automation||deckQA)active=NO;
    if(active==grabbed)return;
    if(active){
        if(CGAssociateMouseAndMouseCursorPosition(false)!=kCGErrorSuccess)return;
        [NSCursor hide];
    }else{
        CGAssociateMouseAndMouseCursorPosition(true);
        [NSCursor unhide];
    }
    grabbed=active;
}
- (void)windowDidResignKey:(NSNotification*)note {
    [self grab:NO];
    if(!game||automation)return;
    auto& r=game->host;
    r.Input={};r.Pilot.detachPad();
    if(r.Page==Page::Fly)r.Change(Page::Pause);
    game->stamp=0;
}
- (BOOL)windowShouldClose:(NSWindow*)window{
#ifndef AIRSHIFT_COMPONENT_TEST
    if(deck&&!deckQA){
        if(deck->market.busy()){
            deck->market.requestStop();
            [deck emit:air_deck::Json{{"message","工坊正在处理文件，完成后可以退出。"}}];
            return NO;
        }
        if(deck->showing&&deck->editor.dirty){
            [deck emit:air_deck::Json{{"exitDraft",true}}];return NO;
        }
    }
#endif
    return YES;
}
- (void)windowWillClose:(NSNotification*)note{[self grab:NO];}
- (void)keyDown:(NSEvent*)e{
    if(e.modifierFlags&NSEventModifierFlagCommand){[super keyDown:e];return;}
    if(!e.isARepeat&&game&&!game->deckVisible)game->host.Input.key(virtualKey(e.keyCode),true,e.timestamp);
}
- (void)keyUp:(NSEvent*)e{if(game&&!game->deckVisible)game->host.Input.key(virtualKey(e.keyCode),false,e.timestamp);}
- (void)flagsChanged:(NSEvent*)e{
    if(!game||game->deckVisible)return;
    const int k=virtualKey(e.keyCode);
    const auto flags=e.modifierFlags;
    if(k==20)game->host.Input.key(k,(flags&NSEventModifierFlagCapsLock)!=0,e.timestamp);
    if(k<160||k>165)return;
    const auto mask=k<162?NSEventModifierFlagShift:k<164?NSEventModifierFlagControl:NSEventModifierFlagOption;
    auto& input=game->host.Input;
    input.key(k,(flags&mask)!=0&&!input.down[k],e.timestamp);
}
- (void)pointer:(NSEvent*)e moving:(BOOL)moving {
    if(!game||game->deckVisible)return;
    auto& r=game->host;
    if(r.Page==Page::Fly){
        if(moving&&self.window.keyWindow)r.Input.move(e.deltaX,e.deltaY,e.timestamp);
    }else{
        NSPoint pt=[self convertPoint:e.locationInWindow fromView:nil];
        const auto size=self.bounds.size;
        if(size.width>0&&size.height>0){
            r.Input.pointerX=int(std::round(pt.x*r.ViewWidth/size.width));
            r.Input.pointerY=int(std::round((self.isFlipped?pt.y:size.height-pt.y)*r.ViewHeight/size.height));
        }
    }
}
- (void)mouseMoved:(NSEvent*)e {[self pointer:e moving:YES];}
- (void)mouseDragged:(NSEvent*)e {[self pointer:e moving:YES];}
- (void)rightMouseDragged:(NSEvent*)e {[self pointer:e moving:YES];}
- (void)otherMouseDragged:(NSEvent*)e {[self pointer:e moving:YES];}
- (void)mouseDown:(NSEvent*)e {[self pointer:e moving:NO];if(game&&!game->deckVisible)game->host.Input.key(mouseKey(e.buttonNumber),true,e.timestamp);}
- (void)mouseUp:(NSEvent*)e {[self pointer:e moving:NO];if(game&&!game->deckVisible)game->host.Input.key(mouseKey(e.buttonNumber),false,e.timestamp);}
- (void)rightMouseDown:(NSEvent*)e {[self mouseDown:e];}
- (void)rightMouseUp:(NSEvent*)e {[self mouseUp:e];}
- (void)otherMouseDown:(NSEvent*)e {[self mouseDown:e];}
- (void)otherMouseUp:(NSEvent*)e {[self mouseUp:e];}
- (void)scrollWheel:(NSEvent*)e {
    [self pointer:e moving:NO];
    if(game&&!game->deckVisible&&e.scrollingDeltaY!=0)game->host.Input.wheel=e.scrollingDeltaY>0?1:-1;
}
- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size{}
- (void)drawInMTKView:(MTKView*)view {
    if(!game)return;
    const bool foreground=automation||deckQA||(self.window.keyWindow&&NSApp.active);
    // Finder and LaunchServices can present a non-key window. Give the
    // first frame a valid drawable even when another app keeps the focus.
    // Don't run the pilot, sample a pad or advance the tape in background.
    if(!foreground&&frames>0)return;
    @autoreleasepool {
        try{
            auto& r=game->host;
            const double now=NSProcessInfo.processInfo.systemUptime;
            const double elapsed=game->stamp?std::clamp(now-game->stamp,0.,.18):1./60.;
            const int limit=r.Pilot.opt.limit;
            const int cap=std::max(30,int(self.window.screen.maximumFramesPerSecond));
            const int want=automation?60:r.Page!=Page::Fly?std::min(60,cap):limit?std::min(cap,limit):cap;
            if(want!=lastLimit){self.preferredFramesPerSecond=want;lastLimit=want;}
            if([self.layer isKindOfClass:CAMetalLayer.class]){
                auto* metal=(CAMetalLayer*)self.layer;
                const bool sync=automation||r.Pilot.opt.vsync;
                if(metal.displaySyncEnabled!=sync)metal.displaySyncEnabled=sync;
            }
            const auto size=self.bounds.size;
            if(size.width<80||size.height<60)return;
            if(r.Menu.naming)return;
            const double maxEdge=r.Pilot.opt.quality==0?1600.:r.Pilot.opt.quality==1?2560.:3840.;
            const double scale=std::min(double(self.window.backingScaleFactor),maxEdge/std::max(size.width,size.height));
            const int width=std::max(1,int(std::round(size.width*scale)));
            const int height=std::max(1,int(std::round(size.height*scale)));
            if(self.drawableSize.width!=width||self.drawableSize.height!=height)self.drawableSize=CGSizeMake(width,height);
            auto drawable=self.currentDrawable;
            if(!drawable||int(drawable.texture.width)!=width||int(drawable.texture.height)!=height)return;
            if(game->installer.busy()){
                r.Input={};game->stamp=0.;game->video.w=width;game->video.h=height;
                if(!game->installer.complete()){game->render(drawable);return;}
                auto batch=game->installer.finish();
                const bool ok=air_packs::activate(r,batch);
                if(automation){
                    check(ok&&batch.installed==2&&r.MapSlot==2&&r.Installed[1]&&r.Installed[2],"ZIP selection: "+batch.error);
                    check(air_maplab::choose(r.Home,game->video.content/"Flight").index==2,"ZIP selection after restart");
                    std::cerr<<"Map ZIP import OK: 2, auto-selected SpaceCenter, remembered after restart\n";
                }
                if(!batch.error.empty()){
                    auto* alert=[NSAlert new];
                    alert.messageText=ok?air_copy::label(@"部分地图未导入"):air_copy::label(@"无法导入这张地图");
                    alert.informativeText=air_copy::label(NS(batch.error));[alert beginSheetModalForWindow:self.window completionHandler:nil];
                }
                game->render(drawable);return;
            }
            if(automation)Exercise::frame(*game,frames,self.window);
            game->stamp=foreground?now:0.;
            if(foreground)game->update(width,height,now,automation?1./60.:elapsed);
            else{
                r.ViewWidth=width;r.ViewHeight=height;
                auto& video=game->video;
                video.w=width;video.h=height;
                game->surfacesAt(r.Pilot.opt.quality);
                r.Eye=r.CurrentView();
                if(r.Preview())r.Eye=air::hangar::preview(r.Eye,r.Game.opt.aircraft,double(width)/height,r.UISeconds,r.Showroom,r.Pilot.opt.course>=5);
            }
#ifndef AIRSHIFT_COMPONENT_TEST
            game->deckVisible=[deck tick];
            game->video.deckFrame.shown=game->deckVisible;
            game->video.deckFrame.scale=r.Showroom.scale;
#endif
            [self grab:r.Page==Page::Fly&&self.window.keyWindow&&NSApp.active];
            if(r.Quit){[self grab:NO];[NSApp terminate:nil];return;}
            game->render(drawable);
            if(r.RequestFilm){r.RequestFilm=false;[self pickFilm];}
            if(r.RequestZip){r.RequestZip=false;[self pickZip];}
            if(r.RequestLivery){
                r.RequestLivery=false;
                if(r.Page==Page::Hangar&&!self.window.attachedSheet){
                    r.Input={};r.Pilot.detachPad();game->stamp=0.;
                    [self grab:NO];
                    [ASLiveryWindow openFor:&game->video home:r.Home parent:self.window];
                }
            }
            if(!automation&&!game->deckVisible&&r.Page==Page::Hangar&&!self.window.attachedSheet&&(frames%90)==0)
                air_packs::refresh(r);
            if(r.RequestMap){
                r.RequestMap=false;
                if(r.Page==Page::Hangar&&!self.window.attachedSheet){
                    r.Input={};r.Pilot.detachPad();game->stamp=0.;
                    [self grab:NO];
                    __weak FlightView* weakView=self;
                    air_maplab::open(self.window,r.Home,r.PersonalMap,[weakView](air::MapLayoutPtr map){
                        FlightView* active=weakView;
                        if(!active||!active->game)return;
                        auto& session=active->game->host;
                        session.PersonalMap=std::move(map);
                        session.MapSlot=session.PersonalMap?3:0;
                        std::error_code ec;
                        session.HasDraft=fs::is_regular_file(session.Home/"MapLab"/"project.airmap",ec);
                        session.Input={};session.Pilot.detachPad();active->game->stamp=0.;
                        if(session.Page!=Page::Hangar)return;
                        session.Pick(air::hangar::Pick::Course,2);
                        session.SaveProfile();
                        if(session.PersonalMap){
                            auto note=air::mapCaption(*session.PersonalMap,12)+"  ·  已用于自定义训练";
                            session.Toast(note.c_str());
                        }else session.Toast("已恢复霜湾群岛与默认部署");
                    },game->video.content/"Flight");
                }
            }
            if(frames==37)startTime=now;
            if(frames>37&&frames<90)worst=std::max(worst,elapsed);
            ++frames;
            if(automation&&frames==Exercise::total){
                [game->video.batch waitUntilCompleted];errorIf(game->video.batch.error);
                check(!fs::exists(fs::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation)/"Content/Flight/panel.dat"),"legacy atlas in application");
                const auto images=fs::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation)/"Content/Flight/Textures";
                for(const auto& file:fs::directory_iterator(images))
                    check(!file.path().filename().string().starts_with("Panel_"),"legacy display artwork in application");
                std::ofstream summary(automationFolder/"MacPlay.txt");
                summary<<"PASS interactive Metal app, "<<frames<<" frames, "<<width<<" x "<<height<<"\n"
                    <<"Notice, hangar, click craft, lessons, spectator cockpit, F2, P, settings, flight, input, flare, map, replay, dogfight.\nNamed profiles, UTF-8 names, duplicate rejection, meter refresh, apply, overwrite, cancel, restore, delete and disk reload.\n"
                    <<"Arcade selection, orbit, zoom, timed/unlimited, precision slider, independent launches, flare, death, range replay, F4, gate score, personal best persistence, blockade.\n"
                    <<"Dedicated tab, target selection, sliders and return fire, AGM loadout, mark-to-call, two landing rules, cliff and crater, replay, AA gear, turret settings, shot and optics, radar, restart, spectator view and persistence.\n"
                    <<"Independent HP, turn pattern, sight selection and Z, T debrief and replay, native L and M sheets.\n"
                    <<"AA auto position, 30 mm, standoff, reactive break, manual override, visual optic, solo radar opponent, advanced hover demo and live takeover.\n"
                    <<"No legacy cockpit atlas. No legacy display images. SpaceCenter detail 9191881/2749131. 16558 coarse faces hidden in 56 sections. No masks in low mode or Iceland.\n"
                    <<"Imported ZIPs for Iceland and SpaceCenter, high/low, BC textures on supported hardware, M, isolated manual volcano drop and map restoration.\n"
                    <<(exerciseMap.empty()?"":"Imported sample, mesh, material, route, clocked map, manual replay, mismatch rejection and stock restore.\n")
                    <<"Lesson warning, opt-out persistence, SpaceCenter scattered launchers, HD and replay, workshop retention, Frost Bay reset.\n"
                    <<"Render wall seconds from frame 38: "<<now-startTime<<". Max frame gap between 38 and 90: "<<worst<<"\n";
                summary.close();
                std::cout<<"PASS player live Metal frames="<<frames<<"\n"<<std::flush;
                [NSApp terminate:nil];
            }
        }catch(const std::exception& e){
            [self grab:NO];self.paused=YES;failed=true;lastFailure=e.what();
            std::cerr<<e.what()<<"\n"<<std::flush;
            if(!automation&&!deckQA){NSAlert* a=[NSAlert new];a.messageText=air_copy::label(@"Airshift 无法继续试飞");a.informativeText=air_copy::label(NS(lastFailure));[a runModal];}
            [NSApp terminate:nil];
        }
    }
}
@end

@interface NativeApp : NSObject<NSApplicationDelegate>
@property(nonatomic,strong) NSWindow* window;
@property(nonatomic,strong) FlightView* surface;
@end

@implementation NativeApp
- (void)applicationDidFinishLaunching:(NSNotification*)note{
    @autoreleasepool {
        try{
            auto bundle=fs::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation);
            auto root=automation?automationFolder:fs::path([NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory,NSUserDomainMask,YES).firstObject fileSystemRepresentation])/"Airshift-Metal-0216";
            // The profile is initialized and locked before launch.
            auto state=std::make_unique<Live>();
            #ifdef AIRSHIFT_DECK_QA
            root=qaHome/"Profile";
#endif
            state->init(bundle/"Content",bundle,root,automation||deckQA);
#ifdef AIRSHIFT_DECK_QA
            if(state->host.Page==Page::Notice)state->host.Activate(inspection::EHot::Resume);
#endif
            if(openArcade){
                auto& session=state->host;
                // Do not skip the notice on a fresh installation. All pilot
                // bindings and sensitivity slots remain in the imported profile.
                session.Pilot.opt.course=air::Arcade::swarm;
                session.Pilot.opt.stingerFree=true;
                session.ChallengePage=air::Arcade::swarm;
            }
            if(openDrills||openGunner||openDuel){
                auto& session=state->host;
                // Enter the practice tab only. Do not accept the notice, or
                // reset the user's aircraft setup, sensitivity or bindings.
                session.Pilot.opt.course=openDuel?3:openGunner?air::Training::defence:air::Training::strike;
                session.Pilot.opt.normalize();
                if(session.Page==Page::Hangar)session.OpenHangar();
            }
            NSScreen* active=NSScreen.mainScreen;
            NSRect avail=active.visibleFrame;
            double w=automation?1056.:std::min({1440.,avail.size.width*.92,avail.size.height*1.55});
            NSRect frame=NSMakeRect(0,0,w,std::round(w*9./16.));
            self.window=[[NSWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|
                    NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
            self.window.title=@"Airshift  ·  掠空    0.2.16    /    Mac 试飞";
            self.window.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
            self.window.releasedWhenClosed=NO;
            self.window.acceptsMouseMovedEvents=YES;
            self.window.contentMinSize=NSMakeSize(900,520);
            self.window.collectionBehavior=NSWindowCollectionBehaviorFullScreenPrimary;
            self.surface=[[FlightView alloc] initWithFrame:frame device:state->video.gpu];
            self.surface->game=std::move(state);
            [self.surface registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
            self.surface.colorPixelFormat=MTLPixelFormatBGRA8Unorm;
            self.surface.paused=YES;
            self.surface.autoResizeDrawable=NO;
            self.surface.framebufferOnly=YES;
            self.surface.delegate=self.surface;
            self.window.contentView=self.surface;
            self.window.delegate=self.surface;
#ifndef AIRSHIFT_COMPONENT_TEST
            if(!automation){
                self.surface->deck=[ASFlightDeck new];
                [self.surface->deck attach:self.surface live:self.surface->game.get() folder:bundle];
            }
#endif
            [self.window center];
            if(automation||deckQA)[self.window orderBack:nil];else{
                [self.window makeKeyAndOrderFront:nil];[self.window makeFirstResponder:self.surface];
                [NSApp activateIgnoringOtherApps:YES];
            }
            self.surface.paused=NO;
        }catch(const std::exception& e){
            failed=true;lastFailure=e.what();std::cerr<<lastFailure<<"\n";
            if(!automation&&!deckQA){auto* a=[NSAlert new];a.messageText=air_copy::label(@"无法载入 Airshift");a.informativeText=air_copy::label(NS(lastFailure));[a runModal];}
            [NSApp terminate:nil];
        }
    }
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)app{
    return !self.surface||!self.window.isVisible||[self.surface windowShouldClose:self.window]?NSTerminateNow:NSTerminateCancel;
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
- (void)applicationWillTerminate:(NSNotification*)note {
    [self.surface grab:NO];
    if(self.surface&&self.surface->game){
        self.surface.paused=YES;
#ifndef AIRSHIFT_COMPONENT_TEST
        [self.surface->deck detach];self.surface->deck=nil;
#endif
        auto& r=self.surface->game->host;
        if(!r.Quit){r.SaveTape();r.SaveProfile();}
        self.surface->game.reset();
    }
}
@end

#ifndef AIRSHIFT_COMPONENT_TEST
int main(int argc,char** argv){
    @autoreleasepool {
#ifdef AIRSHIFT_DECK_QA
        if(argc!=2||!fs::is_directory(argv[1]))return 8;
        qaHome=fs::canonical(argv[1]);
        if(!qaHome.string().starts_with("/private/tmp/Airshift")||!fs::exists(qaHome/".airshift-test"))return 8;
#endif
        const bool workshop=argc>=2&&string(argv[1])=="--workshop";
        const bool testing=deckQA||(argc>=2&&(string(argv[1])=="--exercise"||string(argv[1])=="--reel"||
                      string(argv[1])=="--wire"||string(argv[1])=="--effects"||
                      string(argv[1]).ends_with("-film")));
        try{
            air_seal::setup();
            const auto bundle=fs::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation);
            air_seal::loadFlight(bundle/"Content"/"Flight");
            if(!testing){
                auto home=fs::path([NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory,
                                  NSUserDomainMask,YES).firstObject fileSystemRepresentation])/"Airshift-Metal-0216";
                if(!workshop||(argc>2&&string(argv[2])!="help"&&string(argv[2])!="--help"&&
                             string(argv[2])!="notice"&&string(argv[2])!="validate"))
                    air_profile::importPrevious(home,air_livery::keys);
                if(workshop)return air_workshop::run(home,argc-2,argv+2);
                air_packs::prepare(home);
                // This descriptor is held for the lifetime of the player. Never
                // remove/update a map while Metal is streaming its surfaces.
                const int fd=::open(home.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
                air_packs::require(fd>=0&&::flock(fd,LOCK_EX|LOCK_NB)==0,"此版本正在运行或更新存档，请先关闭另一个窗口。");
            }
        }catch(const std::exception& e){
            std::cerr<<"Airshift  "<<e.what()<<"\n";
            if(!testing&&!workshop){
                [NSApplication sharedApplication];
                auto* box=[NSAlert new];box.messageText=air_copy::label(@"Airshift 暂时无法启动");
                box.informativeText=[NSString stringWithUTF8String:e.what()];[box runModal];
            }
            return 4;
        }
        if(argc==3&&(string(argv[1])=="--reel"||string(argv[1])=="--wire"||string(argv[1])=="--effects"||string(argv[1])=="--arcade-film"||string(argv[1])=="--duel-film"||string(argv[1])=="--aa-film")){
            try{return makeReel(argv[2],string(argv[1])=="--wire",string(argv[1])=="--effects",string(argv[1])=="--arcade-film",string(argv[1])=="--duel-film",string(argv[1])=="--aa-film");}
            catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 3;}
        }
        if(argc==2&&string(argv[1])=="--arcade")openArcade=true;
        if(argc==2&&string(argv[1])=="--duel")openDuel=true;
        if(argc==2&&string(argv[1])=="--drills")openDrills=true;
        if(argc==2&&string(argv[1])=="--aa")openGunner=true;
        if(argc==5&&string(argv[1])=="--exercise"){
            exerciseMap=argv[3];exercisePacks=argv[4];
            automation=true;automationFolder=argv[2];
            if(fs::exists(automationFolder))return 5;
            fs::create_directories(automationFolder);
        }
        NSApplication* app=[NSApplication sharedApplication];
        [app setActivationPolicy:(automation||deckQA)?NSApplicationActivationPolicyAccessory:NSApplicationActivationPolicyRegular];
        auto* bar=[NSMenu new];
        auto* holder=[NSMenuItem new];[bar addItem:holder];
        auto* menu=[NSMenu new];
        [menu addItemWithTitle:@"隐藏 Airshift" action:@selector(hide:) keyEquivalent:@"h"];
        [menu addItem:NSMenuItem.separatorItem];
        [menu addItemWithTitle:@"退出 Airshift" action:@selector(terminate:) keyEquivalent:@"q"];
        holder.submenu=menu;
        // Let AppKit route keyboard edits to the name dialog's field editor.
        // The flight view does not implement these text selectors.
        auto* edits=[NSMenuItem new];edits.title=@"编辑";[bar addItem:edits];
        auto* em=[[NSMenu alloc] initWithTitle:@"编辑"];
        [em addItemWithTitle:@"撤销" action:@selector(undo:) keyEquivalent:@"z"];
        [em addItemWithTitle:@"重做" action:@selector(redo:) keyEquivalent:@"Z"];
        [em addItem:NSMenuItem.separatorItem];
        [em addItemWithTitle:@"剪切" action:@selector(cut:) keyEquivalent:@"x"];
        [em addItemWithTitle:@"拷贝" action:@selector(copy:) keyEquivalent:@"c"];
        [em addItemWithTitle:@"粘贴" action:@selector(paste:) keyEquivalent:@"v"];
        [em addItemWithTitle:@"全选" action:@selector(selectAll:) keyEquivalent:@"a"];
        edits.submenu=em;
        auto* wh=[NSMenuItem new];wh.title=@"窗口";[bar addItem:wh];
        auto* wm=[[NSMenu alloc] initWithTitle:@"窗口"];
        [wm addItemWithTitle:@"最小化" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
        [wm addItemWithTitle:@"关闭" action:@selector(performClose:) keyEquivalent:@"w"];
        NSMenuItem* full=[wm addItemWithTitle:@"切换全屏" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
        full.keyEquivalentModifierMask=NSEventModifierFlagControl|NSEventModifierFlagCommand;
        wh.submenu=wm;app.mainMenu=bar;app.windowsMenu=wm;
        auto* delegate=[NativeApp new];app.delegate=delegate;
        [app run];
        return failed?1:0;
    }
}

#endif
