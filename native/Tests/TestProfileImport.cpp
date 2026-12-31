// Test only isolated sample directories. Never import real users' data during verification.
#include "../Tools/MacPreview/ProfileImport.h"
#include <iostream>
#include <fstream>
#include <stdexcept>
namespace fs=std::filesystem;
namespace {
constexpr const char* keys[]={"jet","scout","heavy","transport","aa","tank","hauler","light-tank","runner","light"};
void check(bool pass,const char* msg) { if(!pass)throw std::runtime_error(msg); }
void save(const fs::path& path,const std::string& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream f(path,std::ios::binary); f<<bytes;
    check(f.good(),"write isolated sample");
}
std::string read(const fs::path& path) {
    std::ifstream f(path,std::ios::binary);
    check(f.good(),"read isolated sample");
    return std::string(std::istreambuf_iterator<char>(f),{});
}
void test(const fs::path& scratch) {
    check(fs::create_directories(scratch),"expected an empty, new sample directory");
#ifdef __APPLE__
    namespace pack=air_packs;
    check(pack::deploymentBase(pack::catalog[0].key)==1&&pack::deploymentBase(pack::catalog[1].key)==2,"preset identities");
    check(pack::deploymentBase(pack::campusDraftV1)==2&&pack::deploymentBase("航天基地")==0,"legacy project is data, not a title match");
    check(pack::deploymentMatches(pack::catalog[1].key,pack::campusDraftV1)&&
          !pack::deploymentMatches(pack::catalog[0].key,pack::campusDraftV1)&&
          !pack::deploymentMatches("frost-bay",pack::campusDraftV1),"deployment compatibility only");
#endif
    const auto a=scratch/"Airshift-Metal-0212",b=scratch/"Airshift-Metal-029",c=scratch/"probe-0214";
    air_profile::importPrevious(c,keys);
    check(!fs::exists(c),"no root on fresh install");
    save(b/"settings.cfg","029");
    save(scratch/"Airshift-Metal-0211/settings.cfg","0211");
    for(const auto* name:{"settings.cfg","last.flight","manual.flight","challenge.scores","MapLab/disabled","MapLab/project.airmap"})
        save(a/name,std::string("0212/")+name);
    for(auto* key:keys)save(a/"Liveries"/(std::string(key)+".airpaint"),key);
    save(a/"Liveries/unlisted.airpaint","unlisted");
    save(a/"cache/ignore","not whitelisted");
    const auto before=fs::last_write_time(a/"settings.cfg");
    air_profile::importPrevious(c,keys);
    for(auto* name:{"settings.cfg","last.flight","manual.flight","challenge.scores","MapLab/disabled","MapLab/project.airmap"}){
        check(read(c/name)==std::string("0212/")+name,"newest profile and inactive draft");
        check(!fs::equivalent(c/name,a/name),"old and new files must be independent");
    }
    for(auto* key:keys)check(read(c/"Liveries"/(std::string(key)+".airpaint"))==key,"saved livery");
    check(!fs::exists(c/"Liveries/unlisted.airpaint")&&!fs::exists(c/"cache"),"unexpected member");
    save(c/"settings.cfg","edited"); save(c/"MapLab/project.airmap","my map"); fs::remove(c/"last.flight");
    air_profile::importPrevious(c,keys);
    check(read(c/"settings.cfg")=="edited"&&read(c/"MapLab/project.airmap")=="my map"&&!fs::exists(c/"last.flight"),"reimport");
    check(read(a/"settings.cfg")=="0212/settings.cfg"&&read(a/"MapLab/project.airmap")=="0212/MapLab/project.airmap"
          &&fs::last_write_time(a/"settings.cfg")==before,"old version was touched");
    const auto v213=scratch/"Airshift-Metal-0213",upgrade=scratch/"upgrade-probe";
    save(v213/"settings.cfg","0213");
    save(v213/"last.flight","saved 12");
    save(v213/"manual.flight","saved manual");
    air_profile::importPrevious(upgrade,keys);
    check(read(upgrade/"settings.cfg")=="0213"&&read(upgrade/"last.flight")=="saved 12"&&
          read(upgrade/"manual.flight")=="saved manual","0213 takes precedence over 0212");
    check(!fs::exists(upgrade/"MapLab")&&!fs::exists(upgrade/"Liveries"),"older profiles must never be merged");
    save(upgrade/"last.flight","saved 13"); air_profile::importPrevious(upgrade,keys);
    check(read(v213/"last.flight")=="saved 12"&&read(upgrade/"last.flight")=="saved 13","independent tape files");
    // Last version is preferred. Preserve edits, but never repopulate the
    // workshop from bundled/legacy maps without a fresh install request.
    auto latest=scratch/"Airshift-Metal-0215";
    fs::rename(c,scratch/"Airshift-Metal-0214");
    save(scratch/"Airshift-Metal-0214"/"Maps"/"untouched","private");
    air_profile::importPrevious(latest,keys);
    check(read(latest/"settings.cfg")=="edited"&&!fs::exists(latest/"Maps")&&
          read(latest/"MapLab/project.airmap")=="my map"&&read(scratch/"Airshift-Metal-0214/Maps/untouched")=="private",
          "0215 profile, explicit map install only");
    auto mac216=scratch/"Airshift-Metal-0216";
    save(latest/"settings.cfg","0215");
    save(latest/"Workshop/Items/paint-local-test/content.airpaint","sample");
    save(latest/"Workshop/Items/paint-local-test/receipt.json","receipt");
    save(latest/"Workshop/Items/paint-local-test/private.txt","unrelated");
    save(latest/"Workshop/accepted.txt","old declaration");
    save(latest/"Workshop/catalog.json","catalog");
    save(latest/"Workshop/Previous/aa.json","marker");
    save(latest/"Workshop/Previous/unlisted.cache","ignore");
    save(latest/"Workshop/Previous"/(std::string(64,'a')+".airpaint"),"prior");
    save(latest/"Maps/unverified/old.airmap","untouched");
    save(latest/"MapLab/imported.txt","import");
#ifndef _WIN32
    fs::create_directory_symlink(latest/"Workshop/Items/paint-local-test",latest/"Workshop/Items/paint-linked");
#endif
    air_profile::importPrevious(mac216,keys);
    check(read(mac216/"settings.cfg")=="0215","0215 must be preferred");
    check(read(mac216/"Workshop/catalog.json")=="catalog"&&read(mac216/"Workshop/Previous/aa.json")=="marker"&&
        read(mac216/"Workshop/Previous"/(std::string(64,'a')+".airpaint"))=="prior","backups");
    check(read(mac216/"Workshop/Items/paint-local-test/content.airpaint")=="sample"&&
        read(mac216/"Workshop/Items/paint-local-test/receipt.json")=="receipt","items");
    check(!fs::exists(mac216/"Workshop/Items/paint-local-test/private.txt")&&
          !fs::exists(mac216/"Workshop/Previous/unlisted.cache")&&!fs::exists(mac216/"Workshop/accepted.txt")&&
          !fs::exists(mac216/"Workshop/Items/paint-linked")&&!fs::exists(mac216/"Maps/unverified"),
          "never inherit consent, symlinks or unlisted files");
    save(mac216/"settings.cfg","0216");air_profile::importPrevious(mac216,keys);
    check(read(mac216/"settings.cfg")=="0216"&&read(latest/"settings.cfg")=="0215","v216 independent");
    auto d=scratch/"fallback";
    auto interim=scratch/"prior";
    save(interim/"Airshift-Metal-028"/"settings.cfg","028");
    save(interim/"Airshift-Metal-027"/"settings.cfg","027");
    air_profile::importPrevious(interim/"Airshift-Metal-0214",keys);
    check(read(interim/"Airshift-Metal-0214"/"settings.cfg")=="028","028 before 027");
    save(d/"Airshift-Metal-025"/"settings.cfg","025");
    save(d/"Airshift-Metal-024"/"settings.cfg","024");
    save(d/"Airshift-Metal-025"/"MapLab"/"project.airmap","active");
#ifndef _WIN32
    fs::create_directory_symlink(a,d/"Airshift-Metal-0212");
    fs::create_directories(d/"Airshift-Metal-029");
    fs::create_symlink(b/"settings.cfg",d/"Airshift-Metal-029/settings.cfg");
    fs::create_directory_symlink(a/"Liveries",d/"Airshift-Metal-025/Liveries");
    fs::create_symlink(a/"last.flight",d/"Airshift-Metal-025/last.flight");
#endif
    const auto next=d/"Airshift-Metal-0216";
    air_profile::importPrevious(next,keys);
    check(read(next/"settings.cfg")=="025"&&read(next/"MapLab/project.airmap")=="active","fallback and active map");
    check(!fs::exists(next/"MapLab/disabled")&&!fs::exists(next/"Liveries")&&!fs::exists(next/"last.flight"),"unsafe link");
#ifndef _WIN32
    fs::create_symlink(a/"MapLab/disabled",d/"Airshift-Metal-025/MapLab/disabled");
    air_profile::importPrevious(d/"next-test",keys);
    check(!fs::exists(d/"next-test/MapLab/project.airmap"),"uncertain inactive draft became active");
#endif
    std::cout<<"PASS isolated profile, version fallback, ten liveries, active and disabled maps, no overwrite, no old file changes\n";
}
}
int main(int argc,char** argv){
    try { check(argc==3,"expected a test folder");test(argv[2]); }
    catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
