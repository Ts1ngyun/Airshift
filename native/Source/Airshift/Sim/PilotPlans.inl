// Included in Controls.cpp. A scheme owns only the fields listed here.
// No projection, session, HUD, weapon, appearance, map, or recording options.
namespace plans_detail {
constexpr bool valid(PlanKind group,int index) {
    return int(group)>=0&&int(group)<3&&index>=0&&index<planCount;
}
template<class O,class Fn> void fields(O& o,PlanKind group,Fn visit) {
    if(group==PlanKind::Sensitivity)visit(o.deadzone);
    if(group==PlanKind::Bindings)visit(o.padLayout,o.padInvert);
    for(auto& f:o.craft) {
        if(group==PlanKind::Sensitivity){
            visit(f.sensitivity,f.mousePitchRate,f.mouseResponse,
                f.pitchGain,f.rollGain,f.yawGain,f.firstSens,f.zoomSens,
                f.pitchCockpitSens,f.rollCockpitSens,f.yawCockpitSens,
                f.aspect04,f.seat04,f.opticalZoom,f.zoomTable,f.scoutKeyRoll);
        }else if(group==PlanKind::Bindings){
            visit(f.mouseRoll,f.mixedAxis,f.invertY,f.zoomTap,f.keyMouse,f.bodyAim);
        }else{
            visit(f.recorded,f.rotor64,f.cruise16,f.transition,f.cooldown,
                f.autoLevel,f.level,f.liftPower,f.descentPower,f.flightSpeed,
                f.sink,f.inertia,f.drift);
        }
    }
    if(group==PlanKind::Vehicle)visit(o.craft[1].steepLift,o.craft[2].steepLift);
}
}
bool Pilot::cleanName(std::string& title){
    if(title.empty()||title.size()>128)return false;
    const auto a=title.find_first_not_of(" ");
    if(a==std::string::npos)return false;
    title=title.substr(a,title.find_last_not_of(" ")-a+1);
    size_t length=0;
    bool visible=false;
    for(size_t i=0;i<title.size();){
        const auto lead=static_cast<unsigned char>(title[i++]);
        const int n=lead<128?0:lead>=194&&lead<=223?1:lead>=224&&lead<=239?2:lead>=240&&lead<=244?3:-1;
        if(n<0||i+size_t(n)>title.size())return false;
        unsigned u=n?lead&((1U<<(6-n))-1):lead;
        for(int k=0;k<n;++k){
            const auto t=static_cast<unsigned char>(title[i++]);
            if((t&192)!=128)return false;
            u=(u<<6)|(t&63);
        }
        if((n==2&&u<2048)||(n==3&&u<65536)||u>0x10ffff||(u>=0xd800&&u<=0xdfff)||
           u<32||(u>=127&&u<=160)||(u>=0x2000&&u<=0x200f)||(u>=0x2028&&u<=0x202f)||
           (u>=0x2060&&u<=0x206f)||u==0xfeff||u==0x3000)return false;
        visible|=u!=32;
        if(++length>12)return false;
    }
    return visible;
}
bool Pilot::hasFactory(PlanKind group,int i) {
    return plans_detail::valid(group,i)&&i<(group==PlanKind::Vehicle?1:2);
}
std::string Pilot::exportPlan(PlanKind group) const{
    if(!plans_detail::valid(group,0))return {};
    std::ostringstream s;s.imbue(std::locale::classic());
    if(groundPlan(group)){
        s<<"AAG1 "<<int(group);
        if(group==PlanKind::Bindings){aa_input::writeMap(s,gunnerKeys);s<<' '<<opt.training.padLayout;}
        else s<<' '<<opt.training.sensitivity<<' '<<opt.training.scopeSensitivity<<' '<<opt.training.invertTurret<<' '<<opt.training.deadzone;
        return s.str();
    }
    s<<std::setprecision(17)<<(group==PlanKind::Vehicle?"KSV2 ":"KSV1 ")<<int(group);
    if(group==PlanKind::Bindings){
        // Fixed Windows A/B use separate rotor and plane bindings. Keep
        // their template id when migrating them, plus the actual pair table.
        const int templateId=opt.preset>=4?opt.preset:0;
        s<<' '<<templateId;
        const auto& map=templateId?bindings[templateId]:mapping();
        for(const auto& pair:map)s<<' '<<pair[0]<<' '<<pair[1];
    }
    plans_detail::fields(opt,group,[&](auto... args){((s<<' '<<args),...);});
    return s.str();
}
bool Pilot::applyPlan(PlanKind group,const std::string& text){
    if(!plans_detail::valid(group,0)||text.empty()||text.size()>4096)return false;
    std::istringstream in(text);in.imbue(std::locale::classic());
    int id=-1;
    std::string head;
    if(groundPlan(group)){
        if(!(in>>head>>id)||head!="AAG1"||id!=int(group))return false;
        Pilot test=*this;
        if(group==PlanKind::Bindings){
            if(!aa_input::readMap(in,test.gunnerKeys)||!(in>>test.opt.training.padLayout))return false;
            test.opt.training.normalize();
        }else{
            auto& t=test.opt.training;
            if(!(in>>t.sensitivity>>t.scopeSensitivity>>t.invertTurret>>t.deadzone))return false;
            t.normalize();
        }
        if(text!=test.exportPlan(group))return false;
        if(group==PlanKind::Bindings)gunnerKeys=test.gunnerKeys;
        opt.training=test.opt.training;
        detachPad();return true;
    }
    if(!(in>>head>>id)||head!=(group==PlanKind::Vehicle?"KSV2":"KSV1")||id!=int(group))return false;
    Options next=opt;
    Keys map{};
    if(group==PlanKind::Bindings){
        int legacy=0;
        if(!(in>>legacy)||(legacy!=0&&legacy!=4&&legacy!=5))return false;
        for(auto& pair:map)if(!(in>>pair[0]>>pair[1]))return false;
        if(!validLayout(map)||(legacy&&map!=bindings[legacy]))return false;
        next.preset=legacy?legacy:map==bindings[0]?0:map==bindings[1]?1:map==bindings[3]?3:2;
        if(legacy<4)next.savedAxes={};
    }
    bool finite=true;
    plans_detail::fields(next,group,[&](auto&... items){
        ((in>>items),...);
        finite=finite&&(...&&std::isfinite(static_cast<double>(items)));
    });
    if(!in||!finite)return false;
    in>>std::ws;
    if(!in.eof())return false;
    // Reject the whole edit on a malformed/out-of-bounds slot. This also
    // guards against invalid boolean values and unexpected extra fields.
    next.normalize();
    Pilot check=*this;
    check.opt=next;
    if(group==PlanKind::Bindings&&next.preset==2){check.bindings[2]=map;check.custom=true;}
    if(check.exportPlan(group)!=text)return false;
    opt=next;
    if(group==PlanKind::Bindings&&next.preset==2){bindings[2]=map;custom=true;}
    if(group!=PlanKind::Vehicle)detachPad();
    return true;
}
const PilotPlan& Pilot::plan(PlanKind g,int i)const{
    static const PilotPlan empty;
    return plans_detail::valid(g,i)?(groundPlan(g)?groundPlans_:plans)[int(g)][i]:empty;
}
int Pilot::activePlan(PlanKind group)const{
    if(!plans_detail::valid(group,0))return -1;
    const auto data=exportPlan(group);
    const int first=(groundPlan(group)?groundSelected_:selectedPlan)[int(group)];
    if(plan(group,first).data==data)return first;
    for(int i=0;i<planCount;++i)if(plan(group,i).data==data)return i;
    return -1;
}
std::string Pilot::currentPlan(PlanKind group)const{
    int index=activePlan(group);
    if(index<0)return !groundPlan(group)&&group==PlanKind::Bindings&&opt.preset>=3?presetName(opt.preset):"自定义";
    return plan(group,index).name;
}
bool Pilot::storePlan(PlanKind group,int index,std::string title){
    if(!plans_detail::valid(group,index)||!cleanName(title))return false;
    for(int i=0;i<planCount;++i)if(i!=index&&plan(group,i).name==title)return false;
    const auto data=exportPlan(group);
    if(group==PlanKind::Bindings&&!(groundPlan(group)?aa_input::valid(gunnerKeys):validLayout(mapping())))return false;
    Pilot verified=*this;
    if(!verified.applyPlan(group,data))return false;
    (groundPlan(group)?groundPlans_:plans)[int(group)][index]={std::move(title),data};(groundPlan(group)?groundSelected_:selectedPlan)[int(group)]=index;
    return true;
}
bool Pilot::renamePlan(PlanKind group,int index,std::string title){
    if(!plan(group,index).ready()||!cleanName(title))return false;
    for(int i=0;i<planCount;++i)if(i!=index&&plan(group,i).name==title)return false;
    (groundPlan(group)?groundPlans_:plans)[int(group)][index].name=std::move(title);
    return true;
}
bool Pilot::usePlan(PlanKind group,int index){
    if(!plan(group,index).ready()||!applyPlan(group,plan(group,index).data))return false;
    (groundPlan(group)?groundSelected_:selectedPlan)[int(group)]=index;
    return true;
}
bool Pilot::resetPlan(PlanKind group,int index){
    if(!plans_detail::valid(group,index))return false;
    const auto& original=(groundPlan(group)?groundDefaults_:factory_)[int(group)][index];
    for(int i=0;i<planCount;++i)if(original.ready()&&i!=index&&plan(group,i).name==original.name)return false;
    (groundPlan(group)?groundPlans_:plans)[int(group)][index]=original;
    return true;
}
bool Pilot::cyclePlan(PlanKind group,int direction){
    int first=activePlan(group);
    if(first<0)first=direction<0?0:planCount-1;
    for(int d=1;d<=planCount;++d) {
        const int index=(first+(direction<0?-d:d)+planCount)%planCount;
        if(plan(group,index).ready())return usePlan(group,index);
    }
    return false;
}
void Pilot::refreshPlans(){
    const auto saved=opt;
    plans={};selectedPlan={};
    opt.course=2;
    // The supplied Practice profile contains the author's recorded scout
    // roll. One hundred percent restores the neutral keyboard multiplier.
    opt.preset=0;
    storePlan(PlanKind::Bindings,0,"默认");
    storePlan(PlanKind::Sensitivity,1,"作者预设");
    storePlan(PlanKind::Vehicle,0,"DF 预设");
    opt.preset=1;
    storePlan(PlanKind::Bindings,1,"作者预设");
    opt.craft[1].scoutKeyRoll=100;
    storePlan(PlanKind::Sensitivity,0,"默认");
    opt=saved;selectedPlan={1,0,0};
    factory_=plans;
    groundPlans_={};groundSelected_={};
    opt.course=Training::defence;
    opt.training.sensitivity=100;opt.training.scopeSensitivity=65;opt.training.invertTurret=false;
    opt.training.padLayout=0;opt.training.deadzone=12;
    gunnerKeys=aa_input::initial();
    for(auto g:{PlanKind::Bindings,PlanKind::Sensitivity}){
        storePlan(g,1,"作者预设");storePlan(g,0,"默认");
    }
    opt=saved;groundDefaults_=groundPlans_;
}
void Pilot::writePlans(std::ostream& out)const{
    out<<"SLOTS1";
    for(int index:selectedPlan)out<<' '<<index;
    out<<'\n';
    for(const auto& row:plans)for(const auto& slot:row)
        out<<std::quoted(slot.name)<<' '<<std::quoted(slot.data)<<'\n';
}
void Pilot::readPlans(std::istream& in){
    std::string tag;
    if(!(in>>tag)||tag!="SLOTS1"){
        // One-time migration of the old single custom binding. Preserve
        // both base presets and never replace the user's working layout.
        if(custom&&validLayout(bindings[2])){
            const auto saved=opt;
            opt.preset=2;
            storePlan(PlanKind::Bindings,2,"旧版自定义");
            opt=saved;
        }
        return;
    }
    auto active=selectedPlan;
    for(auto& index:active)if(!(in>>index)||index<0||index>=planCount)return;
    std::string line;std::getline(in,line);
    for(int t=0;t<3;++t){
        const auto group=PlanKind(t);
        auto next=factory_[t];
        bool valid=true;
        for(int i=0;i<planCount;++i){
            if(!std::getline(in,line))return;
            if(line.size()>4500){valid=false;continue;}
            std::istringstream entry(line);
            auto& slot=next[i];
            if(!(entry>>std::quoted(slot.name)>>std::quoted(slot.data))){valid=false;continue;}
            entry>>std::ws;
            if(!entry.eof()){valid=false;continue;}
            if(!slot.ready()){if(!slot.name.empty()||hasFactory(group,i))valid=false;continue;}
            // Migrate an earlier saved power profile without changing its name
            // or existing tuning. Validate its extended canonical form below.
            if(group==PlanKind::Vehicle&&slot.data.starts_with("KSV1 2 ")){
                slot.data[3]='2';slot.data+=" 1 1";
            }
            // Before separate AA slots, the flight sensitivity could end
            // with a pair of turret values. Migrate those without destroying
            // either the aerial part or an unrelated saved plan.
            if(group==PlanKind::Sensitivity){
                const auto at=slot.data.find(" AA ");
                if(at!=std::string::npos){
                    std::istringstream suffix(slot.data.substr(at+4));int normal=0,scope=0;
                    if((suffix>>normal>>scope)&&normal>=10&&normal<=250&&scope>=10&&scope<=160){
                        groundPlans_[0][i]={slot.name,"AAG1 0 "+std::to_string(normal)+" "+std::to_string(scope)+" 0 12"};
                        slot.data.resize(at);
                    }else valid=false;
                }
            }
            Pilot test=*this;
            if(!cleanName(slot.name)||!test.applyPlan(group,slot.data))valid=false;
            for(int n=0;n<i;++n)if(slot.name==next[n].name)valid=false;
        }
        if(valid){plans[t]=std::move(next);selectedPlan[t]=active[t];}
    }
}

