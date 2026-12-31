// Airshift | UI text and editing share one catalogue. All values live in Pilot.
#include "Settings.h"
#include "Arcade.h"
#include "Hangar.h"
#include "Loadout.h"
#include "Drills.h"
#include "LaunchData.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iomanip>
#include <iterator>
#include <locale>
#include <sstream>
#include <string_view>
#include <utility>

namespace air {
namespace settings_detail {
using std::string;

enum Tab { Practice, Threats, Flight, Pad, KeysPage, Display, Assist, Sensitivity, Schemes };
constexpr int firstBinding=1;
constexpr int ceilings[]={1100,600,600,800};
constexpr int heights[]={0,20,30,45,70,120,180,260,320,350,400,500,600,800,1000,1100};
// Explicit skill rows from motion/client212.json. Id 0 uses client210 defaults.
constexpr int mapRules[]={-1,0,601,602,603,604,605,606,607,608,621,622,623,625,626,629,956,957,958,996,997};
constexpr int markTimes[]={0,-1,15,30,45,60,90};
constexpr int ranges[]={0,200,300,350,500,700,850};
constexpr int spans[]={0,300,450,700,1000};
constexpr int durations[]={0,120,300};
constexpr const char* threatNames[]={"毒刺","镭射 AT4","防空双发","标枪","AA 雷达","直射 AT4",
                                     "步兵线控","机载雷达","空空导弹","单独镭射"};
constexpr const char* threatNotes[]={
    "步兵发射，留意预锁和来袭声。","镭射指示后发射，热诱可中断锁定。","防空车连续发射两枚导弹。",
    "镭射指示后从上方接近。","进入末段并捕获后才告警。","直接射击，无锁定告警。",
    "手动引导，观察尾焰。无锁定告警，热诱无效。","机载雷达末段捕获后才告警。","发射机型决定练习参数。","只练习识别黄色镭射提示。"};
static_assert(std::size(threatNames)==10 && std::size(threatNotes)==10);

int wrap(int current,int step,int count) {
    return (current+count+step)%count;
}

template<size_t N>
int nextOf(const int (&options)[N],int current,int step,int ceiling=2000) {
    const auto head=std::begin(options);
    const auto end=std::upper_bound(head,std::end(options),ceiling);
    if(step>0) {
        const auto it=std::upper_bound(head,end,current);
        return it==end?*head:*it;
    }
    const auto it=std::lower_bound(head,end,current);
    return *(it==head ? end-1 : it-1);
}

string decimals(double n,int places) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s<<std::fixed<<std::setprecision(places)<<n;
    return s.str();
}
string rangeNote(Weapon w,int scale=100,int lockOverride=0,int a=1){
    const auto source=mountedSource(w,a);
    if(!source.distance)return {};
    const int limit=playerRange(w,scale);
    string result;
    if(source.detect&&!source.manual())result="探测 "+std::to_string(source.detect)+" m   ";
    if(source.prelock()){
        const int chosen=lockOverride>=50&&lockOverride<=source.detect?lockOverride:source.lock;
        result+="锁定 "+std::to_string(std::min(chosen,limit))+" m   ";
        if(w==Weapon::Javelin)result+="镭射 +"+std::to_string(source.laser)+" m   ";
    }else if(source.radar()){
        result+=source.projectile?"末段 ":"末段暂按表值 ";
        result+=std::to_string(source.terminal())+" m   ";
    }else if(source.manual())result+="免锁定   ";
    return result+"最大行程 "+std::to_string(limit)+" m";
}
string rangeForThreat(int type){
    if(type==9){
        const auto& jet=reach::get(Weapon::JetAir);
        const auto& heli=reach::get(Weapon::AirMissile);
        return "探测 "+std::to_string(jet.detect)+" m   锁定  固定翼 "+std::to_string(jet.lock)+
            " / 武直 "+std::to_string(heli.lock)+" m   最大行程 "+std::to_string(jet.distance)+" m";
    }
    if(type==10)return "镭射指示器有效距离 500 m。";
    return rangeNote(threatWeapon(type));
}
string percent(int n) { return std::to_string(n)+"%"; }
const char* enabled(bool x) { return x?"开启":"关闭"; }

// The catalogue receives a normalized snapshot even while adjusting a row.
// A single dispatch cannot edit another field if the visible rows change.
struct Page {
    const Settings& ui;
    const Pilot& pilot;
    Options o;
    int craft;
    Settings* edit=nullptr;
    Pilot* target=nullptr;
    int delta=0, index=0;
    double rail=-1.;
    std::vector<OptionRow> list;

    Page(const Settings& menu,const Pilot& p):ui(menu),pilot(p),o(p.opt) {
        o.normalize();
        craft=o.aircraft;
    }

    template<class Apply>
    void item(string name,string value,string note,Apply apply) {
        if(!target) list.push_back({std::move(name),std::move(value),std::move(note)});
        else if(rail<0.&&index==ui.row) apply(*target,delta<0?-1:1);
        ++index;
    }

    void fixed(string name,string value,string note) {
        if(!target)list.push_back({std::move(name),std::move(value),std::move(note),true});
        ++index;
    }

    void toggle(const char* name,bool Options::*field,const string& note) {
        item(name,enabled(o.*field),note,[field](Pilot& p,int){p.opt.*field=!(p.opt.*field);});
    }

    template<size_t N>
    void choice(const char* name,int Options::*field,const char* const (&labels)[N],const char* note) {
        item(name,labels[o.*field],note,[field](Pilot& p,int d){p.opt.*field=wrap(p.opt.*field,d,int(N));});
    }

    void level(const char* name,int Options::*field,int cap,int step,const char* note,int minimum=0) {
        if(target&&index==ui.row&&rail>=0.){
            const int next=minimum+int(std::round(rail*(cap-minimum)/step))*step;
            target->opt.*field=std::clamp(next,minimum,cap);
        }
        item(name,percent(o.*field),note,[=](Pilot& p,int d){
            p.opt.*field=std::clamp(p.opt.*field+d*step,minimum,cap);
        });
        if(!target) list.back().proportion=sat(double(o.*field-minimum)/(cap-minimum));
    }

