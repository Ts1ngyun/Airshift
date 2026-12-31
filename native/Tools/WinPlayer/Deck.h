// AIRSHIFT native Windows hangar. Serves only the bundled local interface.
// No remote WebView navigation, file paths, scripts or command strings enter
// the message bridge. Pickers run in the main loop, outside COM callbacks.
#pragma once
#include "Paint.h"
#include "Dialogs.h"
#include "WinMarket.inl"
#include "Studio.h"
#include <WebView2.h>
#include "DeckIds.inl"
#include <atomic>
#include <deque>
#include <functional>
using Json=air_deck::Json;
template<class I,class A,class B> class Reply final:public I {
    std::atomic<ULONG> refs{1};
    std::function<void(A,B)> action;
public:
    explicit Reply(std::function<void(A,B)> f):action(std::move(f)){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out)return E_POINTER;*out=nullptr;
        if(id!=IID_IUnknown&&id!=deckID<I>())return E_NOINTERFACE;
        *out=static_cast<I*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override{auto n=--refs;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE Invoke(A a,B b) override{
        try{action(a,b);return S_OK;}catch(...){return E_FAIL;}
    }
};
struct FlightDeck {
    Host& r;Preview& video;air_packs::Task& installer;fs::path folder;
    air_deck::Editor editor;
    air_deck::Market market;
    air_studio::Studio studio;
    bool ready=false,showing=false,modal=false,online=false,awaitMap=false,failed=false;
    bool selectFiles=false,refresh=false,wantsFull=false;
    double attached=0,sentAt=0,shownToast=0;
    std::optional<air_deck::Job> output;
    std::vector<fs::path> pending;
    std::deque<Json> commands;
    Com<ICoreWebView2Controller> controller;
    Com<ICoreWebView2> web;
    std::shared_ptr<int> life=std::make_shared<int>(1);
    static constexpr auto home=L"https://airshift.invalid/index.html";
    FlightDeck(Host& h,Preview& v,air_packs::Task& t):r(h),video(v),installer(t),folder(v.folder){}
    ~FlightDeck(){life.reset();market.requestStop();if(controller)controller->Close();}
    template<typename I,typename A,typename B,typename F>
    Com<I> reply(F f){
        std::weak_ptr<int> weak=life;
        Com<I> result;
        result.Attach(new Reply<I,A,B>([weak,f,this](A a,B b){
            if(weak.expired()||failed)return;
            try{f(a,b);}catch(...){failed=true;}
        }));
        return result;
    }
    void setBounds(){
        if(!controller)return;
        RECT area{};GetClientRect(mainWindow,&area);
        if(area.right>0&&area.bottom>0)controller->put_Bounds(area);
    }
    void attach(){
        attached=secondsNow();
        auto dll=folder/"WebView2Loader.dll";
        if(!air_packs::plain(dll)||air_packs::fingerprint(dll)!=webLoaderSHA){failed=true;return;}
        HMODULE loader=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!loader){failed=true;return;}
        auto create=reinterpret_cast<decltype(&CreateCoreWebView2EnvironmentWithOptions)>(
            GetProcAddress(loader,"CreateCoreWebView2EnvironmentWithOptions"));
        if(!create){failed=true;return;}
        auto cb=reply<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,HRESULT,ICoreWebView2Environment*>(
            [this](HRESULT ok,ICoreWebView2Environment* env){
                if(FAILED(ok)||!env){failed=true;return;}
                auto next=reply<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,HRESULT,ICoreWebView2Controller*>(
                    [this](HRESULT ok,ICoreWebView2Controller* created){
                        if(FAILED(ok)||!created){failed=true;return;}
                        configure(created);
                    });
                dx(env->CreateCoreWebView2Controller(mainWindow,next.Get()),"WebView2 控制器");
            });
        auto profile=r.Home/"WebView2";
        if(FAILED(create(nullptr,profile.c_str(),nullptr,cb.Get())))failed=true;
    }
    void configure(ICoreWebView2Controller* created){
        controller=created;controller->put_IsVisible(FALSE);setBounds();
        dx(controller->get_CoreWebView2(&web),"读取机库控件");
        Com<ICoreWebView2Controller2> transparent;
        dx(controller->QueryInterface(deckID<ICoreWebView2Controller2>(),reinterpret_cast<void**>(transparent.GetAddressOf())),"透明机库");
        dx(transparent->put_DefaultBackgroundColor(COREWEBVIEW2_COLOR{0,0,0,0}),"透明背景");
        Com<ICoreWebView2Settings> settings;dx(web->get_Settings(&settings),"机库设置");
        settings->put_IsScriptEnabled(TRUE);settings->put_IsWebMessageEnabled(TRUE);
        settings->put_AreDefaultContextMenusEnabled(FALSE);settings->put_AreDevToolsEnabled(FALSE);
        settings->put_IsStatusBarEnabled(FALSE);settings->put_IsZoomControlEnabled(FALSE);
        settings->put_AreHostObjectsAllowed(FALSE);settings->put_AreDefaultScriptDialogsEnabled(FALSE);
        Com<ICoreWebView2Settings3> extra;
        if(SUCCEEDED(settings->QueryInterface(deckID<ICoreWebView2Settings3>(),reinterpret_cast<void**>(extra.GetAddressOf()))))
            extra->put_AreBrowserAcceleratorKeysEnabled(FALSE);
        Com<ICoreWebView2_3> local;
        dx(web->QueryInterface(deckID<ICoreWebView2_3>(),reinterpret_cast<void**>(local.GetAddressOf())),"机库需要新版 WebView2");
        dx(local->SetVirtualHostNameToFolderMapping(L"airshift.invalid",(folder/"Deck").c_str(),
            COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY),"本地机库资源");
        EventRegistrationToken token{};
        auto nav=reply<ICoreWebView2NavigationStartingEventHandler,ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs*>(
            [](auto*,auto* arg){
                LPWSTR raw=nullptr;bool ok=SUCCEEDED(arg->get_Uri(&raw))&&raw&&wcscmp(raw,home)==0;CoTaskMemFree(raw);
                arg->put_Cancel(!ok);
            });
        dx(web->add_NavigationStarting(nav.Get(),&token),"机库页面边界");
        auto pop=reply<ICoreWebView2NewWindowRequestedEventHandler,ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs*>(
            [](auto*,auto* a){a->put_Handled(TRUE);});
        dx(web->add_NewWindowRequested(pop.Get(),&token),"机库弹窗限制");
        auto down=reply<ICoreWebView2ProcessFailedEventHandler,ICoreWebView2*,ICoreWebView2ProcessFailedEventArgs*>(
            [this](auto*,auto*){failed=true;});
        dx(web->add_ProcessFailed(down.Get(),&token),"机库恢复");
        auto msg=reply<ICoreWebView2WebMessageReceivedEventHandler,ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs*>(
            [this](auto* sender,auto* args){
                if(sender!=web.Get()||commands.size()>=256)return;
                LPWSTR src=nullptr;
                bool ok=SUCCEEDED(args->get_Source(&src))&&src&&wcscmp(src,home)==0;
                CoTaskMemFree(src);if(!ok)return;
                LPWSTR raw=nullptr;
                if(FAILED(args->TryGetWebMessageAsString(&raw))||!raw)return;
                std::wstring_view payload(raw);
                const bool admissible=payload.size()<8500||(payload.size()<1024*1024+2048&&commands.size()<4);
                string msg=admissible?narrow(payload):string();CoTaskMemFree(raw);
                try{
                    auto a=Json::parse(msg,[](int depth,auto,auto&){
                        air_packs::require(depth<14,"机库消息嵌套过深。");return true;
                    });
                    if(a.is_object()&&a.contains("id")&&a.at("id").is_number_unsigned()&&a.at("body").is_object()&&
                       (msg.size()<32768||a.at("body").value("action","")=="studio"))
                        commands.push_back(std::move(a));
                }catch(...){}
            });
        dx(web->add_WebMessageReceived(msg.Get(),&token),"机库通信");
        dx(web->Navigate(home),"打开本机机库");
    }
    void post(const Json& packet){
        if(!web||failed)return;
        auto msg=wide(packet.dump(-1,' ',false,Json::error_handler_t::replace));
        if(FAILED(web->PostWebMessageAsJson(msg.c_str())))failed=true;
    }
    void emit(const Json& packet){if(ready)post({{"event",packet}});}
    void focus(){
        if(controller&&showing)controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    }
    void askFiles(){selectFiles=true;}
    void askOutput(const air_deck::Job& job){output=job;}
    void contact(const Json& a){
        using namespace air_deck;
        string link=shop::contact;
        auto& b=market.current;
        if(yes(a,"submit")){
            require(b.valid(),"请先准备投稿。");
            string body=(b.live?b.link():"请填写 GitHub Release 链接。")+"\n\nSHA-256 "+text(b.entry,"sha256")+
                "\n\n"+text(b.entry,"license")+"\n\n请说明你有权发布并授权工坊收录。";
            link+="/new?title="+urlComponent("[工坊投稿] "+text(b.entry,"id"))+"&body="+urlComponent(body);
        }else if(yes(a,"upload")){
            require(b.valid(),"请先准备投稿。");
            auto repo=publishing::repository(text(b.entry,"author"),text(a,"repository",81));
            link="https://github.com/"+repo+"/releases/new?tag="+urlComponent(text(b.entry,"tag"))+
                "&title="+urlComponent(text(b.entry,"title")+" "+text(b.entry,"version"))+
                "&body="+urlComponent(text(b.entry,"license")+" · SHA-256 "+text(b.entry,"sha256"));
        }else if(yes(a,"releases")){
            require(b.valid()&&!b.repo.empty(),"请先上传草稿。");link="https://github.com/"+b.repo+"/releases";
        }
        require(INT_PTR(ShellExecuteW(mainWindow,L"open",wide(link).c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32,
                "无法打开 GitHub。");
    }
    Json command(const Json& a){
        using namespace air_deck;
        const auto verb=text(a,"action",32);
        if(verb=="fullscreen"){
            if(ready&&showing&&!modal&&!editor.draft)wantsFull=true;
            return {{"ok",true}};
        }
        if(verb=="studio"){
            require(ready&&showing&&!modal&&r.Page==Page::Hangar&&!market.busy()&&!installer.busy()&&
                    !editor.draft&&!awaitMap,"机库忙，请稍后再试。");
            struct ModalGuard {
                FlightDeck& owner;
                explicit ModalGuard(FlightDeck& d):owner(d){owner.modal=true;}
                ~ModalGuard(){owner.modal=false;}
            } guard(*this);
            auto value=studio.run(r,video,a);
            if(value.is_null())return nullptr;
            if(value.value("closed",false))return {{"studio",std::move(value)},{"state",snapshot(r)},{"afterSheet",true}};
            return {{"studio",std::move(value)}};
        }
        require(!studio.active()||verb=="layout"||verb=="state","请先退出编辑器。");
#include "WinBridge.inl"
    void applyMarket(){
        using namespace air_deck;
#include "WinMarketApply.inl"
    void acceptFiles(std::vector<fs::path> files){
        if(studio.active()||files.empty()||files.size()>8||market.busy()||editor.draft||r.Page!=Page::Hangar)return;
        if(files.size()==1&&_wcsicmp(files.front().extension().c_str(),L".flight")==0){
            r.LoadFilm(files.front(),false,true);return;
        }
        Json names=Json::array();
        for(auto& file:files){
            auto ext=file.extension().wstring();for(auto& c:ext)c=wchar_t(towlower(c));
            if(ext!=L".zip"&&ext!=L".airmap"&&ext!=L".airpaint")throw std::runtime_error("仅可导入地图、涂装或回放。");
            names.push_back(pathText(file.filename()));
        }
        pending=std::move(files);emit({{"files",names}});
    }
    void pickers(){
        if(!showing||market.busy()||(!selectFiles&&!output))return;
        modal=true;
        try{
            if(std::exchange(selectFiles,false))acceptFiles(workshopFiles());
            else if(output){
                auto job=std::move(*output);output.reset();
                bool skin=job.id.starts_with("vehicle-")||job.id.starts_with("paint-");
                string ext=job.action=="plan"?"json":skin?"airpaint":"airmap";
                job.destination=job.action=="submit"?outputDirectory():newFile("Airshift-"+job.id+"."+ext,ext);
                if(!job.destination.empty()){
                    market.start(r.Home,folder/"WorkshopCatalog.json",job);emit({{"job",market.status()}});
                }
            }
        }catch(const std::exception& e){emit({{"error",e.what()}});}
        modal=false;focus();
    }
    bool tick(){
        if(market.ready())applyMarket();
        if(studio.finished()){
            try{auto result=studio.finish(r);post({{"id",studio.query},{"result",{{"studio",std::move(result)}}}});}
            catch(const std::exception& e){post({{"id",studio.query},{"error",e.what()}});}
        }
        if(!ready&&!failed&&attached&&secondsNow()-attached>20.)failed=true;
        if(failed&&attached){
            attached=0;ready=false;
            if(controller)controller->Close();
            controller.Reset();web.Reset();commands.clear();
            r.Toast("已使用原生菜单。新版机库需要 Microsoft Edge WebView2 运行时。");
        }
        while(!commands.empty()){
            auto req=std::move(commands.front());commands.pop_front();
            try{
                auto result=command(req.at("body"));
                if(result.is_null()&&studio.busy())studio.query=req.at("id");
                else post({{"id",req.at("id")},{"result",std::move(result)}});
            }
            catch(const std::exception& e){post({{"id",req.at("id")},{"error",e.what()}});}
        }
        bool display=ready&&!failed&&(r.Page==Page::Hangar||r.Page==Page::LessonNotice)&&!installer.busy();
        if(display!=showing){
            showing=display;r.Input={};r.Pilot.detachPad();
            if(controller)controller->put_IsVisible(display);
            if(display){emit({{"state",air_deck::snapshot(r)},{"enter",true}});focus();}
            else{studio.reset(video);pending.clear();editor.end();if(GetForegroundWindow()==mainWindow)SetFocus(mainWindow);}
        }
        if(showing){
            pickers();
            if(refresh||(awaitMap&&r.RequestPreset<0)||r.MessageUntil>std::max(r.UISeconds,shownToast)){
                refresh=awaitMap=false;shownToast=r.MessageUntil;
                emit({{"state",air_deck::snapshot(r)}});
            }
            if(market.busy()&&r.UISeconds-sentAt>.075){sentAt=r.UISeconds;emit({{"job",market.status()}});}
        }
        return showing;
    }
};
