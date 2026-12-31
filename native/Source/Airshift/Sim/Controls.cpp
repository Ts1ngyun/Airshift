#include "Controls.h"
#include "Hangar.h"
#include "Arcade.h"
#include <fstream>
#include "FlightTables.h"
#include <iomanip>
#include <sstream>
#include <tuple>
#include <locale>
#include <cmath>
#include <map>
#include <string_view>
namespace air {
namespace {
constexpr int limits[]={30,60,90,120,144,200,0};
constexpr const char* ids[]={"KeyW","KeyS","KeyA","KeyD","KeyQ","KeyE","ArrowUp","ArrowDown","Space","ShiftLeft",
    "KeyZ","Balance","Rear","Map","Digit1","Digit2","Digit3","Fire","Zoom","Spot","Flare","Repair","KeyV","KeyR","KeyP","KeyH"};
static_assert(std::size(ids)==actionCount);
bool validKey(int k){
    if(k==0||k==1||k==2||k==4||k==5||k==6||k==8||k==20||k==32)return true;
    return (k>=37&&k<=40)||(k>=48&&k<=57)||(k>=65&&k<=90)||(k>=96&&k<=107)||
           (k>=109&&k<=111)||(k>=160&&k<=165)||(k>=186&&k<=192)||(k>=219&&k<=222);
}
// Existing P3 users may have assigned Tab or Del. Preserve them on disk only.
bool storedKey(int k){return validKey(k)||k==9||k==46;}
bool validLayout(const Keys& map){
    std::bitset<256> used;
    for(auto pair:map){
        if(!pair[0])return false;
        for(int code:pair)if(code){
            if(!storedKey(code)||used[code])return false;
            used.set(code);
        }
    }
    return true;
}
bool assignKey(Keys& map,Act action,int slot,int key){
    if(!validKey(key)||size_t(action)>=actionCount||slot<0||slot>1||(!slot&&!key))return false;
    auto& dst=map[size_t(action)][slot];
    if(dst==key)return true;
    if(key)for(auto& pair:map)for(int i=0;i<2;++i)if(pair[i]==key){
        if(i==0&&!dst)return false;
        std::swap(pair[i],dst);
        return true;
    }
    dst=key;
    return true;
}
// bindings.js makeBindings: an old unbound primary must never displace an
// existing primary. Recover the useful part of a damaged layout in two passes.
Keys restoreKeys(const Keys& saved,Keys fallback){
    if(validLayout(saved))return saved;
    std::bitset<256> used;
    for(auto& pair:fallback)pair[1]=0;
    for(size_t i=0;i<actionCount;++i){
        const int k=saved[i][0];
        if(k&&validKey(k)&&!used[k]&&assignKey(fallback,Act(i),0,k))used.set(k);
    }
    for(auto pair:fallback)used.set(pair[0]);
    for(size_t i=0;i<actionCount;++i){
        const int k=saved[i][1];
        if(k&&storedKey(k)&&!used[k]){fallback[i][1]=k;used.set(k);}
    }
    return fallback;
}
bool physical(const Keys& keys,int frame,Act action,int code){
    if(!code||code>=256||code<0)return false;
    const auto& pair=keys[size_t(action)];
    if(action==Act::Look&&frame!=0&&code==20&&pair[0]=='V')return false;
    return pair[0]==code||pair[1]==code;
}
bool active(const Keys& keys,int frame,Act action,const std::bitset<256>& state){
    if(size_t(action)>=actionCount)return false;
    for(int k:keys[size_t(action)])if(physical(keys,frame,action,k)&&state[k])return true;
    return false;
}
int horizontal(const JetConfig& f){return f.mixedAxis?2:f.mouseRoll?1:0;}
void horizontal(JetConfig& f,int value){f.mouseRoll=value==1;f.mixedAxis=value==2;}
double signedAxis(double v){return std::isfinite(v)?clamp(v,-1.,1.):0.;}
double dead(double v,double d){
    const double axis=signedAxis(v);
    return std::copysign(std::max(0.,std::abs(axis)-d)/(1.-d),axis);
}
bool timestamp(double t){return t>0.&&t<=1.e9&&std::isfinite(t);}
constexpr int ceilings[]={1100,600,600,800};
bool replaceFile(const std::filesystem::path& from,const std::filesystem::path& to){
    std::error_code ec;std::filesystem::rename(from,to,ec);return !ec;
}
int flags(const Command& c){
    const auto& f=c.flight;
    return int(f.boost)|(f.mode<<1)|(f.view<<2)|(f.zoom<<3)|(f.look<<4)|(f.balance<<5)|(f.brake<<6)|
        (c.fire<<7)|(c.flare<<8)|(c.repair<<9)|(c.mark<<10)|(c.map<<11)|(c.select<<12)|(c.demo<<14)|
        (f.analogPitch<<16)|(f.analogYaw<<17)|(f.analogRoll<<18);
}
void setFlags(Command& c,unsigned v){
    JetInput& f=c.flight;f.boost=(v&1)!=0;f.mode=(v&2)!=0;f.view=(v&4)!=0;f.zoom=(v&8)!=0;
    f.look=(v&16)!=0;f.balance=(v&32)!=0;f.brake=(v&64)!=0;
    c.fire=(v&128)!=0;c.flare=(v&256)!=0;c.repair=(v&512)!=0;c.mark=(v&1024)!=0;c.map=(v&2048)!=0;
    c.select=(v>>12)&3;c.demo=int((v>>14)&3);
    f.analogPitch=(v&(1u<<16))!=0;f.analogYaw=(v&(1u<<17))!=0;f.analogRoll=(v&(1u<<18))!=0;
}
}
int FlightBook::key(int mode,int tier,int craft,bool space){
    if(!Arcade::supported(mode)||tier<0||tier>2||craft<0||craft>3)return -1;
    if(space&&mode==Arcade::swarm)return previousCount+tier*4+craft;
    return (mode-Arcade::swarm)*12+tier*4+craft;
}
FlightBook::Entry FlightBook::best(int mode,int tier,int craft,bool space)const{
    const int n=key(mode,tier,craft,space);
    return n>=0?entries[n]:Entry{};
}
bool FlightBook::read(const std::filesystem::path& file){
    std::ifstream in(file);
    std::string tag;
    if(!(in>>tag)||(tag!="AIRSHIFT_BEST_1"&&tag!="AIRSHIFT_BEST_2"&&tag!="AIRSHIFT_BEST_3"))return false;
    std::array<Entry,count> checked{};
    const int slots=tag=="AIRSHIFT_BEST_3"?count:previousCount;
    for(int i=0;i<slots;++i){
        auto& e=checked[i];
        if(!(in>>e.points>>e.stars)||e.points<0||e.points>1000000||e.stars<0||e.stars>3)return false;
    }
    std::string trailing;
    if(in>>trailing)return false;
    // Only the two redesigned race courses need fresh scoreboards.
    if(tag=="AIRSHIFT_BEST_1")std::fill(checked.begin()+12,checked.end(),Entry{});
    entries=checked;return true;
}
bool FlightBook::submit(const std::filesystem::path& file,const Arcade& round){
    improved=failed=false;
    const int i=key(round.mode,round.tier,round.craft,round.scattered);
    if(i<0||!round.won()||round.legacy)return false;
    const Entry old=entries[i];
    previous=old.points;
    if(old.points>=round.points&&old.stars>=round.rating())return true;
    auto next=entries;
    next[i]={std::max(old.points,round.points),std::max(old.stars,round.rating())};
    auto temp=file;temp+=".tmp";
    std::ofstream out(temp);out.imbue(std::locale::classic());out<<"AIRSHIFT_BEST_3\n";
    for(auto e:next)out<<e.points<<' '<<e.stars<<'\n';
    out.close();
    if(!out||!replaceFile(temp,file)){failed=true;return false;}
    entries=next;improved=old.points<round.points;
    return true;
}
void RawInput::key(int vk,bool held,double time){
    if(vk<1||vk>=256||held==down[vk])return;
    if(timestamp(time)){
        if(!timed[vk])sampled.set(vk,down[vk]);
        timed.set(vk);
        events.push_back({events.empty()?time:std::max(time,events.back().time),vk,held,++sequence});
    }else if(timed[vk]){
        // A synthetic release (focus loss or menu takeover) wins immediately.
        timed.reset(vk);
        for(auto& e:events)if(e.code==vk)e.code=0;
    }
    if(held)pressed.set(vk);
    down.set(vk,held);
}
void RawInput::move(double x,double y,double time){
    if(!std::isfinite(x)||!std::isfinite(y)||(!x&&!y))return;
    dx+=x;dy+=y;
    if(timestamp(time))pointer.push_back({pointer.empty()?time:std::max(time,pointer.back().time),x,y,++sequence});
}
void RawInput::padDevice(int id){
    if(!connected||device!=id){
        device=id;pad=padPressed=0;lx=ly=rx=ry=lt=rt=0;
    }
    connected=true;
}
void RawInput::consumed(){
    dx=dy=0;wheel=0;pressed.reset();pending.reset();padPressed=0;
    if(!sampling){events.clear();pointer.clear();}
    else{
        events.erase(events.begin(),events.begin()+nextKey);
        pointer.erase(pointer.begin(),pointer.begin()+nextMove);
    }
    nextKey=nextMove=0;sampling=false;
    timed.reset();
    for(auto& event:events)if(event.code)timed.set(event.code);
}
bool Command::operator==(const Command& b) const{
    const auto& u=flight;const auto& v=b.flight;
    return flags(*this)==flags(b)&&u.pitch==v.pitch&&u.roll==v.roll&&u.yaw==v.yaw&&u.throttle==v.throttle&&u.dx==v.dx&&u.dy==v.dy;
}
std::string keyName(int k) {
    switch(k){
        case 0:return "—"; case 1:return "左键";case 2:return "右键";case 4:return "中键";case 5:return "鼠标 4";case 6:return "鼠标 5";
        case 8:return "退格";case 9:return "Tab";case 20:return "Caps";case 32:return "空格";case 37:return "←";case 38:return "↑";
        case 39:return "→";case 40:return "↓";case 46:return "Del";case 160:return "左 Shift";case 161:return "右 Shift";
        case 162:return "左 Ctrl";case 163:return "右 Ctrl";case 164:return "左 Alt";case 165:return "右 Alt";default:break;
    }
    if(k>=96&&k<=105)return "小键盘 "+std::to_string(k-96);
    if(k>=106&&k<=111&&k!=108)return std::string("小键盘 ")+"*+ -./"[k-106];
    if(k>=186&&k<=192)return std::string(1,";=,-./\x60"[k-186]);
    if(k>=219&&k<=222)return std::string(1,"[\\]'"[k-219]);
    if(validKey(k))return std::string(1,char(k));
    return "—";
}
const char* actionName(Act a) {
    static const char* actions[]={"升力 / 加速","降高 / 减速","左偏航","右偏航","左横滚","右横滚","压低机头","抬起机头",
        "悬停制动 / 加力","加力","巡航 / 悬停","保持平衡","自由观察","全图","主武器","副武器","切换武器","开火","瞄准 / 放大",
        "标记目标","热诱","快速修理","切换座舱","返回起点","暂停训练","操作指南"};
    static_assert(std::size(actions)==actionCount);
    return actions[size_t(a)];
}
const char* frameName(int i){
    static const char* names[]={"F-45A  固定翼","MH-33D  小鸟","AH-1035D  武直","CSV-35  运直"};
    return names[std::clamp(i,0,3)];
}
const char* courseName(int i){
    static const char* names[]={"巡航靶场","导弹规避","自定义训练","狗斗对练","飞行教学","全都是毒刺","潮汐穿环","AA 级景区","对地打击","摘车练习","AA 练习"};
    return names[std::clamp(i,0,10)];
}
const char* lessonName(int i){
    static const char* names[]={"速度与高度","滚转与反打","座舱与观察","模式与悬停","接敌与射击","识别与热诱","相向交会","回环与脱离","切圈与龙卷",
        "正舵转弯","反舵修正","高 Yo-Yo","低 Yo-Yo","反咬","对头交火","悬停洗地","悬停龙卷风"};
    static_assert(std::size(names)==hangar::classes);
    return names[std::clamp(i,0,hangar::classes-1)];
}
const char* presetName(int i){
    static constexpr const char* names[]={"PC 默认","Kiana 作者","自定义","经典","Windows A","Windows B"};
    static_assert(std::size(names)==presetCount);
    return names[std::clamp(i,0,presetCount-1)];
}
int limitAt(int i){return limits[std::clamp(i,0,int(std::size(limits))-1)];}
int limitIndex(int v){for(int i=0;i<int(std::size(limits));++i)if(limits[i]==v)return i;return 3;}

Options::Options(){for(int i=0;i<4;++i){craft[i].aircraft=i;if(i)craft[i].cooldown=0;}waveSpeeds.fill(100);}
void Options::setAircraft(int index){
    heights[aircraft]=spawnHeight;
    aircraft=std::clamp(index,0,3);
    spawnHeight=std::clamp(heights[aircraft],0,ceilings[aircraft]);
}
void Options::normalize(){
    aircraft=std::clamp(aircraft,0,3); course=std::clamp(course,0,Training::defence);
    training.normalize();
    if(!Training::wing(course,aircraft))setAircraft(2);
    challengeTier=std::clamp(challengeTier,0,2);
    lesson=std::clamp(lesson,0,hangar::classCount(aircraft)-1);opponent=std::clamp(opponent,0,3);difficulty=std::clamp(difficulty,0,2);
    rivalStyle=std::clamp(rivalStyle,0,2);rivalStore=std::clamp(rivalStore,0,2);
    groundPace=std::clamp(groundPace,0,180);wavePace=std::clamp(wavePace,50,180);
    waveScale=std::clamp(waveScale,50,150);lockStrength=std::clamp(lockStrength,50,150);
    for(int& value:waveSpeeds)if(value<50||value>200)value=100;
    waveSpeeds[0]=100;
    // feel.js:28-44. Unsupported axes have no consumer in the weapon row.
    for(size_t k=0;k<feel.size()+airGround.size();++k){
        if(!k||(k>11&&k<19)){feel[k]={};continue;}
        auto& w=k<feel.size()?feel[k]:airGround[k-feel.size()];
        auto clean=[](int& x,int lo,int hi,int fallback=100){if(x<lo||x>hi)x=fallback;};
        clean(w.scatter,0,200);clean(w.speed,50,150);clean(w.rate,50,200);clean(w.drop,0,200);
        clean(w.cooling,25,300);clean(w.reload,25,300);
        clean(w.lockAngle,2,30,0);clean(w.lockDistance,50,800,0);
    }
    for(int i=0;i<4;i++){
        primary[i]=std::clamp(primary[i],0,i<2?1:0);secondary[i]=std::clamp(secondary[i],0,i==0?3:i==2?2:i==3?0:1);
        // Keep legal P3 overrides outside the new menu limits when reading old tapes.
        auto& f=craft[i];f.aircraft=i;f.sensitivity=clamp(f.sensitivity,.05,3);
        f.pitchGain=clamp(f.pitchGain,.05,2.5);f.yawGain=clamp(f.yawGain,.05,2.5);f.rollGain=clamp(f.rollGain,.05,2.5);
        f.fov=clamp(f.fov,45,110);f.transition=clamp(f.transition,.5,5);f.cooldown=clamp(f.cooldown,0,6);
        if(!i&&f.cooldown<.1)f.cooldown=1.2; // P3/P4 stored zero when this setting was unused.
        f.mousePitchRate=clamp(f.mousePitchRate,5,85);
        // settings.js:47-103. Percentages are still in JS units here.
        if(i!=0)f.seat04=false;
        if(f.mixedAxis)f.mouseRoll=false;
        if(f.cruise16<0||f.cruise16>2)f.cruise16=1;
        if(f.scoutKeyRoll!=100&&f.scoutKeyRoll!=145&&f.scoutKeyRoll!=183)f.scoutKeyRoll=183;
        if(f.opticalZoom!=0&&(f.opticalZoom<2||f.opticalZoom>5))f.opticalZoom=2;
        if(f.zoomTable<1||f.zoomTable>4)f.zoomTable=1;
        f.inertia=clamp(f.inertia,0,100);f.level=clamp(f.level,0,100);f.sink=clamp(f.sink,0,200);
        f.descentPower=clamp(f.descentPower,45,170);f.flightSpeed=clamp(f.flightSpeed,50,175);
        f.liftPower=clamp(f.liftPower,45,170);f.follow=clamp(f.follow,0,150);f.drift=clamp(f.drift,55,160);
        f.mouseResponse=clamp(f.mouseResponse,0,100);
        f.firstSens=clamp(f.firstSens,5,200);f.zoomSens=clamp(f.zoomSens,5,160);
        f.pitchCockpitSens=clamp(f.pitchCockpitSens,5,250);f.rollCockpitSens=clamp(f.rollCockpitSens,5,250);
        f.yawCockpitSens=clamp(f.yawCockpitSens,5,250);
        heights[i]=std::clamp(heights[i],0,ceilings[i]);
        savedAxes[i]=std::clamp(savedAxes[i],0,2);
    }
    threats&=1023;accuracy=std::clamp(accuracy,0,100);spawnHeight=std::clamp(spawnHeight,0,ceilings[aircraft]);
    heights[aircraft]=spawnHeight;
    skillMap=std::clamp(skillMap,-1,999);markDelay=std::clamp(markDelay,-1,120);
    if(startRange!=200&&startRange!=300&&startRange!=350&&startRange!=500&&startRange!=700&&startRange!=850)startRange=0;
    rangeScale=std::clamp(rangeScale,50,150);dropScale=std::clamp(dropScale,0,200);
    travelScale=std::clamp(travelScale,50,150);
    if(duration!=0&&duration!=120&&duration!=300)duration=120;
    if(mapSpan!=0&&mapSpan!=300&&mapSpan!=450&&mapSpan!=700&&mapSpan!=1000)mapSpan=300;
    preset=std::clamp(preset,0,presetCount-1);padLayout=std::clamp(padLayout,0,3);audioBank=std::clamp(audioBank,0,2);
    volume=std::clamp(volume,0,100);quality=std::clamp(quality,0,2);
    deadzone=std::clamp(deadzone,0,40);limit=limitAt(limitIndex(limit));
}
void Training::write(std::ostream& s)const{
    s<<' '<<target<<' '<<airdrop<<' '<<location<<' '<<speed<<' '<<accuracy<<' '<<moving<<' '<<returnFire<<' '
     <<manual<<' '<<gun<<' '<<missile<<' '<<sensitivity<<' '<<scopeSensitivity
     <<' '<<aaHealth<<' '<<heavyHealth<<' '<<leadMode<<' '<<evasive;
}
bool Training::read(std::istream& s,bool extended){
    Training t;
    if(!(s>>t.target>>t.airdrop>>t.location>>t.speed>>t.accuracy>>t.moving>>t.returnFire>>t.manual
         >>t.gun>>t.missile>>t.sensitivity>>t.scopeSensitivity))return false;
    if(extended){
        if(!(s>>t.aaHealth>>t.heavyHealth>>t.leadMode>>t.evasive))return false;
    }else t.evasive=false; // Initial P8 drill recordings used a direct approach.
    auto checked=t;checked.normalize();if(checked!=t)return false;
    *this=t;return true;
}
void Options::write(std::ostream& o) const{
    const bool practice=training.custom!=Training{}.custom||training.ground!=Training{}.ground||
                        training.aaFov!=Training{}.aaFov||training.airFov!=Training{}.airFov;
    const bool expedition=practice||spaceSwarm||(!flightAssist&&!legacy211)||encounter!=0;
    const bool crew=expedition||training.takeover||training.standoff||rivalStore!=2||training.invertTurret||training.padLayout||training.deadzone!=12;
    const bool mapOptions=crew||training.iceland||!highMaps;
    const bool extraPage=mapOptions||Training::active(course)||training!=Training{}||airGround!=decltype(airGround){}||secondary[0]==3||secondary[2]==2;
    const bool expanded=extraPage||course>=5||challengeTier!=1||stingerFree;
    o<<std::setprecision(17)<<(practice?"P13 ":expedition?"P12 ":crew?"P11 ":mapOptions?"P10 ":extraPage?"P9 ":expanded?"P7 ":"P6 ")<<aircraft<<' '<<course<<' '<<opponent<<' '<<lesson<<' '<<difficulty<<' '<<threats<<' '
     <<gunsAA<<' '<<gunsRoad<<' '<<showTypes<<' '<<accuracy<<' '<<markDelay<<' '<<skillMap<<' '<<spawnHeight<<' '<<enemyFire<<' '
     <<preset<<' '<<padLayout<<' '<<audioBank<<' '<<volume<<' '<<quality<<' '<<limit<<' '<<deadzone<<' '
     <<padInvert<<' '<<vsync<<' '<<hints<<' '<<effects<<' '<<telemetry<<' '<<readNotice<<' '<<mapNorth<<' '<<seed<<' '
     <<classicScore<<' '<<showArc<<' '<<defense<<' '<<startRange<<' '<<rangeScale<<' '<<dropScale<<' '
     <<travelScale<<' '<<duration<<' '<<mapSpan<<' '<<rivalStyle<<' '<<groundPace<<' '<<wavePace<<' '<<waveScale<<' '<<lockStrength;
    for(int i=1;i<=9;++i)o<<' '<<waveSpeeds[i];
    o<<' '<<cockpit<<' '<<fittedGuidance<<' '<<tableFire<<' '<<craft[1].steepLift<<' '<<craft[2].steepLift;
    if(expanded)o<<' '<<challengeTier<<' '<<stingerFree;
    if(extraPage)training.write(o);
    if(mapOptions)o<<' '<<training.iceland<<' '<<highMaps;
    if(crew)o<<' '<<training.standoff<<' '<<training.takeover<<' '<<rivalStore<<' '<<training.invertTurret<<' '<<training.padLayout<<' '<<training.deadzone;
    if(expedition)o<<' '<<flightAssist<<' '<<spaceSwarm<<' '<<encounter;
    if(practice)o<<' '<<training.custom.hp<<' '<<training.custom.delay<<' '<<training.ground.hp<<' '<<training.ground.delay<<' '<<training.airFov<<' '<<training.aaFov;
    for(size_t k=1;k<feel.size()+airGround.size();++k){
        const auto& w=k<feel.size()?feel[k]:airGround[k-feel.size()];
        if(w!=WeaponFeel{})o<<' '<<k<<' '<<w.speed<<' '<<w.drop<<' '<<w.rate<<' '<<w.reload
                            <<' '<<w.cooling<<' '<<w.lockAngle<<' '<<w.lockDistance<<' '<<w.scatter;
    }
    o<<'\n';
    for(int i=0;i<4;++i){
        auto& f=craft[i];o<<primary[i]<<' '<<secondary[i]<<' '<<f.fov<<' '<<f.sensitivity<<' '<<f.mousePitchRate<<' '
            <<f.pitchGain<<' '<<f.yawGain<<' '<<f.rollGain<<' '<<f.transition<<' '<<f.cooldown<<' '<<f.autoLevel<<' '<<f.shake<<' '<<f.invertY<<' '
            <<f.recorded<<' '<<f.rotor64<<' '<<f.data210<<' '<<f.data212<<' '<<f.keyMouse<<' '<<f.mouseRoll<<' '<<f.mixedAxis<<' '
            <<f.bodyAim<<' '<<f.cameraReturn<<' '<<f.zoomTap<<' '<<f.aspect04<<' '<<f.seat04<<' '
            <<f.cruise16<<' '<<f.scoutKeyRoll<<' '<<f.opticalZoom<<' '<<f.zoomTable<<' '<<f.inertia<<' '<<f.level<<' '<<f.sink<<' '
            <<f.descentPower<<' '<<f.flightSpeed<<' '<<f.liftPower<<' '<<f.mouseResponse<<' '<<f.firstSens<<' '<<f.zoomSens<<' '
            <<f.pitchCockpitSens<<' '<<f.rollCockpitSens<<' '<<f.yawCockpitSens<<' '<<f.follow<<' '<<f.drift<<' '
            <<(i==aircraft?spawnHeight:heights[i])<<' '<<savedAxes[i]<<'\n';
    }
}
bool Options::read(std::istream& in,bool live){
    std::string magic;
    if(!(in>>magic)||(magic!="P3"&&magic!="P4"&&magic!="P5"&&magic!="P6"&&magic!="P7"&&magic!="P8"&&magic!="P9"&&magic!="P10"&&magic!="P11"&&magic!="P12"&&magic!="P13"))return false;
    const bool practice=magic=="P13";
    const bool expedition=practice||magic=="P12";
    const bool crew=expedition||magic=="P11";
    legacy211=legacy212=legacy213=legacy214=legacy215=false;flightAssist=true;spaceSwarm=false;encounter=0;
    const bool mapOptions=crew||magic=="P10";
    highMaps=true;
    const bool newDrill=mapOptions||magic=="P9";
    const bool extraPage=newDrill||magic=="P8";
    const bool expanded=extraPage||magic=="P7";
    training={};airGround={};rivalStore=2;legacyFlight=false;
    if(expanded)magic="P6";
    challengeTier=1;stingerFree=false;
    fittedGuidance=false;
    tableFire=live;
    craft[1].legacyScoutAxis=!live&&magic!="P6";
    craft[1].steepLift=craft[2].steepLift=live;
    feel={};
    if(!(in>>aircraft>>course>>opponent>>lesson>>difficulty>>threats>>gunsAA>>gunsRoad>>showTypes>>accuracy>>markDelay
        >>skillMap>>spawnHeight>>enemyFire>>preset>>padLayout>>audioBank>>volume>>quality>>limit>>deadzone
        >>padInvert>>vsync>>hints>>effects>>telemetry>>readNotice>>mapNorth>>seed))return false;
    if(magic=="P3"){heights={};savedAxes={};preset=std::clamp(preset,0,2);}
    else {
        if(!(in>>classicScore>>showArc>>defense>>startRange>>rangeScale>>dropScale>>travelScale>>duration>>mapSpan))return false;
        // Earlier P4 test files have the same first 38 tokens and no wave overrides.
        std::string line;
        if(!std::getline(in,line))return false;
        std::istringstream extra(line);
        extra>>std::ws;
        if((magic=="P5"||magic=="P6")&&extra.eof())return false;
        if(!extra.eof()){
            if(!(extra>>rivalStyle>>groundPace>>wavePace>>waveScale>>lockStrength))return false;
            for(int i=1;i<=9;++i)if(!(extra>>waveSpeeds[i]))return false;
            extra>>std::ws;
            if(!extra.eof()&&!(extra>>cockpit))return false;
            if((magic=="P5"||magic=="P6")&&!(extra>>fittedGuidance))return false;
            if(magic=="P6"&&!(extra>>tableFire>>craft[1].steepLift>>craft[2].steepLift))return false;
            if(expanded&&(!(extra>>challengeTier>>stingerFree)||challengeTier<0||challengeTier>2))return false;
            if(extraPage&&!training.read(extra,newDrill))return false;
            if(mapOptions&&!(extra>>training.iceland>>highMaps))return false;
            if(crew&&(!(extra>>training.standoff>>training.takeover>>rivalStore>>training.invertTurret>>training.padLayout>>training.deadzone)||
                       training.padLayout<0||training.padLayout>3||training.deadzone<0||training.deadzone>40||rivalStore<0||rivalStore>2||
                       (training.standoff&&training.evasive)||(training.takeover&&training.leadMode!=2)))return false;
            if(expedition&&(!(extra>>flightAssist>>spaceSwarm>>encounter)||encounter<0||encounter>65535))return false;
            if(practice){
                auto& a=training.custom;auto& b=training.ground;
                if(!(extra>>a.hp>>a.delay>>b.hp>>b.delay>>training.airFov>>training.aaFov)||
                   training.airFov<Training::minFov||training.airFov>Training::maxFov||
                   training.aaFov<Training::minFov||training.aaFov>Training::maxFov||
                   a.hp!=Training::stepHealth(a.hp,0)||b.hp!=Training::stepHealth(b.hp,0)||
                   a.delay!=a.next(0,true)||b.delay!=b.next(0,false))return false;
            }
            std::bitset<WeaponFeelSet{}.size()+2> used;
            for(extra>>std::ws;!extra.eof();extra>>std::ws){
                size_t k=0;
                if(!(extra>>k)||k==0||(k>11&&k<19)||k>=feel.size()+(extraPage?2:0)||used.test(k))return false;
                used.set(k);
                auto& w=k<feel.size()?feel[k]:airGround[k-feel.size()];
                if(!(extra>>w.speed>>w.drop>>w.rate>>w.reload>>w.cooling>>w.lockAngle>>w.lockDistance))return false;
                if(magic=="P6"&&!(extra>>w.scatter))return false;
            }
        }
    }
    for(int i=0;i<4;i++){
        auto& f=craft[i];
        if(!(in>>primary[i]>>secondary[i]>>f.fov>>f.sensitivity>>f.mousePitchRate>>f.pitchGain>>f.yawGain>>f.rollGain
                >>f.transition>>f.cooldown>>f.autoLevel>>f.shake>>f.invertY)||
                !std::isfinite(f.fov+f.sensitivity+f.mousePitchRate+f.pitchGain+f.yawGain+f.rollGain+f.transition+f.cooldown))return false;
        if(magic=="P3")continue;
        if(!(in>>f.recorded>>f.rotor64>>f.data210>>f.data212>>f.keyMouse>>f.mouseRoll>>f.mixedAxis
               >>f.bodyAim>>f.cameraReturn>>f.zoomTap>>f.aspect04>>f.seat04
               >>f.cruise16>>f.scoutKeyRoll>>f.opticalZoom>>f.zoomTable>>f.inertia>>f.level>>f.sink
               >>f.descentPower>>f.flightSpeed>>f.liftPower>>f.mouseResponse>>f.firstSens>>f.zoomSens
               >>f.pitchCockpitSens>>f.rollCockpitSens>>f.yawCockpitSens>>f.follow>>f.drift
               >>heights[i]>>savedAxes[i])||
               !std::isfinite(f.inertia+f.level+f.sink+f.descentPower+f.flightSpeed+f.liftPower+f.mouseResponse+
                              f.firstSens+f.zoomSens+f.pitchCockpitSens+f.rollCockpitSens+f.yawCockpitSens+f.follow+f.drift))return false;
    }
    normalize();return true;
}
namespace {
// PROFILE1 is generated from Ready/Flight/Practice.json#/profile. This is the
// result of pilotOptions(), including the fresh profile's Kiana flight feel,
// not the raw defaults and not the Kiana key layout.
bool practiceDefaults(const std::filesystem::path& file,Pilot& pilot){
    auto& o=pilot.opt;
    auto in=tables::open(file);in.imbue(std::locale::classic());
    std::map<std::string,std::string> fields;
    std::string key,value;
    if(!(in>>key)||key!="PROFILE1")return false;
    while(in>>key){
        if(!(in>>value)||!fields.emplace(key,value).second)return false;
        if(key.starts_with("loadout.")){
            if(!(in>>value)||!fields.emplace(key+".second",value).second)return false;
        }
    }
    bool ok=in.eof();
    auto read=[&](const char* name,auto& dst){
        std::istringstream entry(fields[name]);entry.imbue(std::locale::classic());
        if(!(entry>>dst)||!entry.eof()||!std::isfinite(double(dst)))ok=false;
    };
    auto choice=[&](const char* name,std::initializer_list<std::string_view> options){
        int i=0;
        for(auto option:options){if(fields[name]==option)return i;++i;}
        ok=false;
        return 0;
    };
    o.aircraft=choice("airframe",{"jet","scout","heavy","transport"});
    o.primary[0]=choice("loadout.jet",{"cannon25","cannon30"});
    o.secondary[0]=choice("loadout.jet.second",{"rocket70","airMissile","jetRadar","ground"});
    o.primary[1]=choice("loadout.scout",{"mg762","cannon20"});
    o.secondary[1]=choice("loadout.scout.second",{"infantry","ground"});
    o.primary[2]=choice("loadout.heavy",{"vehicle"});
    o.secondary[2]=choice("loadout.heavy.second",{"wire","airMissile","ground"});
    o.padLayout=choice("padLayout",{"off","standard","left","traditional"});
    o.padInvert=choice("padPitch",{"push","pull"})==1;
    o.quality=choice("quality",{"low","auto","high"});
    o.classicScore=choice("scoring",{"viewer","classic"})==1;
    read("showArc",o.showArc);
    read("cockpit",o.cockpit);
    read("defense",o.defense);read("startRange",o.startRange);read("rangeScale",o.rangeScale);
    read("dropScale",o.dropScale);read("travelScale",o.travelScale);read("duration",o.duration);read("mapSpan",o.mapSpan);
    read("groundPace",o.groundPace);read("wavePace",o.wavePace);read("waveScale",o.waveScale);read("lockStrength",o.lockStrength);
    o.opponent=3;o.rivalStyle=1; // main.js:64-70. A fresh pilot uses cycle + active.
    for(size_t k=1;k<o.feel.size();++k){
        if(k>11&&k!=19)continue;
        const auto id=std::to_string(k)+".";
        const auto info=[&](const char* name,auto& value){read(("mount."+id+name).c_str(),value);};
        auto& r=pilot.mounts[k];
        info("heat",r.heat);info("gravity",r.gravity);info("angle",r.angle);
        info("lock",r.lock);info("lock210",r.lock210);info("limit",r.limit);info("limit210",r.limit210);
        const auto setting=[&](const char* name,int& value){
            const std::string keyName="feel."+id+name;
            if(fields.contains(keyName))read(keyName.c_str(),value);
        };
        auto& w=o.feel[k];
        setting("speed",w.speed);setting("rate",w.rate);
        if(r.gravity)setting("drop",w.drop);
        if(r.heat)setting("cooling",w.cooling);else setting("reload",w.reload);
        if(r.lock){setting("lockAngle",w.lockAngle);setting("lockDistance",w.lockDistance);}
    }
    for(size_t k=1;k<o.waveSpeeds.size();++k){
        const auto card="wave."+std::to_string(k);
        if(fields.contains(card))read(card.c_str(),o.waveSpeeds[k]);
    }
    read("padDeadzone",o.deadzone);read("mapRule",o.skillMap);
    read("startHeight",o.spawnHeight);read("aaAccuracy",o.accuracy);read("markDelay",o.markDelay);
    read("telemetry",o.telemetry);read("showTypes",o.showTypes);read("mapNorth",o.mapNorth);read("volume",o.volume);
    o.heights.fill(o.spawnHeight);
    JetConfig f;
    f.recorded=choice("motionCurve",{"classic","recorded"})==1;
    f.zoomTap=choice("zoomMode",{"hold","tap"})==1;
    f.bodyAim=choice("aimControl",{"world","body"})==1;
    f.cruise16=choice("cruise16",{"0","1","v214"});
    horizontal(f,choice("axis",{"yaw","roll","mixed"}));
    bool reverse=false;
    read("reverse",reverse);f.invertY=!reverse;
    read("scoutKeyRoll",f.scoutKeyRoll);read("inertia",f.inertia);read("autoCorrect",f.autoLevel);
    read("level",f.level);read("sink",f.sink);read("data210",f.data210);read("data212",f.data212);
    read("opticalZoom",f.opticalZoom);read("zoomTable",f.zoomTable);read("rotor64",f.rotor64);
    read("aspect04",f.aspect04);read("seat04",f.seat04);read("keyMouse",f.keyMouse);
    read("cameraReturn",f.cameraReturn);read("mousePitchRate",f.mousePitchRate);
    read("mouseResponse",f.mouseResponse);read("drift",f.drift);read("sensitivity",f.sensitivity);
    read("pitchSens",f.pitchGain);read("rollSens",f.rollGain);read("yawSens",f.yawGain);
    f.sensitivity*=.01;f.pitchGain*=.01;f.rollGain*=.01;f.yawGain*=.01;
    read("firstSens",f.firstSens);read("zoomSens",f.zoomSens);
    read("pitchCockpitSens",f.pitchCockpitSens);read("rollCockpitSens",f.rollCockpitSens);
    read("yawCockpitSens",f.yawCockpitSens);
    read("descentPower",f.descentPower);read("flightSpeed",f.flightSpeed);read("liftPower",f.liftPower);
    read("follow",f.follow);read("fov",f.fov);read("shake",f.shake);
    if(!ok)return false;
    o.craft.fill(f);for(int i=1;i<4;++i)o.craft[i].cooldown=0;
    o.normalize();
    return true;
}
}
#include "GunnerInput.inl"
#include "PilotPlans.inl"
bool Pilot::load(const std::filesystem::path& dir,const std::filesystem::path& profile){
    auto f=tables::open(dir/"keys.dat");std::string name;
    if(!(f>>name)||name!="BINDINGS1")return false;
    for(size_t i=0;i<actionCount;i++){
        if(!(f>>name)||name!=ids[i])return false;
        for(int j=0;j<2;++j)for(int& k:bindings[j][i])if(!(f>>k)||!validKey(k))return false;
    }
    if(!validLayout(bindings[0])||!validLayout(bindings[1])||(f>>name))return false;
    bindings[2]=bindings[0];custom=false;fxaa=true;skipLessonNotice=false;catChinese=false;opt=Options{};detachPad();
    if(!practiceDefaults(dir/"profile.dat",*this))return false;
    // The differences relative to authorBindings() below are the resolved
    // applySnapshot() values for Project/assets/motion/flight04.json A/B.
    // Classic: no side-button pitch or jet-only Caps alternate.
    auto& classic=bindings[3];classic=bindings[1];
    for(Act a:{Act::Down,Act::Up,Act::Look})classic[size_t(a)][1]=0;
    auto& jet=bindings[4];jet=bindings[1];
    jet[size_t(Act::Less)][1]=0;jet[size_t(Act::Look)][1]=0;
    bindings[5]=jet;
    auto& heli=bindings[6];heli=bindings[1];
    heli[size_t(Act::Look)][1]=0;heli[size_t(Act::More)][1]=32;heli[size_t(Act::Power)][0]='F';
    auto& alternate=bindings[7];alternate=heli;
    alternate[size_t(Act::Less)][1]=0;alternate[size_t(Act::RollL)][1]=160;
    alternate[size_t(Act::RollR)][1]=162;alternate[size_t(Act::Boost)]={161,0};
    for(const auto& layout:bindings)if(!validLayout(layout))return false;
    refreshPlans();
    std::ifstream in(profile);in.imbue(std::locale::classic());Options saved=opt;Keys third{};bool has=false;
    if(!in||!saved.read(in,true)||!(in>>has))return true;
    for(auto& pair:third)for(auto& k:pair)if(!(in>>k))return true;
    bindings[2]=restoreKeys(third,classic);opt=saved;custom=has;
    if(opt.preset==2&&!custom)opt.preset=0;
    bool aliasing=true;
    if(in>>name&&(name=="DISPLAY1"||name=="DISPLAY2")&&in>>aliasing)fxaa=aliasing;
    // Earlier practice profiles could shadow the source defaults with stored
    // range edits. Reset these once, leaving all non-distance settings alone.
    if(name!="DISPLAY2"){
        opt.rangeScale=100;
        for(auto& item:opt.feel)item.lockDistance=0;
        for(auto& item:opt.airGround)item.lockDistance=0;
    }
    const int savedCourse=opt.course;
    if(gunner())opt.course=2;
    readPlans(in);
    opt.course=Training::defence;
    readGroundPlans(in);
    bool hide=false;
    if(in>>name>>hide&&name=="SCHOOL_NOTICE1"){
        skipLessonNotice=hide;
        std::string code;
        if(in>>name>>code&&name=="LANGUAGE1")catChinese=(code=="zh-Cat");
    }
    opt.course=savedCourse;
    return true;
}
bool Pilot::save(const std::filesystem::path& file) const{
    auto temp=file;temp+=".tmp";
    std::ofstream out(temp);out.imbue(std::locale::classic());
    opt.write(out);out<<custom<<'\n';
    for(auto p:bindings[2])out<<p[0]<<' '<<p[1]<<'\n';
    out<<"DISPLAY2 "<<fxaa<<'\n';
    writePlans(out);
    writeGroundPlans(out);
    out<<"SCHOOL_NOTICE1 "<<skipLessonNotice<<'\n';
    if(catChinese)out<<"LANGUAGE1 zh-Cat\n";
    out.close();return out&&replaceFile(temp,file);
}
const Keys& Pilot::mapping()const{
    if(gunner())return gunnerKeys;
    const int preset=std::clamp(opt.preset,0,presetCount-1);
    return bindings[preset+(preset>=4&&opt.aircraft!=0?2:0)];
}
bool Pilot::held(const RawInput& input,Act a)const{
    return active(mapping(),opt.aircraft,a,input.down|input.pressed|input.pending);
}
bool Pilot::edge(const RawInput& input,Act a)const{
    return active(mapping(),opt.aircraft,a,input.pressed);
}
std::string Pilot::label(Act a)const{
    const auto& k=mapping()[size_t(a)];return keyName(k[0]?k[0]:k[1]);
}
std::string Pilot::lessonKey(Act a,bool compact)const{
    const auto& pair=mapping()[size_t(a)];
    const bool second=physical(mapping(),opt.aircraft,a,pair[1]);
    if(!second||pair[0]==pair[1])return label(a);
    if(!pair[0]||(compact&&(a==Act::Up||a==Act::Down)&&(pair[1]==5||pair[1]==6)))return keyName(pair[1]);
    if(compact)return keyName(pair[0]);
    return std::string(keyName(pair[0]))+"/"+keyName(pair[1]);
}
void Pilot::setPreset(int n){
    n=std::clamp(n,0,presetCount-1);
    if(n==2&&!custom){bindings[2]=bindings[opt.preset+(opt.preset>=4&&opt.aircraft!=0?2:0)];custom=true;}
    if((n>=4)!=(opt.preset>=4)){
        // settings.js:467-484. Only undo an automatic change if the pilot
        // has not selected another horizontal axis in the meantime.
        for(int i=0;i<4;++i){
            const int axis=i==0?1:0; // AirRoll=MouseX, helicopter yaw=MouseX.
            auto& frame=opt.craft[i];
            if(n>=4){opt.savedAxes[i]=horizontal(frame);horizontal(frame,axis);}
            else if(horizontal(frame)==axis)horizontal(frame,opt.savedAxes[i]);
        }
        if(n<4)opt.savedAxes={};
    }
    opt.preset=n;
}
bool Pilot::rebind(Act a,int slot,int key){
    // settings.js capture() edits the layout the pilot is looking at. Switching
    // schemes alone or cancelling a capture leaves personal keys intact.
    if(gunner()){
        auto next=gunnerKeys;
        if(!gunnerAction(a)||!assignKey(next,a,slot,key)||!aa_input::valid(next))return false;
        gunnerKeys=next;return true;
    }
    Keys next=mapping();
    if(!assignKey(next,a,slot,key))return false;
    if(next==mapping())return true;
    for(int preset:{0,3,1})if(next==bindings[preset]){setPreset(preset);return true;}
    setPreset(2);bindings[2]=next;return true;
}
Command Pilot::sample(const RawInput& r,int ticks){
    const int count=std::max(1,ticks);
    return dispatch(r,r.down|r.pressed|r.pending,r.dx/count,r.dy/count);
}
Command Pilot::sampleTick(RawInput& r,int ticks,int index,double end,double fraction,bool inSeat){
    const int count=std::max(1,ticks);
    // A turret always samples raw motion and hold-to-zoom independently
    // of the last aircraft's mouse curve, seat, tap zoom or side buttons.
    JetConfig groundClock;groundClock.keyMouse=true;groundClock.zoomTap=false;
    const auto& cfg=gunner()?groundClock:opt.craft[opt.aircraft];
    const auto& map=mapping();
    const double through=end-(double(count-index-1)+fraction)*dt;
    const double start=through-dt;
    // MotionKeys.frame() uses an open upper edge for keys and takePointer()
    // a closed one for motion. Retain events in the fractional clock remainder.
    r.sampling=true;
    if(index==0&&cfg.keyMouse&&!r.pointer.empty()){
        auto state=(r.down&~r.timed)|(r.sampled&r.timed);
        auto heldNow=[&](Act a){return active(map,opt.aircraft,a,state);};
        for(const auto& e:r.events){
            if(e.time>end)break;
            if(!e.code)continue;
            const bool seat=heldNow(Act::Seat),zoom=heldNow(Act::Zoom),look=heldNow(Act::Look);
            state.set(e.code,e.held);
            const bool changeSeat=!seat&&heldNow(Act::Seat);
            const bool zoomSeat=!inSeat&&opt.aircraft!=0&&cfg.zoomTap&&!look&&!zoom&&heldNow(Act::Zoom);
            const bool canLook=opt.aircraft==0||opt.aircraft==3; // flight.js:111-114
            if(changeSeat||zoomSeat||(inSeat&&canLook&&look!=heldNow(Act::Look))){
                // changeView(): clean motion only up to the actual transition.
                while(r.nextMove<r.pointer.size()&&r.pointer[r.nextMove].order<e.order)++r.nextMove;
                if(changeSeat||zoomSeat)inSeat=!inSeat;
            }
        }
    }
    // Only these actions use the MotionKeys clock. A seat, mode, weapon
    // or zoom command reaches the next simulation step immediately.
    std::bitset<256> timed,heldOnly,pressed;
    for(Act a:{Act::More,Act::Less,Act::Left,Act::Right,Act::RollL,Act::RollR,
               Act::Down,Act::Up,Act::Power,Act::Boost,Act::Level})
        for(int code:map[size_t(a)])if(code&&r.timed[code])timed.set(code);
    for(Act a:{Act::Map,Act::Look,Act::Zoom})if(a!=Act::Zoom||!cfg.zoomTap)
        for(int code:map[size_t(a)])if(code)heldOnly.set(code);
    while(r.nextKey<r.events.size()&&r.events[r.nextKey].time<through){
        const auto& e=r.events[r.nextKey++];
        if(e.code){
            r.sampled.set(e.code,e.held);
            if(timed[e.code]&&e.held&&e.time>=start)pressed.set(e.code);
        }
    }
    // Fixed 120 Hz replay: a tap shorter than one step occupies one step,
    // never every step in the draw. Navigation uses RawInput::pressed directly.
    if(!index)pressed|=(r.pressed|r.pending)&~timed&~heldOnly;
    const auto keys=(r.down&~timed)|(r.sampled&timed)|pressed;
    double x=r.dx/count,y=r.dy/count;
    if(gunner()&&!opt.legacy215&&!r.pointer.empty()){
        // NSEvent may coalesce several mouse reports into one. Share only
        // the current draw's delivered displacement across its sim ticks.
        // None may spill into the fractional remainder of the next draw.
        if(index==0){
            r.dx=r.dy=0.;
            while(r.nextMove<r.pointer.size()&&r.pointer[r.nextMove].time<=end+1.e-10){
                const auto& m=r.pointer[r.nextMove++];
                r.dx+=m.x;r.dy+=m.y;
            }
        }
        x=r.dx/count;y=r.dy/count;
    }else if(cfg.keyMouse&&!r.pointer.empty()){
        x=y=0;
        while(r.nextMove<r.pointer.size()&&r.pointer[r.nextMove].time<=through+1.e-10){
            const auto& event=r.pointer[r.nextMove++];
            x+=event.x;y+=event.y;
        }
    }else r.nextMove=r.pointer.size();
    auto result=dispatch(r,keys,x,y);
    if(cfg.keyMouse&&result.flight.view&&!active(map,opt.aircraft,Act::Seat,keys)){
        // main.js:485-489 samples the controller seat before advancing flight.
        result.flight.dx=result.flight.dy=0;
        while(r.nextMove<r.pointer.size()&&r.pointer[r.nextMove].time<=end)++r.nextMove;
    }
    return result;
}
Command Pilot::dispatch(const RawInput& r,const std::bitset<256>& keys,double x,double y){
    if(gunner())return groundInput(r,keys,x,y);
    const auto& map=mapping();
    auto k=[&](Act a){return active(map,opt.aircraft,a,keys);};
    Command c;auto& f=c.flight;
    f.pitch=k(Act::Up)-k(Act::Down); f.roll=k(Act::RollR)-k(Act::RollL);
    f.yaw=k(Act::Right)-k(Act::Left); f.throttle=k(Act::More)-k(Act::Less);
    f.dx=x;f.dy=y;
    f.brake=k(Act::Power);f.boost=k(Act::Boost);f.mode=k(Act::Mode);f.view=k(Act::Seat);
    f.zoom=k(Act::Zoom);f.look=k(Act::Look);f.balance=k(Act::Level);
    c.fire=k(Act::Shoot);c.flare=k(Act::Flare);c.repair=k(Act::Repair);c.mark=k(Act::Mark);
    c.map=k(Act::Map);c.select=k(Act::Primary)?1:k(Act::Secondary)?2:k(Act::Toggle)?3:0;

    // flight-pad.js:46-64. A different source, frame or pad setting must
    // contribute one neutral sample before it may drive the aircraft.
    if(!r.connected||!opt.padLayout){detachPad();return c;}
    if(lastLayout!=opt.padLayout||lastDevice!=r.device||lastAircraft!=opt.aircraft||
       lastInvert!=opt.padInvert||lastDeadzone!=opt.deadzone)detachPad();
    lastLayout=opt.padLayout;lastDevice=r.device;lastAircraft=opt.aircraft;
    lastInvert=opt.padInvert;lastDeadzone=opt.deadzone;
    const double d=std::clamp(opt.deadzone,0,40)*.01;
    const double lx=dead(r.lx,d),ly=dead(r.ly,d),rx=dead(r.rx,d),ry=dead(r.ry,d);
    const double lt=std::max(0.,signedAxis(r.lt)),rt=std::max(0.,signedAxis(r.rt));
    auto button=[&](unsigned mask){return ((r.pad|r.padPressed)&mask)!=0;};
    const bool swap=opt.padLayout==2,traditional=opt.padLayout==3;
    const bool jet=opt.aircraft==0,exchange=swap||(traditional&&jet);
    const double lift=traditional?dead(rt-lt,d):swap?ry:ly;
    // UE stick-up is positive. W3C stick-up is negative and Flight.steer
    // subtracts pad.pitch. The default 'push' must lower the nose.
    const double pitch=(swap?ly:ry)*(opt.padInvert?1.:-1.);
    const double yaw=exchange?rx:lx,roll=exchange?lx:rx;
    const bool seat=button(swap?0x40:0x80),assist=button(swap?0x80:0x40);
    const bool mode=(jet||opt.aircraft==3)&&button(0x2000);
    if(!armed){
        armed=!(lift||pitch||yaw||roll||seat||assist||mode);
        return c;
    }
    // combinePad: even opposing digital directions take priority on that
    // axis. Preserve analog provenance for full-stick values of exactly 1.
    if(!k(Act::More)&&!k(Act::Less))f.throttle=lift;
    if(!k(Act::Up)&&!k(Act::Down)){f.pitch=pitch;f.analogPitch=pitch!=0;}
    if(!k(Act::Right)&&!k(Act::Left)){f.yaw=yaw;f.analogYaw=yaw!=0;}
    if(!k(Act::RollR)&&!k(Act::RollL)){f.roll=roll;f.analogRoll=roll!=0;}
    f.view|=seat&&!seatDown;f.mode|=mode&&!modeDown;
    seatDown=seat;modeDown=mode;
    if(jet)f.boost|=assist;
    else f.balance|=assist;
    // Preserve the existing UE weapon, look, navigation and combat buttons.
    f.boost|=button(0x1000);f.look|=button(0x20);
    f.zoom|=button(0x100)||(!traditional&&lt>.45);
    c.fire|=button(0x200)||(!traditional&&rt>.45);
    c.flare|=button(0x4000);c.repair|=button(0x8000);
    if(button(1))c.select=1;else if(button(2))c.select=2;
    c.mark|=button(4);c.map|=button(8);
    return c;
}
bool Tape::save(const std::filesystem::path& file) const{
    if(data.empty())return false;
    auto temp=file;temp+=".tmp";
    std::ofstream out(temp);out.imbue(std::locale::classic());
    if(!start.legacyFlight&&!start.legacyContact&&!start.legacyDistances&&!start.legacyScenario){
        const int version=start.legacy211?9:start.legacy212?10:start.legacy213?11:start.legacy214?12:start.legacy215?13:14;
        out<<"AIRSHIFT_TAPE_"<<version<<" 120 "<<data.size()<<' '<<edits.size()<<' '<<mapKey<<'\n';
    }
    else if(mapKey)out<<"AIRSHIFT_TAPE_8 120 "<<data.size()<<' '<<edits.size()<<' '<<mapKey<<'\n';
    else out<<(start.legacyContact?"AIRSHIFT_TAPE_4 120 ":start.legacyDistances?"AIRSHIFT_TAPE_5 120 ":start.legacyScenario?"AIRSHIFT_TAPE_6 120 ":"AIRSHIFT_TAPE_7 120 ")<<data.size()<<' '<<edits.size()<<'\n';
    start.write(out);
    for(auto& e:edits){out<<e.tick<<' ';e.settings.write(out);}
    for(size_t i=0;i<data.size();){
        const Command& c=data[i];const auto& f=c.flight;size_t last=i+1;
        while(last<data.size()&&c==data[last])++last;
        out<<(last-i)<<' '<<flags(c)<<' '<<f.pitch<<' '<<f.yaw<<' '<<f.roll<<' '<<f.throttle<<' '<<f.dx<<' '<<f.dy<<'\n';
        i=last;
    }
    out.close();return out&&replaceFile(temp,file);
}
bool Tape::load(const std::filesystem::path& file){
    std::ifstream in(file); in.imbue(std::locale::classic());
    std::string tag;size_t n,ed;int hz;Tape tmp;
    if(!(in>>tag>>hz>>n>>ed)||(tag!="AIRSHIFT_TAPE_3"&&tag!="AIRSHIFT_TAPE_4"&&tag!="AIRSHIFT_TAPE_5"&&tag!="AIRSHIFT_TAPE_6"&&tag!="AIRSHIFT_TAPE_7"&&tag!="AIRSHIFT_TAPE_8"&&tag!="AIRSHIFT_TAPE_9"&&tag!="AIRSHIFT_TAPE_10"&&tag!="AIRSHIFT_TAPE_11"&&tag!="AIRSHIFT_TAPE_12"&&tag!="AIRSHIFT_TAPE_13"&&tag!="AIRSHIFT_TAPE_14")||
       hz!=120||n==0||n>4320000||ed>10000)return false;
    if(tag=="AIRSHIFT_TAPE_8"&&(!(in>>tmp.mapKey)||tmp.mapKey==0))return false;
    if((tag=="AIRSHIFT_TAPE_9"||tag=="AIRSHIFT_TAPE_10"||tag=="AIRSHIFT_TAPE_11"||tag=="AIRSHIFT_TAPE_12"||tag=="AIRSHIFT_TAPE_13"||tag=="AIRSHIFT_TAPE_14")&&!(in>>tmp.mapKey))return false;
    if(!tmp.start.read(in))return false;
    tmp.start.legacy215=tag!="AIRSHIFT_TAPE_14";
    tmp.start.legacy214=tmp.start.legacy215&&tag!="AIRSHIFT_TAPE_13";
    tmp.start.legacy213=tmp.start.legacy214&&tag!="AIRSHIFT_TAPE_12";
    tmp.start.legacy212=tmp.start.legacy213&&tag!="AIRSHIFT_TAPE_11";
    tmp.start.legacy211=tmp.start.legacy212&&tag!="AIRSHIFT_TAPE_10";
    tmp.start.legacyFlight=tmp.start.legacy211&&tag!="AIRSHIFT_TAPE_9";
    if(tmp.start.legacy211){tmp.start.flightAssist=false;tmp.start.spaceSwarm=false;}
    const bool mappedDrop=tmp.start.course==Training::delivery&&tmp.start.training.iceland;
    const bool requiresMap=mappedDrop||tmp.start.mappedSwarm();
    if((tmp.mapKey&&tmp.start.course!=2&&!requiresMap)||(!tmp.mapKey&&requiresMap))return false;
    tmp.start.legacyContact=tag=="AIRSHIFT_TAPE_3"||tag=="AIRSHIFT_TAPE_4";
    tmp.start.legacyScenario=tmp.start.legacyFlight&&tag!="AIRSHIFT_TAPE_7"&&tag!="AIRSHIFT_TAPE_8";
    tmp.start.legacyDistances=tmp.start.legacyScenario&&tag!="AIRSHIFT_TAPE_6";
    const unsigned limit=tag=="AIRSHIFT_TAPE_3"?(1u<<16):(1u<<19);
    tmp.edits.resize(ed);size_t last=0;
    for(auto& e:tmp.edits){
        if(!(in>>e.tick)||e.tick<last||e.tick>n||!e.settings.read(in))return false;
        e.settings.legacy215=tmp.start.legacy215;
        e.settings.legacy214=tmp.start.legacy214;
        e.settings.legacy213=tmp.start.legacy213;
        e.settings.legacy212=tmp.start.legacy212;
        e.settings.legacy211=tmp.start.legacy211;
        if(tmp.start.legacy211){e.settings.flightAssist=false;e.settings.spaceSwarm=false;}
        if(e.settings.mappedSwarm()!=tmp.start.mappedSwarm())return false;
        e.settings.legacyFlight=tmp.start.legacyFlight;
        e.settings.legacyContact=tmp.start.legacyContact;
        e.settings.legacyDistances=tmp.start.legacyDistances;
        e.settings.legacyScenario=tmp.start.legacyScenario;
        last=e.tick;
    }
    while(tmp.data.size()<n){
        size_t len;unsigned bits;Command c;auto& f=c.flight;
        if(!(in>>len>>bits>>f.pitch>>f.yaw>>f.roll>>f.throttle>>f.dx>>f.dy) ||
              !len||len>n-tmp.data.size()||bits>=limit||!std::isfinite(f.pitch+f.yaw+f.roll+f.throttle+f.dx+f.dy))return false;
        setFlags(c,bits);tmp.data.insert(tmp.data.end(),len,c);
    }
    if(in>>tag)return false;
    *this=std::move(tmp);return true;
}
} // namespace air