    void aircraft() {
        if(o.course==Training::defence){
            fixed("防空车","LAV-AA","对手为 AH-1035D 武直。其他机型开发中，请等待后续版本。");
            return;
        }
        item("机型",frameName(craft),"每架飞机分别保存配装、视角和操控参数。",[](Pilot& p,int d){
            p.opt.setAircraft(Training::stepCraft(p.opt.course,p.opt.aircraft,d));
        });
    }

    // feel.js:7-55. Offer only the axes supported by the selected mount.
    // The two air-to-air variants occupy independent slots in the profile.
    void weaponRules(bool secondary) {
        const int k=static_cast<int>(loadout(o,secondary));
        if(k<=0||k>=static_cast<int>(o.feel.size()))return;
        const auto& info=pilot.mounts[k];
        const bool client=o.craft[craft].data210||Training::active(o.course);
        const int carrier=client?craft:1;
        const auto source=mountedSource(Weapon(k),carrier);
        const string rangesText=rangeNote(Weapon(k),o.rangeScale,o.feelFor(k).lockDistance,carrier);
        const string label=secondary?"副武器 · ":"主武器 · ";
        const auto axis=[&](const char* name,int WeaponFeel::*field,int lo,int hi,int initial=100,const char* unit="%"){
            const auto v=o.feelFor(k).*field;
            const bool absolute=field==&WeaponFeel::lockAngle||field==&WeaponFeel::lockDistance;
            const int shown=absolute&&(v<lo||v>hi)?initial:v;
            string value=std::to_string(shown)+unit;
            string help="只调整当前挂载，切换武器后分别保留。";
            if(client&&(o.tableFire||Training::active(o.course))&&field==&WeaponFeel::speed){
                const auto ref=Weapon(k)==Weapon::Ground&&craft==0?100.:launch::get(Weapon(k)).initial;
                value+="  /  "+decimals(ref*o.travelScale*shown*.0001,1)+" m/s";
                help="初速已计入全局与本武器倍率，调整仅影响之后发射的弹体。";
            }else if(field==&WeaponFeel::scatter)help="倍率只作用于离架散布。100% 读表，0% 关闭随机散布，保留挂点。";
            if(field==&WeaponFeel::speed||field==&WeaponFeel::lockDistance)help=rangesText;
            if(Weapon(k)==Weapon::Wire&&field==&WeaponFeel::speed)help="线控无下坠，切出后飞向最后瞄点。切回可继续引导。";
            const auto set=[=](Pilot& p,int amount){
                const int next=std::clamp(amount,lo,hi);
                p.opt.feelFor(k).*field=absolute&&next==initial?0:next;
            };
            if(target&&index==ui.row&&rail>=0.&&hi>lo)set(*target,lo+int(std::round(rail*(hi-lo))));
            item(label+name,value,help,[=](Pilot& p,int d){set(p,shown+d);});
            if(!target&&hi>lo)list.back().proportion=sat(double(shown-lo)/(hi-lo));
        };
        axis("弹体速度",&WeaponFeel::speed,50,150);
        axis("射速",&WeaponFeel::rate,50,200);
        if(client&&(o.tableFire||Training::active(o.course))&&launch::get(Weapon(k)).base>0)axis("离架散布",&WeaponFeel::scatter,0,200);
        if(info.gravity&&Weapon(k)!=Weapon::Wire&&Weapon(k)!=Weapon::FootWire)axis("下坠力度",&WeaponFeel::drop,0,200);
        if(info.heat)axis("散热速度",&WeaponFeel::cooling,25,300);
        else axis("装填速度",&WeaponFeel::reload,25,300);
        if(info.lock){
            axis("锁定半角",&WeaponFeel::lockAngle,2,30,info.angle,"°");
            axis("锁定距离",&WeaponFeel::lockDistance,50,source.detect,source.prelock()," m");
        }
    }

