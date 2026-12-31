// Airshift 0.2.12 syllabus. The old grader remains below the tape-version
// gate for recorded flights. This director only emits user input. It cannot
// set the pose, move a target, award a hit or mark an exercise complete.
namespace school {
constexpr double orbitArc=2.*pi;  // Minimum tracked arc in the hover exercise
constexpr double laps=3.;
double turnSpeed(const Jet& j){return std::hypot(j.vel.x,j.vel.y);}
void phase(RangeSession& g,int phase){
    auto& a=g.courseStep;
    a.phase=phase;a.since=g.ord.time;a.timeOn=0.;a.control=0.;
    a.lastYaw=headingOf(g.jet.rot);a.grace=0.;
    g.lessonBits=phase>=3?3:phase>=1?1:0;
}
bool hold(RangeSession::PracticeStep& a,bool inside,double seconds){
    a.timeOn=inside?a.timeOn+dt:0.;
    return a.timeOn>=seconds-1.e-8;
}
void burstLog(RangeSession& g,int id=0){
    auto& s=g.courseStep;
    for(const auto& e:g.ord.events)if(!e.enemy){
        if(e.kind==EventKind::Launch){
            if(g.ord.time-s.lastRound>.37)++s.bursts;
            s.lastRound=g.ord.time;++s.rounds;
        }else if(e.kind==EventKind::Hit&&(!id||e.target==id)){
            if(g.ord.time-s.lastHit>.42)++s.goodHits;
            s.lastHit=g.ord.time;
        }
    }
}
void track(Command& cmd,const RangeSession& g,Vec3 goal,Vec3 velocity,double roll,double yawRate=0.){
    auto& f=cmd.flight;
    const auto& jet=g.jet;
    const auto sight=g.camera();
    const Vec3 start=jet.pos+sight.aimUp*.8;
    const auto& w=g.ord.spec(g.selected());
    const auto shift=sight.aimOrigin-start;
    const auto lateral=shift-sight.aimDir*dot(shift,sight.aimDir);
    const auto solution=[&](Vec3 offset){
        // On a closing pass the target will be much nearer at impact.
        auto rel=offset;
        for(int i=0;i<4;++i){
            const double lead=Ordnance::flightTime(w,std::min(rel.length(),w.range));
            if(!std::isfinite(lead))break;
            rel=offset+velocity*lead;
        }
        rel.z+=Ordnance::dropAt(w,rel.length());
        return rel-lateral*(rel.length()/300.);
    };
    const auto rel=solution(goal-start);
    // Follow the moving sight cue instead of always catching up to the
    // previous cue. The trigger still checks the current ballistic solution.
    const auto follow=g.opt.lesson==14?solution(goal-start+(velocity-jet.vel)*.56):rel;
    const auto err=jet.rot.conj().rotate(follow.unit()-sight.aimDir);
    f.analogYaw=f.analogRoll=f.analogPitch=true;
    f.roll=axis(1.72*angle(roll-bank(jet.rot))-.39*jet.rollRate);
    f.yaw=axis(3.85*err.y-.58*jet.yawRate+yawRate*std::cos(roll));
    f.pitch=axis(3.42*err.z-.64*jet.pitchRate+yawRate*.78*std::sin(roll));
    cmd.fire=rel.length()<w.range&&dot(rel.unit(),sight.aimDir)>std::cos(1.2*rad);
}
}
#include "BasicLessons.inl"
bool RangeSession::flyLesson(Command& cmd)const{
    using namespace school;
    if(opt.lesson<9)return basics::fly(*this,cmd);
    const auto& s=courseStep;
    const int stage=s.phase;
    const double t=ord.time-s.since,height=jet.pos.z-s.height;
    auto& f=cmd.flight;
    const double bank=school::bank(jet.rot);
    const double trim=clamp(-height*.0032-jet.vel.z*.004,-.20,.20);
    switch(opt.lesson){
        case 9:case 10:{
            const double hand=opt.lesson==9?1.:-1.;
            const double yaw=stage==1?hand*.94:0.;
            f.throttle=.86;
            steer(f,jet,stage==2?0.:.53,trim,yaw);
            // Convert the demanded world yaw to a body pitching moment to
            // hold the same sight elevation while banked left or right.
            if(stage==1)f.pitch=axis(f.pitch+.44*std::sin(bank)*f.yaw);
            break;
        }
        case 11:case 12:{
            const double sign=opt.lesson==11?1.:-1.;
            f.throttle=stage==0?-sign*.59:stage==1?.18:sign*.48;
            const double pull=stage==0?.42*sign:stage==1?.022*sign:clamp(-height*.006-jet.vel.z*.005,-.37,.37);
            steer(f,jet,stage==0?.14:stage==1?.79:0.,pull,stage==1?.86:stage==0?.10:0.);
            break;
        }
        case 13:{
            if(stage<2)return false; // use the same throttle cut that makes the target pass
            if(!traffic.targets.empty()){
                const auto& target=traffic.targets[0];
                f.throttle=1.;
                track(cmd,*this,target.pos,target.vel,0.);
                cmd.fire=cmd.fire&&std::fmod(t,1.3)<.35;
            }
            break;
        }
        case 14:{
            if(stage==0)return false;
            if(stage==1&&!traffic.targets.empty()){
                const auto& target=traffic.targets.front();
                track(cmd,*this,target.pos,target.vel,0.);
                cmd.fire=cmd.fire&&t<2.12&&std::fmod(t,1.06)<.42;
            }else if(stage==2){
                f.throttle=1.;f.boost=t>1.25&&t<3.55;
                steer(f,jet,t<2.85?.89:0.,t<2.5?.13:0.,t<2.85?.93:0.);
            }
            break;
        }
        case 15:case 16:{
            if(!stage)return false; // original measured conversion and brake
            const bool orbit=opt.lesson==16;
            const auto rel=s.anchor-jet.pos;
            const double radius=std::max(50.,std::hypot(rel.x,rel.y));
            const Vec3 face{rel.x/radius,rel.y/radius,0.};
            const double lateral=dot(jet.vel,Vec3{-face.y,face.x,0.});
            const double feed=orbit?-lateral/radius:0.;
            const double roll=orbit?(stage==1?.65:.70):0.;
            track(cmd,*this,s.anchor,{},roll,feed*2.35);
            f.throttle=clamp(.10-.021*height-.102*jet.vel.z,.0,1.);
            if(orbit)cmd.fire=false;
            else if(stage==1){
                // Release, brake the forward creep and acquire the same
                // target again. Each burst must arrive through live spread.
                const double part=std::fmod(t,3.82);
                if(part<.73){f.brake=true;f.pitch=f.roll=f.yaw=0.;}
                cmd.fire=cmd.fire&&part>2.47&&part<2.87;
            }else{
                cmd.fire=false;
                if(t<1.45){steer(f,jet,0.,.025,0.);f.throttle=clamp(.28-.06*jet.vel.z,0.,1.);}
                else{f.brake=true;f.throttle=0.;}
            }
            break;
        }
    }
    return true;
}
void RangeSession::measureLesson(){
    using namespace school;
    auto& s=courseStep;
    auto advance=[&](int k){phase(*this,k);};
    auto dwell=[&](bool inside,double t){return hold(s,inside,t);};
    const auto& u=last.flight;
    const double bank=school::bank(jet.rot),pitch=school::pitch(jet.rot);
    const double yaw=headingOf(jet.rot),dy=angle(yaw-s.lastYaw);
    s.lastYaw=yaw;
    const double height=jet.pos.z-s.height;
    const bool level=std::abs(bank)<.15&&std::abs(pitch)<.18&&std::abs(jet.rollRate)<.27;
    if(opt.lesson<9){basics::measure(*this,lessonTag,dy);passed=lessonBits==3;return;}
    if(opt.lesson==9||opt.lesson==10){
        const double rudder=opt.lesson==9?1.:-1.;
        if(!s.phase&&bank>.35&&bank<1.42)advance(1);
        else if(s.phase==1){
            if(u.yaw*rudder>.08||u.dx*rudder>.1)s.grace=.31;
            else s.grace=std::max(0.,s.grace-dt);
            const double step=dy*rudder;
            // Unwrap the measured world heading. Reversing across the
            // same few degrees cannot be farmed for a lap. Ignore poles,
            // the automatic turn at the boundary, and unpowered drift.
            if(!jet.returning&&std::abs(dy)<.05&&std::abs(pitch)<.78){
                if(step<0.||(s.grace>0.&&bank>.17&&bank<1.46))
                    s.sweep=std::max(0.,s.sweep+step);
            }
            if(s.sweep>=laps*2*pi)advance(2);
        }else if(s.phase==2&&dwell(level&&std::abs(jet.yawRate)<.14,1.35))advance(3);
    }else if(opt.lesson==11||opt.lesson==12){
        const double sign=opt.lesson==11?1.:-1.;
        s.crest=std::max(s.crest,sign*height);
        if(!s.phase&&sign*height>=84.&&sign*jet.vel.z>4.)advance(1);
        else if(s.phase==1){
            if(std::abs(dy)<.05&&std::abs(pitch)<.8&&!jet.returning)
                s.sweep=std::max(0.,s.sweep+dy);
            if(s.sweep>1.43&&s.crest>=84.)advance(2);
        }else if(s.phase==2&&dwell(s.crest-sign*height>=58.&&std::abs(height)<21.&&level&&std::abs(jet.vel.z)<10.,1.6))advance(3);
    }else if(opt.lesson==13||opt.lesson==14){
        if(traffic.targets.empty())return;
        const auto& target=traffic.targets.front();
        const Vec3 d=target.pos-jet.pos;
        const double along=dot(d,Vec3{std::cos(s.heading),std::sin(s.heading),0.});
        const auto eye=camera();
        const double alignment=dot(eye.aimDir,(target.pos-eye.aimOrigin).unit());
        if(opt.lesson==13){
            if(!s.phase&&jet.vel.length()<s.startSpeed-3.&&std::abs(angle(yaw-s.heading))>.095&&along<0.)advance(1);
            else if(s.phase==1&&along>24.&&u.yaw<-.08)advance(2);
            else if(s.phase==2){
                burstLog(*this,target.id);
                if(dwell(along>0.&&alignment>.987&&visible(target,eye),1.5)&&s.bursts>=2&&s.goodHits)advance(3);
            }
        }else{
            if(!s.phase&&alignment>.98&&along>150.&&d.length()<=ord.spec(selected()).range)advance(1);
            else if(s.phase==1){
                if(alignment>.985&&along>100.)burstLog(*this,target.id);
                if(s.bursts>=2&&d.length()<525.)advance(2);
            }else if(s.phase==2&&dwell(along<0.&&std::abs(angle(yaw-s.heading))>.59&&
                std::abs(jet.pos.y-s.entry.y)>70.&&d.length()>450.&&level,1.2))advance(3);
        }
    }else{
        const auto relative=jet.pos-s.anchor;
        const double bearing=std::atan2(relative.y,relative.x);
        if(!s.phase){
            if(jet.mode==JetMode::Hover&&turnSpeed(jet)<14.){advance(1);s.lastAngle=bearing;}
            return;
        }
        if(jet.mode!=JetMode::Hover){
            advance(0);s.travel=0.;s.bursts=s.goodHits=0;return;
        }
        if(opt.lesson==15){
            if(s.phase==1){
                burstLog(*this,s.target);
                if(s.goodHits>=3&&s.bursts>=3)advance(2);
            }else if(dwell(level&&!last.fire&&jet.vel.z>-3.&&turnSpeed(jet)<7.,1.12))advance(3);
        }else{
            const auto eye=camera();const double side=dot(jet.vel,jet.rot.right());
            const double sight=dot(eye.aimDir,(s.anchor-eye.aimOrigin).unit());
            if(s.phase==1&&std::abs(side)>7.&&std::abs(bank)>.16){
                advance(2);s.left=side<0.;
            }else if(s.phase==2&&sight>std::cos(14.*rad)&&std::abs(side)>4.&&std::abs(height)<100.&&
                     actor(s.target)&&visible(*actor(s.target),eye)){
                s.travel=std::max(0.,s.travel+angle(bearing-s.lastAngle)*(s.left?1.:-1.));
                if(s.travel>=orbitArc)advance(3);
            }
            s.lastAngle=bearing;
        }
    }
    passed=lessonBits==3;
}
#include "CoachText.inl"
