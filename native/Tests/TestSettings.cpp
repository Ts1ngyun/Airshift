// Menu acceptance probes. Run TestSettings [Flight folder] [fresh profile file].
#include "Settings.h"
#include "Hangar.h"
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <limits>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <string_view>

namespace {
using namespace air;
namespace fs=std::filesystem;
int checks=0;
void expect(bool ok,const char* detail,int line) {
    ++checks;
    if(!ok) {
        std::cerr<<"FAIL  line "<<line<<"  "<<detail<<'\n';
        std::exit(1);
    }
}
#define VERIFY(expr) expect(bool(expr),#expr,__LINE__)

std::string serialize(const Options& o) {
    std::ostringstream stream;
    o.write(stream);
    return stream.str();
}

// P3 consisted of a single header followed by 13 values per aircraft.
// Supply the old layout without invoking a version-3 writer in the game.
std::string legacyOptions(const Options& o){
    std::istringstream current(serialize(o));
    std::ostringstream old;
    std::string header,line,value;
    std::getline(current,header);
    VERIFY(header.starts_with("P6 "));
    std::istringstream fields(header.substr(3));
    old<<"P3";
    for(int i=0;i<29;++i){VERIFY(fields>>value);old<<" "<<value;}
    old<<'\n';
    for(int frame=0;frame<4;++frame){
        std::getline(current,line);
        std::istringstream row(line);
        for(int i=0;i<13;++i){
            VERIFY(row>>value);
            if(i)old<<' ';
            old<<value;
        }
        old<<'\n';
    }
    return old.str();
}

struct Menu {
    Settings s;
    Pilot p;
    Options& o=p.opt;

    void pick(int tab,std::string_view field) {
        s.tab=tab;
        const auto rows=s.rows(p);
        for(int i=0;i<int(rows.size());++i) {
            if(rows[i].name==field) {
                s.row=i;
                return;
            }
        }
        std::cerr<<"missing option "<<field<<"\n";
        std::exit(1);
    }
    void step(int delta=1) { s.adjust(p,delta); }
    void edit(int tab,std::string_view field,int delta=1) { pick(tab,field);step(delta); }
    std::string value() const { return s.rows(p).at(s.row).value; }

    void catalogue(const fs::path& flight) {
        VERIFY(p.load(flight,fs::path{}));
        const std::string before=serialize(o);
        const auto labels=s.tabs(p);
        VERIFY(labels.size()==9 && labels[4]=="键位");
        VERIFY(o.aircraft==1&&o.primary[0]==1&&o.primary[1]==1&&!o.showTypes);
        VERIFY(!o.classicScore&&o.showArc);
        VERIFY(o.defense&&o.startRange==0&&o.rangeScale==100&&o.dropScale==100&&o.travelScale==100);
        VERIFY(o.duration==120&&o.mapSpan==300);
        VERIFY(o.padLayout==0&&!o.padInvert&&o.deadzone==12&&o.preset==0);
        for(int i=0;i<4;++i){
            const auto& f=o.craft[i];
            VERIFY(f.aircraft==i&&f.recorded&&f.keyMouse&&f.bodyAim&&f.zoomTap&&f.cameraReturn);
            VERIFY(f.shake&&f.rotor64&&f.cruise16==1&&f.data210&&f.data212);
            VERIFY(!f.aspect04&&!f.seat04&&!f.invertY&&!f.autoLevel&&!f.mouseRoll&&!f.mixedAxis);
            VERIFY(f.sensitivity==1&&f.pitchGain==1&&f.yawGain==1&&f.rollGain==1&&f.fov==65);
            VERIFY(f.opticalZoom==2&&f.zoomTable==1&&f.firstSens==100&&f.zoomSens==52);
            VERIFY(f.scoutKeyRoll==183&&f.mousePitchRate==32&&f.mouseResponse==65&&f.cooldown==(i?0:1.2));
            VERIFY(f.inertia==52&&f.level==8&&f.sink==100&&f.follow==100&&f.drift==100);
            VERIFY(f.descentPower==100&&f.flightSpeed==100&&f.liftPower==100);
            VERIFY(f.pitchCockpitSens==100&&f.rollCockpitSens==100&&f.yawCockpitSens==100);
        }
        const int expected[]={31,31,22,3,27,8,9,17};
        for(int t=0;t<8;++t) {
            s.tab=t;
            const auto rows=s.rows(p);
            VERIFY(int(rows.size())==expected[t]);
            std::set<std::string> unique;
            for(const auto& entry:rows) {
                VERIFY(!entry.name.empty() && !entry.value.empty() && !entry.note.empty());
                VERIFY(unique.insert(entry.name).second);
            }
            s.row=-1;
            step();
            s.row=600;
            step();
        }
        s.tab=10;
        VERIFY(s.rows(p).empty());
        step();
        VERIFY(before==serialize(o));
        VERIFY(!o.readNotice && !p.custom);
    }