    void drillAxis(const char* name,int Training::*field,int lo,int hi,const char* suffix,const string& note){
        if(target&&index==ui.row&&rail>=0.)
            target->opt.training.*field=std::clamp(lo+int(std::round(rail*(hi-lo))),lo,hi);
        item(name,std::to_string(o.training.*field)+suffix,note,[=](Pilot& p,int d){
            auto& n=p.opt.training.*field;n=std::clamp(n+d,lo,hi);
        });
        if(!target)list.back().proportion=sat(double(o.training.*field-lo)/(hi-lo));
    }
    void gunnerAxes(){
        item("反转炮塔纵轴",o.training.invertTurret?"开启":"关闭","仅影响防空车的鼠标与炮塔摇杆，不改变飞机俯仰。",
             [](Pilot& p,int){p.opt.training.invertTurret=!p.opt.training.invertTurret;});
        drillAxis("炮塔灵敏度",&Training::sensitivity,10,250,"%","第三人称按鼠标位移直接转动，松手即停。");
        drillAxis("瞄具灵敏度",&Training::scopeSensitivity,10,160,"%","开镜后的附加倍率，松开瞄准键复原。");
    }
    void exercises(){
        const auto& v=o.training;
        if(o.course==Training::defence){
            fixed("来袭机型","AH-1035D 武直","高空接近、俯冲攻顶，低血量时尝试在头顶盲区快修。");
            item("主武器",weaponName(loadout(o,false)),rangeNote(loadout(o,false))+"   按热量散热，过热后强制冷却。",
                 [](Pilot& p,int){p.opt.training.gun^=1;});
            item("副武器",weaponName(loadout(o,true)),rangeNote(loadout(o,true))+(v.missile?"   直射，末段捕获。":"   按住连射，保持锁定。"),
                 [](Pilot& p,int){p.opt.training.missile^=1;});
            const auto durability=[&](const char* name,int Training::*field){
                int hp=v.*field;
                item(name,hp?std::to_string(hp)+" HP":"无限","按初始耐久的百分比触发攻顶或脱离。无限时保留承伤统计。更改耐久会重开对练。",
                     [field](Pilot& p,int d){auto& n=p.opt.training.*field;n=Training::stepHealth(n,d);});
            };
            durability("防空车血量",&Training::aaHealth);
            durability("武直血量",&Training::heavyHealth);
            item("武直机动",Training::patternName(v.pattern()),"挂远打击保持 800–900 m 斜距和 400–600 m 高度，使用线控导弹。更改后重新开始。",
                 [](Pilot& p,int d){auto& t=p.opt.training;t.choosePattern(wrap(t.pattern(),d,3));});
            item("天空属于哈夫克（辅助瞄准）",Training::leadName(v.sightPreset()),
                 "德穆兰只看画面，Pro 推演武直航线。接管会自动选位、驾驶、控热和交战，模式键可随时取回控制。",
                 [](Pilot& p,int d){auto& t=p.opt.training;t.chooseSight(wrap(t.sightPreset(),d,4));});
            gunnerAxes();
            fixed("攻顶应对","借坡增角","机炮提前量取决于斜距、初速和横移。线控与火箭均无锁定告警。");
            return;
        }
        const bool drop=o.course==Training::delivery;
        const int which=v.type(o.course);
        item(drop?"空投车型":"地面车型",unitName(Drills::type(which)),drop?"切换车型会重新叫车。AA 落地 0.5 秒后启动德穆兰 Pro 反击。":"击毁后 3 秒刷新。可随时启停靶车。",
          [drop](Pilot& p,int d){auto& n=drop?p.opt.training.airdrop:p.opt.training.target;n=wrap(n,d,Training::count);});
        if(drop){
            item("落点地形",v.siteName(v.location),"洞口从正上方进攻，悬崖可从海面低于落点进攻。",
                 [](Pilot& p,int d){auto& n=p.opt.training.location;n=wrap(n,d,3);});
            item("叫车方式",v.manual?"标记键呼叫":"3 秒后自动","手动时可先飞到合适的入场位置，再按标记键投放。",
                 [](Pilot& p,int){p.opt.training.manual=!p.opt.training.manual;});
            fixed("下落时间","10 秒 + 1.5 秒","反推开始后减速。空投中的载具仍可被锁定，伞面和缆绳不计伤害。");
        }else{
            item("移动状态",v.moving?"移动":"静止","启用后沿跑道往返，弯前减速，出弯恢复设定速度。",
                 [](Pilot& p,int){p.opt.training.moving=!p.opt.training.moving;});
            drillAxis("靶车速度",&Training::speed,5,85," km/h","可提前设置，靶车移动后生效。");
            if(Drills::type(which)==Unit::AA){
                item("AA 还击",v.returnFire?"开启":"关闭","打开后使用 AA 30 mm 机炮，无额外导弹或地载。",
                     [](Pilot& p,int){p.opt.training.returnFire=!p.opt.training.returnFire;});
                drillAxis("AA 准度",&Training::accuracy,0,100,"%","越近越准，0% 只演示弹道。");
            }
            item("每轮时长",o.duration?std::to_string(o.duration/60)+" 分钟":"不限时","击毁后可反复练习。",
                 [](Pilot& p,int d){p.opt.duration=nextOf(durations,p.opt.duration,d);});
        }
    }
    void practice() {
        static constexpr const char* difficulty[]={"轻松","标准","困难"};
        static constexpr const char* primary[][2]={{"25 mm 机炮","30 mm 机炮"},{"7.62 mm 机枪","20 mm 机炮"},
                                                   {"反载具火箭弹",nullptr},{"无",nullptr}};
        static constexpr const char* secondary[][4]={{"70 mm 火箭弹","空空导弹","雷达制导导弹","空对地导弹"},
                                                     {"反步兵火箭弹","空对地导弹",nullptr},
                                                     {"线控导弹","空空导弹","空对地导弹"},{"无",nullptr,nullptr}};
        aircraft();
        item("训练模式",courseName(o.course),"趣味挑战使用独立的时限、强度和来袭编组。",[](Pilot& p,int d){
            p.opt.course=2+wrap(std::max(2,p.opt.course)-2,d,Training::defence-1);
        });
        const bool dedicated=Training::active(o.course);
        if(dedicated){
            exercises();
            if(o.course==Training::defence){
                choice("武直规避难度",&Options::difficulty,difficulty,"轻松用大角度躲弹，困难提前应对、倾角更小。各档保留真实弹道和碰撞。");return;
            }
        }else if(Arcade::supported(o.course)){
            item("挑战强度",o.challengeTier==0?"轻松":o.challengeTier==1?"标准":"困难","调整阵地人数、发射间隔或赛道容错，个人纪录按强度分别保存。",[](Pilot& p,int d){
                p.opt.challengeTier=wrap(p.opt.challengeTier,d,3);
            });
        }else choice("难度",&Options::difficulty,difficulty,"训练强度按练习场规则调整。");
        if(Arcade::supported(o.course)){
            const auto r=Arcade::rulesFor(o.course,o.challengeTier,craft,o.wavePace);
            const bool race=o.course!=Arcade::swarm;
            if(!race&&o.stingerFree)fixed("练习目标","不限时规避","持续轮流发射毒刺。被击落后可回放，不计入通关纪录。");
            else fixed("挑战目标",race?"穿过 "+std::to_string(r.quota)+" / "+std::to_string(r.rings)+" 环":"规避 "+std::to_string(r.quota)+" 枚毒刺",
                  race?"按顺序飞过终点。穿心加分，漏环罚时 4 秒。":"坚持到计时结束，飞出阵地后可以折返继续累积规避数。");
            if(!race)item("挑战时限",o.stingerFree?"不限时":"75 秒","不限时可持续练习，计时模式记录通关得分。",[](Pilot& p,int){p.opt.stingerFree=!p.opt.stingerFree;});
            else fixed("挑战时限",std::to_string(r.seconds)+" 秒","时限由机型、挑战和强度共同决定，自定义训练设置保持不变。");
        }else if(!dedicated){
            item("狗斗对手",o.opponent==3?"轮换机型":frameName(o.opponent),"相距 1,500 m，交错航向入场。武直反载加空空，小鸟 7.62 加反步。",[](Pilot& p,int d){
                p.opt.opponent=wrap(p.opt.opponent,d,4);
            });
            item("教学课目",hangar::title(craft,o.lesson),"飞行教学使用，可切换示范与实操。",[](Pilot& p,int d){
                p.opt.lesson=wrap(p.opt.lesson,d,hangar::classCount(p.opt.aircraft));
            });
        }
        const int first=primaryCount(craft),second=secondaryCount(craft);
        const auto caption=[&](bool alt){
            const auto w=loadout(o,alt);
            if(w==Weapon::None)return string("运直无驾驶员武器。");
            const bool client=o.craft[craft].data210||dedicated;
            const auto note=rangeNote(w,o.rangeScale,o.feelFor(int(w)).lockDistance,client?craft:1);
            if(client&&((w==Weapon::Ground&&(craft==0||craft==2))||w==Weapon::AirMissile))
                return note+"   发射后重新锁定，不影响在途弹。";
            return note;
        };
        item("主武器",primary[craft][o.primary[craft]],
             caption(false),
             [=](Pilot& p,int d){
                 int& n=p.opt.primary[p.opt.aircraft];
                 n=wrap(n,d,first);
             });
        item("副武器",secondary[craft][o.secondary[craft]],
             caption(true),
             [=](Pilot& p,int d){
                 int& n=p.opt.secondary[p.opt.aircraft];
                 n=wrap(n,d,second);
             });
        if(dedicated){
            fixed("练习规则","独立靶场","使用表内基础伤害、散布与弹道。自定义来袭设置不会带入。");
        }else if(Arcade::supported(o.course)){
            fixed("起始点",o.mappedSwarm()?"航天基地 · 离地 300 m":o.course==Arcade::swarm?"霜湾阵地 · 离地 300 m":Arcade::routeName(o.course,o.challengeTier),"按照挑战路线入场，自定义训练的起始高度和靶距不受影响。");
            fixed("热诱与快修","练习版","热诱保护 5 秒，冷却 30 秒。快修 2 秒恢复 35，冷却 20 秒。");
        }else{
            item("起始高度",o.spawnHeight?std::to_string(o.spawnHeight)+" m":"按机型",
                 "离地高度，上限 "+std::to_string(ceilings[craft])+" m。",[](Pilot& p,int d){
                     p.opt.spawnHeight=nextOf(heights,p.opt.spawnHeight,d,ceilings[p.opt.aircraft]);
                 });
            const bool mapped=std::binary_search(std::begin(mapRules)+2,std::end(mapRules),o.skillMap);
            item("训练规则",o.skillMap<0?"练习版":mapped?std::to_string(o.skillMap)+(o.skillMap<900?" · 热诱":" · 快修"):"基础配置",
                 o.skillMap<0?"练习版武器参数。热诱 5 / 30 秒，快修 2 秒恢复 35，冷却 20 秒。":
                 !mapped?"表值，热诱 7 / 25 秒，快修 5 / 20 秒。":
                 o.skillMap<900?"表值，热诱持续 10 秒，冷却 40 秒。":"表值，快修持续 12 秒，冷却 20 秒。",
                 [](Pilot& p,int d){p.opt.skillMap=nextOf(mapRules,p.opt.skillMap,d);});
        }
        item("训练种子",std::to_string(o.seed),"同配置与同输入可用于重复练习。",[](Pilot& p,int d) {
            if(d<0) --p.opt.seed;
            else ++p.opt.seed;
        });
        if(!dedicated){
        aircraftBool("训练参数",&JetConfig::data210,"四架飞机共用，重新入场时生效。","配置表","2.0.16",true);
        aircraftBool("座舱与规则",&JetConfig::data212,"四架飞机共用，重新入场时生效。","2.1.3","2.1.1",true);
        item("耐久规则",o.classicScore?"经典 5.2":"Viewer 对照","重新入场后按所选规则计算耐久与得分。",
             [](Pilot& p,int){p.opt.classicScore=!p.opt.classicScore;});
        if(!Arcade::supported(o.course)){
            item("每轮时长",o.duration?std::to_string(o.duration/60)+" 分钟":"不限时","重新入场后使用所选训练时长。",
                 [](Pilot& p,int d){p.opt.duration=nextOf(durations,p.opt.duration,d);});
            item("起点水平靶距",o.startRange?std::to_string(o.startRange)+" m":"按机型","重置时调整首个靶标与起点的水平距离。",
                 [](Pilot& p,int d){p.opt.startRange=nextOf(ranges,p.opt.startRange,d);});
        }
        }
        level("射程倍率",&Options::rangeScale,150,1,"只影响后续发射的机载弹药。100% 使用原表最大行程。",50);
        level("弹道下坠",&Options::dropScale,200,1,"调整有下坠弹体的重力效果。");
        level("弹体飞行速度",&Options::travelScale,150,1,"按原弹速调整飞行速度。",50);
        if(!dedicated)item("发射与散布",!o.craft[craft].data210?"2.0.16":o.tableFire?"按表 / 分挂点":"旧版对照",
             "使用武器表散布和模型挂点。线控与火箭的基础随机散布为零。",
             [](Pilot& p,int){if(p.opt.craft[p.opt.aircraft].data210)p.opt.tableFire=!p.opt.tableFire;});
        if(!dedicated&&!Arcade::supported(o.course)){
            static constexpr const char* styles[]={"巡航","机动","专家"};
            if(o.course==3&&(o.opponent==0||o.opponent==3))
                item("对手固定翼副武器",o.rivalStore==0?"70 mm 火箭弹":o.rivalStore==1?"雷达导弹":"空空导弹",
                     "AI 主炮为 25 mm。副武器三选一，玩家配装独立。更改后重新开始。",
                     [](Pilot& p,int d){p.opt.rivalStore=wrap(p.opt.rivalStore,d,3);});
            choice("对手机动",&Options::rivalStyle,styles,"专家更早避开对头，优先从侧面和高处切入。难度还影响警戒角与瞄准。");
            level("移动靶速度",&Options::groundPace,180,1,"设为 0 时靶标静止。");
        }
        weaponRules(false);weaponRules(true);
        const bool factory=o.rangeScale==100&&!o.airGround[0].lockDistance&&!o.airGround[1].lockDistance&&std::none_of(o.feel.begin(),o.feel.end(),[](const WeaponFeel& x){
            return x.lockDistance!=0;
        });
        item("恢复武器距离",factory?"已用原表":"恢复原表","重置射程倍率和所有挂载的锁定距离，保留弹速、散布及其他调校。",
             [](Pilot& p,int){
                 p.opt.rangeScale=100;
                 for(auto& w:p.opt.feel)w.lockDistance=0;
                 for(auto& w:p.opt.airGround)w.lockDistance=0;
             });
    }

