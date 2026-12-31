// AIRSHIFT | MIT. The desktop application and the verification CLI use this
// single data-only service. Calls are serialized by the host on a worker.
#pragma once
#include "Transport.h"
#include "../Desktop/MapReader.h"
#include <mutex>

namespace air_workshop {
using PaintCheck=std::function<string(const fs::path&)>;
inline bool vehicle(std::string_view s){
    for(auto key:{"jet","scout","heavy","transport","aa","tank","hauler","light-tank","runner","light"})
        if(s==key)return true;
    return false;
}
inline bool userId(std::string_view s){
    return slug(s)&&(s.starts_with("paint-")||s.starts_with("map-"));
}
inline string suffix(bool skin){return skin?".airpaint":".airmap";}
struct Local {
    string id,title,release,author,hash,body;
    bool paint=false;
    int slot=0;
    fs::path path;
    Json publicInfo()const{
        return {{"id",id},{"title",title},{"version",release},{"author",author},{"type",slot?"preset":paint?"paint":"map"},
                {"vehicle",body},{"sha256",hash}};
    }
};
// Copy to a new file only. Export never overwrites a user's existing work.
inline void copyNew(const fs::path& src,const fs::path& dst){
    std::error_code ec;
    require(plain(src)&&plain(dst.parent_path(),true)&&fs::copy_file(src,dst,fs::copy_options::none,ec)&&!ec,
            "复制失败，请检查目标位置并选择未使用的文件名。");
}
class Store {
    fs::path home,root,library;
    Fetch fetch;
    PaintCheck validatePaint;
    Decoder validateMap;
    void checkRoot()const{
        require(plain(home,true)&&plain(root,true)&&plain(library,true),"本地工坊目录已更改，请重新打开。");
    }
    fs::path localPath(std::string_view id)const{
        checkRoot();
        require(userId(id),"工坊条目标识无效。");
        return library/string(id);
    }
    Local readLocal(const string& id,bool full)const{
        const auto dir=localPath(id);
        require(plain(dir,true),"未安装该作品。");
        const auto info=air_seal::parse(readFile(dir/"receipt.json",8192));
        Local l;
        l.id=field(info,"id");l.title=field(info,"title");
        l.hash=field(info,"sha256");l.author=field(info,"author");l.release=field(info,"version");
        l.paint=id.starts_with("paint-");
        if(l.paint)l.body=field(info,"vehicle");
        require(l.id==id&&air_seal::hexText(l.hash,64)&&(!l.paint||vehicle(l.body)),"本地安装记录损坏。");
        version(l.release);
        l.path=dir/("content"+suffix(l.paint));
        require(plain(l.path)&&(!full||fingerprint(l.path)==l.hash),"本地工坊文件缺失或已被更改。");
        return l;
    }
    // Transactional replacement only of owned directories with known entries.
    static void known(const fs::path& dir,const std::set<string>& allowed){
        require(plain(dir,true),"工坊目录不可用。");
        for(const auto& p:fs::directory_iterator(dir))
            require(plain(p.path())&&allowed.contains(p.path().filename().string()),
                    "目录含其他文件，请先备份并移走这些文件。");
    }
    Local add(const fs::path& sourceFile,bool skin,const Entry* item){
        require(plain(sourceFile)&&fs::file_size(sourceFile)>0&&fs::file_size(sourceFile)<=(skin?27:488)*M,
                "工坊文件大小或类型不正确。");
        Stage temp(library);
        const auto name="content"+suffix(skin);
        const auto payload=temp.path/name;
        copyNew(sourceFile,payload);
        Local l;l.paint=skin;
        l.hash=fingerprint(payload);
        if(item)require(l.hash==item->hash&&fs::file_size(payload)==item->bytes,"下载内容与工坊目录不符。");
        l.id=item?item->id:string(skin?"paint-local-":"map-local-")+l.hash.substr(0,32);
        l.release=item?item->release:"0.0.0";l.author=item?item->author:"local";
        if(skin){
            require(bool(validatePaint),"此端还无法读取涂装。");
            l.body=validatePaint(payload);
            require(vehicle(l.body),"涂装车型无效。");
            l.title=item?item->title:l.body;
        }else{
            auto map=verify(validateMap,payload,4);
            require(!air_packs::deploymentBase(map->geometryKey),"预设地形请通过对应地图包安装。");
            l.title=item?item->title:map->name;
            require(clean(l.title,96),"地图名无效。");
        }
        const auto dir=localPath(l.id);
        l.path=dir/name;
        saveText(temp.path/"receipt.json",l.publicInfo().dump());
        const bool old=fs::exists(dir);
        if(old){
            const auto prior=readLocal(l.id,true);
            if(prior.hash==l.hash&&prior.release==l.release)return prior;
            require(item&&version(l.release)>version(prior.release)&&l.author==prior.author&&prior.body==l.body,
                    "更新需要相同作者、相同车型和更高版本。");
            known(dir,{"receipt.json",name});
        }
        Stage backup(library);
        if(old)fs::rename(dir,backup.path/"old");
        std::error_code ec;
        fs::rename(temp.path,dir,ec);
        if(ec){
            if(old){
                std::error_code back;
                fs::rename(backup.path/"old",dir,back);
                if(back)backup.path.clear(); // retain the original, even on media failure
            }
            throw std::runtime_error("安装失败，保留原版本。");
        }
        temp.path.clear();return l;
    }
    void paintOn(const Local& l){
        require(vehicle(l.body)&&validatePaint(l.path)==l.body,"涂装与车型不符。");
        const auto liveries=home/"Liveries",before=root/"Previous";
        prepare(liveries);prepare(before);
        const auto name=l.body+suffix(true);
        const auto active=liveries/name,record=before/(l.body+".json");
        const auto image=readFile(l.path,27*M);
        require(air_seal::sha(image)==l.hash,"涂装校验失败。");
        // Preserve the first personal paint across a chain of workshop
        // changes. A subsequent local edit gets its own immutable backup.
        string original;
        if(fs::exists(active)){
            require(plain(active),"本地涂装目标不可用。");
            const auto current=readFile(active,27*M);
            const auto hash=air_seal::sha(current);
            bool owned=false;
            if(plain(record)){
                const auto prev=air_seal::parse(readFile(record,4096));
                if(field(prev,"hash")==hash){
                    owned=true;original=prev.at("before").get<string>();
                    require(original.empty()||air_seal::hexText(original,64),"旧涂装记录无效。");
                }
            }
            if(!owned){
                original=hash;
                const auto backup=before/(hash+".airpaint");
                if(!fs::exists(backup))saveText(backup,current);
                require(plain(backup)&&fingerprint(backup)==hash,"无法确认个人涂装备份。");
            }
        }
        Json marker={{"id",l.id},{"hash",l.hash},{"before",original}};
        const auto saved=plain(record)?readFile(record,4096):string{};
        saveText(record,marker.dump());
        try{saveText(active,image);}
        catch(...){
            if(saved.empty())fs::remove(record);
            else saveText(record,saved);
            throw;
        }
    }
    void paintOff(const Local& l){
        const auto liveries=home/"Liveries",before=root/"Previous";
        const auto active=liveries/(l.body+".airpaint"),record=before/(l.body+".json");
        if(!fs::exists(before))return;
        require(plain(before,true),"备份目录不可用。");
        if(!fs::exists(record))return;
        require(plain(record),"备份记录不可用。");
        const auto info=air_seal::parse(readFile(record,4096));
        if(field(info,"id")!=l.id)return;
        if(plain(liveries,true)&&plain(active)&&fingerprint(active)==field(info,"hash")){
            const auto prior=info.at("before").get<string>();
            if(prior.empty())fs::remove(active);
            else{
                require(air_seal::hexText(prior,64),"个人涂装备份编号无效。");
                const auto data=readFile(before/(prior+".airpaint"),27*M);
                require(air_seal::sha(data)==prior,"个人涂装备份损坏，保留当前涂装。");
                saveText(active,data);
            }
        }
        fs::remove(record); // newer artwork in the editor always wins
    }
public:
    Store(fs::path profile,PaintCheck painter,Fetch getter=download,Decoder mapReader=doc::read)
        :home(std::move(profile)),root(home/"Workshop"),library(root/"Items"),
         fetch(std::move(getter)),validatePaint(std::move(painter)),validateMap(std::move(mapReader)){
        require(plain(home,true),"工坊需要本机资料目录。");
        prepare(root);prepare(library);
    }
    Catalog cached()const{
        checkRoot();
        if(!fs::exists(root/"catalog.json"))return {};
        auto c=Catalog::parse(readFile(root/"catalog.json",2*M));c.offline=true;
        return c;
    }
    Catalog sync(const Consent& consent,const Progress& tick={}){
        consent.browse();checkRoot();
        Catalog previous;
        try{previous=cached();}catch(const std::exception&){/* never serve invalid cached data */}
        try{
            Stage temp(root);
            auto file=temp.path/"catalog.json";
            fetch(source,file,2*M,tick);
            checkRoot();
            const auto body=readFile(file,2*M);
            auto next=Catalog::parse(body);
            require(next.revision>=previous.revision,"工坊目录回退，保留本地版本。");
            if(next.revision==previous.revision){
                const auto saved=readFile(root/"catalog.json",2*M);
                require(air_seal::verified(body)==air_seal::verified(saved),"同版目录内容变化，暂缓更新。");
            }
            saveText(root/"catalog.json",body);
            return next;
        }catch(const std::exception& e){
            if(!previous.revision)throw;
            previous.warning=e.what();previous.offline=true;return previous;
        }
    }
    std::vector<Local> installed(bool full=false)const{
        checkRoot();
        std::vector<Local> out;
        for(int n:{1,2}){
            if(full&&plain(home/"Maps",true)){
                const auto target=folderFor(home,catalog[n-1]);
                if(fs::exists(target))require(verifiedAt(target,catalog[n-1],true),"预设文件缺失或损坏，请重新安装。");
                else if(n==2&&fs::exists(folderFor(home,previousCampus)))
                    require(verifiedAt(folderFor(home,previousCampus),previousCampus,true),"旧版预设文件有损坏，请重新安装。");
            }
            if(!ready(home,n,false))continue;
            const auto& data=catalog[n-1];
            Local l;l.slot=n;l.id=n==1?"iceland":"spacecenter";l.title=data.title;l.author="Ts1ngyun";
            l.path=baseFile(home,n);l.hash=data.parts[2].sha;
            const auto receipt=root/(l.id+".json");
            if(plain(receipt)){
                try{
                    auto record=air_seal::parse(readFile(receipt,8192));
                    if(field(record,"sha256")==l.hash&&field(record,"id")==l.id){
                        auto v=field(record,"version");version(v);l.release=v;
                    }
                }catch(const std::exception&){}
            }
            out.push_back(l);
        }
        require(plain(library,true),"工坊资料目录损坏。");
        for(const auto& f:fs::directory_iterator(library)){
            const auto id=f.path().filename().string();
            if(!userId(id)||!plain(f.path(),true))continue;
            try{out.push_back(readLocal(id,full));}catch(const std::exception&){
                if(full)throw;
            }
        }
        return out;
    }
    Local importFile(const fs::path& input,const Consent& consent,const Progress& tick={}){
        consent.install();checkRoot();
        require(plain(input),"选择本地文件，不能使用链接。");
        const auto extension=input.extension();
        if(extension==".airmap"||extension==".airpaint")return add(input,extension==".airpaint",nullptr);
        require(extension==".zip","请选择地图 ZIP、.airmap 或 .airpaint。");
        string release;
        {
            Archive outer(input);
            if(outer.envelope()){
                auto manifest=air_seal::verified(outer.storedText("AirshiftWorkshop.json",32768));
                release=field(manifest,"version");version(release);
                auto id=field(manifest,"id");
                for(auto& prior:installed())if(prior.id==id&&!prior.release.empty())
                    require(version(release)>=version(prior.release),"此地图已有较新版本。");
            }
        }
        auto result=air_packs::install(home,input,[&](const auto& p,int slot){
            auto map=verify(validateMap,p,slot);
            if(slot==4)require(!air_packs::deploymentBase(map->geometryKey)&&clean(map->name,96),"个人地图名称或地形无效。");
        },tick);
        if(result.slot==4){
            auto value=add(result.file,false,nullptr);
            if(!result.reused)saveText(result.file.parent_path()/"managed",value.hash);
            return value;
        }
        for(auto l:installed())if(l.slot==result.slot){
            if(!release.empty())require(l.release==release,"地图版本记录不符。");
            return l;
        }
        throw std::runtime_error("安装后未能找到地图。");
    }
    Local install(const string& id,const Consent& consent,const Progress& tick={}){
        consent.browse();consent.install();
        // Re-read the signed snapshot. Neither a caller-provided URL nor
        // a stale view of the catalog can start a download.
        const auto index=cached();const auto* e=index.find(id);
        require(e,"该条目已经下架或不在当前目录。");
        for(const auto& local:installed())if(local.id==id&&!local.release.empty()){
            require(version(local.release)<=version(e->release),"已安装更新版本。");
            if(local.release==e->release&&(local.slot?ready(home,local.slot,true):fingerprint(local.path)==e->hash))
                return local;
        }
        std::error_code ec;
        auto free=fs::space(root,ec);
        uint64_t needed=e->bytes*2+32*M;
        if(e->slot())for(const auto& f:catalog[e->slot()-1].parts)needed+=f.size;
        require(!ec&&free.available>needed,"空间不足，请先腾出安装及校验空间。");
        Stage temp(root);
        const auto file=temp.path/e->file;
        fetch(e->url(),file,e->bytes,[&](int percent,const string& label){report(tick,percent*55/100,label);});
        checkRoot();
        require(plain(file)&&fs::file_size(file)==e->bytes&&fingerprint(file)==e->hash,
                "文件与签名目录不符，请稍后重试。");
        report(tick,56,"核对文件与许可");
        if(!e->slot()){
            auto value=add(file,e->type=="paint",e);
            report(tick,100,"已安装");return value;
        }
        Archive archive(file);
        require(archive.envelope(),"工坊预设必须使用签名资源包。");
        auto meta=air_seal::verified(archive.storedText("AirshiftWorkshop.json",32768));
        require(field(meta,"id")==e->id&&field(meta,"version")==e->release&&field(meta,"author")==e->author,
                "资源包与目录版本不一致。");
        auto l=importFile(file,consent,[&](int n,const string& label){report(tick,56+n*43/100,label);});
        require(l.id==id,"安装地图不符。");
        require(l.release==e->release,"本地版本与工坊记录不一致。");
        report(tick,100,"已安装");return l;
    }
    // Edits to a custom map live in MapLab/project.airmap. That file is
    // never replaced by installing, activating or removing an item.
    Result activate(const string& id,const Consent& consent){
        consent.install();checkRoot();prepare(home/"MapLab");
        if(int n=preset(id)){
            require(ready(home,n,true),"预设未安装或校验失败。");
            Result value{n,baseFile(home,n),true};
            verify(validateMap,value.file,n);remember(home,value);return value;
        }
        auto l=readLocal(id,true);
        if(l.paint){paintOn(l);return {0,l.path,true};}
        verify(validateMap,l.path,4);
        auto maps=home/"Maps";prepare(maps);
        const auto dir=maps/("Workshop-"+l.hash);prepare(dir);
        const auto file=dir/"Workshop.airmap";
        if(!fs::exists(file)){
            copyNew(l.path,file);
            saveText(dir/"managed",l.hash);
        }
        require(plain(file)&&fingerprint(file)==l.hash,"此导入槽已被其他文件占用。");
        Result value{4,file,true};remember(home,value);return value;
    }
    void remove(const string& id){
        checkRoot();prepare(home/"MapLab");
        if(int i=preset(id)){
            const auto maps=home/"Maps";
            require(plain(maps,true),"该地图尚未安装。");
            std::vector<fs::path> owned;
            for(const auto* data:{&catalog[i-1],i==2?&previousCampus:nullptr}){
                if(!data)continue;
                const auto dir=folderFor(home,*data);
                if(!fs::exists(dir))continue;
                std::set<string> names;for(const auto& file:data->parts)names.insert(file.name);
                known(dir,names);owned.push_back(dir);
            }
            require(!owned.empty(),"该地图尚未安装。");
            if(doc::selected(home)==i)doc::choose(home,0);
            for(auto& dir:owned){
                Stage trash(maps);fs::rename(dir,trash.path/"map");
            }
            auto receipt=root/(id+".json");if(plain(receipt))fs::remove(receipt);
            return;
        }
        const auto l=readLocal(id,true);
        known(l.path.parent_path(),{"receipt.json",l.path.filename().string()});
        if(l.paint)paintOff(l);
        else{
            const auto maps=home/"Maps";
            const auto live=maps/("Workshop-"+l.hash);
            if(plain(maps,true)&&plain(live,true)&&plain(live/"managed")&&readFile(live/"managed",64)==l.hash){
                bool other=false;
                for(auto& item:installed())if(item.id!=id&&!item.paint&&!item.slot&&item.hash==l.hash)other=true;
                if(!other){
                    known(live,{"Workshop.airmap","managed"});
                    require(fingerprint(live/"Workshop.airmap")==l.hash,"请先备份已编辑的地图。");
                    if(lastUser(home)==live/"Workshop.airmap"){
                        if(doc::selected(home)==4)doc::choose(home,0);
                        fs::remove(home/"MapLab"/"imported.txt");
                    }
                    Stage trash(maps);fs::rename(live,trash.path/"map");
                }
            }
        }
        Stage trash(library);
        fs::rename(l.path.parent_path(),trash.path/"item");
    }
    // Use a content match, not just the extension, when exporting. Shipped
    // meshes and third party presets have no re-export permission here.
    void exportFile(const string& id,const fs::path& output,const Consent& consent){
        consent.share();checkRoot();
        fs::path input;
        bool skin=false;
        if(id=="draft"){
            require(plain(home/"MapLab",true),"没有已保存的地图草稿。");
            input=home/"MapLab"/"project.airmap";
        }else if(id.starts_with("vehicle-")&&vehicle(id.substr(8))){
            require(plain(home/"Liveries",true),"没有已保存的涂装。");
            input=home/"Liveries"/(id.substr(8)+".airpaint");skin=true;
        }else{
            require(!preset(id),"预设仅允许导出个人部署配置。");
            auto l=readLocal(id,true);
            input=l.path;skin=l.paint;
        }
        require(plain(input)&&output.extension()==suffix(skin),"请选择正确的导出后缀。");
        if(skin){
            const auto body=validatePaint(input);
            require(vehicle(body)&&(!id.starts_with("vehicle-")||id.substr(8)==body),"涂装车型不符。");
        }else{
            auto map=verify(validateMap,input,4);
            require(!air_packs::deploymentBase(map->geometryKey),"预设地形只导出个人部署，请选择 .json。");
        }
        copyNew(input,output);
    }
    void exportPlan(const string& id,const fs::path& output,const Consent& consent){
        consent.share();checkRoot();
        fs::path path;
        if(id=="draft"){require(plain(home/"MapLab",true),"无草稿。");path=home/"MapLab"/"project.airmap";}
        else if(int n=preset(id)){require(ready(home,n),"未安装该地图。");path=baseFile(home,n);}
        else{auto l=readLocal(id,true);require(!l.paint,"请选择一张地图。");path=l.path;}
        auto map=verify(validateMap,path,preset(id));
        require(output.extension()==".json"&&plain(output.parent_path(),true),"请选择本地 .json 文件。");
        Stage temp(root);
        saveText(temp.path/"plan.json",doc::metadata(*map).dump(2));
        copyNew(temp.path/"plan.json",output);
    }
};
}
