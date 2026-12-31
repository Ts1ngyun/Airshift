// Airshift | MIT. Display-only copy, shared by the Metal HUD, AppKit editors
// and the local hangar. No translated string flows back into the simulator.
#pragma once
#include "../Desktop/Vendor/json/json.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace air_copy {
using std::string;
using std::string_view;
using Json=nlohmann::json;
struct Book {
    Json source=nullptr;
    std::map<string,string,std::less<>> lines;
    std::map<unsigned,std::vector<string>> parts;
    bool selected=false;
    bool active()const{return selected&&!lines.empty();}
    static unsigned prefix(string_view s){
        if(s.size()<3)return 0;
        return (unsigned((unsigned char)s[0])<<16)|(unsigned((unsigned char)s[1])<<8)|(unsigned char)s[2];
    }
    // Only the installed, signed application bundle supplies this file.
    // Never parse workshop files, a network response or a saved user string.
    bool load(const std::filesystem::path& file){
        *this={};
        try{
            std::ifstream input(file,std::ios::binary|std::ios::ate);
            if(!input||input.tellg()<=0||input.tellg()>1024*1024)return false;
            input.seekg(0);
            Book next;
            auto& data=next.source;input>>data;
            const auto& words=data.at("messages");const auto& compounds=data.at("parts");
            if(!words.is_object()||words.empty()||!compounds.is_array())return false;
            for(auto it=words.begin();it!=words.end();++it){
                const auto& v=it.value().get_ref<const string&>();
                if(v.empty()||it.key().empty()||it.key().size()>4096||v.size()>4096)return false;
                next.lines.emplace(it.key(),v);
            }
            for(auto& entry:compounds){
                const auto& key=entry.get_ref<const string&>();
                if(key.size()<6||!next.lines.contains(key))return false;
                next.parts[prefix(key)].push_back(key);
            }
            for(auto& [_,list]:next.parts)
                std::sort(list.begin(),list.end(),[](auto& a,auto& b){return a.size()>b.size();});
            *this=std::move(next);return true;
        }catch(const std::exception&){return false;}
    }
    // The only two variable numeric sentences are already formatted by the
    // simulator. Copy the numeric substring literally. Never pass resource
    // strings as printf formats, even from our own bundle.
    string number(string_view s,string_view original)const{
        constexpr string_view marker="%.1f";
        const auto at=original.find(marker);
        const auto tail=original.substr(at+marker.size());
        if(!s.starts_with(original.substr(0,at))||!s.ends_with(tail)||s.size()<=at+tail.size())return {};
        const auto value=s.substr(at,s.size()-at-tail.size());
        if(value.find_first_not_of("0123456789.-")!=string_view::npos)return {};
        const auto it=lines.find(original);
        if(it==lines.end())return {};
        auto result=it->second;
        const auto mark=result.find(marker);
        if(mark==string::npos)return {};
        result.replace(mark,marker.size(),value);
        return result;
    }
    string render(string_view raw)const{
        if(!active()||raw.size()<4)return string(raw);
        if(auto it=lines.find(raw);it!=lines.end())return it->second;
        if(raw.starts_with("超出外沿 ")){
            if(auto r=number(raw,"超出外沿 %.1f m，罚时 4 秒，连穿中断。");!r.empty())return r;
        }else if(raw.starts_with("距离穿心区还差 ")){
            if(auto r=number(raw,"距离穿心区还差 %.1f m。");!r.empty())return r;
        }
        // The collision report is the sole use of the two-character prefix.
        const bool hit=raw.starts_with("与 ")&&raw.ends_with(" 相撞，耐久耗尽。");
        string out;
        if(hit){out="和 ";raw.remove_prefix(string_view("与 ").size());}
        size_t old=0;
        for(size_t i=0;i+6<=raw.size();){
            const unsigned char ch=raw[i];
            if((ch&0xc0)==0x80){++i;continue;}
            const auto it=parts.find(prefix(raw.substr(i)));
            bool match=false;
            if(it!=parts.end())for(auto& key:it->second)if(raw.substr(i).starts_with(key)){
                out+=raw.substr(old,i-old);out+=lines.at(key);i+=key.size();old=i;match=true;break;
            }
            if(!match)++i;
        }
        out+=raw.substr(old);return out;
    }
};
inline Book book;
#ifdef __OBJC__
inline NSString* label(NSString* original){
    if(!book.active()||!original.length)return original;
    const char* raw=original.UTF8String;
    if(!raw)return original;
    const auto translated=book.render(raw);
    return [NSString stringWithUTF8String:translated.c_str()]?:original;
}
#endif
} // namespace air_copy