    void threats() {
        if(Training::active(o.course)){
            fixed("当前专项",courseName(o.course),"只使用当前专项的目标。切回自定义训练可恢复原来的来袭勾选。");
            exercises();return;
        }
        if(Arcade::supported(o.course)){
            const auto r=Arcade::rulesFor(o.course,o.challengeTier,craft,o.wavePace);
            const bool swarm=o.course==Arcade::swarm;
            const bool quiet=o.course==Arcade::coast;
            fixed("来袭编组",quiet?"无来袭":swarm?std::to_string(r.personnel)+" 名毒刺射手":"2 辆防空车",
                  swarm?rangeForThreat(1):"挑战使用独立编组。切回自定义训练，即可编辑原来的来袭组合。");
            if(quiet){
                fixed("路线",Arcade::routeName(o.course,o.challengeTier),"只有飞行挑战，没有敌方开火。越贴近环心，得分越高。");
                return;
            }
            fixed("开局保护","5 秒",swarm?"入场 5 秒后，射界内的步兵依次开始锁定。":"入场 5 秒后两辆防空车才会开炮。");
            if(swarm){
                fixed("轮射间隔","约 "+decimals(r.spacing*100./o.wavePace,2)+" 秒 / 发","只要有射手能独立锁定，就轮流发射。近地、热诱与遮挡都会影响发射。");
                level("来袭频率",&Options::wavePace,180,1,"调整毒刺轮射间隔。高频会增派射手，人数变化时重新开局。",50);
            }else{
                fixed("路线",Arcade::routeName(o.course,o.challengeTier),"顺着环面正向通过。提前观察下一环的高度和方位，避免直飞穿过火力区。");
                fixed("防空车配置","仅 30 mm 机炮","两车固定在机场，均会过热停火。全程无导弹，热诱无法抵挡炮弹。");
                level("AA 准度",&Options::accuracy,100,5,"挑战会根据难度与机型限制准度。困难档瞄准修正更强，距离越近越危险。");
                fixed("当前准度",decimals(Arcade::gunAccuracy(craft,o.challengeTier,o.accuracy),1)+"%","该数值是本局炮手的瞄准参数。实际命中率还受距离、机动和遮挡影响。");
                return;
            }
            fixed("热诱","开启","趣味挑战始终可以使用热诱，原有训练设置保持不变。");
        }else{
            toggle("敌方开火",&Options::enemyFire,"来袭和对手开火的总开关，保留下方选择。");
            const int count=std::popcount(static_cast<unsigned>(o.threats));
            const int id=hangar::preset(o);
            const string group=id<0?"自选":hangar::presets[id].name;
            item("来袭组合",group+"  "+std::to_string(count)+"/10","切换预设会同步 AA 机炮和地面车辆开关。可在下方单独修改。",[id](Pilot& p,int d){
                const int n=id<0?0:wrap(id,d,hangar::presetTotal);
                hangar::apply(p.opt,n);
            });
            item("来袭全关",(count||o.gunsAA||o.gunsRoad)?"清空选择":"已全关","关闭所有来袭，保留主副武器与训练靶。",[](Pilot& p,int){
                hangar::apply(p.opt,0);
            });
            for(int i=0;i<10;++i) {
                const int bit=1<<i;
                item(threatNames[i],enabled((o.threats&bit)!=0),rangeForThreat(i+1)+"   "+threatNotes[i],[bit](Pilot& p,int){p.opt.threats^=bit;});
        }
        toggle("AA 30 mm",&Options::gunsAA,rangeNote(Weapon::AA30)+"   持续射击至过热。");
        level("AA 准度",&Options::accuracy,100,5,"基准准度随距离衰减，0% 只演示弹道。");
        toggle("地载哈气",&Options::gunsRoad,"开火距离 400 m   最大行程  近炸炮 "+std::to_string(reach::get(Weapon::Runner20).distance)+
               " m / 坦克与步战车 "+std::to_string(reach::get(Weapon::Tank).distance)+" m");
        item("高威胁触发",o.markDelay<0?"累计 8000 分":o.markDelay?("存活 "+std::to_string(o.markDelay)+" 秒"):"关闭",
             "重新入场后按得分或存活时间触发高威胁标记。",[](Pilot& p,int d){
                 const auto it=std::find(std::begin(markTimes),std::end(markTimes),p.opt.markDelay);
                 const int index=it==std::end(markTimes)?0:int(it-std::begin(markTimes));
                 p.opt.markDelay=markTimes[wrap(index,d,int(std::size(markTimes)))];
             });
        toggle("规避辅助",&Options::defense,"启用热诱，关闭后仅靠机动规避来袭。");
        level("来袭频率",&Options::wavePace,180,1,"按原调度规则调整波次间隔。",50);
        }
        level("来袭速度",&Options::waveScale,150,1,"全局倍率和各类型速度相乘。",50);
        item("来袭转向曲线",!o.craft[craft].data210?"旧动画":o.fittedGuidance?"表值拟合":"早期练习",
             !o.craft[craft].data210?"请先在训练参数中选配置表。":
             "表内有分机型转向值。提前量和甩脱判定由 Airshift 估算，下一波生效。",[](Pilot& p,int){
                 if(p.opt.craft[p.opt.aircraft].data210)p.opt.fittedGuidance=!p.opt.fittedGuidance;
             });
        level("来袭锁定强度",&Options::lockStrength,150,1,"100% 使用表值作为转向基准。百分比属于练习设置，作用于下一波。",50);
        for(int type=1;type<=9;++type){
            if(o.course==Arcade::swarm&&type!=1)continue;
            if(target&&index==ui.row&&rail>=0.)target->opt.waveSpeeds[type]=50+int(std::round(rail*150.));
            item(string(threatNames[type-1])+"速度",std::to_string(o.waveSpeeds[type])+"%",
                 rangeForThreat(type),[type](Pilot& p,int d){
                     int& v=p.opt.waveSpeeds[type];v=std::clamp(v+d,50,200);
                 });
            if(!target)list.back().proportion=sat((o.waveSpeeds[type]-50)/150.);
        }
    }

