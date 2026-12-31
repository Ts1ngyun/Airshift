// Primary syllabus for the F-45A, scout, attack and transport aircraft.
// Each lesson has three measured transitions. Holding a timer never
// substitutes for completing the action on the simulated airframe.
namespace basics {
using namespace school;
double lift(const RangeSession& g,double up){
    return clamp(.09+.019*(g.courseStep.height+up-g.jet.pos.z)-.102*g.jet.vel.z,.004,1.);
}
bool fly(const RangeSession& g,Command& c){
    const auto& s=g.courseStep;
    const auto& j=g.jet;
    const bool wing=g.opt.aircraft==0,heavy=g.opt.aircraft==2,tilt=g.opt.aircraft==3;
    const double t=g.ord.time-s.since;
    const int p=s.phase;
    auto& f=c.flight;
    const double trim=clamp((s.height-j.pos.z)*.005-j.vel.z*.004,-.28,.28);
    if(!wing)f.throttle=lift(g,0.);
    switch(g.opt.lesson){
        case 0:
            if(wing){
                f.throttle=p==0?1.:p==1?-.85:.81;
                f.boost=!p&&t<4.2;
                steer(f,j,0.,p==0&&t>1.1?.16:trim,0.);
            }else{
                f.throttle=p==0?.72:p==1?-.42:lift(g,0.);
                if(p==2&&j.pos.z>s.height+4.&&j.vel.z>-3.)f.throttle=-.27;
            }
            break;
        case 1:{
            const double target=wing?.63:tilt?.32:.42;
            steer(f,j,p==0?target:p==1?-target:0.,wing?trim:0.,0.);
            if(p==2&&!wing&&t>.78)f.brake=true;
            break;
        }
        case 2:{
            // Small bank across the seat change. Look is a held rear view
            // on the two rotorcraft and a real head turn on Jet/transport.
            steer(f,j,!p?.28:0.,wing?trim:0.,0.);
            if(!p)f.view=t>1.8&&!j.pilot;
            if(p==1){
                f.look=t>.8;
                if(f.look&&(wing||tilt))
                    f.dx=(t<1.9?-1.:1.)*2.85/clamp(j.cfg.sensitivity,.45,2.);
            }
            if(p==2&&t>1.85&&j.pilot)f.view=true;
            break;
        }
        case 3:
            if(wing||tilt){
                if(!p){
                    f.mode=t>1.25&&j.mode==(wing?JetMode::Cruise:JetMode::Hover)&&j.cool<=0.;
                    if(wing&&j.vertical)f.brake=true;
                }else if(p==1){
                    f.brake=wing;f.throttle=wing?0.:.71;
                    if(tilt)steer(f,j,0.,trim,0.);
                    f.mode=t>3.42&&j.cool<=0.&&j.mode==(wing?JetMode::Hover:JetMode::Cruise);
                    if(f.mode)f.brake=false;
                }else{
                    f.throttle=wing?.9:0.;f.brake=tilt;
                    steer(f,j,0.,wing?trim:0.,0.);
                }
            }else{
                steer(f,j,0.,!p?-.34:0.,!p?.73:0.);
                f.brake=p==1;
                if(p==2)f.throttle=lift(g,0.);
            }
            break;
        case 4:{
            if(p<2)return false; // shared range finder and live mark command
            if(tilt){
                if(j.cfg.zoomTap)f.zoom=j.zoom>.95&&!g.last.flight.zoom;
                if(t>2.08&&j.pilot)f.view=true;
            }else if(wing){
                f.throttle=1.;f.boost=t>1.&&t<3.1;
                const bool climb=j.pos.z<s.height+21.&&s.crest<21.;
                steer(f,j,t<2.8?.58:0.,climb?.36:.0,t<2.8?.53:0.);
            }else{
                f.brake=true;f.throttle=0.;
            }
            break;
        }
        case 5:
            if(p==1)c.flare=!g.ord.alerts.empty()&&g.ord.alerts.front().stage==AlertStage::Incoming&&t>.49;
            if(p==2){
                const bool turn=t<2.75;
                steer(f,j,turn?(wing?.78:.38):0.,wing?trim:0.,turn?.68:0.);
                if(!wing&&!turn)f.brake=true;
                if(wing){f.throttle=1.;f.boost=turn;}
            }
            break;
        case 6:
            if(p<2)return false; // visible approach, no scripted target teleport
            f.look=t>.42&&t<2.38;
            if((wing||tilt)&&j.pilot&&f.look)f.dx=2.;
            if(!wing)f.brake=true;
            else steer(f,j,0.,trim,0.);
            break;
        case 7:
            if(wing){
                f.throttle=1.;
                f.boost=(!p&&t<3.65);
                if(!p&&t<=3.28)break;
                if(s.pitchArc<2.*pi-.17)f.pitch=1.;
                else steer(f,j,0.,0.,0.);
            }else{
                if(p==0)steer(f,j,0.,t<1.65?-.34:0.,t>1.55?.75:0.);
                if(p==1)steer(f,j,0.,0.,-.7);
                if(p==2)f.brake=true;
            }
            break;
        case 8:{
            if(wing){
                f.throttle=.87;
                const double sign=p==0?1.:p==1?-1.:0.;
                steer(f,j,sign*.96,trim,sign*.77);
                f.pitch=axis(f.pitch+.48*std::sin(bank(j.rot))*f.yaw);
            }else if(p<2){
                const bool scout=!heavy&&!tilt;
                steer(f,j,tilt?.41:heavy?.47:.52,scout?-.28:-.12,p?(scout?-.42:-.68):.0);
            }else{f.brake=true;f.throttle=0.;}
            break;
        }
        default:return false;
    }
    return true;
}
void measure(RangeSession& g,int& tag,double dy){
    auto& s=g.courseStep;
    const auto& j=g.jet;
    const auto& f=g.last.flight;
    const double b=bank(j.rot),e=pitch(j.rot),h=j.pos.z-s.height;
    const double v=turnSpeed(j);
    const bool level=std::abs(b)<.17&&std::abs(e)<.21&&std::abs(j.rollRate)<.27;
    const bool wing=g.opt.aircraft==0,tilt=g.opt.aircraft==3;
    const int p=s.phase;
    const auto next=[&](){phase(g,p+1);};
    const auto dwell=[&](bool inside,double seconds){return hold(s,inside,seconds);};
    const auto turn=[&](int hand){
        if(!j.returning&&std::abs(dy)<.052&&std::abs(e)<1.12)
            s.sweep=std::max(0.,s.sweep+dy*hand);
    };
    switch(g.opt.lesson){
        case 0:{
            const double speed=j.vel.length();
            if(!p){
                s.peakSpeed=std::max(s.peakSpeed,speed);
                const bool power=f.throttle>.12||j.boost;
                if(dwell(power&&(wing?speed>s.startSpeed+6.:h>12.&&j.vel.z>2.),wing?2.85:1.48))next();
            }else if(p==1){
                s.crest=std::max(s.crest,h);
                if(dwell(f.throttle<-.05&&(wing?speed<s.peakSpeed-15.:j.vel.z<-.75),wing?1.65:1.13))next();
            }else if(dwell(level&&(wing?speed>=s.startSpeed*.97&&std::abs(j.vel.z)<6.&&std::abs(h)<14.:
                        std::abs(h)<13.&&std::abs(j.vel.z)<2.5),2.28))next();
            break;
        }
        case 1:{
            const double limit=wing?.37:tilt?.17:.22;
            if(!p&&dwell(b>limit&&b<1.33,2.09))next();
            else if(p==1&&dwell(b< -limit&&b> -1.33,2.07))next();
            else if(p==2&&dwell(level&&std::abs(j.yawRate)<.16,2.25))next();
            break;
        }
        case 2:
            if(!p&&j.pilot)next();
            else if(p==1){
                const bool free=wing||tilt;
                if(f.look&&(free?std::hypot(j.lookYaw,j.lookPitch)>.19:j.rear))s.view+=dt;
                if(s.view>2.27)next();
            }else if(p==2&&dwell(!j.pilot&&!j.rear&&!f.look,1.12))next();
            break;
        case 3:
            if(wing||tilt){
                const auto first=wing?JetMode::Hover:JetMode::Cruise,last=wing?JetMode::Cruise:JetMode::Hover;
                if(!p&&j.mode==first)next();
                else if(p==1){
                    const bool stable=wing?v<13.&&std::abs(j.vel.z)<3.:v>17.;
                    if(j.mode==first&&stable)s.control+=dt;
                    if(j.mode==last){if(s.control>=2.25)next();else phase(g,0);}
                }else if(p==2&&dwell(j.mode==last&&level&&(wing?v>44.:v<6.),2.14))next();
            }else{
                if(!p){
                    turn(1);
                    if(s.sweep>2.71&&v>3.)next();
                }else if(p==1&&dwell(f.brake&&j.vel.length()<1.,1.89))next();
                else if(p==2&&dwell(!f.brake&&level&&std::abs(j.vel.z)<2.2&&v<5.,2.20))next();
            }
            break;
        case 4:
            if(!p&&g.ping>0){tag=g.ping;s.target=tag;next();}
            else if(p==1){
                if(g.ping>0&&g.ping!=tag){tag=g.ping;s.target=tag;s.timeOn=0.;}
                if(tilt){
                    if(dwell(j.zoom>.80&&g.ping==tag,3.65))next();
                }else{
                    burstLog(g,tag);
                    if(s.goodHits>0)next();
                }
            }else if(p==2){
                if(tilt){if(dwell(j.zoom<.1&&!j.pilot,1.44))next();}
                else if(wing){if(dwell(!g.last.fire&&level&&s.crest>=19.&&std::abs(angle(headingOf(j.rot)-s.heading))>.38,1.37))next();}
                else if(dwell(!g.last.fire&&level&&v<3.&&std::abs(j.vel.z)<2.2,1.82))next();
                s.crest=std::max(s.crest,h);
            }
            break;
        case 5:{
            const bool incoming=!g.ord.alerts.empty()&&g.ord.alerts.front().stage==AlertStage::Incoming;
            if(!p&&incoming)next();
            else if(p==1&&g.ord.flareLeft>0.&&g.ord.alerts.empty())next();
            else if(p==2){
                if(std::abs(b)>.18)s.crest=std::max(s.crest,std::abs(angle(headingOf(j.rot)-s.heading)));
                if(dwell(level&&s.crest>.31&&g.ord.alerts.empty()&&!j.crashed,1.25))next();
            }
            break;
        }
        case 6:{
            if(!p&&g.ping>0){tag=g.ping;next();}
            else if(p==1){
                if(const auto* target=g.actor(tag);target&&isAirUnit(target->kind)){
                    const auto d=target->pos-j.pos;
                    const auto front=Vec3{std::cos(s.heading),std::sin(s.heading),0.};
                    if(g.ord.time>4.&&dot(d,j.rot.forward())<0.&&dot(d,front)<0.)next();
                }else phase(g,0);
            }else if(p==2){
                if(f.look)s.view+=dt;
                if(dwell(s.view>1.1&&!f.look,.78))next();
            }
            break;
        }
        case 7:
            if(wing){
                if(!j.returning&&std::abs(j.pitchRate)<3.)s.pitchArc=std::max(0.,s.pitchArc+j.pitchRate*dt);
                if(!p&&s.pitchArc>.92*pi&&j.rot.up().z<-.8)next();
                else if(p==1&&s.pitchArc>1.91*pi&&j.rot.up().z>.92)next();
                else if(p==2&&dwell(level&&std::abs(j.pitchRate)<.15&&j.vel.length()>s.startSpeed*.77,2.1))next();
            }else if(p<2){
                turn(!p?1:-1);
                if(s.sweep>=pi){s.sweep=0.;next();}
            }else if(dwell(level&&v<4.&&std::abs(j.yawRate)<.12,1.48))next();
            break;
        case 8:
            if(p<2){
                const int hand=wing&&p==1?-1:1;
                const double side=dot(j.vel,j.rot.right());
                if(wing){
                    if(b*hand>.28)turn(hand);
                    if(s.sweep>=pi*.91){s.sweep=0.;next();}
                }else if(!p){
                    if(dwell(b>.21&&side>3.,.95))next();
                }else{
                    if(b>.17&&side>2.)turn(-1);
                    if(s.sweep>pi*2.)next();
                }
            }else if(dwell(level&&std::abs(j.yawRate)<.13&&(wing||v<4.),1.6))next();
            break;
        default:break;
    }
}
}
