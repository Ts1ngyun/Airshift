// Import documented user files into an independent profile exactly once.
#pragma once
#include <filesystem>
#include <string>
#include <utility>
#if defined(__APPLE__)
#include "../Desktop/MapPacks.h"
#endif

namespace air_profile {
namespace fs=std::filesystem;
template<class Keys>
void importPrevious(const fs::path& root,const Keys& keys){
    std::error_code ec;
    if(fs::exists(root,ec)||ec)return;
    const auto regular=[](const fs::path& p){
        std::error_code err;
        return fs::is_regular_file(fs::symlink_status(p,err))&&!err;
    };
    fs::path old;
    for(const auto* name:{"Airshift-Metal-0215","Airshift-Metal-0214","Airshift-Metal-0213","Airshift-Metal-0212","Airshift-Metal-0211","Airshift-Metal-0210","Airshift-Metal-029","Airshift-Metal-028","Airshift-Metal-027","Airshift-Metal-026","Airshift-Metal-025","Airshift-Metal-024","Airshift-Metal"}){
        const auto candidate=root.parent_path()/name;
        if(!fs::is_directory(fs::symlink_status(candidate,ec))||ec)continue;
        if(regular(candidate/"settings.cfg")){old=candidate;break;}
    }
    if(old.empty()||!fs::create_directory(root,ec)||ec)return;
    const auto copyOne=[&](const fs::path& rel){
        const auto origin=old/rel,dest=root/rel;
        if(!regular(origin)||fs::is_symlink(fs::symlink_status(origin.parent_path(),ec))||ec)return false;
        fs::create_directories(dest.parent_path(),ec);
        if(ec)return false;
        const auto stage=fs::path(dest.string()+".import");
        if(!fs::copy_file(origin,stage,fs::copy_options::none,ec))return false;
        if(!fs::exists(dest,ec)&&!ec){
            fs::rename(stage,dest,ec);
            if(!ec)return true;
        }
        fs::remove(stage,ec);return false;
    };
    if(!copyOne("settings.cfg")){fs::remove(root,ec);return;}
    for(const auto* name:{"last.flight","manual.flight","challenge.scores"})copyOne(name);
    // An inactive draft must never become the launch map on upgrade.
    const auto state=fs::symlink_status(old/"MapLab"/"disabled",ec);
    if(state.type()==fs::file_type::not_found||copyOne("MapLab/disabled"))
        copyOne("MapLab/project.airmap");
    for(const auto* id:keys)copyOne(fs::path("Liveries")/(std::string(id)+".airpaint"));
    // Import only known, data-only slots. Do not traverse link targets,
    // temporary jobs or any extra files the user left in the profile.
    const auto directory=[](const fs::path& p){
        std::error_code err;
        return fs::is_directory(fs::symlink_status(p,err))&&!err;
    };
    const auto safe=[](const std::string& id){
        return !id.empty()&&id.size()<=64&&id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==id.npos;
    };
    const auto list=[&](const fs::path& base,const auto& f){
        if(!directory(old/base))return;
        std::error_code e;
        for(fs::directory_iterator it(old/base,e),end;!e&&it!=end;it.increment(e))f(it->path().filename().string());
    };
    if(directory(old/"Maps")){
#if defined(__APPLE__)
        namespace pack=air_packs;
        for(const auto* definition:{&pack::catalog[0],&pack::catalog[1],&pack::previousCampus}){
            const auto path=pack::folderFor(old,*definition);
            if(!pack::verifiedAt(path,*definition,true))continue;
            const auto relative=fs::path("Maps")/path.filename();
            bool complete=true;
            for(auto& file:definition->parts)if(!copyOne(relative/file.name)){complete=false;break;}
            if(!complete)fs::remove_all(root/relative,ec); // new, incomplete copy only
        }
#endif
        list("Maps",[&](const std::string& name){
            if(name.size()!=73||!name.starts_with("Workshop-")||!safe(name.substr(9)))return;
            const auto rel=fs::path("Maps")/name;
            if(copyOne(rel/"Workshop.airmap"))copyOne(rel/"managed");
        });
        copyOne("MapLab/imported.txt");
    }
    if(directory(old/"Workshop")){
        for(auto item:{"catalog.json","iceland.json","spacecenter.json"})copyOne(fs::path("Workshop")/item);
        list("Workshop/Items",[&](const std::string& id){
            if(!safe(id)||(!id.starts_with("map-")&&!id.starts_with("paint-")))return;
            const auto path=fs::path("Workshop/Items")/id;
            if(copyOne(path/(id.starts_with("map-")?"content.airmap":"content.airpaint")))copyOne(path/"receipt.json");
        });
        list("Workshop/Previous",[&](const std::string& name){
            auto stem=fs::path(name).stem().string();
            bool vehicle=false;for(const auto* id:keys)if(stem==id)vehicle=true;
            if((vehicle&&name.ends_with(".json"))||(stem.size()==64&&stem.find_first_not_of("0123456789abcdef")==stem.npos&&name.ends_with(".airpaint")))
                copyOne(fs::path("Workshop/Previous")/name);
        });
    }
}
} // namespace air_profile