    void rails(){
        const auto initial=o;
        o.course=2;o.setAircraft(0);o.normalize();
        pick(7,"鼠标灵敏度");s.setLevel(p,1.);
        VERIFY(o.craft[0].sensitivity==2.5&&o.craft[1].sensitivity==1.);
        s.setLevel(p,0.);VERIFY(o.craft[0].sensitivity==.05);
        pick(2,"视野角");s.setLevel(p,.6);
        for(auto& frame:o.craft)VERIFY(frame.fov==84.);
        pick(2,"悬停切换冷却");s.setLevel(p,0.);VERIFY(o.craft[0].cooldown==.1);
        s.setLevel(p,1.);VERIFY(o.craft[0].cooldown==6.);
        pick(1,"毒刺速度");s.setLevel(p,1.);
        VERIFY(o.waveSpeeds[1]==200&&o.waveSpeeds[2]==100);
        pick(0,"主武器 · 弹体速度");s.setLevel(p,.75);
        VERIFY(value().starts_with("125%"));
        s.setLevel(p,0.);VERIFY(value().starts_with("50%"));
        o=initial;
    }

    void lenses(const fs::path& dir,const fs::path& profile) {
        const auto initial=o;
        VERIFY(o.training.airFov==86&&o.training.aaFov==96);
        pick(2,"飞机第三人称视野");
        VERIFY(value()=="86°");
        s.setLevel(p,1.);step();
        VERIFY(value()=="120°"&&o.training.aaFov==96);
        o.course=Training::defence;
        pick(2,"AA 第三人称视野");
        VERIFY(value()=="96°");
        s.setLevel(p,0.);step(-1);
        VERIFY(value()=="80°"&&o.training.airFov==120);
        for(int i=80;i<=120;++i){
            VERIFY(o.training.aaFov==i&&o.training.airFov==120);
            VERIFY(std::abs(s.rows(p)[s.row].proportion-(i-80)/40.)<1.e-10);
            step();
        }
        VERIFY(o.training.aaFov==120);
        s.setLevel(p,.425);
        VERIFY(value()=="97°");
        o.course=initial.course;
        pick(2,"飞机第三人称视野");
        for(int i=120;i>=80;--i){
            VERIFY(o.training.airFov==i&&o.training.aaFov==97);
            step(-1);
        }
        VERIFY(o.training.airFov==80);
        for(const auto& craft:o.craft)VERIFY(craft.fov==65);
        if(!profile.empty()){
            auto file=profile;file+=".lens";
            VERIFY(!fs::exists(file)&&p.save(file));
            Pilot restored;
            VERIFY(restored.load(dir,file)&&restored.opt.training.airFov==80&&restored.opt.training.aaFov==97);
            restored.opt.course=Training::defence;
            VERIFY(restored.save(file)&&p.load(dir,file)&&p.gunner());
            VERIFY(o.training.airFov==80&&o.training.aaFov==97);
        }
        // A pre-slider profile must restore the independent defaults.
        std::istringstream prior(serialize(initial));
        VERIFY(o.read(prior)&&o.training.airFov==86&&o.training.aaFov==96);
        o=initial;
    }

