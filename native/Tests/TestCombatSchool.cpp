#include "RangeSession.h"
#include "Hangar.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <memory>

namespace {
using namespace air;
void check(bool ok,const std::string& s){if(!ok)throw std::runtime_error(s);}
void run(RangeSession& g,const std::filesystem::path& data,const std::filesystem::path& dest){
    std::filesystem::create_directories(dest);
    std::ofstream file(dest/"lessons.csv");
    file<<"weapon,lesson,phase1,phase2,phase3,shots,commands,heading_deg,orbit_deg,bursts,hits,hit_groups\n";
    Pilot p;
    std::string err;
    check(p.load(data,{}),"pilot");check(g.load(data,err),err);
    auto& o=p.opt;hangar::firstFlight(o);o.course=4;o.setAircraft(0);o.volume=0;
    check(p.rebind(Act::RollR,0,'K')&&p.rebind(Act::Mode,0,'J')&&p.rebind(Act::Shoot,0,'U'),"test bindings");
    check(p.rebind(Act::Up,1,5),"second key");
    check(p.lessonKey(Act::Up,true)=="鼠标 4"&&p.lessonKey(Act::Up).find("鼠标 4")!=std::string::npos,"author secondary key");
    check(p.lessonKey(Act::Mode,true)=="J"&&hangar::keyLine(p,16).find('J')!=std::string::npos,"hangar live binds");
    o.lesson=9;g.reset(o);
    check(g.task(p).find("[K]")!=std::string::npos&&g.progress()=="1 / 3","phase 1 keyboard help");
    RawInput raw;
    raw.key('K',true);
    for(int t=0;t<110&&g.courseStep.phase<1;++t)g.step(p.sample(raw));
    check(g.courseStep.phase==1&&g.progress()=="2 / 3"&&!g.demo,"manual key did not bank");
    // A momentary roll, release or wrong rudder does not count as a lap.
    for(int n:{9,10}){
        o.lesson=n;g.reset(o);Command c;c.demo=1;
        for(int i=0;i<120*12;++i)g.step(c);
        const double before=g.courseStep.sweep;
        check(g.courseStep.phase==1&&before>1.&&before<2*pi&&g.progress().find("圈")!=std::string::npos,"first lap");
        c=g.last;c.demo=0;c.flight.yaw=n==9?-1.:1.;
        for(int i=0;i<120*2;++i)g.step(c);
        check(!g.passed&&g.courseStep.sweep<before,"wrong-way rudder accumulated a lap");
    }
    for(int cannon:{0,1})for(int n=9;n<=16;++n){
        o.lesson=n;o.primary[0]=cannon;g.reset(o);
        const auto key=std::to_string(n)+"/"+std::to_string(cannon);
        check(g.selected()==(cannon?Weapon::Cannon30:Weapon::Cannon25),"wrong gun "+key);
        for(int i=0;i<120*16&&!g.finished();++i)g.step({});
        check(!g.passed,"idle pass "+key);
        g.reset(o);
        int stages=0;std::vector<Command> record;
        std::array<int,3> when{};
        while(g.alive()&&!g.passed&&record.size()<120*195){
            const auto instruction=g.task(p);
            check(!instruction.empty()&&!g.lessonReadout().empty(),"empty coaching or readout");
            const int phase=g.courseStep.phase;
            if(!phase&&(n==15||n==16))check(instruction.find("[J]")!=std::string::npos,"mode key");
            if(phase==1&&(n==14||n==15))check(instruction.find("[U]")!=std::string::npos,"shoot key");
            Command c;c.demo=1;g.step(c);auto live=g.last;live.demo=0;record.push_back(live);
            if(phase!=g.courseStep.phase){
                check(phase==stages&&g.courseStep.phase==phase+1,"phase order "+key);
                when[stages++]=int(record.size());
            }
        }
        check(g.passed&&stages==3&&!g.high,"demo "+key);
        const auto& measure=g.courseStep;
        if(n==9||n==10)check(measure.sweep>=6*pi&&measure.sweep<6*pi+.1&&g.ord.time>36.,"three valid laps "+key);
        if(n==16)check(measure.travel>=2*pi&&measure.travel<2*pi+.1,"tracked full orbit "+key);
        if(n==15)check(measure.bursts>=3&&measure.goodHits>=3,"separate hits "+key);
        if(n==13||n==14)check(measure.bursts>=2&&g.ord.hits>0,"two distinct bursts against real aircraft "+key);
        const auto end=g.jet.pos;
        const int shots=g.ord.fired;
        g.reset(o);
        for(const auto& input:record)g.step(input);
        check(g.passed&&!g.demo&&g.progress()=="完成"&&(end-g.jet.pos).length()<.001,"command playback "+key);
        if(n==14||n==15)check(shots&&shots==g.ord.fired,"demonstration fire "+key);
        file<<cannon<<','<<n<<','<<when[0]*dt<<','<<when[1]*dt<<','<<when[2]*dt<<','<<shots<<','<<record.size()<<','
            <<g.courseStep.sweep/rad<<','<<g.courseStep.travel/rad<<','<<g.courseStep.bursts<<','
            <<g.ord.hits<<','<<g.courseStep.goodHits<<'\n';
    }
    // A 0.2.11 tape must still use its shorter grader; new saves and
    // edits must use the current rules even when re-opened.
    for(bool old:{false,true}){
        o.lesson=9;o.legacy212=old;o.duration=15;
        Tape tape;tape.start=o;tape.edits.push_back({12,o});
        Command c;c.demo=1;tape.data.assign(120*63,c);
        const auto path=dest/(old?"older.flight":"current.flight");
        check(tape.save(path),"save compatibility fixture");
        Tape loaded;check(loaded.load(path),"load compatibility fixture");
        check(loaded.start.legacy212==old&&loaded.edits.at(0).settings.legacy212==old,"tape version gate");
        g.reset(loaded.start);
        for(auto& sample:loaded.data){
            if(g.ticks==12)g.configure(loaded.edits.at(0).settings);
            g.step(sample);
            if(g.finished()||g.passed)break;
        }
        check(g.passed&&(old?g.ord.time<5.:g.ord.time>45.),"versioned challenge timing");
    }
    check(bool(file),"results");
    std::cout<<"PASS 16 advanced demo and manual playback trials, 16 idle controls, 25/30 mm and rebound keys\n";
}
}
int main(int argc,char** argv){
    try{if(argc!=3)return 2;run(*std::make_unique<air::RangeSession>(),argv[1],argv[2]);}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
