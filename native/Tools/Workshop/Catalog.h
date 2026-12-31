// MIT. No plugins are loaded as code. A signed catalog can identify a
// release asset, never a script, arbitrary host, file path or shell command.
#pragma once
#include "Seal.h"
#include <charconv>

namespace air_workshop {
using namespace air_packs;
using air_seal::Json;
using air_seal::readFile;
constexpr auto source="https://raw.githubusercontent.com/Ts1ngyun/Airshift/refs/heads/codex/airshift/workshop/catalog.json";
constexpr auto origin="https://github.com/Ts1ngyun/Airshift/releases/download/";
constexpr auto contact="https://github.com/Ts1ngyun/Airshift/issues";
constexpr auto notice="工坊内容由各提交者负责。作者及维护者不为作品的来源、权利、安全、准确性或可用性担保。在法律允许的最大范围内，不承担因工坊内容或使用行为造成的损失。用户法定权利和依法不能排除的责任不受影响。";
constexpr auto privacy="主动刷新目录、下载和投稿时会访问 GitHub 及其分发服务。对方可能收到网络地址和请求信息。只有单独确认上传时才发送选定作品和投稿清单，不上传本机设置或回放。";
constexpr auto installNotice="先确认来源和许可。安装只接受地图与涂装数据。请备份个人作品。签名与校验不构成内容安全或权利保证。";
constexpr auto presetNotice="攀升和航天基地使用来源于《三角洲行动》的地图模型及贴图，权利归原权利人。本项目只许可自行创作的练习部署配置，限非商业使用。侵权反馈经核实后将采取下架、删除等措施。";
constexpr auto shareNotice="请仅分享有权公开的作品。投稿者须对授权、隐私和内容承担相应责任。不要提交私人信息、密钥、原游戏资源包或未获许可的素材。公开上传的内容可能被他人下载并保留。";
struct Consent {
    bool network=false,disclaimer=false,rights=false;
    void browse()const{require(network&&disclaimer,"请先阅读工坊声明并允许本次连接 GitHub。");}
    void install()const{require(disclaimer&&rights,"请先阅读工坊免责声明及本作品的使用条件。");}
    void share()const{require(disclaimer&&rights,"分享前请确认你有权分发所选内容。");}
};
inline bool slug(std::string_view id,size_t limit=64){
    return !id.empty()&&id.size()<=limit&&id.front()!='-'&&id.back()!='-'&&
           id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==id.npos;
}
inline bool githubName(std::string_view name){
    return !name.empty()&&name.size()<=39&&name.front()!='-'&&name.back()!='-'&&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")==name.npos;
}
inline bool clean(std::string_view name,size_t cap){
    if(name.empty()||name.size()>cap)return false;
    for(unsigned char c:name)if(c<32||c==127)return false;
    // Don't let the displayed filename or source be visually reversed.
    for(size_t i=0;i+2<name.size();++i){
        auto b=reinterpret_cast<const unsigned char*>(name.data()+i);
        if(b[0]==0xe2&&((b[1]==0x80&&b[2]>=0xaa&&b[2]<=0xae)||
                        (b[1]==0x81&&b[2]>=0xa6&&b[2]<=0xa9)))return false;
    }
    return true;
}
inline std::array<unsigned,3> version(std::string_view v){
    std::array<unsigned,3> out{};
    require(!v.empty()&&v.size()<=17,"工坊版本号无效。");
    for(int i=0;i<3;++i){
        auto end=v.find('.');
        require((i<2)==(end!=v.npos),"版本号应为三段整数。");
        auto n=v.substr(0,end);
        require(n.size()&&n.size()<=5&&(n.size()==1||n.front()!='0'),"工坊版本号无效。");
        auto result=std::from_chars(n.data(),n.data()+n.size(),out[i]);
        require(result.ec==std::errc()&&result.ptr==n.data()+n.size(),"工坊版本号无效。");
        if(i<2)v.remove_prefix(end+1);
    }
    return out;
}
inline string field(const Json& obj,const char* key,size_t max=96){
    require(obj.contains(key)&&obj.at(key).is_string(),"工坊字段缺失。");
    auto result=obj.at(key).get<string>();
    require(clean(result,max),"工坊字段格式不正确。");return result;
}
inline uint64_t count(const Json& obj,const char* key,uint64_t maximum){
    require(obj.contains(key)&&obj.at(key).is_number_unsigned(),"工坊文件大小或版本缺失。");
    auto n=obj.at(key).get<uint64_t>();require(n&&n<=maximum,"超过工坊限制。");return n;
}
inline int preset(std::string_view id){return id=="iceland"?1:id=="spacecenter"?2:0;}
struct Entry {
    string id,type,release,author,title,tag,file,hash,license;
    uint64_t bytes=0;
    Json info;
    int slot()const{return preset(id);}
    string url()const{return string(origin)+tag+"/"+file;}
    static Entry read(const Json& obj){
        require(obj.is_object()&&obj.size()==11,"未知工坊条目字段。");
        Entry e;
        e.id=field(obj,"id");e.type=field(obj,"type");e.release=field(obj,"version");
        e.author=field(obj,"author");e.title=field(obj,"title");e.tag=field(obj,"tag");
        e.file=field(obj,"file");e.hash=field(obj,"sha256");e.license=field(obj,"license");
        require(slug(e.id)&&githubName(e.author)&&air_seal::hexText(e.hash,64),"工坊作者或标识无效。");
        version(e.release);
        require((e.tag.starts_with("workshop-")||e.tag.starts_with("community-"))&&
            e.tag.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyz-.")==string::npos&&
            e.tag.find("..")==string::npos&&e.tag.back()!='.',"无效发布标签。");
        const auto& modes=obj.at("modes");
        if(int i=e.slot()){
            require(e.type=="preset"&&e.author=="Ts1ngyun"&&e.license=="Airshift-NC-1.0+third-party"&&
              e.title==catalog[i-1].title&&e.file==string("Airshift-")+catalog[i-1].id+"-"+e.release+".zip"&&
              modes==Json::array({"custom",i==1?"delivery":"stinger"}),"预设地图与当前训练模式不符。");
        }else{
            const bool map=e.type=="map";
            require((map||e.type=="paint")&&e.id.starts_with(map?"map-":"paint-")&&
              !e.id.starts_with("paint-local-")&&!e.id.starts_with("map-local-")&&
              e.file==e.id+"-"+e.release+(map?".airmap":".airpaint")&&
              modes==Json::array({map?"custom":"livery"})&&
              (e.license=="Airshift-NC-1.0"||e.license=="CC-BY-4.0"||e.license=="CC0-1.0"||
               e.license=="CC-BY-NC-4.0"),"只支持工坊地图和涂装。");
        }
        e.bytes=count(obj,"bytes",(e.slot()?1000:e.type=="map"?488:27)*M);
        e.info=obj;return e;
    }
};
struct Catalog {
    uint64_t revision=0;
    std::vector<Entry> entries;
    bool offline=false;
    string warning;
    const Entry* find(std::string_view id)const{
        for(const auto& e:entries)if(e.id==id)return &e;
        return nullptr;
    }
    static Catalog parse(const string& signedText){
        try{
            const auto data=air_seal::verified(signedText);
            require(data.size()==3&&data.at("schema")==1&&data.at("items").is_array()&&
                    data.at("items").size()<=512,"不支持的工坊目录版本。");
            Catalog c;c.revision=count(data,"revision",0x7fffffff);
            std::set<string> seen;
            for(const auto& row:data.at("items")){
                auto e=Entry::read(row);
                require(seen.insert(e.id).second,"条目标识重复。");
                c.entries.emplace_back(std::move(e));
            }
            return c;
        }catch(const Json::exception&){throw std::runtime_error("工坊目录无效。");}
    }
};
using Fetch=std::function<void(const string&,const fs::path&,uint64_t,const Progress&)>;
}
