// Original code MIT. Only the small immutable input tables use this path.
// Install the authenticated bank before any simulation or rendering thread
// starts. Never replace it while a session is running.
#pragma once
#include <filesystem>
#include <fstream>
#include <sstream>
#include <memory>
#include <map>
namespace air::tables {
namespace fs=std::filesystem;
struct Bank {
    fs::path directory;
    std::map<std::string,std::string,std::less<>> bytes;
};
inline std::shared_ptr<const Bank> active;
inline std::istringstream open(const fs::path& path){
    if(active){
        if(path.parent_path().lexically_normal()!=active->directory)return {};
        const auto item=active->bytes.find(path.filename().string());
        if(item==active->bytes.end())return {};
        return std::istringstream(item->second,std::ios::binary|std::ios::in);
    }
    // Standalone development and replay tests can use the original files.
    // The signed player always installs a bank and cannot fall back to
    // plaintext when an archive is damaged.
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<=0||f.tellg()>2*1024*1024)return {};
    std::string bytes(size_t(f.tellg()),'\0');
    f.seekg(0);
    if(!f.read(bytes.data(),std::streamsize(bytes.size())))return {};
    return std::istringstream(std::move(bytes),std::ios::binary|std::ios::in);
}
}
