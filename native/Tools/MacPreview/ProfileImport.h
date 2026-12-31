// Import documented user files into an independent profile exactly once.
#pragma once
#include <filesystem>
#include <string>
#include <utility>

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
    for(const auto* name:{"Airshift-Metal-0214","Airshift-Metal-0213","Airshift-Metal-0212","Airshift-Metal-0211","Airshift-Metal-0210","Airshift-Metal-029","Airshift-Metal-028","Airshift-Metal-027","Airshift-Metal-026","Airshift-Metal-025","Airshift-Metal-024","Airshift-Metal"}){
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
}
} // namespace air_profile
