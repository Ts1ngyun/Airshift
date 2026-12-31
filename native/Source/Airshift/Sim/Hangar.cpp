#include "Hangar.h"
#include <algorithm>

namespace air::hangar {
int preset(const Options& o) {
    for(int i=0;i<presetTotal;++i) {
        const auto& p=presets[i];
        if(o.threats==p.mask&&o.gunsAA==p.aa&&o.gunsRoad==p.road)return i;
    }
    return -1;
}
void apply(Options& o,int group) {
    if(group<0||group>=presetTotal)return;
    const auto& p=presets[group];
    o.threats=p.mask;o.gunsAA=p.aa;o.gunsRoad=p.road;
}
void firstFlight(Options& o){
    // New profiles only. Never convert saved flight rules or recorded tapes.
    o.setAircraft(0);
    o.course=2;o.skillMap=-1;o.fittedGuidance=true;o.enemyFire=true;o.showTypes=false;
    // A fixed short-normal lens for long pitch/turn drills. The same view
    // angle is used by every seat, without speed or attitude compensation.
    for(auto& frame:o.craft)frame.fov=55.;
    // Match the neutral roll in slot 01. The recording fit remains slot 02.
    o.craft[1].scoutKeyRoll=100;
    apply(o,1);o.normalize();
}
void open(Options& o) {
    o.normalize();
    if(o.course==0)apply(o,0);
    o.course=std::max(o.course,2);
}
void change(Options& o,Pick fieldId,int value) {
    const int a=std::clamp(o.aircraft,0,3);
    switch(fieldId){
        case Pick::Aircraft:if(Training::wing(o.course,value)&&o.course!=Training::defence)o.setAircraft(value);break;
        case Pick::Course:o.course=std::clamp(value,2,Training::defence);break;
        case Pick::Tier:o.challengeTier=std::clamp(value,0,2);break;
        case Pick::Preset:apply(o,value);if(value>0&&value<presetTotal)o.enemyFire=true;break;
        case Pick::Main:o.primary[a]=value;break;
        case Pick::Alt:o.secondary[a]=value;break;
        case Pick::Opponent:o.opponent=value;break;
        case Pick::RivalStore:o.rivalStore=value;break;
        case Pick::Style:o.rivalStyle=value;break;
        case Pick::Fire:o.enemyFire=!o.enemyFire;break;
        case Pick::Lesson:o.lesson=value;break;
        case Pick::Level:o.difficulty=value;break;
        case Pick::Time:o.duration=value;break;
        case Pick::StingerTime:o.stingerFree=value!=0;break;
        case Pick::Target:(o.course==Training::delivery?o.training.airdrop:o.training.target)=value;break;
        case Pick::Speed:o.training.speed=value;break;
        case Pick::Moving:o.training.moving=value!=0;break;
        case Pick::ReturnFire:o.training.returnFire=value!=0;break;
        case Pick::Accuracy:o.training.accuracy=value;break;
        case Pick::SwarmMap:
            if(o.course==5)o.spaceSwarm=value==2;
            break;
        case Pick::DropMap:
            if(o.course==Training::delivery)o.training.iceland=value==1;
            break;
        case Pick::MapDetail:o.highMaps=value!=0;break;
        case Pick::Location:o.training.location=value;break;
        case Pick::Manual:o.training.manual=value!=0;break;
        case Pick::MainAA:o.training.gun=value;break;
        case Pick::AltAA:o.training.missile=value;break;
        case Pick::PlayerHealth:
            if(Training::adjustable(o.course))o.training.rules(o.course).hp=value;
            break;
        case Pick::Respawn:
            if(Training::adjustable(o.course))o.training.rules(o.course).delay=value;
            break;
        case Pick::AAHealth:o.training.aaHealth=value;break;
        case Pick::HeavyHealth:o.training.heavyHealth=value;break;
        case Pick::LeadMode:o.training.chooseSight(value);break;
        case Pick::Evasive:o.training.choosePattern(value);break;
        case Pick::Loadout:break;
    }
    o.normalize();
}
const char* title(int craft,int lesson) {
    if(lesson==4&&craft==3)return "标记与侦察";
    if(lesson==7)return craft==0?"Loop 与改平":"转向与脱离";
    if(lesson==8)return craft==0?"切圈与反打":"龙卷与收杆";
    return lessonName(lesson);
}
const char* tip(int craft,int lesson) {
    const bool jet=craft==0;
    switch(lesson) {
        case 0:return jet?"储存空速再收油，减速 54 km/h 后恢复高度和速度。":"上升 12 米后试着收升力，提前制止下沉并稳高。";
        case 1:return "压右坡度后换左坡度，各稳两秒再反打，消除滚转余量。";
        case 2:return jet||craft==3?"带坡度进舱，偏头观察两侧，再回机外核对姿态。":"带坡度进舱，保持尾后观察两秒多再回机外。";
        case 3:return jet?"切悬停要给前冲留距离，刹停后稳住，再切巡航补空速。":
                           craft==3?"短舱放平后加速巡航，等转换冷却后切回悬停刹车。":"压头带前速转过 155°，制动到近乎停稳，再松杆。";
        case 4:return craft==3?"运直没有驾驶员武器，标记后放大观察，再回机外。":
                           jet?"标记后命中同一靶，拉起到入场高度上方 19 米再转离。":"标记后接近射程，命中同一靶，再制动消除漂移。";
        case 5:return "看方向弧等到「导弹来袭」，交热诱后带坡度转离，再稳住。";
        case 6:return "迎头标记并错开航线，交会后回看对手，松开观察键。";
        case 7:return jet?"先加力建立速度，持续拉杆过顶，提前松杆恢复平飞。":"给右舵再给左舵，各转半圈，收杆消除横移。";
        case 8:return jet?"利用坡度缩小转弯半径，先切入再反打，两侧各约 165°。":"先建立向右横速，反舵一整圈，制动后稳住。";
        case 9:return "正舵让机头顺着坡度走，守住右坡度，右舵三整圈再改平。";
        case 10:return "反舵把机头往坡度反向带，守住右坡度，左舵三整圈再改平。";
        case 11:return "快冲前时上切收油，升高 84 米后切约 82°，压头回圈。";
        case 12:return "咬不近时下切补油，降低 84 米后切约 82°，拉回原高。";
        case 13:return "收油错位引对手冲前，反向收准星，跟尾点射两轮并命中。";
        case 14:return "对头要提前留出脱离线，两轮点射，约 500 米错开加力。";
        case 15:return "悬停压头会有前冲，三轮点射命中，轮间收火重新瞄准。";
        case 16:return "右滚横移后给反舵，盯靶一整圈，偏离 14° 暂停计圈。";
        default:return "";
    }
}
std::string keyLine(const Pilot& p,int lesson){
    using A=Act;
    const bool wing=p.opt.aircraft==0;
    const auto list=[&](std::initializer_list<A> actions){
        std::string line;
        for(auto a:actions){if(!line.empty())line+="   ·   ";line+=p.lessonKey(a);}
        return line;
    };
    switch(lesson){
        case 0:return wing?list({A::More,A::Boost,A::Less}):list({A::More,A::Less});
        case 1:return list({A::RollR,A::RollL});
        case 2:return list({A::Seat,A::Look});
        case 3:return wing||p.opt.aircraft==3?list({A::Mode,A::Power}):list({A::Right,A::Power});
        case 4:return list({A::Mark,p.opt.aircraft==3?A::Zoom:A::Shoot});
        case 5:return list({A::Flare,A::RollR});
        case 6:return list({A::Mark,A::Look});
        case 7:return wing?list({A::Boost,A::Up,A::Down}):list({A::Right,A::Left});
        case 8:return wing?list({A::RollR,A::Up,A::RollL,A::Left}):list({A::RollR,A::Down,A::Left,A::Power});
        case 9:return list({A::RollR,A::Right,A::Up});
        case 10:return list({A::RollR,A::Left,A::Down,A::RollL});
        case 11:return list({A::Up,A::RollR,A::Down});
        case 12:return list({A::Down,A::RollR,A::Up});
        case 13:return list({A::Less,A::RollR,A::Left,A::Shoot});
        case 14:return list({A::Shoot,A::RollR,A::Right,A::Boost});
        case 15:return list({A::Mode,A::Power,A::Down,A::Shoot});
        default:return list({A::Mode,A::Power,A::RollR,A::More,A::Left});
    }
}
void Orbit::drag(int px,int py,double unit,double clock,bool begin){
    if(begin){held=true;if(time<0.)time=clock;}
    else if(held){
        const double norm=1./std::max(.01,unit);
        yaw=std::remainder(yaw+.0055*(px-x)*norm,2.*pi);
        height=clamp(height+.043*(py-y)*norm,-8.5,10.5);
    }
    x=px;y=py;
}
void Orbit::zoom(int wheel){scale=clamp(scale-.046*wheel,.84,1.33);}
Camera preview(Camera c,int craft,double aspect,double seconds,const Orbit& rig,bool briefing) {
    c.previewSeconds=seconds;
    if(rig.time>=0.)seconds=rig.time;
    const double distance[]={1.,.91,1.13,1.74};
    const double angle=.91+.185*std::sin(.185*seconds)+rig.yaw;
    const double ratio=std::max(1.,1.67/std::max(.6,aspect));
    const Vec3 orbit{19.5*std::cos(angle),19.5*std::sin(angle),4.6+.9*std::sin(.26*seconds)+rig.height};
    c.pos=c.bodyPos+c.bodyRot.rotate(orbit*(distance[std::clamp(craft,0,3)]*ratio*rig.scale*(briefing?1.183:1.)));
    const Vec3 to=c.bodyPos-c.pos;
    c.rot=Quat::euler(std::atan2(to.y,to.x),std::atan2(to.z,std::hypot(to.x,to.y)),0.);
    c.vfov=42.;c.pilot=c.rear=false;c.offsetX=(briefing?.014:.091)*std::min(aspect,2.4);c.offsetY=.142;
    return c;
}
} // namespace air::hangar