    void aircraftBool(const char* name,bool JetConfig::*field,const char* note,
                      const char* on="开启",const char* off="关闭",bool global=false) {
        item(name,o.craft[craft].*field?on:off,note,[field,global](Pilot& p,int){
            auto& value=p.opt.craft[p.opt.aircraft].*field;
            value=!value;
            if(global)for(auto& frame:p.opt.craft)frame.*field=value;
        });
    }

    template<size_t N>
    void aircraftChoice(const char* name,int JetConfig::*field,const int (&options)[N],
                        const char* const (&labels)[N],const char* note){
        int i=0;
        while(i<int(N)-1&&options[i]!=o.craft[craft].*field)++i;
        item(name,labels[i],note,[field,i,&options](Pilot& p,int d){
            p.opt.craft[p.opt.aircraft].*field=options[wrap(i,d,int(N))];
        });
    }

    void axis(const char* name,double JetConfig::*field,int lo,int hi,int step,
              int scale,const char* suffix,const char* note) {
        const double value=o.craft[craft].*field;
        string label;
        if(std::string_view(suffix)=="%") label=percent(int(std::round(scale*value)));
        else label=decimals(value,scale==100?2:0)+suffix;
        const auto set=[=](Pilot& p,int amount){
            auto& setting=p.opt.craft[p.opt.aircraft].*field;
            setting=double(std::clamp(amount,lo,hi))/scale;
            if(field==&JetConfig::fov)for(auto& frame:p.opt.craft)frame.fov=setting;
        };
        if(target&&index==ui.row&&rail>=0.)set(*target,lo+int(std::round(rail*(hi-lo)/step))*step);
        item(name,label,note,[=](Pilot& p,int d){set(p,int(std::round(value*scale))+d*step);});
        if(!target)list.back().proportion=sat((value*scale-lo)/(hi-lo));
    }

