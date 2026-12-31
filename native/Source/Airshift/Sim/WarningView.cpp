#include "WarningView.h"
#include <algorithm>
#include <fstream>
#include "FlightTables.h"
#include <map>
#include <sstream>

namespace air {
bool WarningView::load(const std::filesystem::path& file){
    auto in=tables::open(file);
    std::string line;
    if(!std::getline(in,line)||line!="PROFILE1")return false;
    std::map<std::string,std::string> fields;
    while(std::getline(in,line))if(line.starts_with("warning.")||line.starts_with("alertLayout ")){
        std::istringstream tokens(line);
        std::string k,v,more;
        if(!(tokens>>k>>v)||(tokens>>more)||!fields.emplace(k,v).second)return false;
    }
    WarningView value;
    if(fields["alertLayout"]=="classic")value.wide=false;
    else if(fields["alertLayout"]!="wide")return false;
    bool valid=true;
    auto number=[&](const std::string& key){
        std::istringstream token(fields["warning."+key]);
        token.imbue(std::locale::classic());
        double n=0;
        if(!(token>>n)||!token.eof()||!std::isfinite(n)){valid=false;return 0.;}
        return n;
    };
    // audio.js:6-9. No clip names or external audio paths are taken from user settings.
    const std::array<std::string,3> stages={"pending","locked","incoming"};
    const std::array<std::string,3> types={"jetRadar","jetAir","rocket70"};
    for(size_t i=0;i<3;++i){
        const auto& event=fields["warning.audio."+stages[i]];
        if(event=="UI_Missile_Aimed_Tracked")value.audio[i]=AlertStage::Pending;
        else if(event=="UI_Missile_Aimed_Locked")value.audio[i]=AlertStage::Locked;
        else if(event=="UI_Missile_Fired_Warning_Launch")value.audio[i]=AlertStage::Incoming;
        else return false;
        const auto color=number("color."+std::to_string(i));
        if(color<0||color>0xffffff||std::floor(color)!=color)return false;
        value.inks[i]=static_cast<std::uint32_t>(color);
        const double low=number("trails."+types[i]+".min"),high=number("trails."+types[i]+".max");
        if(low<=0||high<low)return false;
        value.lifetime[i]=(low+high)*.5;
    }
    value.laserAngle=number("laserAngle");
    value.rootTop=number("LockWarning.Top");
    value.plateTop=number("DFCanvasPanel_0.Top");
    value.plateRight=number("DFCanvasPanel_0.Right");
    value.plateBottom=number("DFCanvasPanel_0.Bottom");
    value.bgBottom=number("LockBg.Bottom");
    value.iconLeft=number("DFImage_Icon.Left");
    value.iconRight=number("DFImage_Icon.Right");
    value.iconBottom=number("DFImage_Icon.Bottom");
    if(!valid||value.laserAngle<0||value.laserAngle>180||value.bgBottom<=0||
       value.plateRight<=0||value.iconRight<=0||value.iconBottom<=0)return false;
    *this=value;
    return true;
}

AlertStage WarningView::sound(AlertStage stage)const{
    if(stage==AlertStage::Pending)return audio[0];
    if(stage==AlertStage::Locked)return audio[1];
    if(stage==AlertStage::Incoming)return audio[2];
    return stage;
}

bool WarningView::glint(Vec3 marker,Vec3 aircraft,Vec3 eye,bool linked,bool alive,bool protectedStart,bool enhanced)const{
    if(!linked||!alive||protectedStart)return false;
    if(!enhanced)return true;
    const auto a=aircraft-marker,b=eye-marker;
    const double length=std::sqrt(a.length2()*b.length2());
    const double angle=length==0?pi*.5:std::acos(clamp(dot(a,b)/length,-1.,1.));
    return angle<=laserAngle*rad;
}

WarningView::Vapour WarningView::trail(const Shot& shot,bool enhanced,const WarningView* view){
    // trail-styles.js:104-109, flight-fx.js:6-21 and vapour.js:5,59-70.
    if(trailFor(shot.weapon)==Trail::Fire)return {0.,0.};
    const bool smoke=trailFor(shot.weapon)==Trail::Smoke;
    if(enhanced&&view&&shot.owner==Unit::Jet){
        if(shot.type==8||(!shot.enemy&&shot.weapon==Weapon::JetRadar))return {view->lifetime[0],1.55};
        if(shot.type==9||(!shot.enemy&&(shot.weapon==Weapon::AirMissile||shot.weapon==Weapon::JetAir)))
            return {view->lifetime[1],1.};
        if(!shot.enemy&&shot.weapon==Weapon::Rocket70)return {view->lifetime[2],1.};
    }
    if(shot.enemy)switch(shot.type){
        case 1:return {.48*.74,.77}; // drift
        case 2:return {.48*.46,.62}; // rush
        case 3:return {.48,.98};     // pair
        case 4:return {.48*.67,.92}; // loft
        case 6:return {.48*.35,.46}; // drop
        case 9:return {.48*.76,.8};  // chase
        default:break;
    }
    return {.48,smoke?1.55:1.};
}

std::vector<WarningView::Slot> WarningView::bundles(const Layout& view,const std::vector<Alert>& cues){
    if(view.slots.size()<=3)return view.slots;
    auto wrap=[](double a){return std::atan2(std::sin(a),std::cos(a));};
    auto order=view.slots;
    std::stable_sort(order.begin(),order.end(),[&](const Slot& a,const Slot& b){
        return cues[a.index].stage>cues[b.index].stage;
    });
    std::vector<Slot> out;out.reserve(order.size());
    for(auto s:order){
        const auto phase=cues[s.index].stage;
        // Bound the cluster by the first, most urgent bearing. A long arc of
        // sources around the player must not collapse into one false direction.
        auto match=out.end();
        double delta=.43;
        for(auto it=out.begin();it!=out.end();++it){
            if(cues[it->index].stage!=phase)continue;
            double diff=std::abs(wrap(s.bearing-it->angle));
            if(diff<delta){delta=diff;match=it;}
        }
        if(match==out.end()){s.angle=s.bearing;out.push_back(s);}
        else{
            match->bearing=wrap(match->bearing+wrap(s.bearing-match->bearing)/++match->count);
            match->half=std::max(match->half,std::min(.52,s.half+.45*delta));
        }
    }
    for(size_t n=0;n<out.size();++n){
        auto& s=out[n];
        s.angle=s.bearing;
        // Preserve azimuth. Stack two different states on concentric arcs.
        double outer=0.;
        for(size_t j=0;j<n;++j)
            if(std::abs(wrap(out[j].angle-s.angle))<.26)
                outer=std::max(outer,out[j].radius+std::max(2.9*s.size,view.slots.front().radius*.127));
        s.radius=std::max(s.radius,outer);
    }
    return out;
}

WarningView::Layout WarningView::layout(const std::vector<Alert>& cues,AlertListener listener,Vec3 pos,
                                         double w,double h,bool enhanced,bool armed,bool showTypes,double elapsed)const{
    Layout out;
    if(cues.empty()||w<=0||h<=0)return out;
    const bool compact=w<990||h<610; // hud.js, desktop
    out.compact=compact;
    const auto wrap=[](double a){return std::atan2(std::sin(a),std::cos(a));};
    const double r=wide?std::min(h*.29,w*.35):std::min({compact?86.:117.,h*.157,w*.245});
    const double size=clamp(h*.0128,6.5,13.);
    const double gap=std::min(.32,2.8*size/r);
    const std::array<std::uint32_t,4> legacy={0xffdb57,0xffe271,0xe63340,0xf02636};
    for(size_t i=0;i<cues.size();++i){
        const auto& c=cues[i];
        if(c.stage==AlertStage::None)continue;
        const bool laser=c.stage==AlertStage::Laser,pending=c.stage==AlertStage::Pending,live=c.stage==AlertStage::Incoming;
        const double a=wrap(listener.bearing(c.pos-pos)-pi*.5);
        if(wide){
            if(!live&&c.member&&std::any_of(out.slots.begin(),out.slots.end(),[&](const Slot& item){
                const auto& other=cues[item.index];
                return other.stage!=AlertStage::Incoming&&other.source==c.source&&other.wave==c.wave;
            }))continue;
            const auto nearSlot=std::find_if(out.slots.begin(),out.slots.end(),
                [&](const Slot& s){return std::abs(wrap(s.bearing-a))<gap;});
            if(laser&&nearSlot!=out.slots.end()&&cues[nearSlot->index].stage==AlertStage::Laser)continue;
            double angle=a;
            if(nearSlot!=out.slots.end()){
                const double delta=wrap(a-nearSlot->bearing);
                const int side=delta<0?-1:1;
                if(out.slots.size()==1){
                    const double mid=nearSlot->bearing+delta*.5;
                    nearSlot->angle=mid-side*gap*.5;
                    angle=mid+side*gap*.5;
                }else{
                    const int capacity=int(std::floor(2*pi/gap));
                    for(int n=1;n<=capacity;++n){
                        angle=a+(n%2?side:-side)*std::ceil(n*.5)*gap;
                        if(std::all_of(out.slots.begin(),out.slots.end(),
                           [&](const Slot& s){return std::abs(wrap(s.angle-angle))>gap*.86;}))break;
                    }
                }
            }
            const auto color=enhanced?inks[live?2:c.stage==AlertStage::Locked?1:0]:legacy[size_t(c.stage)-1];
            out.slots.push_back({i,angle,a,r,size,pending?.36+.085*c.progress:.41,color});
        }else{
            // alert-hud.js:73-110. Do not move an inner icon's bearing to make room.
            if(laser&&std::any_of(out.slots.begin(),out.slots.end(),[&](const Slot& s){
                return cues[s.index].stage==AlertStage::Laser&&std::cos(s.angle-a)>std::cos(.35);
            }))continue;
            const double half=laser?.31:pending?.20+.32*c.progress:.55;
            const double spacing=compact?11.:14.;
            double radius=laser?r-spacing:r;
            if(!laser)while(std::any_of(out.slots.begin(),out.slots.end(),[&](const Slot& s){
                return s.radius==radius&&std::cos(s.angle-a)>std::cos(s.half+half+.09);
            }))radius+=spacing;
            out.slots.push_back({i,a,a,radius,laser?5.:live?8.:6.,half,laser||pending?0xffdb51u:0xff4248u});
        }
    }
    if(wide){
        const double k=clamp(std::min(w/2560.,h/1440.),.4,1.15);
        out.height=std::round(enhanced?k*bgBottom:clamp(h*.027,20.,29.));
        out.width=std::round(enhanced?std::min(w-20.,plateRight*k):out.height*5.1);
        out.left=std::round((w-out.width)*.5);
        const double bottom=h-(listener.rear?80.:armed?(compact?76.:elapsed<12?135.:90.):45.);
        const double anchor=h+(rootTop+plateTop-plateBottom*.5)*k;
        double center=std::min(std::floor(enhanced&&!compact?anchor:h*.80),bottom-out.height*.5);
        if(center<h*.62)center=std::max(53.,h*.23);
        out.top=std::round(center-out.height*.5);
        out.iconX=out.left+(enhanced?(iconLeft+iconRight*.5)*k:out.height*.5);
        out.iconSize=enhanced?iconBottom*k*.285:out.height*.295;
    }else{
        const bool lower=!listener.rear&&!compact&&!showTypes&&h>=690;
        out.top=lower?std::min(std::round(h*.79),h-(armed?181.:124.)):listener.rear?(compact?58.:80.):compact?16.:78.;
        const auto count=std::count_if(cues.begin(),cues.end(),[](const Alert& a){return a.stage==AlertStage::Incoming;});
        out.height=compact?30.:36.;
        out.width=(compact?148.:178.)+(count>1?32.:0.);
        out.left=std::round(w*.5)-out.width*.5;
        out.iconX=out.left+out.height*.5;
        out.iconSize=compact?8.:10.;
    }
    return out;
}
}