    void practice() {
        edit(0,"机型",-1);
        VERIFY(o.aircraft==0);
        pick(0,"训练模式");
        o.course=2;
        for(int i=2;i<=Training::defence;++i) {
            VERIFY(o.course==i && value()==courseName(i));
            step(0);
        }
        VERIFY(o.course==2);
        edit(0,"难度",-1); VERIFY(o.difficulty==0);
        step(-1); VERIFY(o.difficulty==2);
        VERIFY(o.opponent==3&&o.rivalStyle==1);
        edit(0,"狗斗对手",-1); VERIFY(o.opponent==2);
        edit(0,"对手机动",1); VERIFY(o.rivalStyle==2);step(-1);VERIFY(o.rivalStyle==1);
        edit(0,"移动靶速度",-1);VERIFY(o.groundPace==99);
        edit(0,"教学课目",-1); VERIFY(o.lesson==hangar::classCount(o.aircraft)-1);
        step(0); VERIFY(o.lesson==0);
        pick(0,"主武器"); VERIFY(o.primary[0]==1&&value()=="30 mm 机炮");
        step();VERIFY(o.primary[0]==0&&value()=="25 mm 机炮");
        step();VERIFY(o.primary[0]==1&&value()=="30 mm 机炮");
        edit(0,"副武器",-1);VERIFY(o.secondary[0]==3&&value()=="空对地导弹");
        edit(0,"副武器",-1); VERIFY(o.secondary[0]==2 && value()=="雷达制导导弹");
        edit(0,"起始高度",-1); VERIFY(o.spawnHeight==1100);
        edit(0,"机型"); VERIFY(o.aircraft==1&&o.spawnHeight==0&&o.heights[0]==1100);
        edit(0,"起始高度",-1); VERIFY(o.spawnHeight==600);
        edit(0,"起始高度"); VERIFY(o.spawnHeight==0);
        edit(0,"主武器"); VERIFY(o.primary[1]==0 && value()=="7.62 mm 机枪");
        edit(0,"副武器"); VERIFY(o.secondary[1]==1 && value()=="空对地导弹");
        edit(0,"机型"); VERIFY(o.aircraft==2);
        edit(0,"主武器"); VERIFY(o.primary[2]==0 && value()=="反载具火箭弹");
        edit(0,"副武器"); VERIFY(o.secondary[2]==1);
        edit(0,"机型"); VERIFY(o.aircraft==3);
        edit(0,"副武器"); VERIFY(o.secondary[3]==0 && value()=="无");
        edit(0,"起始高度",-1); VERIFY(o.spawnHeight==800);
        edit(0,"机型"); VERIFY(o.aircraft==0&&o.spawnHeight==1100&&o.primary[0]==1&&o.secondary[0]==2);
        edit(0,"起始高度");VERIFY(o.spawnHeight==0);
        std::set<int> maps;
        pick(0,"训练规则");
        for(int n=0;n<21;++n) {
            VERIFY(maps.insert(o.skillMap).second);
            step();
        }
        VERIFY(o.skillMap==0 && maps.contains(-1) && maps.contains(601) && maps.contains(997) && !maps.contains(624));
        o.skillMap=624;step();VERIFY(o.skillMap==625);
        edit(0,"训练种子",-1); VERIFY(o.seed==212);
        edit(0,"耐久规则");VERIFY(o.classicScore);
        edit(0,"训练参数");edit(0,"座舱与规则");
        for(const auto& f:o.craft)VERIFY(!f.data210&&!f.data212);
        edit(0,"训练参数");edit(0,"座舱与规则");
        for(const auto& f:o.craft)VERIFY(f.data210&&f.data212);
        edit(0,"每轮时长");VERIFY(o.duration==300);
        step();VERIFY(o.duration==0&&value()=="不限时");step(-1);VERIFY(o.duration==300);
        pick(0,"起点水平靶距");
        for(int n:{200,300,350,500,700,850,0,200}){step();VERIFY(o.startRange==n);}
        edit(0,"射程倍率",-1);edit(0,"弹道下坠");edit(0,"弹体飞行速度");
        VERIFY(o.rangeScale==99&&o.dropScale==101&&o.travelScale==101);
        const auto snapshot=o;
        o.setAircraft(0);o.primary[0]=1;o.secondary[0]=1;
        VERIFY(o.tableFire);
        edit(0,"发射与散布");VERIFY(!o.tableFire);
        edit(0,"发射与散布");VERIFY(o.tableFire);
        edit(0,"主武器 · 离架散布",-1);VERIFY(o.feel[4].scatter==99);
        edit(0,"副武器 · 离架散布");VERIFY(o.feel[19].scatter==101);
        edit(0,"主武器 · 下坠力度");edit(0,"主武器 · 散热速度",-1);
        edit(0,"副武器 · 锁定半角");edit(0,"副武器 · 锁定距离",-1);
        VERIFY(o.feel[4].drop==101&&o.feel[4].cooling==99);
        VERIFY(o.feel[19].lockAngle==13&&o.feel[19].lockDistance==449);
        o.setAircraft(2);o.secondary[2]=0;
        edit(0,"副武器 · 弹体速度");VERIFY(value().find("102.0 m/s")!=std::string::npos);
        for(const auto& item:s.rows(p))VERIFY(item.name!="副武器 · 下坠力度");
        VERIFY(o.feel[6].drop==100);
        o.secondary[2]=1;edit(0,"副武器 · 锁定距离");
        VERIFY(o.feel[7].lockDistance==351&&o.feel[19].lockDistance==449);
        edit(0,"副武器 · 装填速度",-1);
        std::istringstream saved(serialize(o));Options restored;
        VERIFY(restored.read(saved)&&restored.feel==o.feel&&restored.feel[7].reload==99);
        edit(0,"恢复武器距离",0);
        VERIFY(o.rangeScale==100&&o.feel[7].lockDistance==0&&o.feel[19].lockDistance==0);
        VERIFY(o.feel[7].reload==99&&o.feel[4].scatter==99&&o.feel[19].lockAngle==13);
        VERIFY(value()=="已用原表");
        o=snapshot;
    }

    void threats() {
        const bool oldCurve=o.fittedGuidance;
        edit(1,"来袭转向曲线");VERIFY(o.fittedGuidance!=oldCurve);
        std::istringstream curveStore(serialize(o));Options curveRestore;
        VERIFY(curveRestore.read(curveStore)&&curveRestore.fittedGuidance==o.fittedGuidance);
        edit(1,"来袭转向曲线");VERIFY(o.fittedGuidance==oldCurve);
        edit(1,"来袭频率",-1);edit(1,"来袭速度",1);edit(1,"来袭锁定强度",-1);
        VERIFY(o.wavePace==99&&o.waveScale==101&&o.lockStrength==99);
        edit(1,"毒刺速度",1);edit(1,"空空导弹速度",-1);
        VERIFY(o.waveSpeeds[1]==101&&o.waveSpeeds[7]==100&&o.waveSpeeds[9]==99);
        edit(1,"AA 30 mm"); edit(1,"地载哈气");
        edit(1,"来袭全关",0);
        VERIFY(o.threats==0 && !o.gunsAA && !o.gunsRoad);
        for(int i=0;i<10;++i) {
            s.row=3+i;
            step(0);
            VERIFY(o.threats==(1<<(i+1))-1);
        }
        VERIFY(o.threats==1023);
        edit(1,"敌方开火",0);
        VERIFY(!o.enemyFire && o.threats==1023);
        edit(1,"来袭组合");
        VERIFY(o.threats==0);
        step();VERIFY(o.threats==567 && o.gunsAA&&!o.gunsRoad);
        step();VERIFY(o.threats==547 && !o.gunsAA&&!o.gunsRoad);
        step();VERIFY(o.threats==1023 && o.gunsAA&&o.gunsRoad);
        step();VERIFY(o.threats==65 && !o.gunsAA&&!o.gunsRoad);
        edit(1,"防空双发"); VERIFY(o.threats==69);
        edit(1,"步兵线控"); VERIFY(o.threats==5);
        edit(1,"来袭组合",-1); VERIFY(o.threats==0);
        edit(1,"AA 准度",-1);
        for(int i=0;i<40;++i)step(-1);
        VERIFY(o.accuracy==0);
        for(int i=0;i<40;++i)step();
        VERIFY(o.accuracy==100);
        pick(1,"高威胁触发");
        for(int t:{30,15,-1,0,90,60,45}) {step(-1); VERIFY(o.markDelay==t);}
        edit(1,"规避辅助");VERIFY(!o.defense);
    }