    void flight() {
        aircraft();
        if(o.course==Training::defence){
            fixed("机械射界","上仰 80°","炮管受车体姿态影响。开上土坡，将车头朝向敌机借坡抬炮。");
            drillAxis("AA 第三人称视野",&Training::aaFov,Training::minFov,Training::maxFov,"°",
                      "水平视野 80°–120°，与飞机分开保存。车内增加 8°，按住开镜键可放大 2.8 倍。");
            fixed("第三人称","鼠标直控","炮塔随鼠标移动，停手即停。车外按开镜键不会切换视角或放大。");
            fixed("移动","前进 / 倒车 / 制动","车体按独立键位驾驶。鼠标只转炮塔，转动车体时尽量保持瞄准方位。");
            gunnerAxes();return;
        }
        const auto& f=o.craft[craft];
        item("机能方案",pilot.currentPlan(PlanKind::Vehicle),"只替换四种飞机的动力、惯性和模式参数。前往方案页另存。",[](Pilot& p,int d){
            p.cyclePlan(PlanKind::Vehicle,d);
        });
        drillAxis("飞机第三人称视野",&Training::airFov,Training::minFov,Training::maxFov,"°",
                  "四架飞机共用 80°–120° 水平视野，与 AA 分开保存。调整时不改变武器射线。");
        axis("视野角",&JetConfig::fov,45,110,1,1,"°","座舱垂直视野，推荐 55°。第三人称水平视野请用上一项。");
        aircraftBool("机身响应",&JetConfig::recorded,"录屏校准保留起停惯性，经典响应更直接。","录屏校准","经典");
        if(craft==0) {
            axis("悬停切换冷却",&JetConfig::cooldown,10,600,10,100," s","固定翼完成模式切换后开始计时。过渡期间按键不会排队。");
            static constexpr int curves[]={1,2,0};
            static constexpr const char* names[]={"Flight 16","2.0.14","2.0.13"};
            aircraftChoice("固定翼巡航",&JetConfig::cruise16,curves,names,"Flight 16 用原表推力和阻尼曲线。速度下限按玩家实测，动力合成由 Airshift 估算。");
        }else aircraftBool("旋翼动力",&JetConfig::rotor64,"Rotor 64 使用机型与共用曲线原始节点，力和姿态由 Airshift 合成。","Rotor 64","2.0.15");
        if((craft==1||craft==2)&&f.rotor64&&f.recorded&&f.data210)
            aircraftBool("俯冲升力",&JetConfig::steepLift,"压头超过 15° 后按转速和机身朝向算升力。沿用本体曲线，合成方式为练习器估算。","曲线拟合","旧版对照");
        aircraftBool("键鼠协同",&JetConfig::keyMouse,"按键优先，按模拟步读取鼠标相对移动。");
        aircraftBool("视角自动回正",&JetConfig::cameraReturn,"自由观察结束后平滑回正。");
        aircraftBool("放大操作",&JetConfig::zoomTap,"点按切换放大，按住则在松开时恢复。","点按","按住");
        const int axisId=f.mixedAxis?2:f.mouseRoll?1:0;
        constexpr const char* axes[]={"偏航","横滚","联动"};
        item("鼠标左右",axes[axisId],"水平移动控制偏航、横滚或两轴联动。",[axisId](Pilot& p,int d){
            auto& frame=p.opt.craft[p.opt.aircraft];
            frame.mouseRoll=wrap(axisId,d,3)==1;frame.mixedAxis=wrap(axisId,d,3)==2;
        });
        aircraftBool("鼠标微调",&JetConfig::bodyAim,"座舱随动可连续偏航。","座舱随动","经典");
        aircraftBool("鼠标纵向反转",&JetConfig::invertY,"只反转当前机型的鼠标俯仰。","后拉压头","前推压头");
        aircraftBool("自动回正",&JetConfig::autoLevel,"松开操控后辅助机身恢复平衡。");
        axis("自动平衡力度",&JetConfig::level,0,100,1,1,"%","设置机身调平力度。");
        axis("升力",&JetConfig::liftPower,45,170,1,1,"%","设置上升动力倍率。");
        axis("主动下降率",&JetConfig::descentPower,45,170,1,1,"%","设置按下降键时的下降倍率。");
        axis("飞行速度",&JetConfig::flightSpeed,50,175,1,1,"%",craft==0?"100% 时巡航平飞下限 250、俯仰下限 230 km/h，按玩家实测设置。":"调整当前机型的速度倍率。");
        axis("松键下坠",&JetConfig::sink,0,200,1,1,"%","调整释放升降键后的下坠。");
        axis("操纵惯性",&JetConfig::inertia,0,100,1,1,"%","调整机身转向响应。");
        axis("水平滑行惯性",&JetConfig::drift,55,160,1,1,"%","调整水平滑行时的惯性。");
        axis("镜头跟随幅度",&JetConfig::follow,0,150,1,1,"%","机外按机型滞后跟随。旋翼保持地平线，0% 与机身同步。");
    }
    void sensitivity() {
        aircraft();
        if(o.course==Training::defence){
            item("灵敏度方案",pilot.currentPlan(PlanKind::Sensitivity),"防空车独立保存炮塔、开镜灵敏度与纵轴反转。飞机参数保持不变。",[](Pilot& p,int d){p.cyclePlan(PlanKind::Sensitivity,d);});
            gunnerAxes();return;
        }
        item("灵敏度方案",pilot.currentPlan(PlanKind::Sensitivity),"切换四机型的操控灵敏度。已修改的数值可在方案页另存。",[](Pilot& p,int d){
            p.cyclePlan(PlanKind::Sensitivity,d);
        });
        if(craft==1){
            static constexpr int rolls[]={100,145,183};
            static constexpr const char* names[]={"经典 100%","教学估算 145%","录屏校准 183%"};
            aircraftChoice("小鸟键盘横滚",&JetConfig::scoutKeyRoll,rolls,names,"只影响键盘横滚，手柄与鼠标保持独立。");
        }
        axis("鼠标灵敏度",&JetConfig::sensitivity,5,250,1,100,"%","只影响鼠标。高速移动受限速和惯性影响，见上方试算。");
        axis("鼠标俯仰限速",&JetConfig::mousePitchRate,10,55,1,1,"°/s","限制鼠标俯仰速率。");
        axis("鼠标响应速度",&JetConfig::mouseResponse,0,100,1,1,"%","调整鼠标动作的即时响应。");
        axis("俯仰倍率",&JetConfig::pitchGain,5,250,1,100,"%","影响按键、鼠标和手柄的俯仰，受机型转速上限约束。");
        axis("偏航倍率",&JetConfig::yawGain,5,250,1,100,"%","影响按键、鼠标及手柄的偏航。联动轴会同时改变横滚。");
        axis("横滚倍率",&JetConfig::rollGain,5,250,1,100,"%","影响按键、鼠标及手柄的横滚。小鸟另有独立按键倍率。");
        axis("第一人称倍率",&JetConfig::firstSens,5,200,1,1,"%","当前机型座舱鼠标倍率。固定翼启用 04 时以 50% 替代。");
        axis("放大倍率",&JetConfig::zoomSens,5,160,1,1,"%","放大时的鼠标灵敏度。");
        axis("座舱俯仰",&JetConfig::pitchCockpitSens,5,250,1,1,"%","座舱内的附加俯仰倍率。");
        axis("座舱横滚",&JetConfig::rollCockpitSens,5,250,1,1,"%","座舱内的附加横滚倍率。");
        axis("座舱偏航",&JetConfig::yawCockpitSens,5,250,1,1,"%","座舱内的附加偏航倍率。");
        static constexpr int lenses[]={0,2,3,4,5},tables[]={1,2,3,4};
        static constexpr const char* lensNames[]={"旧视角","2 ×","3 ×","4 ×","5 ×"};
        static constexpr const char* tableNames[]={"HD","HD2","HD3","HD4"};
        aircraftChoice("瞄具倍率",&JetConfig::opticalZoom,lenses,lensNames,"按原版瞄具倍率选择放大灵敏度。");
        aircraftChoice("瞄具灵敏度表",&JetConfig::zoomTable,tables,tableNames,"按瞄具倍率读取对应的灵敏度档。");
        aircraftBool("04 纵向微调",&JetConfig::aspect04,"使用 04 对照表的纵横灵敏度比。");
        if(craft==0)aircraftBool("04 座舱倍率",&JetConfig::seat04,"以 04 座舱比例替代第一人称倍率。");
    }

