// MIT. Windows x64 frontend to the shared simulation and drawing commands.
// No administrator privileges, network connection, browser plug-in or engine
// installation is needed to fly. WebView2 is optional for the new hangar.
#include "Deck.h"
#include <array>
#include <fstream>
#include <cstdio>
#include <string_view>
#include <dwmapi.h>
#include <hidusage.h>
#include <shellscalingapi.h>

namespace {
struct Sound {
    struct Block {WAVEHDR header{};std::array<int16_t,FlightAudio::framesPerTick*2> samples{};};
    HWAVEOUT device=nullptr;
    std::array<Block,10> ring{};
    unsigned pos=0;
    bool start(){
        WAVEFORMATEX format{WAVE_FORMAT_PCM,2,FlightAudio::sampleRate,FlightAudio::sampleRate*4,4,16,0};
        if(waveOutOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){device=nullptr;return false;}
        for(auto& b:ring){
            b.header.lpData=reinterpret_cast<char*>(b.samples.data());
            b.header.dwBufferLength=DWORD(b.samples.size()*sizeof(int16_t));
            if(waveOutPrepareHeader(device,&b.header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR)return false;
        }
        return true;
    }
    void push(const int16_t* data,size_t count){
        if(!device||!count)return;
        auto& b=ring[pos];
        if((b.header.dwFlags&WHDR_INQUEUE)||count>b.samples.size())return;
        memcpy(b.samples.data(),data,count*sizeof(int16_t));
        b.header.dwBufferLength=DWORD(count*2);
        if(waveOutWrite(device,&b.header,sizeof(WAVEHDR))==MMSYSERR_NOERROR)pos=(pos+1)%ring.size();
    }
    void flush(){if(device)waveOutReset(device);pos=0;}
    ~Sound(){
        if(!device)return;flush();
        for(auto& b:ring)if(b.header.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(device,&b.header,sizeof(WAVEHDR));
        waveOutClose(device);
    }
};
static fs::path diagnostics;
static void logLine(const string& s){
    if(diagnostics.empty())return;
    std::ofstream out(diagnostics,std::ios::app|std::ios::binary);
    if(out)out<<s<<"\r\n";
}
static void failure(const string& msg){
    logLine("ERROR "+msg);
    auto m=wide(msg+"\n\n如需反馈，请附上本机 Native-0216 目录下的启动记录 startup.log。");
    MessageBoxW(mainWindow,m.c_str(),L"掠空  /  无法继续试飞",MB_OK|MB_ICONERROR);
}
struct Live {
    Preview video;
    Host host;
    Sound sound;
    air_packs::Task installer;
    std::unique_ptr<FlightDeck> deck;
    double stamp=0,findPad=0;
    int surfaceMode=-1,pad=-1;
    std::weak_ptr<const MapLayout> lastMap;
    bool focused=true,captured=false,rawMouse=false,inDialog=false,displayed=false;
    bool fullscreen=false,offlineShop=false,closeNow=false,shutting=false;
    DWORD normalStyle=0;
    WINDOWPLACEMENT previous{sizeof(WINDOWPLACEMENT)};
    std::vector<fs::path> dropped;
    Live():host(video.game,video.pilot,video.c,video.viewer){}
    void init(const fs::path& path,const fs::path& home,bool nativeOnly){
        video.folder=path;video.content=path/"Content";video.mapHome=home;
        logLine("D3D11 / shaders / models");
        video.init();
        logLine("resources OK");
        auto& p=video.pilot;
        check(p.load(video.content/"Flight",home/"settings.cfg"),"无法读取控制配置。");
        p.languageMenu=air_copy::book.load(path/"Deck"/"zh-cat.json");
        air_copy::book.selected=p.catChinese;
        video.viewer.update(video.c,video.game,video.content);
        bool lost=false;
        try{
            host.MapSlot=air_packs::doc::selected(home);
            host.PersonalMap=air_packs::doc::choose(home,host.MapSlot,false);
            if(host.PersonalMap){
                int base=air_packs::deploymentBase(host.PersonalMap->geometryKey);
                if(base&&!air_packs::ready(home,base))throw std::runtime_error("部署缺少地图。");
            }
        }catch(...){host.MapSlot=0;host.PersonalMap.reset();lost=true;}
        auto preset=[home](int i){
            return [home,i,cache=std::weak_ptr<const MapLayout>{}]()mutable->MapLayoutPtr{
                try{
                    auto selected=cache.lock();
                    if(!selected){selected=air_packs::doc::choose(home,i,false);cache=selected;}
                    return selected;
                }catch(...){return {};}
            };
        };
        host.IcelandDrop=preset(1);host.SpaceField=preset(2);
        host.begin(home);
        air_packs::refresh(host);
        if(!host.Installed[1])p.opt.training.iceland=false;
        if(!host.Installed[2])p.opt.spaceSwarm=false;
        if(lost)host.Toast("已临时使用霜湾群岛，旧部署仍保留在本机。");
        air_livery::load(video,home);
        if(sound.start()){
            host.audio=[this](const int16_t* s,size_t n){sound.push(s,n);};
            host.flush=[this]{sound.flush();};
            logLine("PCM 48000 Hz stereo");
        }else host.Toast("未检测到可用音频输出，已静音。");
        RAWINPUTDEVICE mouse{HID_USAGE_PAGE_GENERIC,HID_USAGE_GENERIC_MOUSE,0,mainWindow};
        rawMouse=RegisterRawInputDevices(&mouse,1,sizeof(mouse))!=FALSE;
        logLine(rawMouse?"Raw Input":"Relative cursor fallback");
        deck=std::make_unique<FlightDeck>(host,video,installer);
        if(!nativeOnly){try{deck->attach();}catch(...){deck->failed=true;}}
        else deck->failed=true;
        DragAcceptFiles(mainWindow,TRUE);
    }
    void controller(){
        if(!focused||host.Page!=Page::Fly||secondsNow()<findPad)return;
        XINPUT_STATE state{};
        if(pad>=0&&XInputGetState(DWORD(pad),&state)!=ERROR_SUCCESS){
            pad=-1;host.Input.connected=false;host.Pilot.detachPad();
        }
        if(pad<0){
            for(int n=0;n<4;++n)if(XInputGetState(n,&state)==ERROR_SUCCESS){pad=n;break;}
            if(pad<0){findPad=secondsNow()+.7;return;}
        }
        auto& g=state.Gamepad;auto& in=host.Input;
        in.padDevice(pad+1);
        auto axis=[](SHORT n){return n<0?n/32768.:n/32767.;};
        in.lx=axis(g.sThumbLX);in.ly=axis(g.sThumbLY);in.rx=axis(g.sThumbRX);in.ry=axis(g.sThumbRY);
        in.lt=g.bLeftTrigger/255.;in.rt=g.bRightTrigger/255.;
        in.padPressed|=g.wButtons&~in.pad;in.pad=g.wButtons;
    }
    void toggleFull(){
        if(!fullscreen){
            normalStyle=GetWindowLongW(mainWindow,GWL_STYLE);GetWindowPlacement(mainWindow,&previous);
            MONITORINFO mi{sizeof(MONITORINFO)};
            if(!GetMonitorInfoW(MonitorFromWindow(mainWindow,MONITOR_DEFAULTTONEAREST),&mi))return;
            auto a=mi.rcMonitor;SetWindowLongW(mainWindow,GWL_STYLE,LONG(normalStyle&~WS_OVERLAPPEDWINDOW));
            SetWindowPos(mainWindow,HWND_TOP,a.left,a.top,a.right-a.left,a.bottom-a.top,SWP_FRAMECHANGED|SWP_NOOWNERZORDER);
        }else{
            SetWindowLongW(mainWindow,GWL_STYLE,normalStyle);SetWindowPlacement(mainWindow,&previous);
            SetWindowPos(mainWindow,nullptr,0,0,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOMOVE|SWP_FRAMECHANGED);
        }
        fullscreen=!fullscreen;
    }
    void centerCursor(){
        RECT r{};GetClientRect(mainWindow,&r);
        POINT p{r.right/2,r.bottom/2};ClientToScreen(mainWindow,&p);SetCursorPos(p.x,p.y);
    }
    void grab(bool on){
        if(on==captured)return;
        captured=on;
        if(on){
            RECT r{};GetClientRect(mainWindow,&r);MapWindowPoints(mainWindow,nullptr,reinterpret_cast<POINT*>(&r),2);
            ClipCursor(&r);SetCursor(nullptr);centerCursor();
        }else{ClipCursor(nullptr);SetCursor(LoadCursorW(nullptr,IDC_ARROW));}
    }
    void unfocus(){
        grab(false);host.Input={};host.Pilot.detachPad();host.Showroom.held=false;sound.flush();stamp=0;
    }
    ~Live(){grab(false);}
    void cursor(LPARAM l){
        if(captured||!video.w)return;
        RECT r{};GetClientRect(mainWindow,&r);
        host.Input.pointerX=MulDiv(GET_X_LPARAM(l),video.w,std::max<LONG>(r.right,1));
        host.Input.pointerY=MulDiv(GET_Y_LPARAM(l),video.h,std::max<LONG>(r.bottom,1));
    }
    void readRaw(LPARAM l){
        RAWINPUT input{};UINT n=sizeof(input);
        if(!captured||!rawMouse||!focused||GetRawInputData(HRAWINPUT(l),RID_INPUT,&input,&n,sizeof(RAWINPUTHEADER))!=n)return;
        if(input.header.dwType!=RIM_TYPEMOUSE||(input.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE))return;
        auto x=input.data.mouse.lLastX,y=input.data.mouse.lLastY;
        if(x||y)host.Input.move(x,y,secondsNow());
    }
    void mouseFallback(){
        if(!captured||rawMouse)return;
        POINT p{};RECT r{};GetClientRect(mainWindow,&r);GetCursorPos(&p);ScreenToClient(mainWindow,&p);
        int dx=p.x-r.right/2,dy=p.y-r.bottom/2;
        if(dx||dy){host.Input.move(dx,dy,secondsNow());centerCursor();}
    }
    void switchMap(){
        int index=std::exchange(host.RequestPreset,-1);
        if(host.Page!=Page::Hangar||host.Pilot.opt.course!=2)return;
        try{
            auto m=air_packs::doc::choose(host.Home,index);
            host.PersonalMap=std::move(m);host.MapSlot=index;air_packs::refresh(host);
            host.Showroom.held=false;host.Input={};host.SelectionAt=host.UISeconds;
            host.MessageUntil=0;
        }catch(const std::exception& e){host.Toast(e.what());}
        stamp=0.;
    }
    void world(){
        auto& game=video.game;
        auto layout=game.terrain.personal();
        const int variant=game.opt.quality+game.terrain.variant()*8+(game.terrain.imported()&&game.opt.highMaps?4:0);
        if(surfaceMode==variant&&lastMap.lock()==layout)return;
        auto sky=std::move(video.world.back());
        video.buffers.clear();video.world.clear();video.fine={};video.userTextures.clear();video.personalSun.Reset();
        video.world=game.terrain.build(game.opt.quality);video.world.push_back(std::move(sky));
        video.syncMap();surfaceMode=variant;lastMap=layout;stamp=0.;
    }
    void paint(bool visible){
        auto& target=video.hud;
        host.Hot.clear();target.begin();
        if(!visible){
            air_copy::book.selected=(host.Page==Page::Settings?host.Draft:host.Pilot).catChinese;
            inspection::air_ui::Paint brush(host,&target);
            if(host.Page==Page::Fly)brush.Flight();else brush.Overlay();
            if(host.MessageUntil>host.UISeconds){
                const double top=host.Eye.pilot?brush.Y-273.:brush.H-323.;
                brush.Box(brush.X-242,top,484,49,inspection::air_ui::Dim(inspection::air_ui::Dark,.86));
                brush.Center(host.Message,brush.X,top+12,19,inspection::air_ui::White,true);
            }
            if(installer.busy())air_packs::drawProgress(brush,installer.progress(),inspection::air_ui::Ink);
        }
        target.finish();
    }
    void startMaps(std::vector<fs::path> files){
        if(files.empty()||host.Page!=Page::Hangar||installer.busy()||files.size()>8)return;
        if(files.size()==1&&_wcsicmp(files[0].extension().c_str(),L".flight")==0){
            host.LoadFilm(files[0],false,true);return;
        }
        if(MessageBoxW(mainWindow,wide(string(air_workshop::notice)+"\n\n"+air_workshop::presetNotice+
           "\n\n是否确认来源和使用条件，继续安装本地地图？").c_str(),L"地图导入",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
        installer.launch(host.Home,files,air_packs::doc::read,
           host.Pilot.opt.course==Training::delivery?1:host.Pilot.opt.course==Arcade::swarm?2:0);
    }
    void requests();
    void step(int w,int h){
        const double now=secondsNow(),elapsed=stamp?std::clamp(now-stamp,0.,.18):1./60.;
        stamp=now;
        if(installer.busy()){
            host.Input={};stamp=0.;
            if(installer.complete()){
                auto batch=installer.finish();
                air_packs::activate(host,batch);
                if(!batch.error.empty())alertBox(batch.error);
            }
        }else{
            mouseFallback();controller();
            host.frame(now,elapsed,w,h);
            if(host.RequestPreset>=0)switchMap();
        }
        auto before=host.Page;
        auto visible=deck->tick();
        if(std::exchange(deck->wantsFull,false)){toggleFull();stamp=0.;return;}
        if(host.Quit)return;
        if(host.Page!=before){
            host.Eye=host.CurrentView();
            if(host.Preview())host.Eye=air::hangar::preview(host.Eye,host.Game.opt.aircraft,double(w)/h,host.UISeconds,
                host.Showroom,host.Pilot.opt.course>=5);
        }
        if(visible!=displayed){logLine(visible?"WebView2 deck":"Native drawing");displayed=visible;}
        video.deckFrame.shown=visible;video.deckFrame.scale=host.Showroom.scale;
        grab(focused&&host.Page==Page::Fly&&!IsIconic(mainWindow));
        world();video.size(w,h);
        if(host.Page==Page::Fly){
            video.viewer.update(video.c,video.game,video.content);video.observe();
        }else video.resetOptic();
        paint(visible);video.draw(host.Preview(),host.Fraction,host.Pilot.opt.vsync,host.Page==Page::Fly);
        requests();
    }
};
static Live* active=nullptr;
static void openNativeCatalog(){
    auto note=wide(string(air_workshop::notice)+"\n\n"+air_workshop::presetNotice+
        "\n\n完整机库需要 Microsoft Edge WebView2 运行时。可以先去 GitHub 下载地图 ZIP，回机库按 I 本地导入。\n\n现在打开地图下载页吗？");
    if(MessageBoxW(mainWindow,note.c_str(),L"掠空工坊",MB_YESNO|MB_DEFBUTTON2)==IDYES)
        ShellExecuteW(mainWindow,L"open",L"https://github.com/Ts1ngyun/Airshift/releases/tag/workshop-0.2.15",nullptr,nullptr,SW_SHOWNORMAL);
}
void Live::requests(){
    if(!host.RequestFilm&&!host.RequestZip&&!host.RequestLivery&&!host.RequestMap&&!offlineShop&&dropped.empty())return;
    inDialog=true;unfocus();
    try{
        if(host.RequestFilm){
            host.RequestFilm=false;
            auto files=pickFiles(L"掠空回放\0*.flight\0");
            if(!files.empty())host.LoadFilm(files.front(),false,true);
        }
        if(std::exchange(offlineShop,false))openNativeCatalog();
        if(host.RequestZip){
            host.RequestZip=false;
            if(deck->showing)deck->selectFiles=true;
            else startMaps(pickFiles(L"掠空地图\0*.zip\0",true));
        }
        if(!dropped.empty()){
            auto files=std::exchange(dropped,{});
            if(deck->showing)deck->acceptFiles(std::move(files));
            else startMaps(std::move(files));
        }
        if(host.RequestLivery||host.RequestMap){
            const bool skin=host.RequestLivery;host.RequestLivery=host.RequestMap=false;
            if(deck->showing)deck->emit({{"studioOpen",skin?"paint":"map"}});
            else alertBox("涂装和地图编辑需要 Microsoft Edge WebView2 运行时。可以继续使用原生训练与本地地图。");
        }
    }catch(const std::exception& e){alertBox(e.what());}
    inDialog=false;stamp=0;host.Input={};deck->focus();
}
static int vkFromMessage(WPARAM wp,LPARAM lp){
    const int key=int(wp);bool ext=(lp&0x01000000)!=0;
    if(key==VK_SHIFT)return MapVirtualKeyW((lp>>16)&255,MAPVK_VSC_TO_VK_EX);
    if(key==VK_CONTROL)return ext?VK_RCONTROL:VK_LCONTROL;
    if(key==VK_MENU)return ext?VK_RMENU:VK_LMENU;
    return key;
}
static LRESULT CALLBACK messages(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
    try{
        if(msg==WM_GETMINMAXINFO){
            auto* mm=reinterpret_cast<MINMAXINFO*>(lp);
            mm->ptMinTrackSize={960,600};return 0;
        }
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_DPICHANGED){
            auto& rect=*reinterpret_cast<RECT*>(lp);
            SetWindowPos(wnd,nullptr,rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top,
                SWP_NOACTIVATE|SWP_NOZORDER);return 0;
        }
        if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
        if(msg==WM_PAINT){
            PAINTSTRUCT p{};BeginPaint(wnd,&p);
            if(!active)FillRect(p.hdc,&p.rcPaint,HBRUSH(GetStockObject(BLACK_BRUSH)));
            EndPaint(wnd,&p);return 0;
        }
        if(msg==WM_CLOSE){if(active)active->closeNow=true;else PostQuitMessage(0);return 0;}
        if(!active)return DefWindowProcW(wnd,msg,wp,lp);
        auto& g=*active;auto& input=g.host.Input;
        switch(msg){
            case WM_SIZE:case WM_MOVE:
                g.grab(false);
                if(g.deck){
                    if(msg==WM_SIZE)g.deck->setBounds();
                    else if(g.deck->controller)g.deck->controller->NotifyParentWindowPositionChanged();
                }
                return 0;
            case WM_ENTERSIZEMOVE:g.unfocus();return 0;
            case WM_EXITSIZEMOVE:g.stamp=0;return 0;
            case WM_ACTIVATEAPP:
                g.focused=wp!=0;
                if(!g.focused)g.unfocus();
                else if(g.deck)g.deck->focus();
                return 0;
            case WM_SETCURSOR:if(g.captured&&LOWORD(lp)==HTCLIENT){SetCursor(nullptr);return TRUE;}break;
            case WM_SYSCOMMAND:if((wp&0xfff0)==SC_KEYMENU)return 0;break;
            case WM_DROPFILES:{
                auto drop=HDROP(wp);UINT n=DragQueryFileW(drop,0xffffffff,nullptr,0);
                if(n&&n<=8&&g.host.Page==Page::Hangar&&(!g.deck||!g.deck->studio.active())){
                    g.dropped.clear();
                    for(UINT i=0;i<n;i++){
                        wstring s(DragQueryFileW(drop,i,nullptr,0)+1,0);
                        auto read=DragQueryFileW(drop,i,s.data(),UINT(s.size()));
                        if(read){s.resize(read);g.dropped.emplace_back(s);}
                    }
                }
                DragFinish(drop);return 0;
            }
            case WM_INPUT:g.readRaw(lp);return DefWindowProcW(wnd,msg,wp,lp);
        }
        if(!g.focused||g.inDialog||g.installer.busy())return DefWindowProcW(wnd,msg,wp,lp);
        if(msg==WM_SYSKEYDOWN&&wp==VK_F4)return DefWindowProcW(wnd,msg,wp,lp);
        if(g.deck&&g.deck->showing)return DefWindowProcW(wnd,msg,wp,lp);
        switch(msg){
            case WM_SYSKEYDOWN:case WM_KEYDOWN:case WM_KEYUP:case WM_SYSKEYUP:{
                bool down=msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN;
                if(down&&(lp&0x40000000))return 0;
                int vk=vkFromMessage(wp,lp);
                if(g.host.Page==Page::Hangar&&vk=='G'){if(down)g.offlineShop=true;return 0;}
                if(down&&msg==WM_SYSKEYDOWN&&wp==VK_RETURN){g.toggleFull();return 0;}
                if(vk>0&&vk<256)input.key(vk,down,secondsNow());return 0;
            }
            case WM_MOUSEMOVE:g.cursor(lp);return 0;
            case WM_MOUSEWHEEL:input.wheel+=GET_WHEEL_DELTA_WPARAM(wp)>0?1:-1;return 0;
            case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_RBUTTONDOWN:case WM_RBUTTONUP:
            case WM_MBUTTONDOWN:case WM_MBUTTONUP:case WM_XBUTTONDOWN:case WM_XBUTTONUP:{
                bool down=msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN||msg==WM_MBUTTONDOWN||msg==WM_XBUTTONDOWN;
                int code=(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP)?1:(msg==WM_RBUTTONDOWN||msg==WM_RBUTTONUP)?2:
                    (msg==WM_MBUTTONDOWN||msg==WM_MBUTTONUP)?4:(GET_XBUTTON_WPARAM(wp)==XBUTTON1?5:6);
                if(down)SetCapture(wnd);
                else if(!(GET_KEYSTATE_WPARAM(wp)&(MK_LBUTTON|MK_RBUTTON|MK_MBUTTON|MK_XBUTTON1|MK_XBUTTON2))&&GetCapture()==wnd)
                    ReleaseCapture();
                g.cursor(lp);input.key(code,down,secondsNow());return TRUE;
            }
        }
    }catch(...){if(active)active->grab(false);PostQuitMessage(2);return 0;}
    return DefWindowProcW(wnd,msg,wp,lp);
}
static int loop(Live& game){
    MSG event{};double frameAt=0.;bool first=true;
    struct Activate {
        explicit Activate(Live& g){active=&g;}
        ~Activate(){active=nullptr;}
    } activate(game);
    while(!game.host.Quit){
        unsigned count=0;
        while(count++<1024&&PeekMessageW(&event,nullptr,0,0,PM_REMOVE)){
            if(event.message==WM_QUIT)return int(event.wParam);
            if(event.hwnd==mainWindow&&event.message==WM_SYSKEYDOWN&&event.wParam==VK_RETURN&&!game.inDialog&&!game.deck->editor.draft){
                if(!(event.lParam&0x40000000))game.toggleFull();continue;
            }
            TranslateMessage(&event);DispatchMessageW(&event);
        }
        if(std::exchange(game.closeNow,false)){
            game.unfocus();
            if(game.deck->studio.busy())continue;
            if(game.deck->showing&&game.deck->studio.active()){
                game.deck->emit({{"exitStudio",true}});continue;
            }
            if(game.deck->market.busy()||game.installer.busy()){
                game.deck->market.requestStop();game.host.Toast("正在等待文件操作完成，请稍后再关闭。");continue;
            }
            if(game.deck->showing&&game.deck->editor.draft&&game.deck->editor.dirty){
                game.deck->emit({{"exitDraft",true}});continue;
            }
            if(game.host.Page!=Page::Notice)game.host.Exit();
            break;
        }
        RECT rect{};GetClientRect(mainWindow,&rect);
        if(!first&&(!game.focused||IsIconic(mainWindow)||rect.right<80||rect.bottom<60)){
            game.stamp=0;frameAt=0;
            MsgWaitForMultipleObjectsEx(0,nullptr,100,QS_ALLINPUT,MWMO_INPUTAVAILABLE);continue;
        }
        double now=secondsNow();
        if(now<frameAt-.001){
            MsgWaitForMultipleObjectsEx(0,nullptr,DWORD((frameAt-now)*1000.),QS_ALLINPUT,MWMO_INPUTAVAILABLE);continue;
        }
        const auto& p=game.host.Pilot.opt;
        const int fps=game.host.Page==Page::Fly?p.limit:60;
        frameAt=fps>0?now+1./fps:now;
        double upper=p.quality==0?1600.:p.quality==1?2560.:3840.;
        const double scale=std::min(1.,upper/std::max(1L,std::max(rect.right,rect.bottom)));
        game.step(std::max(1,int(std::round(scale*rect.right))),std::max(1,int(std::round(scale*rect.bottom))));
        if(first){logLine("first frame submitted");first=false;}
    }
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR cmd,int show){
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_APPLICATION_DIR);
    // PerMonitorV2 and UTF-8 are declared in the embedded application manifest.
    auto init=OleInitialize(nullptr);
    if(FAILED(init)){alertBox("无法初始化 Windows 桌面组件。");return 1;}
    struct Cleanup {~Cleanup(){wic.Reset();OleUninitialize();}} cleanup;
    int rc=1;
    try{
        auto dir=modulePath().parent_path();
        const auto home=knownFolder(FOLDERID_LocalAppData)/"Airshift"/"Native-0216";
        fs::create_directories(home);
        check(air_packs::plain(home,true),"存档文件夹不可用。");
        HANDLE lock=CreateFileW((home/"instance.lock").c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
        check(lock!=INVALID_HANDLE_VALUE,"请先关闭正在运行的掠空，然后重试。");
        struct Lock {HANDLE h;~Lock(){CloseHandle(h);}} single{lock};
        diagnostics=home/"startup.log";
        std::ofstream(diagnostics,std::ios::binary)<<"AIRSHIFT 0.2.16 Windows x64 / Ts1ngyun\r\n";
        INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES|ICC_PROGRESS_CLASS};
        InitCommonControlsEx(&controls);startImages();
        WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=messages;wc.hInstance=instance;
        wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.lpszClassName=L"AirshiftNative0216";
        check(RegisterClassExW(&wc)!=0,"无法创建游戏窗口。");
        RECT space{};SystemParametersInfoW(SPI_GETWORKAREA,0,&space,0);
        int w=std::min(1600L,space.right-space.left-64),h=std::min(950L,space.bottom-space.top-64);
        w=std::max(960,std::min(w,int(h*1.76)));h=std::max(600,std::min(h,int(w*.62)));
        mainWindow=CreateWindowExW(0,wc.lpszClassName,L"掠空   AIRSHIFT    /    0.2.16    ·    Windows 试飞版",
            WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,(space.left+space.right-w)/2,(space.top+space.bottom-h)/2,w,h,
            nullptr,nullptr,instance,nullptr);
        check(mainWindow!=nullptr,"无法创建窗口");
        ShowWindow(mainWindow,show==SW_SHOWMINIMIZED?SW_SHOWNORMAL:show);UpdateWindow(mainWindow);
        auto player=std::make_unique<Live>();
        player->init(dir,home,wstring(cmd)==L"--native-menu");
        player->focused=GetForegroundWindow()==mainWindow;
        rc=loop(*player);
        logLine("normal exit");
    }catch(const std::exception& e){failure(e.what());}
    catch(...){failure("启动或运行过程中发生异常。");}
    if(mainWindow)DestroyWindow(mainWindow);
    return rc;
}