    void flight() {
        auto& jet=o.craft[0];auto& scout=o.craft[1];
        s.tab=2;
        for(const auto& item:s.rows(p))VERIFY(item.name!="切换冷却"&&item.name!="模式过渡");
        VERIFY(jet.cooldown==1.2&&jet.transition==1.55);
        edit(2,"悬停切换冷却");VERIFY(jet.cooldown==1.3);step(-1);VERIFY(jet.cooldown==1.2);
        pick(2,"机能方案");
        VERIFY(value()=="DF 预设");
        step();VERIFY(jet.recorded&&jet.zoomTap&&jet.bodyAim&&jet.scoutKeyRoll==183);
        edit(2,"固定翼巡航");VERIFY(jet.cruise16==2);
        step();VERIFY(jet.cruise16==0);step();VERIFY(jet.cruise16==1);
        edit(2,"鼠标左右");VERIFY(jet.mouseRoll&&!jet.mixedAxis);
        step();VERIFY(!jet.mouseRoll&&jet.mixedAxis);step();VERIFY(!jet.mouseRoll&&!jet.mixedAxis);
        edit(2,"机身响应");VERIFY(!jet.recorded&&jet.keyMouse);step();
        edit(2,"键鼠协同");VERIFY(!jet.keyMouse);step();
        edit(2,"视角自动回正");VERIFY(!jet.cameraReturn);
        edit(2,"放大操作");VERIFY(!jet.zoomTap);
        edit(2,"鼠标微调");VERIFY(!jet.bodyAim);
        edit(7,"04 纵向微调");VERIFY(jet.aspect04);
        edit(7,"04 座舱倍率");VERIFY(jet.seat04);
        edit(7,"瞄具倍率");VERIFY(jet.opticalZoom==3);
        edit(7,"瞄具灵敏度表");VERIFY(jet.zoomTable==2);
        edit(2,"视野角");VERIFY(jet.fov==66&&scout.fov==66);
        edit(2,"自动回正");
        edit(2,"鼠标纵向反转");
        edit(5,"镜头晃动");VERIFY(!scout.shake&&!jet.shake);
        edit(2,"机型");
        VERIFY(s.rows(p).size()==22&&scout.fov==66);
        VERIFY(!scout.autoLevel&&!scout.invertY&&!scout.shake&&scout.cameraReturn&&scout.zoomTap);
        edit(2,"旋翼动力");VERIFY(!scout.rotor64);step();VERIFY(scout.rotor64);
        edit(2,"俯冲升力");VERIFY(!scout.steepLift);step();VERIFY(scout.steepLift);
        edit(7,"小鸟键盘横滚");VERIFY(scout.scoutKeyRoll==100);
        step();VERIFY(scout.scoutKeyRoll==145);step();VERIFY(scout.scoutKeyRoll==183);
        edit(7,"鼠标灵敏度");
        for(int i=0;i<260;++i)step();
        VERIFY(scout.sensitivity==2.5&&value()=="250%");
        for(int i=0;i<260;++i)step(-1);
        VERIFY(scout.sensitivity==.05&&value()=="5%");
        edit(7,"鼠标俯仰限速",-1);VERIFY(scout.mousePitchRate==31);
        edit(7,"俯仰倍率",-1);edit(7,"偏航倍率");edit(7,"横滚倍率");
        VERIFY(scout.pitchGain==.99&&scout.yawGain==1.01&&scout.rollGain==1.01);
        edit(7,"第一人称倍率");edit(7,"放大倍率",-1);edit(7,"鼠标响应速度");
        VERIFY(scout.firstSens==101&&scout.zoomSens==51&&scout.mouseResponse==66);
        edit(7,"座舱俯仰");edit(7,"座舱偏航",-1);edit(7,"座舱横滚");
        VERIFY(scout.pitchCockpitSens==101&&scout.yawCockpitSens==99&&scout.rollCockpitSens==101);
        edit(2,"自动平衡力度");edit(2,"松键下坠");edit(2,"操纵惯性");
        VERIFY(scout.level==9&&scout.sink==101&&scout.inertia==53);
        edit(2,"水平滑行惯性",-1);edit(2,"镜头跟随幅度");
        VERIFY(scout.drift==99&&scout.follow==101);
        edit(2,"升力",-1);edit(2,"主动下降率");edit(2,"飞行速度");
        VERIFY(scout.liftPower==99&&scout.descentPower==101&&scout.flightSpeed==101);
        edit(2,"机型");VERIFY(s.rows(p).size()==22&&o.aircraft==2);
        step();VERIFY(s.rows(p).size()==21&&o.aircraft==3);
        step();VERIFY(o.aircraft==0);
        VERIFY(jet.fov==66&&jet.invertY&&jet.autoLevel&&!jet.shake&&jet.cooldown==1.2);
    }

