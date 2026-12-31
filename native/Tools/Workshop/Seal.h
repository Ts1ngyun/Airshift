// MIT. Distribution envelope reader. CryptoKit is linked by the Apple host.
// No game process, user credentials, or keys from another product are used.
#pragma once
#include "../Desktop/MapPacks.h"
#include "../Desktop/Vendor/json/json.hpp"
#include "FlightTables.h"
#include "AirshiftKeys.h"  // private build output, not checked in
#include <span>
#include <sstream>

extern "C" int32_t air_gcm_open(const unsigned char*,const unsigned char*,size_t,
                                 const unsigned char*,size_t,unsigned char*);
extern "C" int32_t air_ed25519_verify(const unsigned char*,const unsigned char*,size_t,
                                      const unsigned char*);
namespace air_seal {
using namespace air_packs;
using Json=nlohmann::json;
using Key=std::array<unsigned char,32>;
inline std::string sha(std::string_view bytes){
    Hash h;h.add(bytes.data(),bytes.size());return h.finish();
}
inline bool hexText(std::string_view s,size_t n){
    return s.size()==n&&s.find_first_not_of("0123456789abcdef")==s.npos;
}
inline string readFile(const fs::path& path,uint64_t cap){
    require(plain(path),"需要本地常规文件。");
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    require(bool(f)&&f.tellg()>0&&uint64_t(f.tellg())<=cap,"文件大小无效。");
    string s(size_t(f.tellg()),'\0');
    f.seekg(0);
    require(bool(f.read(s.data(),std::streamsize(s.size())))&&f.peek()==EOF,"文件读取不完整。");
    return s;
}
inline Json parse(const string& bytes){
    require(bytes.size()&&bytes.size()<=2*M,"清单过大或为空。");
    try{
        std::vector<std::set<string>> seen;
        return Json::parse(bytes,[&](int depth,Json::parse_event_t event,Json& value){
            require(depth<15,"清单嵌套过深。");
            using Event=Json::parse_event_t;
            if(event==Event::object_start)seen.emplace_back();
            if(event==Event::key)require(!seen.empty()&&seen.back().emplace(value.get<string>()).second,"清单有重复字段。");
            if(event==Event::object_end)seen.pop_back();
            return true;
        });
    }catch(const Json::exception&){throw std::runtime_error("清单格式不正确。");}
}
inline Json verified(const string& source){
    const auto root=parse(source);
    require(root.is_object()&&root.size()==2&&root.contains("data")&&root.at("data").is_object()&&
            root.contains("ed25519")&&root.at("ed25519").is_string(),"工坊签名不完整。");
    const auto signature=root.at("ed25519").get<string>();
    require(hexText(signature,128),"工坊签名格式错误。");
    std::array<unsigned char,64> bytes{};
    const auto digit=[](char c){return c<='9'?c-'0':c-'a'+10;};
    for(size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<unsigned char>(16*digit(signature[i*2])+digit(signature[i*2+1]));
    // Restricted to integer and UTF-8 string metadata. Match release.py's
    // sorted-key JSON encoding independent of wire formatting.
    const auto data=root.at("data").dump();
    require(air_ed25519_verify(verifyKey.data(),reinterpret_cast<const unsigned char*>(data.data()),data.size(),bytes.data())==1,
            "工坊签名校验失败，已保留原来的内容。");
    return root.at("data");
}
// The caller only commits the completed output after all records authenticate.
// At most one plaintext block and one ciphertext block are retained here.
template<class Sink>
void decrypt(std::istream& input,uint64_t stored,const Key& key,std::string_view context,
             uint64_t expectedLimit,Sink sink){
    std::array<unsigned char,72> aad{};
    require(input.read(reinterpret_cast<char*>(aad.data()),36)&&std::memcmp(aad.data(),"ASGCM001",8)==0,
            "不支持的资源封装。");
    const uint64_t size=uint64_t(read32(&aad[8]))|(uint64_t(read32(&aad[12]))<<32);
    require(read32(&aad[16])==M&&size>0&&size<=expectedLimit&&stored==36+size+28*((size+M-1)/M),
            "资源长度不符。");
    Hash h;h.add(context.data(),context.size());
    const auto digest=h.raw();std::copy(digest.begin(),digest.end(),aad.begin()+36);
    const auto chunk=size_t(std::min<uint64_t>(M,size));
    ByteVec ciphertext(chunk+28),plainText(chunk);
    for(uint64_t offset=0;offset<size;offset+=M){
        const auto index=uint32_t(offset/M);
        for(size_t i=0;i<4;++i)aad[68+i]=uint8_t(index>>(8*i));
        const size_t count=std::min<uint64_t>(size-offset,M);
        require(bool(input.read(reinterpret_cast<char*>(ciphertext.data()),std::streamsize(count+28))),
                "加密资源不完整。");
        require(air_gcm_open(key.data(),ciphertext.data(),count+28,aad.data(),aad.size(),plainText.data())==1,
                "资源认证失败，请检查版本并重新下载。");
        sink(plainText.data(),count);
    }
}
inline void loadFlight(const fs::path& dir){
    const auto file=dir/"Flight.asdata";
    if(air::tables::active){
        require(air::tables::active->directory==dir.lexically_normal(),"已装入其他飞行数据。");
        return;
    }
    require(plain(file),"缺少飞行资源。");
    const auto stored=fs::file_size(file);
    std::ifstream src(file,std::ios::binary);
    string payload;
    decrypt(src,stored,flightKey,"Airshift/Flight/v1",8*M+24,
            [&](const unsigned char* data,size_t length){payload.append(reinterpret_cast<const char*>(data),length);});
    require(payload.starts_with("ASTABLE1")&&src.peek()==EOF,"飞行数据版本不符。");
    auto bank=std::make_shared<air::tables::Bank>();
    bank->directory=dir.lexically_normal();
    size_t at=8;
    for(const auto* name:{"curves.dat","ordnance.dat","profile.dat","keys.dat"}){
        require(at+4<=payload.size(),"飞行数据缺失。");
        const auto size=read32(reinterpret_cast<const unsigned char*>(payload.data()+at));
        at+=4;
        require(size&&size<=2*M&&size<=payload.size()-at,"飞行表长度无效。");
        bank->bytes.emplace(name,payload.substr(at,size));
        at+=size;
    }
    require(at==payload.size(),"飞行表包含未识别内容。");
    air::tables::active=std::move(bank);
}
}

namespace air_seal {
inline int unpackMap(Archive& z,const fs::path& file,const Progress& tick){
    require(z.envelope(),"请选择签名地图包。");
    const string header=z.storedText("AirshiftWorkshop.json",32768);
    const string notice=z.storedText("NOTICE.txt",65536);
    const auto meta=verified(header);
    const auto* payload=z.stored("Map.asg");
    const auto is=[&](const char* name,const auto& value){return meta.contains(name)&&meta.at(name)==value;};
    const int slot=is("id","iceland")?1:is("id","spacecenter")?2:0;
    require(slot&&is("schema",1)&&is("type","preset")&&is("author","Ts1ngyun")&&
            is("notice",sha(notice))&&is("license","Airshift-NC-1.0+third-party"),"工坊预设的声明或签名不符。");
    const auto& preset=catalog[slot-1];
    uint64_t expanded=0;
    for(auto& part:preset.parts)expanded+=part.size;
    require(is("base",preset.id)&&is("title",preset.title)&&is("routes",preset.routes)&&
            is("expanded",expanded)&&meta.contains("sha256")&&meta.at("sha256").is_string()&&
            meta.contains("bytes")&&meta.at("bytes").is_number_unsigned(),"训练部署与当前版本不符。");
    const auto raw=meta.at("bytes").get<uint64_t>();
    require(raw>0&&raw<1000*M,"工坊压缩包超出大小限制。");
    std::error_code ec;
    const auto free=fs::space(file.parent_path(),ec);
    require(!ec&&free.available>=raw+expanded+24*M,"本地空间不足，暂时无法校验并展开地图。");
    std::ofstream out(file,std::ios::binary);
    require(bool(out),"无法写入资源目录。");
    Hash h;uint64_t done=0;
    decrypt(z.positioned(*payload),payload->size,mapKey,header,raw,
       [&](const unsigned char* p,size_t n){
           out.write(reinterpret_cast<const char*>(p),n);
           require(out.good(),"展开地图时写入失败。");
           h.add(p,n);done+=n;
           report(tick,int(20*done/raw),"验证工坊地图");
       });
    out.close();
    require(out.good()&&done==raw&&is("sha256",h.finish()),"工坊地图数据不完整。");
    return slot;
}
inline void saveReceipt(const fs::path& home,Archive& package,int slot){
    const auto meta=verified(package.storedText("AirshiftWorkshop.json",32768));
    const auto id=slot==1?"iceland":"spacecenter";
    require(slot>=1&&slot<=2&&meta.at("id")==id&&meta.at("version").is_string(),"地图登记信息不完整。");
    const auto receipt=Json{{"id",id},{"sha256",catalog[slot-1].parts[2].sha},{"version",meta.at("version")}};
    saveText(home/"Workshop"/(string(id)+".json"),receipt.dump());
}
inline void setup(){
    air_packs::openEnvelope=&unpackMap;
    air_packs::receiptForEnvelope=&saveReceipt;
}
}
