// Fixed-wing lessons. The demonstration can only emit ordinary commands.
// The evaluator observes the resulting trajectory and impact log, never
// auto-completes on a timeout, and is identical during manual practice.
namespace school {
double bank(Quat q){return std::atan2(-q.right().z,q.up().z);}
double pitch(Quat q){return std::asin(clamp(q.forward().z,-1.,1.));}
double axis(double x){return clamp(x,-1.,1.);}
void steer(JetInput& f,const Jet& j,double roll,double elevation,double rudder){
    const double a=bank(j.rot);
    f.roll=axis(1.6*angle(roll-a)-.38*j.rollRate);
    f.yaw=axis(rudder-.4*j.yawRate);
    const double dy=elevation-pitch(j.rot);
    f.pitch=axis(2.5*dy-.62*j.pitchRate+.43*std::sin(a)*f.yaw);
    // A controller at full travel and a held keyboard key share the same limits.
    f.analogYaw=f.analogPitch=f.analogRoll=true;
}
}
void RangeSession::combatLesson(Command& c)const{
    using namespace school;
    auto& f=c.flight;
    const auto& s=courseStep;
    const int phase=s.phase;
    const double since=ord.time-s.since;
    const double turn=angle(headingOf(jet.rot)-s.heading);
    const double distance=jet.pos.z-s.height;
    const auto sight=camera();
    const auto shot=[&](Vec3 point,Vec3 velocity,double roll){
        const auto muzzle=jet.pos+sight.aimUp*.8;
        const auto& row=ord.spec(selected());
        const auto d=point-muzzle;
        const double time=Ordnance::flightTime(row,std::min(d.length(),row.range));
        auto aim=d+velocity*time;
        aim.z+=Ordnance::dropAt(row,aim.length());
        const auto offset=sight.aimOrigin-muzzle;
        aim-=(offset-sight.aimDir*dot(offset,sight.aimDir))*(aim.length()/300.);
        const auto error=jet.rot.conj().rotate(aim.unit()-sight.aimDir);
        f.roll=axis(1.72*angle(roll-school::bank(jet.rot))-.39*jet.rollRate);
        f.yaw=axis(3.85*error.y-.58*jet.yawRate);
        f.pitch=axis(3.42*error.z-.64*jet.pitchRate);
        f.analogYaw=f.analogRoll=f.analogPitch=true;
        c.fire=aim.length()<row.range&&dot(aim.unit(),sight.aimDir)>std::cos(1.2*rad);
    };
    switch(opt.lesson){
        case 9:case 10:{
            const bool regular=opt.lesson==9;
            const double turnInput=regular?.79:-.85;
            if(phase==0)steer(f,jet,.58,0.,0.);
            else if(phase==1)steer(f,jet,.58,regular?.09:0.,turnInput);
            else steer(f,jet,0.,0.,0.);
            break;
        }
        case 11:case 12:{
            const double sign=opt.lesson==11?1.:-1.;
            f.throttle=phase==0?-sign*.59:phase==1?-.12:sign*.48;
            const double pull=phase==0?.35*sign:phase==1?.025*sign:clamp(-distance*.006-jet.vel.z*.005,-.37,.37);
            const double roll=phase==0?.16:phase==1?.82:turn<.95?.4:0.;
            steer(f,jet,roll,pull,phase==1?.92:phase==0?.16:turn<.95?.45:0.);
            break;
        }
        case 13:{
            f.throttle=phase==0?-1.:phase==1?-.4:.65;
            if(phase==0)steer(f,jet,.5,0.,turn<.27?.58:0.);
            else if(phase==1)steer(f,jet,-.43,.025,-.6);
            else if(!traffic.targets.empty())shot(traffic.targets[0].pos,traffic.targets[0].vel,0.);
            break;
        }
        case 14:{
            if(phase<2&&!traffic.targets.empty()){
                shot(traffic.targets[0].pos,traffic.targets[0].vel,0.);
                if(phase==0)c.fire=false;
            }else steer(f,jet,.78,.06,.9);
            break;
        }
        case 15:case 16:{
            if(phase==0){
                f.mode=jet.mode==JetMode::Cruise&&jet.cool<=0.;
                f.brake=jet.vertical;
                return;
            }
            const bool orbit=opt.lesson==16;
            const double roll=orbit?(phase==1?.48:.29):0.;
            shot(s.anchor,{},roll);
            const double lift=clamp(.14+.024*(s.height-jet.pos.z)-.102*jet.vel.z,.0,1.);
            f.throttle=lift;
            if(orbit){
                c.fire=false;
                // A short opposite-pedal correction keeps the nose on the
                // ground reference as the helicopter-like side force builds.
                const double lateral=dot(jet.vel,jet.rot.right());
                const double r=std::max(95.,(s.anchor-jet.pos).length());
                f.yaw=axis(f.yaw-lateral/r);
            }else if(phase>=2){
                c.fire=false;steer(f,jet,0.,.035,0.);
                f.throttle=clamp(.33-.065*jet.vel.z,0.,1.);
            }else if(since<.4)c.fire=false;
            break;
        }
    }
}
void RangeSession::gradeCombat(){
    auto& s=courseStep;const auto& u=last.flight;
    const auto phase=[&](int k){s.phase=k;s.since=ord.time;s.timeOn=0.;lessonBits=k>=3?3:k>=1?1:0;};
    const auto dwell=[&](bool inside,double seconds){s.timeOn=inside?s.timeOn+dt:0.;return s.timeOn>=seconds;};
    const double bank=school::bank(jet.rot),pitch=school::pitch(jet.rot);
    const double turn=angle(headingOf(jet.rot)-s.heading);
    const double height=jet.pos.z-s.height;
    const auto eye=camera();
    switch(opt.lesson){
        case 9:case 10:{
            const double rudder=opt.lesson==9?1.:-1.;
            if(s.phase==0&&bank>.35&&bank<1.45)phase(1);
            else if(s.phase==1&&dwell(bank>.20&&u.yaw*rudder>.08&&turn*rudder>.15,.12))phase(2);
            else if(s.phase==2&&dwell(std::abs(bank)<.14&&std::abs(jet.rollRate)<.26&&std::abs(pitch)<.35,.24))phase(3);
            break;
        }
        case 11:case 12:{
            const double sign=opt.lesson==11?1.:-1.;
            s.crest=std::max(s.crest,sign*height);
            if(!s.phase&&sign*height>=50.&&sign*jet.vel.z>4.)phase(1);
            else if(s.phase==1&&std::abs(turn)>.67&&s.crest>=50.)phase(2);
            else if(s.phase==2&&s.crest-sign*height>=36.&&std::abs(height)<26.&&std::abs(turn)>.61&&
                    std::abs(bank)<.43&&std::abs(pitch)<.27)phase(3);
            break;
        }
        case 13:case 14:{
            if(traffic.targets.empty())break;
            const auto& t=traffic.targets.front();
            const auto delta=t.pos-jet.pos;
            const double along=dot(delta,Vec3{std::cos(s.heading),std::sin(s.heading),0.});
            const double alignment=dot(eye.aimDir,(t.pos-eye.aimOrigin).unit());
            if(opt.lesson==13){
                if(!s.phase&&jet.vel.length()<s.startSpeed-3.&&std::abs(turn)>.095&&along<0.)phase(1);
                else if(s.phase==1&&along>24.&&u.yaw<-.08)phase(2);
                else if(s.phase==2&&dwell(along>0.&&alignment>.99&&visible(t,eye),.25))phase(3);
            }else{
                if(!s.phase&&alignment>.98&&along>150.&&delta.length()<=ord.spec(selected()).range)phase(1);
                if(s.phase==1){
                    for(const auto& event:ord.events)if(!event.enemy&&event.kind==EventKind::Launch&&
                           alignment>.995&&along>100.)s.hasFired=true;
                    if(s.hasFired&&delta.length()<510.)phase(2);
                }else if(s.phase==2&&along<0.&&std::abs(turn)>.25&&std::abs(jet.pos.y-s.entry.y)>14.)phase(3);
            }
            break;
        }
        case 15:case 16:{
            const double flat=std::hypot(jet.vel.x,jet.vel.y);
            const Vec3 at=jet.pos-s.anchor;
            const double bearing=std::atan2(at.y,at.x);
            if(!s.phase){
                if(jet.mode==JetMode::Hover&&flat<14.){phase(1);s.lastAngle=bearing;}
                break;
            }
            if(jet.mode!=JetMode::Hover){phase(0);s.travel=0.;break;}
            if(opt.lesson==15){
                if(s.phase==1){
                    for(const auto& event:ord.events)if(!event.enemy&&event.kind==EventKind::Hit&&event.target==s.target)phase(2);
                }else if(s.phase==2&&dwell(pitch>-.12&&std::abs(bank)<.18&&jet.vel.z>-3.,.16))phase(3);
            }else{
                const double side=dot(jet.vel,jet.rot.right());
                const double aim=dot(eye.aimDir,(s.anchor-eye.aimOrigin).unit());
                if(s.phase==1&&std::abs(side)>6.&&std::abs(bank)>.12){phase(2);s.left=side<0.;}
                if(s.phase==2&&aim>std::cos(14.*rad)&&std::abs(side)>4.&&std::abs(height)<100.&&
                   actor(s.target)&&visible(*actor(s.target),eye)){
                    s.travel+=angle(bearing-s.lastAngle)*(s.left?1.:-1.);
                    if(s.travel>20.*rad)phase(3);
                }
                s.lastAngle=bearing;
            }
            break;
        }
    }
    passed=lessonBits==3;
}
std::string RangeSession::progress()const{
    if(passed)return "完成";
    if(coached()){
        const auto& s=courseStep;
        if((opt.lesson==9||opt.lesson==10)&&s.phase==1&&s.sweep>.03)
            return "第 "+std::to_string(std::min(3,1+int(s.sweep/(pi*2))))+" 圈 / 共 3 圈";
        if(opt.lesson==16&&s.phase==2)return std::to_string(int(clamp(s.travel/rad,0.,360.)))+"° / 360°";
        return std::to_string(s.phase+1)+" / 3";
    }
    if(opt.lesson<9)return lessonBits?"2 / 2":"1 / 2";
    return std::to_string(courseStep.phase+1)+" / 3";
}
std::string RangeSession::combatHint(const Pilot& pilot)const{
    using A=Act;
    const auto key=[&](A a){return " ["+pilot.lessonKey(a,true)+"] ";};
    const int p=courseStep.phase;
    switch(opt.lesson){
        case 9:case 10:
            if(!p)return key(A::RollR)+"压右坡度到 25° 左右，提前松滚转。";
            if(p==1)return opt.lesson==9?key(A::Right)+"顺着右坡度给正舵，轻带"+key(A::Up)+"稳高度。":
                 key(A::Left)+"反向给舵，保持右坡度，把机头向左收。";
            return key(A::RollL)+"反打，快平时松开，别靠自动回正。";
        case 11:case 12:
            if(!p)return opt.lesson==11?key(A::Up)+"拉起、收油上切，升高 50 m 后再转。":
                key(A::Down)+"压头下切，掉高 50 m，留意速度和地面。";
            if(p==1)return key(A::RollR)+"压坡度，给"+key(A::Right)+"转进弯内 40°。";
            return (opt.lesson==11?key(A::Down)+"下切":key(A::Up)+"拉回")+"，回到入场高度附近，反滚收平。";
        case 13:
            if(!p)return key(A::Less)+"收油，配合"+key(A::RollR)+"向右让位，等尾机冲前。";
            if(p==1)return key(A::Left)+"反向收头，观察对手从尾后越过机翼。";
            return key(A::More)+"跟上，压住对飞机尾，准星保持 0.25 秒。";
        case 14:
            if(!p)return "对手迎头进场。机头对准对方，进入主炮射程再开火。";
            if(p==1)return key(A::Shoot)+"短点射，接近 500 m 就准备错开。";
            return key(A::RollR)+"配合"+key(A::Right)+"向右错开，从侧面交会。";
        case 15:case 16:
            if(!p)return key(A::Mode)+"转入悬停，按住"+key(A::Power)+"收住前速，再松开。";
            if(opt.lesson==15)return p==1?key(A::Down)+"压头，把准星压到靶上，用"+key(A::Shoot)+"短点射。":
                 key(A::Up)+"抬回水平，补"+key(A::More)+"稳住高度。";
            if(p==1)return key(A::RollR)+"压右坡度，补"+key(A::More)+"建立侧向速度。";
            return (courseStep.left?key(A::Right):key(A::Left))+"反舵盯靶，横移绕靶 20°    "+
                std::to_string(int(clamp(courseStep.travel/rad,0.,20.)))+"°";
        default:return {};
    }
}
