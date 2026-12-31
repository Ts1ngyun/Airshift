// Shared Win32 / macOS offline map store. Only constant file names are written.
// Never run an archiver, scripts or programs from an import.
#pragma once
#include "MapCatalog.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <zlib.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#else
#include <CommonCrypto/CommonDigest.h>
#endif
namespace air_packs {
namespace fs=std::filesystem;
using std::string;
// A previously shipped Space Center terrain has the same ground mesh and
// coordinate system, with an earlier wall layout. Recognise it only for
// deployment compatibility and export restrictions. Package verification
// and the high-detail renderer still require the exact current content.
inline constexpr std::string_view campusDraftV1="6ba5c47adee6d8d36f7737140026ecd4f86d42d250fa84cdbf42ec40f5d2fa03";
inline int deploymentBase(std::string_view key){
    if(key==campusDraftV1)return 2;
    for(int i=0;i<2;++i)if(key==catalog[i].key)return i+1;
    return 0;
}
inline bool deploymentMatches(std::string_view base,std::string_view overlay){
    return base==overlay||(base==catalog[1].key&&overlay==campusDraftV1);
}
using ByteVec=std::vector<unsigned char>;
using Progress=std::function<void(int,const string&)>;
constexpr uint64_t M=1u<<20;
inline void require(bool flag,const char* text){if(!flag)throw std::runtime_error(text);}
inline void report(const Progress& cb,int value,const string& s){if(cb)cb(std::clamp(value,0,100),s);}
inline string hex(const unsigned char* x,size_t n=32){
    constexpr char alphabet[]="0123456789abcdef";string s;s.reserve(2*n);
    for(size_t i=0;i<n;++i){s+=alphabet[x[i]>>4];s+=alphabet[x[i]&15];}return s;
}
class Hash {
#ifdef _WIN32
    BCRYPT_ALG_HANDLE provider=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
public:
    Hash(){
        require(BCryptOpenAlgorithmProvider(&provider,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0,"无法启动 SHA-256。");
        if(BCryptCreateHash(provider,&hash,nullptr,0,nullptr,0,0)!=0){
            BCryptCloseAlgorithmProvider(provider,0);throw std::runtime_error("无法校验地图。");
        }
    }
    ~Hash(){BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(provider,0);}
    void add(const void* p,size_t n){if(n)require(n<0xffffffffu&&BCryptHashData(hash,(PUCHAR)p,ULONG(n),0)==0,"地图数据校验失败。");}
    std::array<unsigned char,32> raw(){std::array<unsigned char,32> d{};require(BCryptFinishHash(hash,d.data(),32,0)==0,"地图摘要读取失败。");return d;}
#else
    CC_SHA256_CTX ctx;
public:
    Hash(){CC_SHA256_Init(&ctx);}
    void add(const void* p,size_t n){if(n)require(n<0xffffffffu&&CC_SHA256_Update(&ctx,p,CC_LONG(n))==1,"地图数据校验失败。");}
    std::array<unsigned char,32> raw(){std::array<unsigned char,32> d{};CC_SHA256_Final(d.data(),&ctx);return d;}
#endif
    string finish(){return hex(raw().data());}
    Hash(const Hash&)=delete;
    Hash& operator=(const Hash&)=delete;
};
inline bool plain(const fs::path& p,bool dir=false){
    std::error_code ec;auto st=fs::symlink_status(p,ec);
    if(ec||fs::is_symlink(st)||!(dir?fs::is_directory(st):fs::is_regular_file(st)))return false;
#ifdef _WIN32
    const auto attr=GetFileAttributesW(p.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return false;
#endif
    return true;
}
inline string fingerprint(const fs::path& p){
    Hash h;std::ifstream f(p,std::ios::binary);ByteVec buf(512*1024);
    require(bool(f),"无法打开地图文件。");
    while(f){f.read((char*)buf.data(),buf.size());h.add(buf.data(),size_t(f.gcount()));}
    require(f.eof()&&!f.bad(),"地图读取中断。");return h.finish();
}
inline void prepare(const fs::path& dir){
    std::error_code ec;
    if(!plain(dir,true))fs::create_directory(dir,ec);
    require(!ec&&plain(dir,true),"无法创建本地地图目录。请检查写入权限。");
}
inline string nonce(){
    static std::atomic_uint32_t n=0;
    return std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(++n);
}
// 0.2.9 used the same geometry and deployment, without the new surface bank.
// Old and new packages keep their own immutable record and directory. Prefer
// the new version, even after a subsequent import of the older archive.
inline constexpr MapPack previousCampus=[]{
    auto value=catalog[1];
    value.tag="31f556abaaa33159";
    value.parts[0]={"AirshiftMap.json",610ULL,"31f556abaaa33159811921a12cbe4cdb58ad714b48069322cb48cf25fd2f25ba"};
    value.parts[4]={"SpaceCenter.hdtex",174774100ULL,"a1fc083748e67b8f59064abc25841fed00507e9ccd67fbbfae389be978719041"};
    return value;
}();
inline fs::path folderFor(const fs::path& home,const MapPack& def){
    return home/"Maps"/(string(def.id)+"-"+def.tag);
}
inline bool verifiedAt(const fs::path& dir,const MapPack& def,bool full){
    if(!plain(dir,true))return false;
    for(const Entry& e:def.parts){
        const auto p=dir/e.name;std::error_code ec;
        if(!plain(p)||fs::file_size(p,ec)!=e.size||ec)return false;
        if(full&&fingerprint(p)!=e.sha)return false;
    }
    return true;
}
inline fs::path directory(const fs::path& home,int slot){
    if(slot<1||slot>2)return {};
    const auto path=folderFor(home,catalog[slot-1]);
    if(slot==2&&plain(home/"Maps",true)&&!verifiedAt(path,catalog[1],false)){
        const auto old=folderFor(home,previousCampus);
        if(verifiedAt(old,previousCampus,false))return old;
    }
    return path;
}
inline bool readyAt(const fs::path& dir,int id,bool full=false){
    if(id<1||id>2)return false;
    return verifiedAt(dir,catalog[id-1],full)||(id==2&&verifiedAt(dir,previousCampus,full));
}
inline bool ready(const fs::path& home,int id,bool full=false){
    return plain(home/"Maps",true)&&readyAt(directory(home,id),id,full);
}
inline int identify(std::string_view id){
    for(int i=0;i<2;++i)if(catalog[i].id==id)return i+1;
    return 0;
}
inline fs::path baseFile(const fs::path& home,int id){
    if(id<1||id>2)return {};
    return directory(home,id)/catalog[id-1].parts[2].name;
}
inline uint16_t read16(const unsigned char* d){return uint16_t(d[0]|(uint16_t(d[1])<<8));}
inline uint32_t read32(const unsigned char* d){return uint32_t(read16(d))|uint32_t(read16(d+2))<<16;}
struct Part {
    string name;
    uint64_t start=0,packed=0,size=0;
    uint32_t crc=0;
    uint16_t method=0;
};
class Archive {
    std::ifstream f;
    uint64_t length=0;
    void load(void* p,size_t n){
        require(bool(f.read(static_cast<char*>(p),std::streamsize(n))),"ZIP 读取中断，请重新复制完整文件。");
    }
    ByteVec get(uint64_t at,uint64_t n){
        require(n<=2*M&&at<=length&&n<=length-at,"ZIP 结构异常。");
        ByteVec b((size_t)n);f.seekg(std::streamoff(at));load(b.data(),b.size());return b;
    }
    static bool safe(std::string_view name){
        if(name.empty()||name.size()>640||name.front()=='/'||name.find_first_of("\\:")!=string::npos)return false;
        for(auto c:name)if((unsigned char)c<32u||c==127)return false;
        while(!name.empty()){
            const auto i=name.find('/');const auto seg=name.substr(0,i);
            if(seg.empty()||seg=="."||seg==".."||seg.back()==' '||seg.back()=='.')return false;
            if(i==string::npos)break;
            name.remove_prefix(i+1);
        }return true;
    }
    void scan(){
        require(length>=22&&length<=1800*M,"请选择完整的 Airshift 地图 ZIP，单包上限为 1800 MiB。");
        const auto tail=get(length-std::min<uint64_t>(length,65557),std::min<uint64_t>(length,65557));
        int i=int(tail.size())-22;
        for(;i>=0;--i)if(read32(&tail[i])==0x06054b50&&i+22+read16(&tail[i+20])==int(tail.size()))break;
        require(i>=0,"没有找到 ZIP 目录，请确认文件已下载完整。");
        auto* footer=&tail[i];unsigned entries=read16(footer+10);
        uint64_t size=read32(footer+12),at=read32(footer+16);
        require(!read32(footer+4)&&entries==read16(footer+8)&&entries&&entries<=40&&size>=46&&at+size==length-tail.size()+i,
                "这里只能导入 Airshift 地图包或打包的 .airmap。请勿选择原始资源包或游戏本体。");
        auto list=get(at,size);size_t off=0;uint64_t total=0;
        std::set<string> names;std::vector<std::pair<uint64_t,uint64_t>> spans;
        for(unsigned j=0;j<entries;++j){
            require(off+46<=size,"ZIP 目录不完整。");
            const auto* h=list.data()+off;
            const uint16_t flags=read16(h+8),len=read16(h+28),method=read16(h+10);
            const uint64_t packed=read32(h+20),raw=read32(h+24),offset=read32(h+42);
            const uint32_t crc=read32(h+16),mode=(read32(h+38)>>16)&0170000;
            require(read32(h)==0x02014b50&&(flags&~0x080eu)==0&&(method==0||method==8)&&!read16(h+34)
                &&(mode==0||mode==0100000||mode==0040000),"不接受加密、多卷、链接或不支持的 ZIP 格式。");
            off+=46ull+len+read16(h+30)+read16(h+32);
            require(off<=size&&len&&len<=640,"ZIP 文件名异常。");
            const string original((const char*)h+46,len);
            require(safe(original),"地图 ZIP 含有无效路径。");
            const auto lh=get(offset,30);
            require(read32(lh.data())==0x04034b50&&read16(lh.data()+6)==flags&&read16(lh.data()+8)==method&&read16(lh.data()+26)==len,
                    "ZIP 文件记录不一致。");
            if(!(flags&8))require(read32(lh.data()+14)==crc&&read32(lh.data()+18)==packed&&read32(lh.data()+22)==raw,"ZIP 数据长度不一致。");
            const auto rn=get(offset+30,len);
            require(original==string((char*)rn.data(),rn.size()),"ZIP 目录与内容不一致。");
            const auto start=offset+30+len+read16(lh.data()+28);
            require(start+packed<=at&&raw<=960*M&&(total+=raw)<=1630*M&&(method!=0||packed==raw),"ZIP 条目超出地图容量。");
            spans.emplace_back(offset,start+packed);
            if(original.back()=='/'){require(raw==0,"无效文件夹。");continue;}
            const auto filename=original.substr(original.find_last_of('/')+1);
            if(filename==".DS_Store"||original.starts_with("__MACOSX/")||filename.starts_with("._")){
                require(raw<=M,"ZIP 附加信息过大。");continue;
            }
            require(mode!=0040000&&raw&&packed&&packed<=1000*M&&names.emplace(filename).second,"地图包有空文件或重复条目。");
            parts.push_back({filename,start,packed,raw,crc,method});
        }
        require(off==size&&!parts.empty(),"未找到可导入的地图。");
        std::sort(spans.begin(),spans.end());
        for(size_t j=1;j<spans.size();++j)require(spans[j-1].second<=spans[j].first,"ZIP 条目重叠。");
    }
public:
    std::vector<Part> parts;
    explicit Archive(const fs::path& path){
        require(plain(path),"请选择本地地图文件。");
        f.open(path,std::ios::binary|std::ios::ate);
        require(bool(f)&&f.tellg()>0,"无法打开地图 ZIP。");
        length=uint64_t(f.tellg());scan();
    }
    const Part* stored(std::string_view name)const{
        for(const auto& item:parts)if(item.name==name&&item.method==0&&item.packed==item.size)return &item;
        return nullptr;
    }
    bool envelope()const{return parts.size()==3&&stored("Map.asg")&&stored("AirshiftWorkshop.json")&&stored("NOTICE.txt");}
    string storedText(std::string_view name,uint64_t limit){
        const auto* item=stored(name);
        require(item&&item->size<=limit,"资源包说明缺失或过大。");
        const auto data=get(item->start,item->size);
        require(crc32(0,data.data(),unsigned(data.size()))==item->crc,"资源说明损坏。");
        return string(data.begin(),data.end());
    }
    std::istream& positioned(const Part& part){
        f.seekg(std::streamoff(part.start));require(bool(f),"资源包不可读。");return f;
    }
    bool matches(const MapPack& def)const{
        return parts.size()==5&&std::all_of(std::begin(def.parts),std::end(def.parts),[&](const auto& item){
            return std::any_of(parts.begin(),parts.end(),[&](const auto& p){return p.name==item.name&&p.size==item.size;});
        });
    }
    int identifyMap()const{
        if(parts.size()==1&&parts[0].size<=488*M){
            auto name=parts.front().name;
            for(auto& c:name)if(c>='A'&&c<='Z')c+=32;
            if(name.ends_with(".airmap"))return 4;
        }
        for(int i=0;i<2;++i)if(matches(catalog[i]))return i+1;
        if(matches(previousCampus))return 2;
        throw std::runtime_error("此 ZIP 与地图包版本不匹配。请选择兼容的攀升、航天基地或只包含一张 .airmap 的 ZIP。");
    }
    // All files are streamed with a tight per-entry bound. ZIP paths never
    // participate in creating output names, even for a custom workshop map.
    string unpack(const Part& p,const fs::path& target,const std::function<void(size_t)>& progress){
        f.seekg(std::streamoff(p.start));
        std::ofstream out(target,std::ios::binary);require(bool(out),"无法写入地图暂存目录。");
        uint64_t left=p.packed,done=0;uint32_t crc=0;Hash hash;
        ByteVec in(M/4),buf(M/4);
        auto emit=[&](unsigned char* d,size_t n){
            require(n<=p.size-done,"ZIP 展开内容超过记录长度。");
            if(!n)return;
            require(bool(out.write((const char*)d,n)),"地图写入失败，请检查剩余空间。");
            hash.add(d,n);crc=uint32_t(crc32(crc,d,unsigned(n)));done+=n;progress(n);
        };
        if(!p.method){
            while(left){auto n=std::min<uint64_t>(in.size(),left);load(in.data(),n);left-=n;emit(in.data(),n);}
        }else{
            z_stream s{};
            require(inflateInit2(&s,-MAX_WBITS)==Z_OK,"无法初始化 ZIP 读取器。");
            struct End {z_stream& s;~End(){inflateEnd(&s);}} guard{s};
            for(;;){
                if(!s.avail_in&&left){
                    const auto n=std::min<uint64_t>(in.size(),left);load(in.data(),n);left-=n;
                    s.next_in=in.data();s.avail_in=(uInt)n;
                }
                const auto before=s.avail_in;s.next_out=buf.data();s.avail_out=(uInt)buf.size();
                auto status=inflate(&s,Z_NO_FLUSH);
                emit(buf.data(),buf.size()-s.avail_out);
                if(status==Z_STREAM_END)break;
                require(status==Z_OK&&(s.avail_in!=before||s.avail_out<buf.size()),"ZIP 压缩数据损坏。");
            }
            require(!left&&!s.avail_in,"ZIP 条目有多余内容。");
        }
        out.close();require(out.good()&&done==p.size&&crc==p.crc,"地图数据校验失败，请重新复制 ZIP。");
        return hash.finish();
    }
};
// A desktop host may register its platform verifier once at startup.
// No decoder or key is embedded in the portable ZIP reader.
using Unwrap=int(*)(Archive&,const fs::path&,const Progress&);
inline Unwrap openEnvelope=nullptr;
// Keep the installed version in a separate receipt even when the native
// file picker, rather than the network client, was used for installation.
using OnInstalled=void(*)(const fs::path&,Archive&,int);
inline OnInstalled receiptForEnvelope=nullptr;
struct Stage {
    fs::path path;
    explicit Stage(const fs::path& parent){
        require(plain(parent,true),"暂存位置不可用。");
        path=parent/(".pending-"+nonce());
        std::error_code ec;
        require(fs::create_directory(path,ec)&&!ec,"无法建立工坊临时目录。");
        fs::permissions(path,fs::perms::owner_all,fs::perm_options::replace,ec);
#ifndef _WIN32
        if(ec){fs::remove(path,ec);throw std::runtime_error("无法保护暂存目录。");}
#endif
    }
    Stage(const Stage&)=delete;
    Stage& operator=(const Stage&)=delete;
    ~Stage(){if(!path.empty()){std::error_code ec;fs::remove_all(path,ec);}}
};
struct Result {
    int slot=0;fs::path file;bool reused=false;
};
// The caller reopens the document with the same full geometry validator used
// by the workshop before switching the selected map or changing settings.
template<class Validator>
Result install(const fs::path& home,const fs::path& zip,Validator validate,const Progress& cb={}){
    report(cb,0,"检查地图包");
    require(plain(home,true),"请使用本机资料目录。");
    Archive outer(zip);
    std::unique_ptr<Stage> staging;
    std::unique_ptr<Archive> inner;
    int expected=0;
    if(outer.envelope()){
        require(openEnvelope,"请使用支持签名工坊包的版本。");
        require(plain(home,true),"请使用本机资料目录。");
        prepare(home/"Maps");
        if(receiptForEnvelope)prepare(home/"Workshop");
        staging=std::make_unique<Stage>(home/"Maps");
        const auto file=staging->path/"payload.zip";
        expected=openEnvelope(outer,file,cb);
        require(expected==1||expected==2,"未知工坊预设。");
        inner=std::make_unique<Archive>(file);
    }
    Archive& z=inner?*inner:outer;
    const int id=z.identifyMap();
    require(!expected||expected==id,"工坊预设与地图不符。");
    const MapPack* def=id==4?nullptr:id==2&&z.matches(previousCampus)?&previousCampus:&catalog[id-1];
    const auto root=home/"Maps";prepare(root);
    std::error_code ec;
    const auto free=fs::space(root,ec);uint64_t amount=0;
    for(auto& e:z.parts)amount+=e.size;
    require(ec||free.available>=amount+16*M,"磁盘空间不足。请为航天基地预留 1.8 GB，攀升预留 0.8 GB。");
    struct Folder {
        fs::path path;
        ~Folder(){if(!path.empty()){std::error_code e;fs::remove_all(path,e);}}
    };
    auto tmp=root/(".install-"+nonce());
    require(fs::create_directory(tmp,ec)&&!ec,"无法建立地图暂存目录。");
    Folder stage{tmp};
    string custom;
    int last=-1;uint64_t expanded=0;
    for(const auto& p:z.parts){
        const Entry* match=nullptr;
        if(def)for(auto& item:def->parts)if(p.name==item.name)match=&item;
        require(id==4||match,"地图条目与清单不一致。");
        const string name=match?match->name:"Workshop.airmap";
        const string label=id==4?"个人地图":catalog[id-1].title;
        const auto h=z.unpack(p,tmp/name,[&](size_t n){
            expanded+=n;int now=int(expanded*87/amount);
            if(now!=last){last=now;report(cb,expected?20+now*67/87:now,label);}
        });
        if(!match)custom=h;else require(h==match->sha,"地图版本或校验值不符。原有地图已保留。");
    }
    report(cb,89,"核对地形、出生点和路线");
    const string name=id==4?"Workshop.airmap":catalog[id-1].parts[2].name;
    validate(tmp/name,id);
    const fs::path target=id==4?root/("Workshop-"+custom):folderFor(home,*def);
    bool reused=false;
    if(fs::exists(target,ec)){
        require(plain(target,true),"地图目录不可用。");
        const auto file=target/name;
        reused=id==4?(plain(file)&&fs::file_size(file)==amount&&fingerprint(file)==custom):verifiedAt(target,*def,true);
    }
    report(cb,98,"启用地图");
    if(!reused){
        fs::path backup;
        if(fs::exists(target,ec)){
            backup=root/(".previous-"+nonce());
            fs::rename(target,backup,ec);
            require(!ec,"当前地图被占用，未替换本地版本。");
        }
        fs::rename(tmp,target,ec);
        if(ec){
            if(!backup.empty()){std::error_code restore;fs::rename(backup,target,restore);}
            throw std::runtime_error("地图安装失败，请检查本地目录权限。");
        }
        stage.path.clear();
    }
    if(expected&&receiptForEnvelope)receiptForEnvelope(home,outer,id);
    report(cb,100,"已导入");
    return {id,target/name,reused};
}
inline fs::path lastUser(const fs::path& home){
    const auto p=home/"MapLab"/"imported.txt";std::error_code ec;
    if(!plain(p)||fs::file_size(p,ec)!=64||ec)return {};
    std::ifstream f(p,std::ios::binary);string id(64,' ');
    if(!f.read(id.data(),64)||id.find_first_not_of("0123456789abcdef")!=string::npos)return {};
    const auto dir=home/"Maps"/("Workshop-"+id);
    if(!plain(home/"Maps",true)||!plain(dir,true)||!plain(dir/"Workshop.airmap"))return {};
    return dir/"Workshop.airmap";
}
inline void saveText(const fs::path& file,const string& data){
    prepare(file.parent_path());
    const auto tmp=file.parent_path()/(".choose-"+nonce());
    std::ofstream f(tmp,std::ios::binary);f<<data;f.close();
    bool ok=bool(f);
    if(ok){
#ifdef _WIN32
        ok=MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
#else
        std::error_code e;fs::rename(tmp,file,e);ok=!e;
#endif
    }
    if(!ok){std::error_code e;fs::remove(tmp,e);throw std::runtime_error("地图选择未能保存。");}
}
inline void remember(const fs::path& home,const Result& r){
    if(r.slot==4){
        auto dir=r.file.parent_path().filename().string();
        require(dir.starts_with("Workshop-")&&dir.size()==73,"个人地图标识有误。");
        saveText(home/"MapLab"/"imported.txt",dir.substr(9));
    }
    saveText(home/"MapLab"/"disabled",r.slot==4?"Workshop\n":string(catalog[r.slot-1].id)+"\n");
}
} // air_packs
