// MIT. Uses a new profile and an ephemeral test authority. No public upload.
#include "Apple.h"
#include "Workshop.h"
#include "RangeSession.h"
#include "Hangar.h"
#import <Foundation/Foundation.h>
#include <iostream>
#include <iomanip>
#include <chrono>
namespace w=air_workshop;
namespace {
using namespace air_packs;
using w::Json;
int rejected=0;
template<class F>void refuse(F f,const char* what){
    try{f();}catch(const std::exception&){++rejected;return;}
    throw std::runtime_error(what);
}
string runFlight(const fs::path& data){
    auto flight=std::make_unique<air::RangeSession>();
    auto& g=*flight;
    std::string reason;
    if(!g.load(data,reason))throw std::runtime_error(reason);
    air::Options o;air::hangar::firstFlight(o);
    o.volume=0;o.duration=0;o.course=3;o.setAircraft(0);o.opponent=0;o.rivalStyle=2;
    o.encounter=4;o.difficulty=2;o.enemyFire=true;
    g.reset(o);g.ord.durability(0);
    Hash h;
    auto digest=[&](auto v){h.add(&v,sizeof(v));};
    int hits=0,rounds=0;
    for(int i=0;i<4200;++i){
        air::Command c;c.flight.throttle=1.;c.flight.boost=i<450;
        c.flight.analogYaw=true;c.flight.yaw=std::sin(i*.006)*.55;
        c.fire=i<800;
        g.step(c);
        const auto& b=g.traffic.rivalPilot.body;
        for(auto v:{g.jet.pos,g.jet.vel,g.jet.rot.forward(),b.pos,b.vel,b.rot.forward()}){
            digest(v.x);digest(v.y);digest(v.z);
        }
        for(const auto& e:g.ord.events){
            digest(e.kind);digest(e.time);digest(e.weapon);digest(e.amount);
            if(e.kind==air::EventKind::Damage)++hits;
            if(e.kind==air::EventKind::Launch)++rounds;
        }
    }
    require(rounds>0&&hits>0,"test engagement did not exercise weapons");
    return h.finish();
}
void tables(const fs::path& test){
    const auto original=fs::absolute("Content/Flight");
    const auto expected=runFlight(original);
    auto dir=test/"flight";
    fs::create_directories(dir);
    auto blob=air_seal::readFile(test/"Flight.asdata",M);
    auto broken=blob;broken.back()^=1;
    saveText(dir/"Flight.asdata",broken);
    refuse([&]{air_seal::loadFlight(dir);},"unauthenticated bank opened");
    require(!air::tables::active,"partial table exposure");
    saveText(dir/"Flight.asdata",blob);
    for(const auto* item:{"range.txt","coast.grid","audio.dat","impacts.dat","gunnery.dat"})
        if(plain(original/item))w::copyNew(original/item,dir/item);
    std::vector<double> times;
    for(int i=0;i<121;++i){
        // No other thread exists in this isolated benchmark.
        air::tables::active.reset();
        auto start=std::chrono::steady_clock::now();
        air_seal::loadFlight(dir);
        double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(i)times.push_back(elapsed);
    }
    for(auto& [name,data]:air::tables::active->bytes)
        require(data==air_seal::readFile(original/name,2*M),"table bytes differ");
    require(air::tables::active->bytes.size()==4&&expected==runFlight(dir),"trajectory or firing events changed");
    std::sort(times.begin(),times.end());
    std::cout<<"PASS 4 tables, 4200 identical steps and event streams, 120 warm loads med/p95 ms "
             <<times[59]<<" / "<<times[113]<<std::endl;
}
void service(const fs::path& dir,bool packs){
    auto home=dir/"home";
    require(fs::create_directory(home),"test profile already exists");
    string answer="r1.json";bool offline=false,badFile=false;
    int calls=0;
    auto fetch=[&](const string& url,const fs::path& to,uint64_t cap,const Progress& tick){
        ++calls;
        require(w::permitted(url),"URL outside allowlist");
        if(offline)throw std::runtime_error("offline fixture");
        auto source=dir/(url==w::source?answer:to.filename().string());
        require(fs::file_size(source)<=cap,"cap");
        report(tick,5,"copy");w::copyNew(source,to);
        if(badFile){std::ofstream f(to,std::ios::binary|std::ios::app);f<<'!';}
        report(tick,100,"copy");
    };
    const w::Consent all{true,true,true},local{false,true,true};
    w::Store s(home,w::checkPaint,fetch);
    require(!s.cached().revision&&s.installed().empty(),"uninstalled map visible");
    refuse([&]{s.sync({});},"unconfirmed network");
    refuse([&]{s.install("iceland",{true,true,false});},"unconfirmed install");
    refuse([&]{s.exportFile("draft",dir/"no.airmap",{});},"unconfirmed share");
    refuse([&]{s.activate("../escape",local);},"escaped id");
    refuse([&]{s.remove("paint-x/../../bad");},"escaped remove");
    require(!calls&&!w::permitted("https://example.com/")&&!w::permitted("https://github.com.evil/full")&&
          !w::permitted("https://objects.githubusercontent.com/x")&&!w::permitted("file:///tmp")&&
          !w::permitted("https://github.com@localhost/release",true)&&
          w::permitted("https://release-assets.githubusercontent.com/a",true),"network policy");
    refuse([&]{air_seal::parse("{\"a\":1,\"a\":2}");},"duplicate property");
    for(const auto* file:{"fake.json","invalid.json","repeat.json","badtype.json","reversed.json"}){
        answer=file;refuse([&]{s.sync(all);},"bad catalog accepted");
    }
    require(!s.cached().revision,"untrusted catalog saved");
    answer="r1.json";auto list=s.sync(all);
    require(list.revision==1&&!list.offline&&list.find("paint-amber"),"no inventory");
    offline=true;require(s.sync(all).offline,"cache missing");offline=false;
    answer="fake.json";require(!s.sync(all).warning.empty(),"forgery fallback");
    answer="same.json";require(s.sync(all).offline,"equivocation");
    require(s.cached().find("paint-amber"),"previous lost");
    std::cout<<"PASS explicit consent, signed allowlist, forgery rejection, cache, same-revision conflict"<<std::endl;
    require(w::checkPaint(dir/"sizes.airpaint")=="jet","ImageIO size fields");
    // Test the whole import/activate/restore path against editor documents.
    for(const auto& file:fs::directory_iterator(dir/"invalid")){
        refuse([&]{s.importFile(file.path(),local);},"invalid document imported");
    }
    require(s.installed().empty(),"failed import touched library");
    auto draft=home/"MapLab"/"project.airmap";prepare(draft.parent_path());
    auto ref=dir/"sample.airmap";w::copyNew(ref,draft);
    auto hash=fingerprint(draft);
    auto mine=s.importFile(ref,local);auto duplicate=s.importFile(ref,local);
    require(mine.id==duplicate.id&&s.installed().size()==1,"duplicate import");
    s.activate(mine.id,local);
    require(doc::selected(home)==4&&doc::choose(home,4,false),"activation");
    s.exportFile("draft",dir/"export.airmap",local);
    refuse([&]{s.exportFile(mine.id,dir/"export.airmap",local);},"clobbered existing export");
    s.exportPlan(mine.id,dir/"routes.json",local);
    auto base=doc::read(draft);
    require(doc::metadata(*base)==doc::metadata(*doc::overlay(base,dir/"routes.json")),"plan roundtrip");
    require(hash==fingerprint(dir/"export.airmap"),"user map altered");
    auto map=s.install("map-field",all);s.activate(map.id,local);s.remove(mine.id);
    require(doc::selected(home)==4&&doc::choose(home,4,false),"removed other user map");
    s.remove(map.id);
    require(doc::selected(home)==0&&fingerprint(draft)==hash,"draft overwritten");
    auto zip=s.importFile(dir/"solo.zip",local);s.activate(zip.id,local);s.remove(zip.id);
    require(lastUser(home).empty(),"personal zip removal");
    std::cout<<"PASS independent map, ZIP, draft, deployment overlay and export without replacing prior files"<<std::endl;
    auto paint=home/"Liveries"/"jet.airpaint";prepare(paint.parent_path());w::copyNew(dir/"own.airpaint",paint);
    const auto personal=fingerprint(paint);
    auto p=s.install("paint-amber",all);s.activate(p.id,local);
    require(p.release=="1.0.0"&&fingerprint(paint)==p.hash&&p.hash!=personal,"paint activation failed");
    s.exportFile("vehicle-jet",dir/"jet.airpaint",local);
    require(p.hash==fingerprint(dir/"jet.airpaint"),"paint export");
    auto prev=calls;s.install(p.id,all);require(prev==calls,"downloaded valid cache twice");
    answer="r2.json";require(s.sync(all).revision==2,"revision");
    badFile=true;refuse([&]{s.install(p.id,all);},"bad hash");badFile=false;
    require(fingerprint(p.path)==p.hash&&fingerprint(paint)==p.hash,"damaged previous artwork");
    auto next=s.install(p.id,all);
    require(next.release=="1.0.1"&&next.hash!=p.hash&&fingerprint(paint)==p.hash,"unrequested activation");
    s.activate(p.id,local);require(fingerprint(paint)==next.hash,"did not apply update");
    answer="r1.json";require(s.sync(all).revision==2,"downgrade accepted");
    s.remove(p.id);require(fingerprint(paint)==personal,"original paint not restored");
    auto own=s.importFile(dir/"jet.airpaint",local);s.activate(own.id,local);
    const auto edit=air_seal::readFile(dir/"paint-amber-1.0.1.airpaint",27*M);
    saveText(paint,edit);s.remove(own.id);
    require(fingerprint(paint)==air_seal::sha(edit),"removed subsequent local edit");
    std::cout<<"PASS paint backup, valid upgrade, cooldown of stale catalog, revised work preserved"<<std::endl;
    if(packs)for(const auto& id:{"iceland","spacecenter"}){
        int last=-1;
        auto current=s.install(id,all,[&](int pc,const string&){require(pc>=last&&pc<=100,"progress");last=pc;});
        require(last==100&&ready(home,current.slot,true)&&current.release=="0.2.15","preset installation");
        auto r=s.activate(id,local);require(doc::selected(home)==r.slot,"map not enabled");
        auto plan=dir/(string(id)+".json");s.exportPlan(id,plan,local);
        auto detail=doc::read(r.file);
        require(doc::overlay(detail,plan)->routes.size()==size_t(catalog[r.slot-1].routes),"preset routes");
        refuse([&]{s.exportFile(id,dir/"blocked.airmap",local);},"re-exported preset");
        if(r.slot==1){
            refuse([&]{s.importFile(dir/"tampered.zip",local);},"map tamper");
            require(ready(home,r.slot,true)&&doc::selected(home)==r.slot,"valid content lost");
        }
        s.remove(id);
        require(!ready(home,r.slot)&&doc::selected(home)==0&&fingerprint(draft)==hash,"map remove");
        std::cout<<"PASS encrypted map "<<id<<" routes "<<detail->routes.size()<<" and removal"<<std::endl;
    }
    // An arbitrary file in an owned directory must prevent recursive removal.
    auto pinned=s.importFile(ref,local);
    saveText(pinned.path.parent_path()/"keep.txt","user");
    refuse([&]{s.remove(pinned.id);},"deleted unrelated file");
    require(plain(pinned.path.parent_path()/"keep.txt"),"unrelated file lost");
    fs::rename(home/"Workshop",home/"Saved");
    fs::create_directory_symlink(home/"Saved",home/"Workshop");
    refuse([&]{s.sync(all);},"symlinked root");
    refuse([&]{s.remove(pinned.id);},"symlinked root remove");
    for(const auto& p:fs::recursive_directory_iterator(home)){
        auto name=p.path().filename().string();
        require(!name.starts_with(".pending-")&&!name.starts_with(".install-"),"leaked temporary files");
    }
    std::cout<<"PASS existing artwork, path isolation, no staging leaks, "<<rejected<<" rejections"<<std::endl;
}
}
int main(int argc,char** argv){
    @autoreleasepool {
        try{
            if(argc<2||argc>3)return 2;
            const auto root=fs::absolute(argv[1]);air_seal::setup();
            tables(root);service(root,argc==3);return 0;
        }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
    }
}
