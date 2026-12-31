// MIT. This command port is part of Airshift, not a downloadable plugin.
// Keep presentation separate. A future view can use Store on a worker.
#include "Apple.h"
#include "Workshop.h"
#include <iostream>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
namespace air_workshop {
namespace {
struct Exclusive {
    int fd=-1;
    explicit Exclusive(const fs::path& p){
        fd=::open(p.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        if(fd<0||::flock(fd,LOCK_EX|LOCK_NB)!=0){
            if(fd>=0)::close(fd);
            throw std::runtime_error("工坊正在使用此存档，请退出游戏后重试。");
        }
    }
    ~Exclusive(){if(fd>=0)::close(fd);}
};
void printNotice(){
    std::cerr<<notice<<"\n"<<privacy<<"\n"<<installNotice<<"\n"<<presetNotice<<"\n"
             <<shareNotice<<"\n侵权反馈或申请下架  "<<contact<<"\n";
}
void help(){
    std::cout<<R"(AIRSHIFT 0.2.16  工坊命令
  --workshop notice
  --workshop list | verify | catalog
  --workshop sync --accept-notice --allow-network
  --workshop info ID
  --workshop install ID | update ID     --accept-notice --confirm-rights --allow-network
  --workshop import PATH | activate ID  --accept-notice --confirm-rights
  --workshop remove ID --confirm-remove
  --workshop export ID OUTPUT | export-plan ID OUTPUT --accept-notice --confirm-rights
  --workshop validate PATH
ID 取 list 或 catalog 的 id。导出个人地图用 draft，涂装用 vehicle-jet 等。
地图为 .airmap，涂装为 .airpaint，部署为 .json。请先退出游戏，再操作资料库。
网络访问仅限 sync、install 和 update。使用选项表示本次已阅读并接受相应条件。
)";
}
}
int run(const fs::path& home,int argc,char** argv){
    printNotice();
    try{
        Consent consent;bool confirmRemove=false;
        std::vector<string> args;
        for(int i=0;i<argc;++i){
            const string s=argv[i];
            if(s=="--allow-network")consent.network=true;
            else if(s=="--accept-notice")consent.disclaimer=true;
            else if(s=="--confirm-rights")consent.rights=true;
            else if(s=="--confirm-remove")confirmRemove=true;
            else if(s=="--help")args.emplace_back("help");
            else {require(!s.starts_with("--"),"未知参数，请查看 --workshop help。");args.push_back(s);}
        }
        if(args.empty()||args[0]=="help"){help();return 0;}
        const auto& op=args[0];
        if(op=="notice")return 0;
        const size_t need=op=="catalog"||op=="list"||op=="verify"||op=="sync"?1:
                          op=="export"||op=="export-plan"?3:2;
        require(args.size()==need,"参数数量不符，请查看 --workshop help。");
        const string id=need>=2?args[1]:"";
        Json out;
        if(op=="validate"){
            auto f=fs::absolute(id);
            if(f.extension()==".airpaint")out={{"type","paint"},{"vehicle",checkPaint(f)}};
            else{
                require(f.extension()==".airmap","仅支持 .airpaint 或 .airmap。");
                auto map=verify(doc::read,f,4);
                require(!air_packs::deploymentBase(map->geometryKey)&&clean(map->name,96),"请仅投稿个人原创地图。");
                out={{"type","map"},{"title",map->name},{"routes",map->routes.size()}};
            }
            out["bytes"]=fs::file_size(f);out["sha256"]=fingerprint(f);
            std::cout<<out.dump(2)<<"\n";return 0;
        }
        prepare(home);
        Exclusive lock(home);
        Store store(home,checkPaint);
        int last=-1;
        const auto tick=[&](int pc,const string& msg){
            if(pc/5!=last){last=pc/5;std::cerr<<pc<<"%  "<<msg<<"\n";}
        };
        if(op=="list"||op=="verify"){
            out=Json::array();
            for(const auto& l:store.installed(op=="verify"))out.push_back(l.publicInfo());
        }else if(op=="sync"||op=="catalog"||op=="info"){
            const auto cat=op=="sync"?store.sync(consent,tick):store.cached();
            if(op=="info"){
                const auto* e=cat.find(id);require(e,"当前目录中没有此作品，请先更新目录。");out=e->info;
                out["notice"]=notice;out["conditions"]=e->slot()?presetNotice:installNotice;
                out["report"]=contact;
            }else{
                out={{"revision",cat.revision},{"offline",cat.offline},{"warning",cat.warning},{"items",Json::array()}};
                for(auto& item:cat.entries)out["items"].push_back(item.info);
            }
        }else if(op=="install"||op=="update"){
            if(op=="update"){
                bool found=false;for(const auto& item:store.installed())if(item.id==id)found=true;
                require(found,"该作品尚未安装。");
                consent.install();auto catalog=store.sync(consent);
                require(!catalog.offline,"更新时无法取得最新目录，请稍后重试。");
            }
            out=store.install(id,consent,tick).publicInfo();
        }else if(op=="activate"){
            const auto r=store.activate(id,consent);
            out={{"active",id},{"slot",r.slot}};
        }else if(op=="remove"){
            require(confirmRemove,"请先备份作品，确认后使用 --confirm-remove。");
            store.remove(id);out={{"removed",id}};
        }else if(op=="import"){
            out=store.importFile(fs::absolute(id),consent,tick).publicInfo();
        }else if(op=="export"||op=="export-plan"){
            const auto to=fs::absolute(args[2]);
            if(op=="export")store.exportFile(id,to,consent);
            else store.exportPlan(id,to,consent);
            out={{"exported",id},{"bytes",fs::file_size(to)},{"sha256",fingerprint(to)}};
        }else throw std::runtime_error("未知工坊命令，请查看 --workshop help。");
        std::cout<<out.dump(2)<<"\n";return 0;
    }catch(const std::exception& e){
        std::cerr<<"工坊操作未完成  "<<e.what()<<"\n";return 2;
    }
}
}
