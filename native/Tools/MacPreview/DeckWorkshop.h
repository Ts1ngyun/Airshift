// MIT | Native, serial, data-only workshop adapter for the Mac hangar.
// All target paths are derived here from a verified id or a system picker.
#pragma once
#include "DeckPublish.h"
#include <future>
#include <mutex>
namespace air_deck {
namespace shop=air_workshop;
namespace pkg=air_packs;
using pkg::plain;

inline Json legal(){
    return {{"notice",shop::notice},{"privacy",shop::privacy},{"install",shop::installNotice},
            {"presets",shop::presetNotice},{"share",shop::shareNotice},{"contact",shop::contact},
            {"version","2026.12.31-B"}};
}
inline bool consented(const fs::path& home){
    try{
        auto file=home/"Workshop"/"accepted.txt";
        return plain(home/"Workshop",true)&&plain(file)&&air_seal::readFile(file,128)==legal().at("version").get<string>();
    }catch(...){return false;}
}
inline void accept(const fs::path& home){
    pkg::prepare(home/"Workshop");
    pkg::saveText(home/"Workshop"/"accepted.txt",legal().at("version").get<string>());
}
inline int vehicleIndex(const string& id){
    for(int i=0;i<air_livery::fleet;i++)if(id==air_livery::keys[i])return i;
    return -1;
}
inline Json personalMap(const fs::path& path){
    // Only inspect the length-bounded header here. The action that actually
    // loads or shares a file always verifies the complete payload and layout.
    auto root=mapHeader(path);
    auto name=root.at("mapName").get<string>(),base=root.at("geometry").get<string>();
    require(pkg::doc::title(name),"草稿名称无效。");
    string preset;
    if(int slot=pkg::deploymentBase(base))preset=pkg::catalog[slot-1].title;
    return {{"id","draft"},{"title",name},{"type","map"},{"base",preset},
            {"bytes",fs::file_size(path)},{"routes",root.at("routes").size()}};
}

inline Json catalogView(shop::Store& store,const fs::path& home,const fs::path& builtin,
                        bool online=false,string warning={}){
    auto index=shop::Catalog{};
    bool bundled=false;
    try{index=store.cached();}
    catch(...){warning="本地目录验签失败，暂时显示随应用提供的目录。请刷新后再下载。";}
    if(!index.revision){
        auto content=air_seal::readFile(builtin,2*pkg::M);
        index=shop::Catalog::parse(content);bundled=true;
        const auto cached=home/"Workshop"/"catalog.json";
        if(!fs::exists(cached))pkg::saveText(cached,content);
    }
    Json items=Json::array(),installed=Json::array(),mine=Json::array();
    for(auto& e:index.entries){
        auto row=e.info;
        uint64_t unpacked=e.bytes,needed=e.bytes*2+32*pkg::M;
        if(int slot=e.slot()){
            const auto& pack=pkg::catalog[slot-1];unpacked=0;
            for(const auto& file:pack.parts)unpacked+=file.size;
            needed+=unpacked;row["routes"]=pack.routes;
        }
        row["needed"]=needed;row["size"]=unpacked;
        items.push_back(std::move(row));
    }
    int current=0;
    try{current=pkg::doc::selected(home);}catch(...){warning+=" 上次地图选择异常，重新启用可修复。";}
    for(auto& item:store.installed()){
        Json info=item.publicInfo();info["slot"]=item.slot;
        info["bytes"]=fs::file_size(item.path);
        if(item.slot){
            uint64_t size=0;
            auto pack=pkg::catalog[item.slot-1];if(item.slot==2&&!pkg::verifiedAt(pkg::folderFor(home,pack),pack,false))pack=pkg::previousCampus;
            for(const auto& file:pack.parts)size+=file.size;
            info["bytes"]=size;
        }
        if(item.paint){
            auto marker=home/"Workshop"/"Previous"/(item.body+".json");
            auto paint=home/"Liveries"/(item.body+".airpaint");
            bool active=false;
            if(plain(marker.parent_path(),true)&&plain(marker)&&plain(paint.parent_path(),true)&&plain(paint))try{
                auto prev=air_seal::parse(air_seal::readFile(marker,4096));
                active=prev.at("id")==item.id&&pkg::fingerprint(paint)==item.hash;
            }catch(...){}
            info["active"]=active;
            info["vehicleName"]=air_livery::names[vehicleIndex(item.body)];
        }else info["active"]=item.slot?current==item.slot:current==4&&pkg::lastUser(home)==home/"Maps"/("Workshop-"+item.hash)/"Workshop.airmap";
        installed.push_back(std::move(info));
    }
    auto draft=home/"MapLab"/"project.airmap";
    if(plain(draft.parent_path(),true)&&plain(draft)){
        try{mine.push_back(personalMap(draft));}
        catch(...){warning+=" 地图草稿暂时无法读取，原文件已保留。";}
    }
    if(plain(home/"Liveries",true))for(int i=0;i<air_livery::fleet;i++){
        const string k=air_livery::keys[i];
        const auto file=home/"Liveries"/(k+".airpaint");
        if(!plain(file))continue;
        bool thirdParty=false;
        for(const auto& item:installed)if(item.value("vehicle","")==k&&item.value("active",false))thirdParty=true;
        if(thirdParty)continue;
        mine.push_back({{"id","vehicle-"+k},{"type","paint"},{"title",string(air_livery::names[i])+" · "+air_livery::titles[i]},
                        {"vehicle",k},{"index",i},{"bytes",fs::file_size(file)}});
    }
    std::error_code ec;auto space=fs::space(home,ec);
    return {{"items",items},{"local",installed},{"mine",mine},{"revision",index.revision},
            {"bundled",bundled},{"online",online},{"free",ec?0:space.available},{"warning",warning}};
}

inline Json contribution(shop::Store& store,const string& id,const Json& fields,
                         const fs::path& output,const shop::Consent& ok){
    ok.share();
    const bool skin=id.starts_with("vehicle-")&&shop::vehicle(id.substr(8));
    require(skin||id=="draft","仅接受个人原创作品。");
    const auto slug=text(fields,"slug",40),author=text(fields,"author",39);
    const auto title=text(fields,"title"),license=text(fields,"license"),version=text(fields,"version",17);
    require(shop::slug(slug,40)&&!slug.starts_with("local-")&&slug.find("--")==string::npos,
            "作品代号请用小写字母、数字和单个短横线。");
    require(shop::githubName(author),"请填写有效的 GitHub 用户名。");
    auto titleText=NS(title);
    NSMutableCharacterSet* unsafe=[NSCharacterSet.controlCharacterSet mutableCopy];
    [unsafe formUnionWithCharacterSet:NSCharacterSet.illegalCharacterSet];
    [unsafe formUnionWithCharacterSet:NSCharacterSet.newlineCharacterSet];
    require([titleText rangeOfCharacterFromSet:unsafe].location==NSNotFound&&
            [[titleText stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet] isEqualToString:titleText],
            "请去掉标题中的控制字符及首尾空格。");
    require(title.front()!=' '&&title.back()!=' '&&title.find_first_of("<>[]`@")==string::npos,
            "标题含特殊字符或多余空格。");
    require(yes(fields,"original")&&yes(fields,"public")&&yes(fields,"assets"),"三项投稿声明都需要逐项确认。");
    const string kind=skin?"paint":"map",key=kind+"-"+slug,tag="community-"+key+"-"+version;
    const auto file=key+"-"+version+shop::suffix(skin);
    require(plain(output,true),"请先选择保存位置。");
    auto folder=output/tag;
    require(!fs::exists(folder),"已经有同名投稿目录，请改版本或换一个位置。");
    shop::version(version);
    air_seal::Stage tmp(output);
    store.exportFile(id,tmp.path/file,ok);
    const auto sha=pkg::fingerprint(tmp.path/file);
    Json item={{"id",key},{"type",kind},{"author",author},{"title",title},{"tag",tag},{"version",version},
               {"modes",Json::array({skin?"livery":"custom"})},{"license",license},{"file",file},
               {"bytes",fs::file_size(tmp.path/file)},{"sha256",sha}};
    shop::Entry::read(item);
    pkg::saveText(tmp.path/"submission.json",item.dump(2)+"\n");
    require(!fs::exists(folder),"已存在同名作品。");
    fs::rename(tmp.path,folder);tmp.path.clear();return item;
}

struct Job {
    string action,id;
    Json body;
    fs::path destination;
    std::vector<fs::path> files;
    bool online=false;
    publishing::Bundle post;
};
struct Response {
    Json meta=Json::object();
    air::MapLayoutPtr map;
    int slot=-1;
    bool refreshPaint=false;
    publishing::Bundle post;
};
struct Market {
    publishing::Bundle current;
    std::mutex lock;
    std::atomic_bool stop{false};
    int progress=0;
    bool cancellable=false;
    string phase;
    std::future<Response> task;
    bool busy()const{return task.valid();}
    bool ready()const{return busy()&&task.wait_for(std::chrono::seconds(0))==std::future_status::ready;}
    void requestStop(){
        std::lock_guard guard(lock);
        if(cancellable){stop=true;phase="正在取消，清理未完成的下载";}
    }
    ~Market(){stop=true;if(task.valid())task.wait();}
    Json status(){
        std::lock_guard guard(lock);
        return {{"progress",progress},{"phase",phase},{"cancel",cancellable&&!stop}};
    }
    void update(int percent,const string& note,bool cancel=false){
        std::lock_guard guard(lock);
        if(cancellable&&stop)throw std::runtime_error("已取消，保留原有内容。");
        progress=std::clamp(percent,0,100);phase=note;cancellable=cancel;
    }
    void start(const fs::path& home,const fs::path& bundled,Job job){
        require(!busy(),"请等当前任务完成。");
        if(job.action=="draft"||job.action=="publish")job.post=current;
        stop=false;update(0,"检查本机资料",job.action=="sync"||job.action=="install");
        task=std::async(std::launch::async,[this,home,bundled,job]{
            @autoreleasepool {
                Response out;
                const auto& command=job.action;const auto& id=job.id;
                const auto& a=job.body;
                bool online=job.online;
                string warning;
                require(consented(home),"请先阅读并接受本版工坊须知。");
                const shop::Consent ok{yes(a,"network"),true,yes(a,"rights")};
                auto fetch=[this](const string& address,const fs::path& file,uint64_t bytes,const pkg::Progress& cb){
                    shop::downloadCancellable(address,file,bytes,cb,&stop);
                };
                shop::Store store(home,shop::checkPaint,fetch,air_maplab::readChecked);
                const auto tick=[this,&command](int pc,const string& label){
                    update(pc,label,command=="sync"||(command=="install"&&pc<55));
                };
                if(command=="sync"){
                    auto catalog=store.sync(ok,tick);
                    if(stop)throw std::runtime_error("已停止刷新。");
                    online=!catalog.offline;warning=catalog.warning;
                    out.meta["message"]=online?"已从 GitHub 更新并验证签名。":"网络暂不可用，保留上次验证的目录。";
                }else if(command=="install"){
                    const auto index=store.cached();
                    const auto* item=index.find(id);
                    require(item&&item->hash==text(a,"hash",64),"目录已变化，请刷新后重新核对作品。");
                    auto added=store.install(id,ok,tick);
                    out.meta["selected"]=added.id;
                    out.meta["message"]="安装完成，可在已安装中启用。";
                }else if(command=="import"){
                    ok.install();require(!job.files.empty()&&job.files.size()<=8,"一次请选择 1 至 8 个文件。");
                    size_t n=0,saved=0;
                    for(const auto& file:job.files){
                        try{
                            auto added=store.importFile(file,ok,[&](int pc,const string& label){
                                update(int((100*n+pc)/job.files.size()),label);
                            });
                            out.meta["selected"]=added.id;++saved;
                        }catch(const std::exception& e){if(warning.empty())warning=e.what();}
                        ++n;
                    }
                    if(!saved)throw std::runtime_error(warning);
                    out.meta["message"]="已导入 "+std::to_string(saved)+" 项，选择「启用」即可使用。";
                }else if(command=="activate"){
                    update(10,"校验并读取作品");
                    auto active=store.activate(id,ok);
                    if(active.slot){
                        out.map=pkg::verify(air_maplab::readChecked,active.file,active.slot);
                        out.slot=active.slot;
                    }else out.refreshPaint=true;
                    out.meta["message"]=active.slot?"已启用地图和部署。":"已应用涂装。原有个人涂装已保留。";
                }else if(command=="remove"){
                    require(yes(a,"confirmed"),"卸载需要确认。");
                    const auto before=pkg::doc::selected(home);store.remove(id);
                    if(before!=pkg::doc::selected(home))out.slot=0;
                    out.refreshPaint=id.starts_with("paint-");
                    out.meta["message"]="已卸载，个人草稿不受影响。";
                }else if(command=="export"||command=="plan"){
                    update(5,"检查来源和导出内容");
                    if(command=="plan")store.exportPlan(id,job.destination,ok);
                    else{
                        require(id=="draft"||id.starts_with("vehicle-"),"仅可导出个人作品。");
                        store.exportFile(id,job.destination,ok);
                    }
                    out.meta["message"]=command=="plan"?"已导出部署 JSON，未包含地图模型。":"导出完成。";
                }else if(command=="submit"){
                    update(5,"核对投稿说明与内容");
                    const auto item=contribution(store,id,a,job.destination,ok);
                    out.post.folder=job.destination/text(item,"tag");
                    out.post.entry=item;
                    out.post.manifestHash=pkg::fingerprint(out.post.folder/"submission.json");
                    out.meta["submission"]=item;
#ifdef AIRSHIFT_DECK_QA
                    out.meta["canUpload"]=true;
#else
                    out.meta["canUpload"]=!publishing::tool().empty();
#endif
                    out.meta["message"]="投稿文件已备好，尚未上传。";
                }else if(command=="draft"||command=="publish"){
                    ok.browse();ok.share();
                    auto b=job.post;
                    const bool publish=command=="publish";
                    pkg::Stage stage(home/"Workshop");
#ifdef AIRSHIFT_DECK_QA
                    auto gh=publishing::testCli(b,a);
#else
                    auto gh=publishing::cli(stage.path);
#endif
                    publishing::run(b,stage.path,a,publish,gh,tick);
                    out.post=b;
                    out.meta["sent"]={{"repository",b.repo},{"draft",b.draft},{"published",b.live},{"link",b.link()}};
                    out.meta["message"]=b.live?"版本已公开，仍需提交审核。":"GitHub 草稿已上传并校验，尚未公开。";
                }else if(command=="verify"){
                    update(5,"复核本机作品及地图校验值");
                    auto count=store.installed(true).size();
                    out.meta["message"]="已通过完整性校验，共 "+std::to_string(count)+" 项。";
                }else require(command=="list","未知的工坊操作。");
                update(100,"读取作品清单");
                out.meta["market"]=catalogView(store,home,bundled,online,warning);
                return out;
            }
        });
    }
};
} // namespace air_deck