    void controls() {
        VERIFY(p.usePlan(PlanKind::Bindings,0));
        const auto pc=p.bindings[0],author=p.bindings[1];
        VERIFY(pc[size_t(Act::Up)][0]==160 && pc[size_t(Act::Down)][0]==162);
        VERIFY(author[size_t(Act::Up)][1]==6 && author[size_t(Act::Down)][1]==5);
        edit(4,"键位方案");
        VERIFY(o.preset==1 && p.label(Act::Up)=="↓");
        step(-1);
        pick(4,actionName(Act::Left));
        step(-1);
        VERIFY(s.slot==0 && !s.capturing);
        step(0); VERIFY(s.capturing);
        VERIFY(!s.captureKey(p,13) && s.capturing && !p.custom);
        VERIFY(!s.captureKey(p,46)&&s.capturing&&!p.custom&&o.preset==0);
        VERIFY(!s.captureKey(p,9)&&s.capturing&&!p.custom);
        VERIFY(!s.captureKey(p,27) && !s.capturing && !p.custom);
        step(0);
        VERIFY(s.captureKey(p,'D') && !s.capturing && p.custom && o.preset==2);
        VERIFY(p.label(Act::Left)=="D" && p.label(Act::Right)=="A");
        RawInput key;
        key.key('D',true);
        VERIFY(p.sample(key).flight.yaw==-1.);
        step(1); VERIFY(s.slot==1);
        step(0);
        const auto before=p.bindings[2];
        VERIFY(!s.captureKey(p,'W')&&s.capturing&&p.bindings[2]==before);
        VERIFY(s.captureKey(p,6));
        VERIFY(p.bindings[2][size_t(Act::Left)][1]==6);
        step(0); VERIFY(s.captureKey(p,46));
        VERIFY(p.bindings[2][size_t(Act::Left)][1]==0);
        const auto custom=p.bindings[2];
        VERIFY(p.storePlan(PlanKind::Bindings,2,"键位三"));
        edit(4,"键位方案");VERIFY(o.preset==0);
        step();VERIFY(o.preset==1);step();VERIFY(o.preset==2&&p.mapping()==custom);
        // Historical P3/P4 Windows snapshots still work without occupying a named slot.
        p.setPreset(3);
        VERIFY(o.preset==3&&p.label(Act::Left)=="A"&&p.mapping()[size_t(Act::Down)][1]==0);
        p.setPreset(4);VERIFY(o.preset==4&&p.mapping()[size_t(Act::Down)][1]==5&&o.craft[0].mouseRoll);
        o.setAircraft(1);
        VERIFY(p.mapping()[size_t(Act::Power)][0]=='F'&&p.mapping()[size_t(Act::More)][1]==32);
        VERIFY(!o.craft[1].mouseRoll&&p.mapping()[size_t(Act::Less)][1]==162);
        p.setPreset(5);VERIFY(o.preset==5&&p.mapping()[size_t(Act::Less)][1]==0);
        VERIFY(p.mapping()[size_t(Act::RollL)][1]==160&&p.mapping()[size_t(Act::RollR)][1]==162);
        o.setAircraft(0);
        p.setPreset(0);VERIFY(o.preset==0&&!o.craft[0].mouseRoll&&p.label(Act::Left)=="A");
        step();step();
        VERIFY(o.preset==2 && custom==p.bindings[2]);
        RawInput buffered;
        buffered.key('D',true);buffered.key(119,true);buffered.dx=3;
        buffered.deferFlight();
        buffered.key('D',false);buffered.key(119,false);
        buffered.deferFlight();
        VERIFY(!buffered.edge(119)&&!buffered.edge('D')&&buffered.dx==3&&p.sample(buffered).flight.yaw==-1.);
        buffered.consumed();
        VERIFY(!buffered.active('D')&&buffered.dx==0&&p.sample(buffered).flight.yaw==0.);
        VERIFY(pc==p.bindings[0] && author==p.bindings[1]);
        edit(3,"手柄布局");
        RawInput pad;
        pad.connected=true;
        pad.ly=.8;
        VERIFY(p.sample(pad).flight.throttle==0.);
        pad.ly=0.; p.sample(pad);
        pad.ly=.8; VERIFY(p.sample(pad).flight.throttle>.6);
        edit(3,"手柄布局"); VERIFY(p.sample(pad).flight.throttle==0.);
        edit(3,"摇杆死区");VERIFY(o.deadzone==13);
        edit(3,"手柄俯仰反转"); VERIFY(o.padInvert);
    }