    void pad() {
        static constexpr const char* layouts[]={"关闭","标准","左手","传统"};
        if(pilot.gunner()){
            static constexpr const char* notes[]={"防空车仅使用键盘和鼠标。","左杆驾驶，右杆转炮塔。","左杆转炮塔，右杆驾驶。","左杆转向，左右扳机倒车与前进，右肩键开火。"};
            item("手柄布局",layouts[o.training.padLayout],notes[o.training.padLayout],[](Pilot& p,int d){
                auto& v=p.opt.training.padLayout;v=wrap(v,d,4);p.detachPad();
            });
            drillAxis("摇杆死区",&Training::deadzone,0,40,"%","仅调整防空车双摇杆。更换布局后先让摇杆回中。");
            item("反转炮塔纵轴",o.training.invertTurret?"开启":"关闭","防空车的鼠标与炮塔摇杆共用纵向设置。",
                 [](Pilot& p,int){p.opt.training.invertTurret=!p.opt.training.invertTurret;});
            return;
        }
        const char* help[]={"仅使用键盘和鼠标。","左杆升降偏航，右杆俯仰横滚。",
                            "左杆俯仰横滚，右杆升降偏航。","扳机控制升降，右肩开火。"};
        item("手柄布局",layouts[o.padLayout],help[o.padLayout],[](Pilot& p,int d){
            p.opt.padLayout=wrap(p.opt.padLayout,d,4);
            p.detachPad();
        });
        level("摇杆死区",&Options::deadzone,40,1,"重新连接或更换布局后，先回中并松开按键。");
        toggle("手柄俯仰反转",&Options::padInvert,"独立于鼠标纵向设置。");
    }

