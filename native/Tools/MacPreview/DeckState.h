// Airshift | MIT. UI snapshots contain presentation values only, never a
// filesystem path, session key, callback name, simulated result or model data.
#pragma once
#include "../Workshop/Workshop.h"
namespace air_deck {
using Json=air_seal::Json;
using air_packs::require;
using Hot=inspection::EHot;
using Choice=air::hangar::Pick;

inline int integer(const Json& a,const char* key,int first,int last){
    require(a.contains(key)&&a.at(key).is_number_integer(),"需要整数参数。");
    const auto n=a.at(key).get<double>();
    require(n>=first&&n<=last,"数值超出训练范围。");
    return int(n);
}
inline double real(const Json& a,const char* key,double first,double last){
    require(a.contains(key)&&a.at(key).is_number(),"需要数值参数。");
    const double n=a.at(key).get<double>();
    require(n>=first&&n<=last,"数值越界。");return n;
}
inline bool yes(const Json& a,const char* key){
    return a.contains(key)&&a.at(key).is_boolean()&&a.at(key).get<bool>();
}
inline string text(const Json& a,const char* key,size_t count=96){
    return air_workshop::field(a,key,count);
}
inline Json keys(const air::Pilot& p){
    Json rows=Json::array();
    air::Settings page;page.tab=4;
    const auto names=page.rows(p);
    for(int i=0;i<p.bindingRows();++i){
        const auto act=p.bindingAt(i);
        const auto& bind=p.mapping()[size_t(act)];
        rows.push_back({{"action",int(act)},{"label",names.at(1+i).name},{"vk",bind},
                        {"keys",{air::keyName(bind[0]),air::keyName(bind[1])}}});
    }
    return rows;
}
inline Json schemes(const air::Pilot& p){
    Json all=Json::array();
    for(int k=0;k<3;k++){
        auto kind=air::PlanKind(k);Json slots=Json::array();
        for(int j=0;j<air::planCount;++j){
            const auto& plan=p.plan(kind,j);
            slots.push_back({{"name",plan.name},{"used",plan.ready()},{"factory",p.hasFactory(kind,j)}});
        }
        all.push_back({{"active",p.activePlan(kind)},{"current",p.currentPlan(kind)},{"slots",std::move(slots)}});
    }
    return all;
}
// The neutral input meter uses the existing simulator on a copy of the
// aircraft. The AA views show the centred manual servo at settled zoom.
inline Json meter(const air::Jet& jet,const air::Pilot& p,const Json& a){
    auto& o=p.opt;
    const int mode=a.contains("axis")?integer(a,"axis",0,4):0;
    const int counts=a.contains("counts")?integer(a,"counts",1,1000):120;
    const bool alternate=yes(a,"alternate");
    Json curves=Json::array();
    const char* labels[]={"机外","座舱","座舱开镜","越肩"};
    for(int i=0;i<(p.gunner()||!o.aircraft?4:3);++i){
        air::AxisTrace trace;
        string label=labels[i];
        if(p.gunner()){
            const double rate=i>=2?45.:120.;
            const auto& t=o.training;
            const double gain=.108*counts*t.sensitivity*.01*(i%2?t.scopeSensitivity*.01:1.);
            trace.peak=std::min(rate,gain/(air::AxisTrace::press*air::dt));
            for(int n=0;n<air::AxisTrace::press;++n)trace.speed[n]=trace.peak;
            trace.held=trace.peak*air::dt*air::AxisTrace::press;
            label=string(i>=2?"导弹":"机炮")+(i%2?" · 开镜":" · 跟随");
        }else{
            trace=air::measureAxis(jet,o.craft[o.aircraft],i,air::SampleInput(mode),counts,alternate);
        }
        curves.push_back({{"name",label},{"speed",trace.speed},{"peak",trace.peak},{"turn",trace.held},{"tail",trace.tail}});
    }
    return curves;
}

struct Editor {
    std::unique_ptr<air::Pilot> draft;
    air::Settings menu;
    bool dirty=false,otherChanges=false;
    void end(){draft.reset();dirty=otherChanges=false;menu={};}
    Json edit(Host& r,const Json& a){
        auto cmd=text(a,"cmd");
        if(cmd=="begin"){
            require(!draft,"已有未关闭的编辑。");
            draft=std::make_unique<air::Pilot>(r.Pilot);dirty=otherChanges=false;menu={};
        }
        require(bool(draft),"请重新打开设置。");
        auto& p=*draft;
        if(cmd=="close"||cmd=="save"){
            if(cmd=="save"&&dirty){
                p.opt.normalize();
                require(p.save(r.Profile),"无法写入本地设置，修改仍保留在编辑器内。");
                r.Pilot=p;air_copy::book.selected=p.catChinese;r.OpenHangar();
            }
            end();return nullptr;
        }
        menu.tab=integer(a,"tab",0,7);menu.capturing=false;
        // Visiting AA controls must never switch the user's training mode.
        struct Restore {
            air::Options& o;int course;
            ~Restore(){if(course>=0)o.course=course;}
        } restore{p.opt,-1};
        if((menu.tab==4||menu.tab==7||menu.tab==2||menu.tab==3)&&a.contains("ground")&&yes(a,"ground")!=p.gunner()){
            restore.course=p.opt.course;p.opt.course=yes(a,"ground")?air::Training::defence:2;
        }
        if(cmd=="language"){
            require(p.languageMenu&&a.contains("cat")&&a.at("cat").is_boolean(),"界面语言不可用。");
            const bool selected=yes(a,"cat");
            p.catChinese=selected;
            dirty=otherChanges||p.catChinese!=r.Pilot.catChinese;
        }else if(cmd=="adjust"||cmd=="level"){
            auto rows=menu.rows(p);
            menu.row=integer(a,"row",0,int(rows.size())-1);
            require(!rows[menu.row].fixed&&!(menu.tab==4&&menu.row>0),"此项不可直接更改。");
            if(cmd=="level"){
                require(rows[menu.row].proportion>=0.,"此项没有滑杆。");
                menu.setLevel(p,real(a,"value",0.,1.));
            }else menu.adjust(p,integer(a,"step",-1,1));
            dirty=otherChanges=true;
        }else if(cmd=="key"){
            int row=integer(a,"row",0,p.bindingRows()-1),slot=integer(a,"slot",0,1);
            int key=integer(a,"key",0,255);
            require(key!=27&&key!=46&&(key||slot),"这个按键已保留。");
            require(p.rebind(p.bindingAt(row),slot,key),"这个按键不能用于当前动作，原绑定已保留。");
            dirty=otherChanges=true;
        }else if(cmd=="plan"){
            auto kind=air::PlanKind(integer(a,"kind",0,2));
            int i=integer(a,"slot",0,air::planCount-1);
            const auto op=text(a,"op");
            const auto& plan=p.plan(kind,i);
            if(op=="apply")require(plan.ready()&&p.usePlan(kind,i),"无法套用这个方案。");
            else if(op=="store"){
                require(!plan.ready()||yes(a,"confirm"),"覆盖需要确认。");
                require(p.storePlan(kind,i,text(a,"name",64)),"方案名请用 1–12 个字符，同一类名称不能重复。");
            }else if(op=="rename")
                require(plan.ready()&&p.renamePlan(kind,i,text(a,"name",64)),"方案名无效或已有同名方案。");
            else if(op=="reset")require(yes(a,"confirm")&&p.resetPlan(kind,i),"恢复失败，请检查是否有重名方案。");
            else require(false,"未知方案操作。");
            dirty=otherChanges=true;
        }else require(cmd=="begin"||cmd=="view","未知编辑操作。");
        Json list=Json::array();
        for(auto& row:menu.rows(p))
            list.push_back({{"name",row.name},{"value",row.value},{"help",row.note},
                            {"fixed",row.fixed},{"level",row.proportion}});
        return {{"catChinese",p.catChinese&&p.languageMenu},{"languageMenu",p.languageMenu},
                {"tab",menu.tab},{"tabs",menu.tabs(p)},{"rows",std::move(list)},{"keys",keys(p)},
                {"meter",menu.tab==7?meter(r.Game.jet,p,a):Json(nullptr)},
                {"schemes",schemes(p)},{"dirty",dirty},{"gunner",p.gunner()},{"craft",p.opt.aircraft}};
    }
};
// Keep edited deployments tied to their installed base. Looking at the
// menu reads only the small, bounded JSON header, never the map mesh.
inline Json mapHeader(const fs::path& path){
    namespace pack=air_packs;
    std::ifstream in(path,std::ios::binary);unsigned char head[12]{};
    require(bool(in.read((char*)head,12))&&!memcmp(head,"AIRMAP01",8),"草稿格式不正确。");
    const auto len=pack::read32(head+8);
    require(len&&len<=4*pack::M,"草稿头无效。");
    pack::ByteVec bytes(len);require(bool(in.read((char*)bytes.data(),len)),"读取草稿失败。");
    return pack::doc::parse(bytes.data(),len);
}
inline int baseIndex(const string& key){
    return air_packs::deploymentBase(key);
}
inline bool draftAllowed(const Host& r){
    if(!r.HasDraft||!air_packs::plain(r.Home/"MapLab",true))return false;
    if(r.Installed[1]&&r.Installed[2])return true;
    try{
        const int n=baseIndex(text(mapHeader(r.Home/"MapLab"/"project.airmap"),"geometry",128));
        return !n||r.Installed[n];
    }catch(...){return false;}
}
inline Json snapshot(Host& r){
    auto& p=r.Pilot;auto& o=p.opt;
    const auto& t=o.training;
    const auto& rule=t.rules(o.course);
    Json active=Json::array(),presets=Json::array(),courses=Json::array(),targets=Json::array();
    for(int i=0;i<10;++i)if(o.threats&(1<<i))active.push_back(i);
    if(o.gunsAA)active.push_back(10);
    if(o.gunsRoad)active.push_back(11);
    for(auto& entry:air::hangar::presets)presets.push_back(entry.name);
    for(int i=0;i<air::hangar::classCount(o.aircraft);++i)courses.push_back(air::hangar::title(o.aircraft,i));
    for(int i=0;i<air::Training::count;++i){
        const auto which=air::Drills::type(i);
        targets.push_back({{"name",air::unitName(which)},{"aa",which==air::Unit::AA},{"thumb",air_livery::index(which)}});
    }
    Json maps=Json::array({{{"id",0},{"name","霜湾群岛"}}});
    for(int i=1;i<=2;i++)if(r.Installed[i])maps.push_back({{"id",i},{"name",air_packs::catalog[i-1].title}});
    for(int i:{3,4})if(i==3?draftAllowed(r):r.HasImport)
        maps.push_back({{"id",i},{"name",i==3?"个人部署":"导入地图"}});
    auto last=air_packs::plain(r.Home/"last.flight");
    auto best=air::Arcade::supported(o.course)?r.Book.best(o.course,o.challengeTier,o.aircraft,o.mappedSwarm()):air::FlightBook::Entry{};
    Json s={
        {"catChinese",p.catChinese&&p.languageMenu},{"course",o.course},{"craft",o.aircraft},{"primary",o.primary},{"secondary",o.secondary},
        {"duration",o.duration},{"opponent",o.opponent},{"style",o.rivalStyle},{"store",o.rivalStore},
        {"firing",o.enemyFire},{"level",o.difficulty},{"tier",o.challengeTier},{"free",o.stingerFree},
        {"points",best.points},{"stars",best.stars},{"threats",active},{"presets",presets},
        {"preset",air::hangar::preset(o)},{"hp",rule.hp},{"delay",rule.delay},
        {"lesson",o.lesson},{"courses",courses},{"counts",{air::hangar::classCount(0),air::hangar::classCount(1),
            air::hangar::classCount(2),air::hangar::classCount(3)}},
        {"lessonTip",air::hangar::tip(o.aircraft,o.lesson)},{"lessonKeys",air::hangar::keyLine(p,o.lesson)},
        {"lessonNotice",r.Page==Page::LessonNotice},{"demonstrate",r.LessonPreview},
        {"last",last},{"manualFilm",air_packs::plain(r.Home/"manual.flight")},
        {"keys",keys(p)},{"schemes",schemes(p)},{"modeKey",p.label(air::Act::Mode)},{"markKey",p.label(air::Act::Mark)},
        {"map",r.MapSlot},{"maps",maps},{"installed",r.Installed},{"hd",o.highMaps},{"quality",o.quality},
        {"mapName",r.PersonalMap?r.PersonalMap->name:"霜湾群岛"},
        {"routes",r.PersonalMap?r.PersonalMap->routes.size():0},{"drop",t.iceland&&r.Installed[1]},
        {"swarm",o.spaceSwarm&&r.Installed[2]},{"target",t.type(o.course)},{"targets",targets},
        {"speed",t.speed},{"moving",t.moving},{"accuracy",t.accuracy},{"shootBack",t.returnFire},
        {"manual",t.manual},{"site",t.location},{"sites",{t.siteName(0),t.siteName(1),t.siteName(2)}},
        {"aa",{{"gun",t.gun},{"store",t.missile},{"pattern",t.pattern()},{"sight",t.sightPreset()},
               {"self",t.aaHealth},{"opp",t.heavyHealth}}},
        {"hpValues",air::Training::healthSteps},{"delays",air::Training::delays},
        {"width",r.ViewWidth},{"height",r.ViewHeight}
    };
    if(air::Arcade::supported(o.course)){
        auto v=air::Arcade::rulesFor(o.course,o.challengeTier,o.aircraft,o.wavePace);
        s["arcade"]={{"name",air::Arcade::routeName(o.course,o.challengeTier,o.spaceSwarm)},
            {"seconds",v.seconds},{"quota",v.quota},{"personnel",v.personnel},{"rings",v.rings},{"radius",v.radius}};
    }
    if(r.MessageUntil>r.UISeconds){s["toast"]=r.Message.value;r.MessageUntil=0.;}
    return s;
}
inline void pick(Host& r,const Json& a){
    const auto name=text(a,"field");
    const int n=integer(a,"value",-2,1023);
    struct Field {const char* name;Choice code;int lo=0,hi=1;};
    static constexpr Field fields[]={
        {"course",Choice::Course,2,10},{"craft",Choice::Aircraft,0,3},{"main",Choice::Main},
        {"alt",Choice::Alt,0,3},{"opp",Choice::Opponent,0,3},{"style",Choice::Style,0,2},{"fire",Choice::Fire},
        {"level",Choice::Level,0,2},{"store",Choice::RivalStore,0,2},{"duration",Choice::Time,0,300},
        {"preset",Choice::Preset,0,air::hangar::presetTotal-1},{"lesson",Choice::Lesson,0,16},
        {"tier",Choice::Tier,0,2},{"free",Choice::StingerTime},{"target",Choice::Target,0,5},
        {"speed",Choice::Speed,5,85},{"moving",Choice::Moving},{"return",Choice::ReturnFire},
        {"accuracy",Choice::Accuracy,0,100},{"location",Choice::Location,0,2},{"manual",Choice::Manual},
        {"gun",Choice::MainAA},{"missile",Choice::AltAA},{"aaHP",Choice::AAHealth,0,200},
        {"heliHP",Choice::HeavyHealth,0,200},{"sight",Choice::LeadMode,0,3},{"pattern",Choice::Evasive,0,2},
        {"drop",Choice::DropMap},{"hd",Choice::MapDetail},{"swarm",Choice::SwarmMap,0,2},
        {"hp",Choice::PlayerHealth,0,200},{"respawn",Choice::Respawn,-2,60}
    };
    auto& o=r.Pilot.opt;
    if(name=="threat"){
        require(o.course==2&&n>=0&&n<12,"请选择自定义训练。");
        if(n<10)o.threats^=1<<n;else if(n==10)o.gunsAA=!o.gunsAA;else o.gunsRoad=!o.gunsRoad;
        if((n<10&&(o.threats&(1<<n)))||(n==10&&o.gunsAA)||(n==11&&o.gunsRoad))o.enemyFire=true;
    }else if(name=="quality"){
        require(n>=0&&n<=2,"画质档位无效。");o.quality=n;
    }else if(name=="map"){
        require(o.course==2&&n>=0&&n<=4&&(n==0||(n==3&&draftAllowed(r))||(n==4&&r.HasImport)||
            ((n==1||n==2)&&r.Installed[n])),"请先安装这张地图。");
        r.Activate(Hot::SelectMap,n);
    }else{
        for(const auto& f:fields)if(name==f.name){
            require(n>=f.lo&&n<=f.hi,"选项越界。");
            if(name=="drop"&&n)require(r.Installed[1],"需要先安装攀升。");
            if(name=="swarm"&&n)require(n==2&&r.Installed[2],"需要先安装航天基地。");
            r.Pick(f.code,n);return;
        }
        require(false,"未知的机库选项。");
    }
}
} // namespace air_deck
