// Portable reader for the Mac map workshop AIRMAP01 and its deployment overlay.
// Data only: neither a filename nor a URL is ever resolved from the header.
#pragma once
#include "PackSession.h"
#include "Vendor/json/json.hpp"
#include <cmath>
#include <bit>
#include <span>
#include <limits>
#include <string_view>

namespace air_packs {
namespace doc {
using Json=nlohmann::json;
using namespace air;
inline Json parse(const unsigned char* first,size_t n){
    require(n&&n<=4*M,"地图头超过 4 MiB。");
    try{
        auto root=Json::parse(first,first+n,[](int depth,Json::parse_event_t,Json&){
            require(depth<20,"地图配置嵌套过深。");return true;
        });
        require(root.is_object()&&root.at("version")==1&&root.at("format")=="Airshift-MapLab",
                "无法识别地图版本。");
        return root;
    }catch(const Json::exception&){throw std::runtime_error("地图配置格式有误。");}
}
inline const Json& list(const Json& j,size_t max){
    require(j.is_array()&&j.size()<=max,"地图条目数量不正确。");return j;
}
inline double number(const Json& j,double lo,double hi){
    require(j.is_number(),"地图数值格式不正确。");
    auto x=j.get<double>();require(x>=lo&&x<=hi,"地图数据超出范围。");return x;
}
inline size_t countOf(const Json& j,size_t max){
    require(j.is_number_integer(),"需要整数。");return size_t(number(j,1.,double(max)));
}
inline double heading(const Json& j){
    auto turn=std::fmod(std::fmod(number(j,-360.,360.),360.)+360.,360.);
    const auto q=std::round(turn*1.e8)/1.e8;return (q>=360.?0.:q)*air::rad;
}
inline Vec3 position(const Json& p,bool custom){
    require(list(p,3).size()==3,"地图坐标必须有三项。");
    double x=custom?MapLayout::radius:2992.,y=custom?MapLayout::radius:2392.;
    return {number(p[0],-x,x),number(p[1],-y,y),number(p[2],0.,2000.)};
}
inline constexpr std::pair<Unit,const char*> kinds[]={
    {Unit::Infantry,"infantry"},{Unit::AA,"aa"},{Unit::Tank,"tank"},{Unit::Hauler,"ifv"},
    {Unit::LightTank,"lightTank"},{Unit::Runner,"assault"},{Unit::Light,"light"},{Unit::Laser,"laser"}};
inline string unitCode(Unit kind){
    for(const auto& [type,id]:kinds)if(type==kind)return id;
    throw std::runtime_error("不支持此部署单位。");
}
inline bool title(const string& text){
    unsigned letters=0;bool visible=false;
    for(size_t k=0;k<text.size();++k){
        auto c=(unsigned char)text[k];
        if(c<32||c==127||(c==194&&k+1<text.size()&&(unsigned char)text[k+1]<160))return false;
        if((c&0xc0)!=0x80)letters+=1+(c>=240);
        visible|=c>32;
    }
    return visible&&letters<=48;
}
inline void plan(MapLayout& m,const Json& root){
    const bool custom=m.geometryKey!="frost-bay";
    require(m.geometryKey==root.at("geometry").get<string>(),"个人部署对应另一张地图。");
    m.name=root.at("mapName").get<string>();require(title(m.name),"地图名称格式无效。");
    const auto& p=root.at("player");
    m.playerAGL=number(p.at("heightAGL"),50.,1100.);
    m.yaw=heading(p.at("headingDegrees"));m.start=position(p.at("ground"),custom);
    m.routes.clear();
    for(const auto& row:list(root.at("routes"),MapLayout::maxRoutes)){
        auto& r=m.routes.emplace_back();
        const auto& code=row.at("unit");bool ok=false;
        for(const auto& [kind,id]:kinds)if(code==id){r.kind=kind;ok=true;break;}
        require(ok,"无法识别部署单位。");
        r.kph=number(row.at("speedKmh"),0.,r.kind==Unit::Laser?0.:r.kind==Unit::Infantry?25.:100.);
        r.respawn=number(row.at("respawnSeconds"),0.,300.);
        r.yaw=heading(row.at("headingDegrees"));
        r.loop=row.at("loop").get<bool>();
        require((!r.kph||r.kph>=1.)&&(!r.respawn||r.respawn>=1.),"无效速度或刷新时间。");
        for(const auto& pt:list(row.at("points"),MapLayout::maxWaypoints)){
            const auto a=position(pt,custom);
            if(!r.points.empty())require((r.points.back()-a).length()>.20,"相邻路径点太近。");
            r.points.push_back(a);
        }
        require(!r.points.empty()&&(r.kind!=Unit::Laser||(!r.loop&&r.points.size()==1)),"部署点无效。");
        if(r.loop&&r.points.size()>2)require((r.points.back()-r.points.front()).length()>.20,"环线首尾重合。");
    }
}
inline Json metadata(const MapLayout& m){
    auto point=[](Vec3 p){return Json::array({p.x,p.y,p.z});};
    Json routes=Json::array();
    for(const auto& r:m.routes){
        Json pts=Json::array();for(auto v:r.points)pts.push_back(point(v));
        routes.push_back({{"unit",unitCode(r.kind)},{"speedKmh",r.kph},{"respawnSeconds",r.respawn},
            {"headingDegrees",r.yaw/rad},{"loop",r.loop},{"points",pts}});
    }
    return {{"format","Airshift-MapLab"},{"version",1},{"mapName",m.name},{"geometry",m.geometryKey},
        {"axes","X north, Y east, Z up, metres"},
        {"player",{{"ground",point(m.start)},{"heightAGL",m.playerAGL},{"headingDegrees",m.yaw/rad}}},
        {"routes",routes}};
}
inline ByteVec bytes(const fs::path& p,size_t cap){
    require(plain(p),"找不到地图文件。");std::ifstream f(p,std::ios::binary|std::ios::ate);
    require(bool(f)&&f.tellg()>0&&uint64_t(f.tellg())<=cap,"地图文件大小超出限制。");
    ByteVec b(static_cast<size_t>(f.tellg()));f.seekg(0);
    require(bool(f.read((char*)b.data(),b.size())),"地图文件读取失败。");return b;
}
inline Layout read(const fs::path& p){
    static_assert(std::endian::native==std::endian::little&&sizeof(Vertex)==36);
    try{
        auto file=bytes(p,488*M);
        require(file.size()>=44&&!std::memcmp(file.data(),"AIRMAP01",8),"请选择有效的 Airshift 地图文件。");
        Hash whole;whole.add(file.data(),file.size()-32);
        require(whole.finish()==hex(file.data()+file.size()-32),"地图校验失败。");
        size_t n=read32(file.data()+8);
        require(n<=file.size()-44,"地图头损坏。");
        const auto root=parse(file.data()+12,n);
        std::span<const unsigned char> b(file.data()+12+n,file.size()-44-n);
        auto layout=std::make_shared<MapLayout>();auto& m=*layout;
        m.geometryKey=root.at("geometry").get<string>();
        require(m.geometryKey=="frost-bay"||m.geometryKey.size()==64,"地图缺少地形标识。");
        plan(m,root);Hash tag;
        auto record=[&](const void* data,uint64_t size){tag.add(&size,sizeof(size));tag.add(data,size);};
        auto take=[&](auto& values,size_t count){
            using T=typename std::decay_t<decltype(values)>::value_type;
            require(count&&count<=b.size()/sizeof(T),"地图数据截断。");
            auto len=count*sizeof(T);values.resize(count);std::memcpy(values.data(),b.data(),len);
            record(b.data(),len);b=b.subspan(len);
        };
        constexpr size_t limit=MapLayout::maxTriangles*3;
        size_t vertices=0,indices=0,textureBytes=0;
        for(const auto& row:list(root.at("surfaces"),2048)){
            auto& g=m.meshes.emplace_back();g.name=row.at("name").get<string>();g.texture=row.at("texture").get<string>();
            size_t nv=countOf(row.at("vertices"),limit),ni=countOf(row.at("indices"),limit);
            vertices+=nv;indices+=ni;
            require(g.name.size()<=128&&g.texture.size()<=64&&vertices<=limit&&indices<=limit&&ni%3==0,"网格数量或名称有误。");
            take(g.vertices,nv);take(g.indices,ni);record(g.texture.data(),g.texture.size());
            for(auto i:g.indices)require(i<nv,"模型索引越界。");
            for(const auto& v:g.vertices){
                const double len=double(v.nx)*v.nx+double(v.ny)*v.ny+double(v.nz)*v.nz;
                require(std::abs(v.x)<=MapLayout::radius&&std::abs(v.y)<=MapLayout::radius&&v.z>=0.&&v.z<=2000.&&
                    std::abs(v.u)<1.e6&&std::abs(v.v)<1.e6&&len>.01&&len<4.,"模型坐标或法线无效。");
            }
        }
        std::set<string> names;bool chart=false;
        for(const auto& row:list(root.at("images"),192)){
            auto& t=m.textures.emplace_back();t.name=row.at("name").get<string>();
            t.width=unsigned(countOf(row.at("width"),4096));t.height=unsigned(countOf(row.at("height"),4096));
            const bool tile=tacticalHalf(t.name)>0.;
            require(t.name.starts_with("MapLab_")&&t.name.size()>7&&t.name.size()<=64&&names.insert(t.name).second&&
                (tile?(!chart&&t.width>=2&&t.width==t.height):t.name.find_first_not_of("0123456789",7)==string::npos),
                "贴图信息不完整。");
            chart|=tile;
            auto count=size_t(t.width)*t.height*4;
            textureBytes+=count;require(textureBytes<=256*M,"贴图超过 256 MiB。");
            record(t.name.data(),t.name.size());record(&t.width,sizeof(t.width));record(&t.height,sizeof(t.height));
            take(t.rgba,count);
        }
        require(b.empty(),"地图有多余数据。");
        for(const auto& g:m.meshes)
            require(g.texture=="Scenery"||(names.contains(g.texture)&&!tacticalHalf(g.texture)),"无效贴图引用。");
        // Workshop v1 runs the binary geometry digest through hashText once more.
        Hash identity;identity.add(tag.raw().data(),32);
        require((m.meshes.empty()?"frost-bay":identity.finish())==m.geometryKey,"地图地形校验未通过。");
        return layout;
    }catch(const Json::exception&){throw std::runtime_error("地图文件缺少必要字段。");}
}
inline Layout overlay(const Layout& base,const fs::path& p){
    try{
        auto file=bytes(p,4*M);auto root=parse(file.data(),file.size());
        auto m=base?std::make_shared<MapLayout>(*base):std::make_shared<MapLayout>();
        if(!base)m->geometryKey="frost-bay";
        if(m->geometryKey==catalog[1].key&&root.at("geometry")==campusDraftV1)
            root["geometry"]=m->geometryKey;
        plan(*m,root);return m;
    }catch(const Json::exception&){throw std::runtime_error("请检查个人部署文件的字段。");}
}
inline int selected(const fs::path& home){
    auto folder=home/"MapLab",p=folder/"disabled";
    if(!plain(p))return plain(folder/"project.airmap")?3:0;
    auto chars=bytes(p,128);string id(chars.begin(),chars.end());
    if(id=="Workshop\n")return 4;
    for(int i=0;i<2;++i)if(id==string(catalog[i].id)+"\n")return i+1;
    return 0;
}
inline Layout choose(const fs::path& home,int id,bool save=true){
    require(id>=0&&id<=4,"未知地图。");Layout m;
    if(id==3)m=read(home/"MapLab"/"project.airmap");
    if(id==4)m=read(lastUser(home));
    if(id==1||id==2){require(ready(home,id),"请先导入地图 ZIP。");m=verify(read,baseFile(home,id),id);}
    if(save){
        auto state=home/"MapLab"/"disabled";
        if(id==3){std::error_code ec;fs::remove(state,ec);require(!ec,"无法更新地图选择。");}
        else saveText(state,id==4?"Workshop\n":id?string(catalog[id-1].id)+"\n":"Frost Bay\n");
    }
    return m;
}
} // doc
} // air_packs
