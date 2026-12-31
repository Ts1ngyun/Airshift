#pragma once
#include "Terrain.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <charconv>
#include <iostream>
namespace ice {
// Read only the geometry of the trusted, bundled AIRMAP01 test fixture.
// MapLab separately validates full projects, textures and fingerprints.
inline air::MapLayoutPtr fixture(const std::filesystem::path& file){
    std::ifstream in(file,std::ios::binary);
    char magic[8]={};std::uint32_t length=0;
    in.read(magic,8).read(reinterpret_cast<char*>(&length),4);
    if(!in||std::string_view(magic,8)!="AIRMAP01"||length>4194304)throw std::runtime_error("Iceland header");
    std::string header(length,' ');
    in.read(header.data(),length);
    const auto group=header.find("\"surfaces\"");
    const auto begin=header.find('[',group),end=header.find(']',begin);
    if(!in||end==std::string::npos)throw std::runtime_error("Iceland surfaces");
    auto map=std::make_shared<air::MapLayout>();
    std::size_t v=air::MapLayout::maxTriangles*3,i=v;
    for(auto p=header.find('{',begin);p<end;p=header.find('{',p+1)){
        const auto close=header.find('}',p);
        if(close>end)throw std::runtime_error("Iceland mesh");
        auto field=[&](const char* name){
            const auto at=header.find(name,p),colon=header.find(':',at);
            auto start=header.find_first_not_of(" \n\t\r",colon+1);
            if(at>=close||colon>=close||start>=close)throw std::runtime_error("Iceland field");
            return start;
        };
        auto& s=map->meshes.emplace_back();
        const auto name=field("\"name\""),last=header.find('"',name+1);
        if(header[name]!='"'||last>=close)throw std::runtime_error("Iceland mesh name");
        s.name=header.substr(name+1,last-name-1);
        auto read=[&](auto& buffer,const char* key,std::size_t& limit){
            size_t count=0;
            const auto parsed=std::from_chars(header.data()+field(key),header.data()+close,count);
            if(parsed.ec!=std::errc{}||!count||count>limit)throw std::runtime_error("Iceland mesh size");
            limit-=count;buffer.resize(count);
            in.read(reinterpret_cast<char*>(buffer.data()),count*sizeof(buffer.front()));
            if(!in)throw std::runtime_error("Iceland data");
        };
        read(s.vertices,"\"vertices\"",v);
        read(s.indices,"\"indices\"",i);
        for(auto ix:s.indices)if(ix>=s.vertices.size())throw std::runtime_error("Iceland index");
    }
    if(map->meshes.empty())throw std::runtime_error("Iceland geometry");
    return map;
}
}
