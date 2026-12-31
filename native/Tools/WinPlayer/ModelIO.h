// Shared, bounded static geometry path for the native desktop editor.
// This header is also compiled by the data round-trip checks on macOS.
#pragma once
#include "../Desktop/MapReader.h"
#include "../MacPreview/MapLab/Vendor/ufbx.h"
#include <unordered_map>
namespace air_model {
using namespace air;
using std::vector;
using std::string;
using std::string_view;
namespace fs=std::filesystem;
using Image=MapLayout::Image;
#ifndef _WIN32
inline string pathText(const fs::path& p){return p.string();}
#endif
#include "WinModel.inl"
inline string geometryKey(const MapLayout& m){
    if(m.meshes.empty())return "frost-bay";
    air_packs::Hash book;
    auto record=[&](const void* p,uint64_t n){book.add(&n,sizeof(n));book.add(p,n);};
    for(auto& g:m.meshes){
        record(g.vertices.data(),g.vertices.size()*sizeof(Vertex));
        record(g.indices.data(),g.indices.size()*sizeof(uint32_t));
        record(g.texture.data(),g.texture.size());
    }
    for(auto& t:m.textures){
        record(t.name.data(),t.name.size());record(&t.width,sizeof(t.width));record(&t.height,sizeof(t.height));
        record(t.rgba.data(),t.rgba.size());
    }
    air_packs::Hash identity;identity.add(book.raw().data(),32);return identity.finish();
}
inline MapLayoutPtr importMesh(const fs::path& file,ImportSettings opt,ImportSummary& summary){
    const auto format=ext(file);
    ensure(format==".fbx"||format==".obj"||format==".glb"||format==".gltf","请选择 FBX、OBJ、GLB 或 glTF 2.0 静态模型。");
    ensure(opt.unit>=0&&opt.unit<=3&&opt.axis>=0&&opt.axis<=2&&opt.turns>=0&&opt.turns<=3,"模型参数有误。");
    auto raw=air_packs::doc::bytes(file,modelBytes);
    Builder b(file,opt);
    const bool gltf=format==".glb"||format==".gltf",obj=format==".obj";
    if(gltf){
        try{Bytes binary;gl::Reader reader(b,raw,format==".glb",binary);}
        catch(const J::exception&){throw std::runtime_error("请检查 glTF 模型及其配套文件。");}
    }else importUfbx(b,raw,obj);
    auto m=b.finish(obj,gltf);summary=b.summary;
    m->geometryKey=geometryKey(*m);return m;
}
// Only deployment fields are editable. Never accept geometry or resources from JS.
inline MapLayoutPtr update(const MapLayoutPtr& base,const J& plan){
    ensure(base&&plan.at("format")=="Airshift-MapLab"&&plan.at("version")==1,"无效的地图部署格式。");
    MapLayout header;header.geometryKey=base->geometryKey;
    air_packs::doc::plan(header,plan);
    auto result=std::make_shared<MapLayout>(*base);
    result->routes=std::move(header.routes);result->playerAGL=header.playerAGL;
    result->start=header.start;result->yaw=header.yaw;result->name=std::move(header.name);
    return result;
}
inline string encode(const MapLayout& m){
    static_assert(std::endian::native==std::endian::little&&sizeof(Vertex)==36);
    validateGeometry(m);
    ensure(geometryKey(m)==m.geometryKey,"地图数据发生变化，请重新打开。");
    auto meta=air_packs::doc::metadata(m);
    auto& meshes=meta["surfaces"]=J::array();auto& images=meta["images"]=J::array();
    size_t n=44;
    for(auto& g:m.meshes){
        meshes.push_back({{"name",g.name},{"texture",g.texture},{"vertices",g.vertices.size()},{"indices",g.indices.size()}});
        n+=g.vertices.size()*sizeof(Vertex)+g.indices.size()*4;
    }
    for(auto& t:m.textures){
        images.push_back({{"name",t.name},{"width",t.width},{"height",t.height}});n+=t.rgba.size();
    }
    const auto json=meta.dump();n+=json.size();
    ensure(json.size()<=maxJson&&n<=projectBytes,"完整地图超过保存上限，请降低贴图分辨率或简化网格。");
    string bytes="AIRMAP01";bytes.reserve(n);
    auto add=[&](const void* data,size_t count){bytes.append(reinterpret_cast<const char*>(data),count);};
    uint32_t size=uint32_t(json.size());add(&size,4);bytes+=json;
    for(auto& g:m.meshes){
        add(g.vertices.data(),g.vertices.size()*sizeof(Vertex));add(g.indices.data(),g.indices.size()*4);
    }
    for(auto& t:m.textures)add(t.rgba.data(),t.rgba.size());
    air_packs::Hash h;h.add(bytes.data(),bytes.size());add(h.raw().data(),32);
    ensure(bytes.size()==n,"地图长度校验失败。");return bytes;
}
inline MapLayoutPtr saveProject(const fs::path& home,const MapLayout& m){
    using namespace air_packs;
    const auto dir=home/"MapLab",dst=dir/"project.airmap",backup=dir/"previous.airmap";
    prepare(dir);auto path=dir/(".studio-"+nonce()+".tmp");
    struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove(p,ec);}} cleanup{path};
    saveText(path,encode(m));auto checked=doc::read(path);
    if(fs::exists(dst)){
        auto bytes=doc::bytes(dst,projectBytes);
        saveText(backup,string(reinterpret_cast<const char*>(bytes.data()),bytes.size()));
        ensure(air_packs::fingerprint(backup)==air_packs::fingerprint(dst),"备份原草稿失败。");
    }
#ifdef _WIN32
    ensure(MoveFileExW(path.c_str(),dst.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),"保存草稿失败，请检查剩余空间。");
#else
    fs::rename(path,dst);
#endif
    std::error_code ec;fs::remove(dir/"disabled",ec);
    ensure(!ec,"已保存个人地图，启用失败，请从自定义训练中选择。");
    return checked;
}
}
