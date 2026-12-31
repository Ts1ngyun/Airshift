// Local profile slots, loading legacy layouts, independence, and 120 Hz input response.
#include "Settings.h"
#include "Hangar.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
namespace {
using namespace air;
namespace fs=std::filesystem;
using Kind=PlanKind;
constexpr auto sensitivity=Kind::Sensitivity,binding=Kind::Bindings,vehicle=Kind::Vehicle;
int checks=0;
void test(bool pass,const std::string& name){++checks;if(!pass)throw std::runtime_error(name);}
std::string serialized(const Options& o){std::ostringstream s;o.write(s);return s.str();}
std::string fileText(const fs::path& file){std::ifstream f(file);std::ostringstream s;s<<f.rdbuf();return s.str();}
void slots(const fs::path& flight,const fs::path& out){
    Pilot p;
    test(p.load(flight,{}),"load");
    hangar::firstFlight(p.opt);p.opt.readNotice=true;
    test(p.activePlan(sensitivity)==0&&p.activePlan(binding)==0&&p.activePlan(vehicle)==0,"fresh profile default slots");
    for(auto kind:{sensitivity,binding,vehicle})for(int i=0;i<4;++i){
        test(p.plan(kind,i).ready()==(kind==vehicle?i==0:i<2),"factory occupancy");
        if(p.plan(kind,i).ready())test(p.usePlan(kind,i),"factory load");
    }
    test(p.plan(sensitivity,0).name=="默认"&&p.plan(binding,1).name=="作者预设"&&p.plan(vehicle,0).name=="DF 预设","labels");
    test(p.usePlan(binding,0)&&p.mapping()[size_t(Act::Up)][1]==40,"PC up");
    test(p.usePlan(binding,1)&&p.mapping()[size_t(Act::Up)][1]==6,"Kiana up");
    test(p.usePlan(sensitivity,0)&&p.opt.craft[1].scoutKeyRoll==100,"neutral");
    test(p.usePlan(sensitivity,1)&&p.opt.craft[1].scoutKeyRoll==183,"recording");
    test(!p.storePlan(binding,4,"overflow")&&!p.usePlan(vehicle,-1),"bounds");
    test(!p.storePlan(Kind(-1),0,"invalid")&&!p.resetPlan(Kind(5),2),"bad kind");
    for(const auto& n:{"","       ","x\ny","1234567890123","\xC0\x80","\xED\xA0\x80","\xF5\x80\x80\x80","\xE2\x80\xAE"}){
        test(!p.renamePlan(sensitivity,1,n),"bad UTF-8 or blank name");
    }
    test(!p.renamePlan(sensitivity,1,"默认")&&!p.renamePlan(vehicle,2,"空槽"),"protect names");
    for(int i=0;i<4;++i){
        p.opt.craft[i].sensitivity=1.+i*.03;
        p.opt.craft[i].firstSens=74+i;
        p.opt.craft[i].yawCockpitSens=88+i;
        p.opt.craft[i].mousePitchRate=24+i;
        p.opt.craft[i].liftPower=115+i;
        p.opt.craft[i].inertia=37+i;
        p.opt.craft[i].invertY=i%2==1;
    }
    p.opt.craft[1].steepLift=false;
    p.opt.padInvert=true;p.opt.deadzone=17;
    test(p.rebind(Act::Seat,0,'J'),"new binding");
    test(p.storePlan(binding,2,"  座舱测试  ")&&p.plan(binding,2).name=="座舱测试","trim");
    test(p.renamePlan(binding,2,"方案 \"三\"")&&p.storePlan(sensitivity,2,"微调 3")&&p.storePlan(vehicle,2,"轻型 A"),"save");
    const auto key3=p.exportPlan(binding),sens3=p.exportPlan(sensitivity),body3=p.exportPlan(vehicle);
    p.opt.craft[0].liftPower=90;p.opt.craft[1].sensitivity=.48;
    test(p.rebind(Act::Seat,0,'K'),"another binding");
    test(p.storePlan(binding,3,"机库四")&&p.storePlan(sensitivity,3,"低敏")&&p.storePlan(vehicle,3,"机能四"),"fourth slots");
    test(p.storePlan(vehicle,1,"第二机能"),"vehicle 2");
    const auto key4=p.exportPlan(binding),sens4=p.exportPlan(sensitivity),body4=p.exportPlan(vehicle);
    test(key3!=key4&&sens3!=sens4&&body3!=body4,"distinct");
    p.opt.volume=60;p.opt.craft[0].fov=68;p.opt.threats=543;p.opt.feel[2].speed=142;
    test(p.usePlan(binding,2)&&p.exportPlan(binding)==key3&&p.exportPlan(sensitivity)==sens4&&p.exportPlan(vehicle)==body4,"keys only");
    test(p.usePlan(sensitivity,2)&&p.exportPlan(sensitivity)==sens3&&p.exportPlan(binding)==key3&&p.exportPlan(vehicle)==body4,"gain only");
    test(p.usePlan(binding,3)&&p.usePlan(vehicle,2)&&p.exportPlan(binding)==key4&&p.exportPlan(vehicle)==body3&&p.exportPlan(sensitivity)==sens3,"vehicle only");
    test(p.opt.volume==60&&p.opt.craft[0].fov==68&&p.opt.threats==543&&p.opt.feel[2].speed==142,"no unrelated writes");
    test(p.opt.deadzone==17&&p.opt.padInvert,"pad values");
    test(p.renamePlan(binding,0,"自定布局")&&p.storePlan(sensitivity,1,"重命名 2"),"named factory overrides");
    const auto path=out/"pilot.cfg";
    test(p.save(path)&&p.save(path),"atomic profile save");
    Pilot q;
    test(q.load(flight,path)&&q.opt.fittedGuidance&&q.opt.readNotice&&q.opt.tableFire,"saved P6");
    test(serialized(p.opt)==serialized(q.opt)&&p.mapping()==q.mapping(),"saved edits");
    for(auto group:{sensitivity,binding,vehicle})for(int i=0;i<4;++i){
        test(q.plan(group,i).data==p.plan(group,i).data&&q.plan(group,i).name==p.plan(group,i).name,"all slots round trip");
        test(q.usePlan(group,i)&&q.activePlan(group)==i,"apply and selected identity");
        test(q.exportPlan(group)==q.plan(group,i).data,"lossless group");
    }
    test(q.resetPlan(binding,0)&&q.resetPlan(sensitivity,1)&&q.plan(binding,0).name=="默认"&&q.plan(sensitivity,1).name=="作者预设","recover builtin");
    test(q.resetPlan(vehicle,2)&&!q.plan(vehicle,2).ready()&&!q.usePlan(vehicle,2),"clear custom");
    auto corrupt=q;
    corrupt.opt.craft[0].sensitivity=std::numeric_limits<double>::quiet_NaN();
    test(!corrupt.storePlan(sensitivity,1,"不可用"),"reject nonfinite sensitivity");
    corrupt=q;
    corrupt.opt.craft[1].inertia=std::numeric_limits<double>::infinity();
    test(!corrupt.storePlan(vehicle,0,"不可用"),"reject nonfinite inertia");
    const auto before=q.exportPlan(sensitivity);
    auto& damaged=q.plans[0][3].data;
    damaged+=" invalid";
    test(!q.usePlan(sensitivity,3)&&q.exportPlan(sensitivity)==before,"no partial application");
    // P4 lacks one field, inserted after the cockpit option. Leave an old
    // custom layout present so it must survive conversion into slot 3.
    auto old=fileText(path);old.resize(old.find("SLOTS1"));
    const auto end=old.find('\n');
    std::istringstream header(old.substr(0,end));std::vector<std::string> tokens;
    std::string e;while(header>>e)tokens.push_back(e);
    test(tokens.front()=="P6"&&tokens.size()>=56,"P6 header");
    // This fixture has a single custom weapon. Remove the P6-only scalar
    // and launch toggle first, then verify both P5 and P4 read paths.
    test(q.opt.craft[2].steepLift,"heavy lift binding");
    test(tokens.back()=="100","P6 spread multiplier");
    tokens.pop_back();
    tokens.erase(tokens.end()-11,tokens.end()-8);
    tokens.front()="P5";
    const auto p5=out/"v5.cfg";
    {std::ofstream f(p5);for(auto& v:tokens)f<<v<<" ";f<<old.substr(end);}
    Pilot prior;
    test(prior.load(flight,p5)&&prior.opt.tableFire&&!prior.opt.craft[1].legacyScoutAxis&&prior.opt.craft[2].steepLift&&prior.opt.fittedGuidance&&prior.opt.feel[2].speed==142,"live P5 migration");
    {std::ifstream f(p5);Options tape;test(tape.read(f)&&!tape.tableFire&&tape.craft[1].legacyScoutAxis&&!tape.craft[2].steepLift&&tape.feel[2].scatter==100,"recorded P5 legacy model");}
    const auto extra=tokens.size()-8;
    test(tokens.at(extra-1)=="1","P5 guidance");
    tokens.erase(tokens.begin()+static_cast<std::ptrdiff_t>(extra)-1);tokens.front()="P4";
    const auto legacy=out/"legacy.cfg";
    {std::ofstream f(legacy);for(auto& value:tokens)f<<value<<" ";f<<old.substr(end);}
    Pilot migrated;
    test(migrated.load(flight,legacy)&&migrated.custom&&!migrated.opt.fittedGuidance&&migrated.opt.readNotice,"P4 migration");
    test(migrated.plan(binding,2).ready()&&migrated.usePlan(binding,2)&&migrated.mapping()==p.bindings[2],"old custom binding");
    test(migrated.opt.feel[2].speed==142,"P4 weapon overrides");
    test(migrated.save(legacy)&&migrated.load(flight,legacy)&&migrated.plan(binding,2).name=="旧版自定义","migration persisted");
}
void controls(const fs::path& root,const fs::path& out){
    Jet j;Pilot p;test(j.load(root/"curves.dat")&&p.load(root,{}),"flight curves");
    hangar::firstFlight(p.opt);
    std::ofstream csv(out/"sensitivity.csv");
    csv<<std::setprecision(9)<<"aircraft,profile,view,input,counts,mouse_scale,pitch_deg,yaw_deg,roll_deg,peak_deg_s,half_peak_ms,held_deg,coast_deg\n";
    for(int craft=0;craft<4;++craft){
        p.opt.setAircraft(craft);
        for(int s=0;s<=1;++s){
            test(p.usePlan(sensitivity,s),"load sensitivity");
            for(int v=0;v<(craft?3:4);++v)for(int axis=0;axis<5;++axis){
                const auto mode=SampleInput(axis);
                double last=0.,key=0.;
                for(int value:{50,100,150,250}){
                    auto cfg=p.opt.craft[craft];cfg.sensitivity=value*.01;
                    const auto r=measureAxis(j,cfg,v,mode);
                    test(std::isfinite(r.pitch+r.roll+r.yaw+r.tail)&&r.peak>0.,"finite response");
                    if(axis>=2){
                        if(last>0.)test(std::abs(r.held-key)<1.e-7,"mouse gain leaked into keys");
                        key=r.held;
                    }else if(last>0.)test(r.peak+.0001>=last,"higher pointer sensitivity reversed response");
                    csv<<craft<<','<<s<<','<<v<<','<<axis<<','<<(axis<2?120:0)<<','<<value<<','<<r.pitch<<','<<r.yaw<<','<<r.roll<<','<<r.peak<<','<<r.halfMS<<','<<r.held<<','<<r.tail<<'\n';
                    last=r.peak;
                }
            }
        }
        auto cfg=p.opt.craft[craft];auto old=measureAxis(j,cfg,0,SampleInput::MouseY);
        cfg.firstSens=50;
        const auto cockpit=measureAxis(j,cfg,1,SampleInput::MouseY),third=measureAxis(j,cfg,0,SampleInput::MouseY);
        test(std::abs(old.pitch-third.pitch)<1.e-8&&std::abs(cockpit.pitch)<std::abs(old.pitch)*.83,"seat independence");
        const auto fast=measureAxis(j,cfg,0,SampleInput::MouseY,5000.);
        test(fast.peak<=cfg.mousePitchRate+.01,"pitch cap");
        SensitivityMeter m;m.sample(j,p.opt,SampleInput::RollKey);
        const auto t=m.tag;
        p.opt.craft[craft].mouseResponse=20;m.sample(j,p.opt,SampleInput::RollKey);
        test(!m.tag.empty()&&t!=m.tag,"meter refresh");
        const auto axis0=m.vertical[0].pitch;
        m.sample(j,p.opt,SampleInput::RollKey,60,false);
        test(std::abs(m.vertical[0].pitch)<std::abs(axis0),"small input");
        if(craft==0||craft==3){
            m.sample(j,p.opt,SampleInput::RollKey,120,true);
            test(std::abs(m.vertical[0].pitch-axis0)>.01,"mode switch");
            test(std::abs(m.vertical[0].pitch-measureAxis(j,p.opt.craft[craft],0,SampleInput::MouseY,120.,true).pitch)<1.e-7,"view and mode");
        }
        auto shoulder=measureAxis(j,cfg,3,SampleInput::MouseY);
        test(craft?shoulder.peak==0.:(shoulder.peak>0.&&shoulder.peak<old.peak),"jet-only shoulder");
    }
    test(j.ticks==0,"preview advanced the live aircraft");
    // In linked mode both axes respond to the same swipe. The graph must
    // show the selected component, never the magnitude of two angular rates.
    p.opt.setAircraft(1);
    auto& cfg=p.opt.craft[1];cfg.mixedAxis=true;cfg.mouseRoll=false;
    SensitivityMeter plot;
    for(auto axis:{SampleInput::YawKey,SampleInput::RollKey}){
        plot.sample(j,p.opt,axis,120);
        for(int lens=0;lens<3;++lens){
            const auto& r=plot.horizontal[lens];
            const auto angle=axis==SampleInput::YawKey?r.yaw:r.roll;
            test(std::abs(r.yaw)>.1&&std::abs(r.roll)>.1,"both axes active");
            test(std::abs(r.held+r.tail-angle)<1.e-8,"selected component only");
        }
    }
    for(double demand:{.4,1.,-1.})for(double gain:{1.,1.5,2.,2.5}){
        Jet first=j,second=j;
        for(Jet* a:{&first,&second}){
            a->cfg=cfg;a->cfg.scoutKeyRoll=a==&first?100:183;a->cfg.rollGain=gain;
            a->reset({0,0,400.});
        }
        for(int tick=0;tick<230;++tick){
            JetInput stick;
            if(tick<180){stick.analogRoll=true;stick.roll=demand;}
            first.step(stick);second.step(stick);
            test(std::abs(first.rollRate-second.rollRate)<1.e-8,"keyboard roll altered stick response");
        }
    }
}
}
int main(int count,char** args){
    try{test(count==3,"TestPlans <Flight> <out>");fs::create_directories(args[2]);slots(args[1],args[2]);controls(args[1],args[2]);
        std::cout<<"PASS Plans "<<checks<<" checks, all 12 named slots, P4 migration, 520 response measurements\n";return 0;}
    catch(const std::exception& e){std::cerr<<"FAIL Plans "<<e.what()<<'\n';return 1;}
}