    void inputDetails() {
        Pilot local=p;
        local.opt.setAircraft(0);
        local.setPreset(1);
        const auto personal=local.bindings[2];
        VERIFY(!local.rebind(Act::More,0,0)&&local.bindings[2]==personal&&local.opt.preset==1);
        VERIFY(local.rebind(Act::More,0,'W')&&local.opt.preset==1&&local.bindings[2]==personal);
        VERIFY(local.rebind(Act::More,0,'U')&&local.opt.preset==2);
        VERIFY(local.mapping()[size_t(Act::Up)][1]==6&&local.mapping()[size_t(Act::Left)][0]=='A');
        for(int code:{106,107,109,110,111,186,187,188,189,190,191,192,219,220,221,222}){
            VERIFY(local.rebind(Act::More,1,code)&&keyName(code)!="—");
            RawInput r;r.key(code,true);
            VERIFY(local.held(r,Act::More)&&local.edge(r,Act::More)&&local.sample(r).flight.throttle==1);
        }
        for(int code:{-1,3,7,9,13,27,46,108,112,123,185,193,223,256})
            VERIFY(!local.rebind(Act::More,1,code));
        for(int frame=0;frame<4;++frame){
            local.opt.setAircraft(frame);local.setPreset(1);
            RawInput r;r.key(20,true);
            VERIFY(local.held(r,Act::Look)==(frame==0));
            VERIFY(local.sample(r).flight.look==(frame==0));
            r.key('V',true);VERIFY(local.sample(r).flight.look);
        }
        local.opt.setAircraft(1);
        VERIFY(local.rebind(Act::Look,0,'K'));
        RawInput caps;caps.key(20,true);
        VERIFY(local.sample(caps).flight.look);
        local.setPreset(0);
        RawInput power;power.key(32,true);
        VERIFY(local.sample(power).flight.brake&&!local.sample(power).flight.boost);
        power.key(161,true);
        VERIFY(local.sample(power).flight.boost);

        local.opt.setAircraft(0);
        local.opt.padLayout=1;local.opt.deadzone=12;local.opt.padInvert=false;
        RawInput r;r.padDevice(1);
        r.ry=1;
        VERIFY(!local.sample(r).flight.analogPitch);
        r.ry=0;local.sample(r);
        r.ry=1;r.lx=.56;r.rx=-1;r.ly=-.56;
        auto f=local.sample(r).flight;
        VERIFY(f.pitch==-1&&f.roll==-1&&f.analogPitch&&f.analogRoll&&f.analogYaw);
        VERIFY(std::abs(f.throttle+.5)<1.e-12&&std::abs(f.yaw-.5)<1.e-12);
        r.key(160,true);r.key('D',true);r.key('A',true);r.key('W',true);
        f=local.sample(r).flight;
        VERIFY(f.pitch==1&&f.yaw==0&&f.roll==-1&&f.throttle==1);
        VERIFY(!f.analogPitch&&!f.analogYaw&&f.analogRoll);
        r={};r.padDevice(1);r.pad=64|128|8192;
        f=local.sample(r).flight;
        VERIFY(f.boost&&!f.balance&&f.mode&&f.view);
        f=local.sample(r).flight;VERIFY(f.boost&&!f.mode&&!f.view);
        r.pad=0;local.sample(r);
        for(int cause=0;cause<6;cause++){
            r.ry=1;
            if(cause==0)local.opt.padInvert=true;
            if(cause==1)local.opt.deadzone=24;
            if(cause==2)local.opt.setAircraft(1);
            if(cause==3){r.padDevice(2);r.ry=1;}
            if(cause==4)local.detachPad();
            if(cause==5){r.connected=false;local.sample(r);r.connected=true;}
            VERIFY(local.sample(r).flight.pitch==0);
            r.ry=0;local.sample(r);
            r.ry=1;VERIFY(local.sample(r).flight.pitch==1);
        }
        r.ry=0;r.pad=64|8192;
        f=local.sample(r).flight;
        VERIFY(!f.boost&&f.balance&&!f.mode);
        r.pad=0;r.lx=std::numeric_limits<double>::quiet_NaN();
        r.rx=std::numeric_limits<double>::infinity();
        f=local.sample(r).flight;
        VERIFY(f.yaw==0&&f.roll==0&&!f.analogYaw&&!f.analogRoll);
        local.opt.padLayout=3;r.lx=r.rx=0;r.lt=r.rt=.75;
        local.sample(r);r.rt=1;r.lt=0;
        const auto traditional=local.sample(r);
        VERIFY(traditional.flight.throttle==1&&!traditional.fire&&!traditional.flight.zoom);
    }