void Pilot::writeGroundPlans(std::ostream& out)const{
    out<<"GUNNER1 "<<groundSelected_[0]<<' '<<groundSelected_[1];
    aa_input::writeMap(out,gunnerKeys);out<<'\n';
    for(int k=0;k<2;++k)for(const auto& slot:groundPlans_[k])
        out<<std::quoted(slot.name)<<' '<<std::quoted(slot.data)<<'\n';
}
void Pilot::readGroundPlans(std::istream& in){
    std::string tag;int normal=-1,keys=-1;Keys live;
    if(!(in>>tag>>normal>>keys)||tag!="GUNNER1"||normal<0||normal>=planCount||keys<0||keys>=planCount||
       !aa_input::readMap(in,live))return;
    gunnerKeys=live;
    for(int k=0;k<2;++k){
        auto row=groundDefaults_[k];const auto group=PlanKind(k);
        bool valid=true;
        for(int i=0;i<planCount;++i){
            auto& slot=row[i];
            if(!(in>>std::quoted(slot.name)>>std::quoted(slot.data)))return;
            if(!slot.ready()){if(!slot.name.empty()||hasFactory(group,i))valid=false;continue;}
            Pilot copy=*this;
            if(!cleanName(slot.name)||!copy.applyPlan(group,slot.data))valid=false;
            for(int n=0;n<i;++n)if(slot.name==row[n].name)valid=false;
        }
        if(valid){groundPlans_[k]=std::move(row);groundSelected_[k]=k?keys:normal;}
    }
}
