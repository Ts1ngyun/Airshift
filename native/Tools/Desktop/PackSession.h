// Worker side of the desktop installer. Only poll / apply touches the UI.
// A single bad archive can never overwrite a draft or clear the active preset.
#pragma once
#include "MapPacks.h"
#include "MapLayout.h"
#include "Hangar.h"
#include "Training.h"
#include <future>
#include <mutex>
#include <utility>

namespace air_packs {
using Layout=air::MapLayoutPtr;
using Decoder=std::function<Layout(const fs::path&)>;
struct Batch {
    Layout map;
    Result active;
    int installed=0,unmodified=0,errors=0;
    string error;
};
inline Layout verify(const Decoder& read,const fs::path& file,int slot){
    auto map=read(file);
    require(bool(map),"地图文件损坏。");
    if(slot==1||slot==2){
        const auto& def=catalog[slot-1];
        require(map->geometryKey==def.key&&map->routes.size()==size_t(def.routes)&&map->name==def.title,
                "地图与部署预设不符。");
    }
    return map;
}
inline Batch startImport(const fs::path& home,const std::vector<fs::path>& files,
                         const Decoder& read,int prefer,const Progress& update={}){
    Batch b;
    if(files.empty()||files.size()>8){b.errors=1;b.error="一次请选择 1 至 8 个地图 ZIP。";return b;}
    for(size_t i=0;i<files.size();++i){
        try{
            Layout decoded;
            Result r=install(home,files[i],[&](const auto& p,int slot){
                decoded=verify(read,p,slot);
            },[&](int n,const string& note){report(update,int((i*100+n)/files.size()),note);});
            ++b.installed;
            if(r.reused)++b.unmodified;
            // A drill prefers its own map even when both ZIPs are selected.
            if(prefer&&b.active.slot==prefer)continue;
            b.active=r;b.map=std::move(decoded);
        }catch(const std::exception& e){++b.errors;if(b.error.empty())b.error=e.what();}
    }
    return b;
}
class Task {
    mutable std::mutex mutex;
    std::pair<int,string> status;
    std::future<Batch> worker; // joined before the mutex and status are destroyed
public:
    bool busy()const{return worker.valid();}
    bool complete()const{return busy()&&worker.wait_for(std::chrono::seconds(0))==std::future_status::ready;}
    std::pair<int,string> progress()const{std::lock_guard lock(mutex);return status;}
    void launch(fs::path home,std::vector<fs::path> files,Decoder read,int prefer){
        require(!busy(),"请等待这一批地图导入完成。");
        status={0,"检查地图包"};
        worker=std::async(std::launch::async,[this,home,files,read,prefer]{
            return startImport(home,files,read,prefer,[this](int n,const string& label){
                std::lock_guard lock(mutex);status={n,label};
            });
        });
    }
    Batch finish(){return worker.get();}
};
template<class Host> void refresh(Host& r,const fs::path& dev={}){
    for(int id=1;id<=2;++id)r.Installed[id]=ready(r.Home,id)||(!dev.empty()&&plain(dev/"Maps"/catalog[id-1].parts[2].name));
    r.HasImport=!lastUser(r.Home).empty();
    r.HasDraft=plain(r.Home/"MapLab"/"project.airmap");
}
template<class Host> bool activate(Host& r,Batch& batch){
    r.Input={};r.Showroom.held=false;r.Pilot.detachPad();refresh(r);
    if(!batch.map)return false;
    const auto id=batch.active.slot;
    if(r.Pilot.opt.course==5&&id==2){
        // Only the exercise changes. Preserve the selected personal map
        // and its on-disk workshop marker, even on multi-file imports.
        r.Pick(air::hangar::Pick::SwarmMap,2);r.SaveProfile();r.SelectionAt=r.UISeconds;
        r.Toast("航天基地已安装  ·  已选分散毒刺阵地");return true;
    }
    try{remember(r.Home,batch.active);}
    catch(const std::exception& e){batch.error=e.what();return false;}
    refresh(r);
    r.MapSlot=id;r.PersonalMap=std::move(batch.map);
    using P=air::hangar::Pick;
    const bool drop=r.Pilot.opt.course==air::Training::delivery&&id==1;
    if(drop)r.Pick(P::DropMap,1);
    else if(r.Pilot.opt.course!=2)r.Pick(P::Course,2);
    r.SaveProfile();r.SelectionAt=r.UISeconds;
    string line=batch.installed>1?"已导入 "+std::to_string(batch.installed)+" 张  ·  ":"";
    line+=air::mapCaption(*r.PersonalMap,10);
    line+=drop?"  ·  已选摘车预设":id==4?"  ·  已载入个人部署":
          "  ·  已启用 "+std::to_string(r.PersonalMap->routes.size())+" 个部署点";
    r.Toast(line.c_str());return true;
}
template<class Painter,class Palette>
void drawProgress(Painter& ui,const std::pair<int,string>& progress,Palette ink){
    const double x=ui.X-294.,y=ui.Y-93.;
    ui.Box(0.,0.,ui.W,ui.H,ink(0x020810,.65f));
    ui.Box(x,y,588,186,ink(0x0a1924,.98f));
    ui.Box(x,y,5.,186.,ink(0x4ff7c1,1.f));
    ui.Text("正在导入地图",x+34.,y+28.,31.,ink(0xf1fbff,1.f),0,true);
    ui.Right(std::to_string(progress.first)+" %",x+553.,y+28.,29.,ink(0x4ff7c1,1.f),true);
    ui.Box(x+35.,y+92.,518.,6.,ink(0x283e48,1.f));
    if(progress.first)ui.Box(x+35.,y+92.,5.18*progress.first,6.,ink(0x4ff7c1,1.f));
    ui.Text(progress.second.c_str(),x+35.,y+122.,20.,ink(0xf1fbff,1.f));
}
} // namespace air_packs