    void bindings() {
        item("键位方案",pilot.currentPlan(PlanKind::Bindings),pilot.gunner()?"防空车独立键位。鼠标移动控制炮塔，车体使用独立驾驶键。":"切换已保存的按键、轴向和手柄布局。前往方案页另存或改名。",[](Pilot& p,int d){
            p.cyclePlan(PlanKind::Bindings,d);
        });
        const int selected=std::clamp(ui.slot,0,1);
        for(int i=0;i<pilot.bindingRows();++i) {
            const auto act=pilot.bindingAt(i);
            const bool current=ui.row==firstBinding+i;
            const bool waiting=current && ui.capturing;
            const auto& keys=pilot.mapping()[size_t(act)];
            string value[2]={keyName(keys[0]),keyName(keys[1])};
            if(current) value[selected]=waiting?"[按键]":"["+value[selected]+"]";
            constexpr const char* groundLabels[]={"前进","倒车","车体左转","车体右转","制动","炮手视角","车内开镜","瞄具 / 接管",
                "机炮","导弹","切换武器","开火","标记","快速修理","地图","重新开始","暂停","指南"};
            static_assert(std::size(groundLabels)==gunnerActions.size());
            item(pilot.gunner()?groundLabels[i]:actionName(act),value[0]+"  /  "+value[1],
                 waiting?"按新键，冲突时交换。Del 清空副键，Esc 取消。":
                 pilot.gunner()?"仅编辑防空车。左右选择主副键，回车录入。":pilot.custom && o.preset!=2?"以当前方案改键，成功后更新自定义键位。":"左右选主副键，回车录入自定义键位。",
                 [this](Pilot&,int d){
                     if(delta==0) {
                         edit->slot=std::clamp(edit->slot,0,1);
                         edit->capturing=true;
                     } else edit->slot=d<0?0:1;
                 });
        }
    }

    void display() {
        static constexpr const char* banks[]={"主音色","备用音色","旧录音"};
        static constexpr const char* quality[]={"低","中","高"};
        level("音效音量",&Options::volume,100,5,"调整训练音效和提示音的总音量。");
        choice("警报音色",&Options::audioBank,banks,"切换预锁、锁定与来袭提示音。");
        choice("画质",&Options::quality,quality,"低画质优先保证训练流畅。");
        item("帧率上限",o.limit?std::to_string(o.limit)+" FPS":"不限","渲染限帧，模拟固定为 120 Hz。",
             [](Pilot& p,int d){p.opt.limit=limitAt(wrap(limitIndex(p.opt.limit),d,7));});
        toggle("垂直同步",&Options::vsync,"同步到显示器刷新率。");
        toggle("战斗特效",&Options::effects,"开关烟迹等视觉效果，弹道与伤害独立。");
        aircraftBool("镜头晃动",&JetConfig::shake,"四架飞机共用镜头震动设置。","开启","关闭",true);
        item("快速抗锯齿",pilot.fxaa?"FXAA":"关闭","FXAA 平滑边缘。关闭后保留原生像素，细线可能出现锯齿。",
             [](Pilot& p,int){p.fxaa=!p.fxaa;});
        if(pilot.languageMenu)
            item("界面语言",pilot.catChinese?"极其猫中文":"简体中文","更换机库、教学、局内提示和工坊的文字。按键、数值和语音不变。",
                 [](Pilot& p,int){p.catChinese=!p.catChinese;});
    }

    void assist() {
        toggle("操作提示",&Options::hints,"提示跟随当前键位。");
        toggle("来袭类型",&Options::showTypes,"显示有效告警的来源类型。");
        toggle("训练遥测",&Options::telemetry,"显示飞行读数和每枚机载线控的飞行时间、当前速度与转速。");
        item("小地图朝向",o.mapNorth?"北朝上":o.course==Training::defence?"车头朝上":"机头朝上","切换固定北向或跟随载具朝向。",[](Pilot& p,int){
            p.opt.mapNorth=!p.opt.mapNorth;
        });
        toggle("落点辅助",&Options::showArc,"在瞄准时显示弹道预测点。");
        item("小地图半径",o.mapSpan?std::to_string(o.mapRadius())+" m":"隐藏",o.course==Training::defence?"近距观察坡道。白色为车头，青色为炮塔。隐藏后仍可展开大地图。":"设置小地图显示半径或隐藏小地图。",
             [](Pilot& p,int d){p.opt.mapSpan=nextOf(spans,p.opt.mapSpan,d);});
        toggle("座舱模型",&Options::cockpit,"第一人称显示座舱模型，不影响瞄准方向。");
        if(!pilot.gunner())toggle("辅助瞄准",&Options::flightAssist,"显示准星附近载具的弹道提前量。你仍需手动瞄准和开火。");
        item("教学须知",pilot.skipLessonNotice?"不再提醒":"每次提醒","进入飞行教学时显示人工核验提示。",[](Pilot& p,int){p.skipLessonNotice=!p.skipLessonNotice;});
    }

    void populate() {
        switch(ui.tab) {
        case Practice: practice(); break;
        case Threats: threats(); break;
        case Flight: flight(); break;
        case Pad: pad(); break;
        case KeysPage: bindings(); break;
        case Display: display(); break;
        case Assist: assist(); break;
        case Sensitivity: sensitivity(); break;
        case Schemes: break; // Drawn as cards, not spreadsheet rows.
        default: break;
        }
    }
};
} // namespace settings_detail

std::vector<std::string> Settings::tabs(const Pilot& p) const {
    return {"训练",Training::active(p.opt.course)?"专项":"来袭",p.gunner()?"车辆":"飞行","手柄","键位","音画","辅助","灵敏度","方案"};
}

std::vector<OptionRow> Settings::rows(const Pilot& pilot) const {
    settings_detail::Page page(*this,pilot);
    page.list.reserve(36);
    page.populate();
    return std::move(page.list);
}

void Settings::setLevel(Pilot& pilot,double proportion){
    if(capturing||row<0||!std::isfinite(proportion))return;
    settings_detail::Page page(*this,pilot);
    page.target=&pilot;
    page.edit=this;
    page.rail=sat(proportion);
    page.populate();
    pilot.opt.normalize();
}

void Settings::adjust(Pilot& pilot,int delta) {
    if(capturing || row<0) return;
    settings_detail::Page page(*this,pilot);
    page.target=&pilot;
    page.edit=this;
    page.delta=delta;
    pilot.opt.normalize();
    page.populate();
    pilot.opt.normalize();
}

bool Settings::captureKey(Pilot& pilot,int vk) {
    using namespace settings_detail;
    if(!capturing) return false;
    const int index=row-firstBinding;
    if(vk==27 || tab!=KeysPage || index<0 || index>=pilot.bindingRows() || slot<0 || slot>1) {
        capturing=false;
        return false;
    }
    if(vk<=0 || vk>=256) return false;
    if(!pilot.rebind(pilot.bindingAt(index),slot,vk==46?0:vk)) return false;
    capturing=false;
    return true;
}
} // namespace air