    void timedInput(){
        Pilot local=p;
        local.setPreset(0);
        local.opt.setAircraft(0);local.opt.padLayout=0;local.opt.craft[0].keyMouse=true;
        const double start=10;
        auto take=[&](RawInput& r,int tick,bool seat=false){
            return local.sampleTick(r,4,tick,start+4*dt,0,seat);
        };
        RawInput raw;
        raw.key('Q',true,start+.25*dt);raw.move(7,-4,start+.5*dt);
        raw.key('Q',false,start+1.1*dt);raw.move(-7,4,start+1.5*dt);
        raw.key('E',true,start+2.1*dt);raw.key('E',false,start+2.2*dt);
        raw.move(1,2,start+2.8*dt);raw.move(2,3,start+1.8*dt);
        raw.deferFlight();
        for(int i=0;i<4;++i){
            const auto f=take(raw,i).flight;
            VERIFY(f.roll==(i==0?-1:i==2?1:0));
            VERIFY(f.dx==(i==0?7:i==1?-7:i==2?3:0)&&f.dy==(i==0?-4:i==1?4:i==2?5:0));
        }
        raw.consumed();
        VERIFY(!raw.active('Q')&&!raw.active('E')&&!raw.dx&&!raw.dy);

        RawInput delayed;
        delayed.move(10,-4,start+dt*.4);delayed.move(12,-9,start+dt*1.2);
        delayed.key('W',true,start+1.35*dt);
        auto first=local.sampleTick(delayed,1,0,start+1.5*dt,.5).flight;
        VERIFY(first.dx==10&&first.dy==-4&&first.throttle==0);
        delayed.consumed();
        auto next=local.sampleTick(delayed,1,0,start+2.5*dt,.5).flight;
        VERIFY(next.dx==12&&next.dy==-9&&next.throttle==1);
        delayed.consumed();
        next=local.sampleTick(delayed,1,0,start+3.5*dt,.5).flight;
        VERIFY(next.dx==0&&next.dy==0&&next.throttle==1);

        RawInput view;
        view.move(10,5,start+.1*dt);view.key('C',true,start+2.1*dt);
        view.move(-2,-3,start+2.2*dt);
        for(int i=0;i<4;++i){
            const auto f=take(view,i).flight;
            VERIFY(f.view&&f.dx==(i==2?-2:0)&&f.dy==(i==2?-3:0));
        }
        for(int frame=0;frame<4;++frame){
            local.opt.setAircraft(frame);local.opt.craft[frame].keyMouse=true;
            RawInput head;
            head.move(8,0,start+.1*dt);head.key('V',true,start+.2*dt);head.move(4,9,start+.4*dt);
            const auto f=take(head,0,true).flight;
            VERIFY(f.look&&f.dx==((frame==0||frame==3)?4:12)&&f.dy==9);
        }
        local.opt.setAircraft(0);local.opt.craft[0].keyMouse=false;
        RawInput legacy;
        legacy.move(-4,2,start+.3*dt);legacy.move(12,6,start+3.5*dt);
        for(int i=0;i<4;++i){
            const auto f=take(legacy,i).flight;
            VERIFY(f.dx==2&&f.dy==2);
        }
        RawInput stale;
        stale.key('W',true,start-3*dt);stale.key('W',false,start-2*dt);
        stale.key('M',true,start+.2*dt);stale.key('M',false,start+2*dt);
        auto old=take(stale,0);VERIFY(!old.map&&old.flight.throttle==0);
    }

    void display() {
        edit(5,"警报音色",-1); VERIFY(o.audioBank==2);
        edit(5,"画质",-1); VERIFY(o.quality==2);
        edit(5,"帧率上限"); VERIFY(o.limit==144);
        step(); step(); VERIFY(o.limit==0);
        step(); VERIFY(o.limit==30);
        edit(5,"音效音量"); VERIFY(o.volume==43);
        edit(5,"战斗特效"); VERIFY(!o.effects);
        edit(5,"垂直同步"); VERIFY(!o.vsync);
        VERIFY(p.fxaa);
        edit(5,"快速抗锯齿"); VERIFY(!p.fxaa&&value()=="关闭");
        VERIFY(!p.languageMenu&&!p.catChinese);
        p.languageMenu=true;
        const auto beforeLanguage=serialize(o);
        pick(5,"界面语言");VERIFY(value()=="简体中文");
        step();VERIFY(value()=="极其猫中文"&&p.catChinese);
        step();VERIFY(value()=="简体中文"&&!p.catChinese);
        step();VERIFY(serialize(o)==beforeLanguage&&p.catChinese);
        p.languageMenu=false;
        edit(6,"训练遥测"); VERIFY(o.telemetry);
        edit(6,"操作提示"); VERIFY(!o.hints);
        edit(6,"小地图朝向"); VERIFY(!o.mapNorth);
        edit(6,"来袭类型"); VERIFY(o.showTypes);
        edit(6,"落点辅助");VERIFY(!o.showArc);
        edit(6,"座舱模型");VERIFY(!o.cockpit);
        VERIFY(o.flightAssist&&!p.skipLessonNotice);
        edit(6,"辅助瞄准");VERIFY(!o.flightAssist);edit(6,"辅助瞄准");
        edit(6,"教学须知");VERIFY(p.skipLessonNotice);
        pick(6,"小地图半径");
        for(int n:{450,700,1000,0,300,450}){step();VERIFY(o.mapSpan==n);}
        VERIFY(!o.readNotice);
    }

    void persistence(const fs::path& dir,const fs::path& profile) {
        Options copy;
        std::istringstream in(serialize(o));
        VERIFY(copy.read(in) && serialize(copy)==serialize(o));
        if(profile.empty()) return;
        VERIFY(!fs::exists(profile) && !fs::exists(profile.string()+".tmp"));
        VERIFY(p.save(profile));
        Pilot again;
        VERIFY(again.load(dir,profile));
        VERIFY(serialize(again.opt)==serialize(o) && again.custom==p.custom&&!again.fxaa&&again.skipLessonNotice);
        VERIFY(again.catChinese&&!again.languageMenu);
        again.catChinese=false;
        VERIFY(again.save(profile)&&again.load(dir,profile)&&!again.catChinese);
        {std::ofstream bad(profile,std::ios::app);bad<<"LANGUAGE1 broken\n";}
        VERIFY(again.load(dir,profile)&&!again.catChinese);
        VERIFY(p.save(profile)&&again.load(dir,profile)&&again.catChinese);
        for(int i=0;i<presetCount+2;++i) VERIFY(again.bindings[i]==p.bindings[i]);
        auto legacy=profile;legacy+=".p3";
        VERIFY(!fs::exists(legacy));
        std::ofstream old(legacy);
        const auto p3=legacyOptions(o);
        old<<p3<<p.custom<<'\n';
        for(auto pair:p.bindings[2])old<<pair[0]<<' '<<pair[1]<<'\n';
        old.close();
        VERIFY(old&&again.load(dir,legacy)&&again.fxaa&&again.custom==p.custom&&!again.catChinese);
        VERIFY(legacyOptions(again.opt)==p3&&again.bindings[2]==p.bindings[2]);
        VERIFY(!again.opt.classicScore&&again.opt.showArc&&!again.skipLessonNotice&&again.opt.flightAssist);
        VERIFY(again.opt.defense&&again.opt.duration==120&&again.opt.mapSpan==300&&again.opt.startRange==0);
        VERIFY(again.opt.rangeScale==100&&again.opt.dropScale==100&&again.opt.travelScale==100);
        VERIFY(again.opt.craft[0].recorded&&again.opt.craft[0].zoomTap&&again.opt.craft[0].keyMouse);
        Tape tape;tape.start=o;
        Command analog;
        analog.flight.pitch=1;analog.flight.roll=-1;analog.flight.yaw=.1;
        analog.flight.analogPitch=analog.flight.analogRoll=analog.flight.analogYaw=true;
        auto digital=analog;digital.flight.analogPitch=digital.flight.analogRoll=digital.flight.analogYaw=false;
        tape.data={analog,analog,digital,analog};
        auto edited=o;edited.craft[0].cruise16=2;edited.craft[0].mouseResponse=13;
        edited.craft[0].data210=edited.craft[0].data212=false;
        tape.edits={{2,edited}};
        auto path=profile;path+=".flight";
        Tape loaded;
        VERIFY(!fs::exists(path)&&tape.save(path)&&loaded.load(path));
        VERIFY(loaded.data==tape.data&&loaded.data[2]!=loaded.data[1]);
        VERIFY(serialize(loaded.start)==serialize(o)&&loaded.edits.size()==1);
        VERIFY(loaded.edits[0].tick==2&&serialize(loaded.edits[0].settings)==serialize(edited));
        path+=".v3";
        VERIFY(!fs::exists(path));
        std::ofstream prior(path);
        prior<<"AIRSHIFT_TAPE_3 120 2 0\n"<<p3<<"2 65 1 0 -1 0 5 -4\n";
        prior.close();
        VERIFY(prior&&loaded.load(path)&&loaded.data.size()==2&&loaded.data[0]==loaded.data[1]);
        VERIFY(legacyOptions(loaded.start)==p3&&loaded.edits.empty());
        VERIFY(!loaded.data[0].flight.analogPitch&&loaded.data[0].flight.boost&&loaded.data[0].flight.brake);
        path+=".bad";
        VERIFY(!fs::exists(path));
        std::ofstream bad(path);
        bad<<"AIRSHIFT_TAPE_3 120 1 0\n"<<p3<<"1 65536 1 0 -1 0 5 -4\n";
        bad.close();
        VERIFY(bad&&!loaded.load(path)&&loaded.data.size()==2);
        auto win=profile;win+=".windows";
        Pilot windows=p;windows.opt.craft[2].mixedAxis=true;
        windows.setPreset(5);windows.opt.setAircraft(2);
        VERIFY(!windows.opt.craft[2].mixedAxis&&windows.mapping()[size_t(Act::RollL)][1]==160);
        VERIFY(!fs::exists(win)&&windows.save(win)&&again.load(dir,win));
        VERIFY(again.opt.preset==5&&again.mapping()==windows.mapping());
        again.setPreset(2);
        VERIFY(again.opt.craft[2].mixedAxis&&again.bindings[2]==p.bindings[2]);
    }
};
} // namespace

int main(int argc,char** argv) {
    const auto flight=argc>=2?fs::path(argv[1]):fs::path("Content/Flight");
    const auto profile=argc>=3?fs::path(argv[2]):fs::path{};
    Menu menu;
    menu.catalogue(flight);
    menu.rails();
    menu.lenses(flight,profile);
    menu.practice();
    menu.threats();
    menu.flight();
    menu.controls();
    menu.inputDetails();
    menu.timedInput();
    menu.display();
    menu.persistence(flight,profile);
    std::cout<<"PASS  Settings  "<<checks<<" checks  9 tabs, 4 loadouts, 21 practice/map rules, "
             <<"10 threat cards, dual bindings, pad rearm, "<<(profile.empty()?"serialization":"profile round trip")<<"\n";
}
