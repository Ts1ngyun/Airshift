// Live coaching. Key labels come from the active pilot profile, including
// secondary mouse-button bindings. Distances, durations and angles are actual.
namespace school {
std::string whole(double v){return std::to_string(int(std::lround(v)));}
std::string tenths(double v){
    const int value=int(std::lround(std::max(0.,v)*10.));
    return std::to_string(value/10)+"."+std::to_string(value%10);
}
}
std::string RangeSession::lessonReadout()const{
    using namespace school;
    if(!coached())return {};
    const auto& s=courseStep;
    const int stage=s.phase;
    if(passed){
        const auto elapsed="完成用时  "+tenths(s.since)+" s       ";
        if(opt.lesson==9||opt.lesson==10)return elapsed+"有效转向  "+whole(s.sweep/rad)+"°       已改平";
        if(opt.lesson==16)return elapsed+"有效绕靶  "+whole(s.travel/rad)+"°       已完成一整圈";
        if(opt.lesson>=13)return elapsed+"点射  "+std::to_string(s.bursts)+" 轮       命中  "+std::to_string(ord.hits)+" 发";
        if(opt.lesson==11||opt.lesson==12)return elapsed+"最大高度差  "+whole(s.crest)+" m       切入  "+whole(s.sweep/rad)+"°";
        return elapsed+hangar::tip(opt.aircraft,opt.lesson);
    }
    const auto height="高度差  "+whole(jet.pos.z-s.height)+" m";
    const auto speed="空速  "+whole(speedOf(jet))+" km/h";
    const auto side="横速  "+whole(dot(jet.vel,jet.rot.right()))+" m/s";
    const auto tilt="坡度  "+whole(school::bank(jet.rot)/rad)+"°";
    const auto lock="稳定  "+tenths(s.timeOn)+" s";
    const auto n=std::to_string(s.bursts);
    const bool wing=opt.aircraft==0,transport=opt.aircraft==3;
    const std::string split="       ";
    switch(opt.lesson){
        case 0:return (wing?speed:"升降  "+whole(jet.vel.z)+" m/s")+split+height+split+lock;
        case 1:return tilt+split+"稳定  "+tenths(s.timeOn)+" / "+(stage==2?"2.3":"2.1")+" s";
        case 2:return std::string(jet.pilot?"座舱":"机外")+split+"有效观察  "+tenths(s.view)+" s"+split+tilt;
        case 3:if(wing||transport)return std::string(modeName(jet.mode))+split+speed+split+
                  (stage==1?"稳住  "+tenths(std::min(s.control,2.25))+" / 2.3 s":"切换冷却  "+tenths(jet.cool)+" s");
               return "水平速度  "+tenths(turnSpeed(jet))+" m/s"+split+(stage?lock:"右转  "+whole(s.sweep/rad)+"°");
        case 4:if(!stage)return "先确认标记落在可见目标上，注意距离变化。";
               if(stage==1)return transport?"观察  "+tenths(s.timeOn)+" / 3.7 s":"已开火  "+std::to_string(s.rounds)+" 发"+split+"命中  "+std::to_string(s.goodHits)+" 轮";
               return transport?lock:height+split+speed+split+tilt;
        case 5:return (ord.flareLeft>0.?"热诱保护  "+tenths(ord.flareLeft)+" s":
                       ord.flareCool>0.?"热诱冷却  "+tenths(ord.flareCool)+" s":"热诱就绪")+split+
                       "转向  "+whole(s.crest/rad)+"°"+split+tilt;
        case 6:return stage==2?"交会后观察  "+tenths(s.view)+" s":speed+split+
            (traffic.targets.empty()?"等待对手":"相距  "+whole((traffic.targets.front().pos-jet.pos).length())+" m");
        case 7:return wing?"Loop  "+whole(s.pitchArc/rad)+"°"+split+speed+split+height:
                 "转向  "+whole(s.sweep/rad)+"°"+split+side+split+lock;
        case 8:return "已切入  "+whole(s.sweep/rad)+"°"+split+tilt+split+(wing?speed:side);
        case 9:case 10:return tilt+split+height+split+(stage==2?lock:
            "累计  "+whole(std::min(1080.,s.sweep/rad))+"° / 1080°");
        case 11:case 12:return height+split+"切入  "+whole(s.sweep/rad)+"°"+split+(stage==2?lock:speed);
        case 13:case 14:return (traffic.targets.empty()?"等待对手":"相距  "+whole((traffic.targets.front().pos-jet.pos).length())+" m")+
            split+"点射  "+n+" 轮"+split+(opt.lesson==13&&stage==2?"命中  "+std::to_string(s.goodHits)+" 轮":speed);
        case 15:return "点射  "+n+" 轮"+split+"命中  "+std::to_string(s.goodHits)+" / 3 轮"+split+
                         "水平速度  "+whole(turnSpeed(jet))+" m/s";
        case 16:return side+split+height+split+"偏离靶心  "+whole(std::acos(clamp(
                    dot(camera().aimDir,(s.anchor-camera().aimOrigin).unit()),-1.,1.))/rad)+"°";
        default:return {};
    }
}
std::string RangeSession::coachHint(const Pilot& pilot)const{
    using A=Act;
    const auto k=[&](A a){return " ["+pilot.lessonKey(a,true)+"] ";};
    const bool wing=opt.aircraft==0,tilt=opt.aircraft==3;
    const auto& s=courseStep;
    const int p=s.phase;
    const double bank=school::bank(jet.rot);
    const auto skew=angle(headingOf(jet.rot)-s.heading);
    const auto level=[&](){
        if(bank>.16)return k(A::RollL)+"向左反打，接近平翼就松开，别压过头。";
        if(bank<-.16)return k(A::RollR)+"向右反打，接近平翼就松开，别压过头。";
        if(jet.rot.forward().z>.16)return k(A::Down)+"压回水平，轻带油门稳住高度。";
        if(jet.rot.forward().z<-.16)return k(A::Up)+"抬回水平，松开舵量稳住机身。";
        return std::string("收住滚转和俯仰，稳住平飞，留意机身惯性。");
    };
    switch(opt.lesson){
        case 0:
            if(!p)return wing?k(A::More)+"推油门，配合"+k(A::Boost)+"建立空速，注意热量。":
                       k(A::More)+"建立升力，升高 12 米以上再稳住上升率。";
            if(p==1)return wing?k(A::Less)+"收油减速，比峰值慢 54 km/h 后稳住。":
                          k(A::Less)+"抵消上升惯性，开始下降后准备提前补升力。";
            return wing?k(A::More)+"恢复空速，回到入场高度上下 14 米内。":
                  (jet.pos.z>s.height+13.?k(A::Less)+"继续缓降，回到入场高度上下 13 米内。":
                   k(A::More)+"点按稳高，升降率收进 ±2.5 m/s。");
        case 1:
            if(!p)return k(A::RollR)+"向右压坡度，放开滚转后守住约 30°。";
            if(p==1)return k(A::RollL)+"越过平翼转入左坡度，稳住约 30°。";
            return level();
        case 2:
            if(!p)return k(A::Seat)+"进座舱，准备按住"+k(A::Look)+"观察。";
            if(p==1)return !jet.pilot?k(A::Seat)+"回到座舱再继续观察。":wing||tilt?
                    k(A::Look)+"按住并移动鼠标扫视两侧，保持偏头。":k(A::Look)+"按住看后方，确认尾后空域。";
            return last.flight.look?"松开"+k(A::Look)+"，观察视线回到机头。":
                  jet.pilot?k(A::Seat)+"切回机外，核对坡度和机头朝向。":"保持机外观察，核对地平线。";
        case 3:
            if(wing||tilt){
                if(jet.mode==JetMode::Entering||jet.mode==JetMode::Leaving)return "保持高度，观察转换过程，别连按切换键。";
                if(!p)return k(A::Mode)+(wing?"切悬停。留出前冲距离，按"+k(A::Power)+"刹住。":"切巡航，观察短舱变化，保持高度。");
                if(p==1&&s.control<2.25)return wing?k(A::Power)+"制动，把水平速度收进 13 m/s 并稳住。":k(A::More)+"保持向前加速，平稳巡航。";
                if(p==1)return k(A::Mode)+(wing?"恢复巡航，补油门重建空速。":"切回悬停，制动消除惯性。");
                return wing?k(A::More)+"保持平飞，空速稳定在 160 km/h 以上。":k(A::Power)+"制动悬停，把水平速度收进 6 m/s。";
            }
            if(!p)return k(A::Down)+"微压机头建立前速，给"+k(A::Right)+"右转约 155°。";
            if(p==1)return k(A::Power)+"制动，把速度收进 1 m/s，等惯性消退。";
            return "松开"+k(A::Power)+"，点按升力，稳住悬停。";
        case 4:
            if(!p)return "对准靶标按"+k(A::Mark)+"标记，确认车型和距离。";
            if(p==1)return tilt?k(A::Zoom)+"放大已标记的目标，保持观察。":k(A::Shoot)+"点射已标记的目标，用弹着修正。";
            if(tilt)return k(A::Seat)+"退出放大并切回机外，确认周围空域。";
            if(wing&&s.crest<19.)return k(A::Up)+"拉起，至少升到入场高度上方 19 米。";
            if(wing&&std::abs(skew)<.38)return k(A::Right)+"转离射线约 25°，然后反打改平。";
            return wing?level():k(A::Power)+"刹停，松开开火键，检查残余漂移。";
        case 5:
            if(!p){
                if(!ord.alerts.empty()&&ord.alerts.front().stage==AlertStage::Locked)return "红色锁定。继续看方向弧，等到「导弹来袭」。";
                return "看方向弧判断来向，等「导弹来袭」再按"+k(A::Flare)+"。";
            }
            if(p==1)return ord.flareCool>0.?"等待热诱恢复，下一次出现来袭时再交。":k(A::Flare)+"释放热诱，准备错开弹体的飞行方向。";
            if(s.crest<.31)return k(A::RollR)+"压坡度并给"+k(A::Right)+"转离 18° 以上，弹体仍有碰撞。";
            return level();
        case 6:
            if(!p)return "瞄准迎面飞机，按"+k(A::Mark)+"标记，保持横向间距。";
            if(p==1)return wing?k(A::More)+"加速交会，从侧面通过，注意对方的机头。":k(A::Down)+"压头带前速，保持侧向间距等交会。";
            return s.view<1.1?k(A::Look)+"按住观察后方，认清对手的离场方向。":"松开"+k(A::Look)+"，把视线带回机头。";
        case 7:
            if(wing){
                if(!p&&s.pitchArc<.1)return k(A::Boost)+"先建立速度，再持续按"+k(A::Up)+"拉起。";
                if(p<2)return k(A::Up)+(p?"保持拉杆过顶，地平线将回正时提前松杆。":"持续拉起，观察倒扣时的地平线。");
                return jet.vel.length()<s.startSpeed*.77?k(A::More)+"补油门恢复空速。":level();
            }
            if(!p)return k(A::Right)+"带一点前速持续右转半圈。";
            if(p==1)return k(A::Left)+"反舵左转半圈，把机头带回。";
            return k(A::Power)+"制动收杆，消除残余转速和横移。";
        case 8:
            if(wing){
                if(!p)return k(A::RollR)+"先压右坡度，给"+k(A::Up)+"切进弯内约 165°。";
                if(p==1)return k(A::RollL)+"换左坡度，配合"+k(A::Left)+"反切约 165°。";
                return level();
            }
            if(!p)return k(A::RollR)+"压右坡度，微压机头，横速达到 3 m/s 以上。";
            if(p==1)return dot(jet.vel,jet.rot.right())<2.?k(A::RollR)+"补右坡度，稍压机头，先找回横移再转。":
                k(A::Left)+"轻给反舵，保持向右横移，连续转一整圈。";
            return k(A::Power)+"制动收杆，观察惯性，保持悬停。";
        case 9:case 10:{
            const bool same=opt.lesson==9;
            if(!p)return k(A::RollR)+"向右压到约 30°，先建立坡度。";
            if(p==2)return level();
            if(bank<.17)return k(A::RollR)+"补回右坡度，坡度太小不计圈。";
            if(bank>1.46)return k(A::RollL)+"减小坡度，避免滚过头。";
            if(std::abs(school::pitch(jet.rot))>.78)return "俯仰过大。先收回机头，避免翻过垂直方向。";
            if(jet.returning)return "已到场地边缘，回到训练区后继续计圈。";
            if(std::abs(jet.pos.z-s.height)>40.)return (jet.pos.z>s.height?k(A::Down):k(A::Up))+"微调高度，保持右坡度，别丢舵量。";
            if(s.grace<=0.)return k(same?A::Right:A::Left)+"持续给舵，沿原方向完成三圈。";
            return same?k(A::Right)+"保持正舵，轻带"+k(A::Up)+"稳住高度，完成三圈。":
                 k(A::Left)+"保持反舵，轻带"+k(A::Down)+"稳住高度，完成三圈。";
        }
        case 11:case 12:{
            const bool high=opt.lesson==11;
            if(!p)return high?k(A::Up)+"拉起收油，上切升高 84 米。":k(A::Down)+"压头补油，留足净空，下切 84 米。";
            if(p==1)return k(A::RollR)+"压坡度，给"+k(A::Right)+"切入约 82°，留住高度差。";
            if(std::abs(jet.pos.z-s.height)>21.)return (jet.pos.z>s.height?k(A::Down):k(A::Up))+"收回高度差，回到入场高度上下 21 米内。";
            return level();
        }
        case 13:case 14:{
            const bool reverse=opt.lesson==13;
            if(traffic.targets.empty())return "等待对手进入空域。";
            const auto d=traffic.targets.front().pos-jet.pos;
            const double along=dot(d,Vec3{std::cos(s.heading),std::sin(s.heading),0.});
            if(reverse){
                if(!p)return k(A::Less)+"收油，配合"+k(A::RollR)+"向右错开，让尾机冲前。";
                if(p==1)return k(A::Left)+"反向收机头，等对手从机翼旁冲前。";
                return k(A::Shoot)+"跟尾点射两轮，命中后继续咬住 1.5 秒。";
            }
            if(!p)return "迎头对准机身，进入主炮射程，提前想好脱离方向。";
            if(p==1&&s.bursts>=2)return last.fire?"第二轮点射后松开"+k(A::Shoot)+"，准备错开。":"保持松开"+k(A::Shoot)+"，接近 500 米压坡度错开。";
            if(p==1)return along<100.?(!pilot.mapping()[size_t(A::Restart)][0]&&!pilot.mapping()[size_t(A::Restart)][1]?
                       "已过交会点，按 F2 看示范，再按 F2 重新实操。":"已过交会点，按"+k(A::Restart)+"重练，或 F2 看示范。"):
                       k(A::Shoot)+"分两轮短点射，间隔半秒，接近 500 米就错开。";
            return std::abs(skew)<.6?k(A::RollR)+"压坡度，给"+k(A::Right)+"避开对手，转离约 35°。":
                       "加力拉开到 450 米以外，反打收平，别回头撞机。";
        }
        case 15:case 16:
            if(!p)return k(A::Mode)+"切入悬停，按住"+k(A::Power)+"刹停前冲。";
            if(opt.lesson==15){
                if(p==1)return k(A::Shoot)+"分三轮点射，每轮命中后收火，刹住再瞄。";
                return k(A::Power)+"抬平机头，制动稳住，检查余速。";
            }
            if(p==1)return k(A::RollR)+"压右坡度，补"+k(A::More)+"建立横移。";
            if(std::abs(dot(jet.vel,jet.rot.right()))<=4.)return (s.left?k(A::RollL):k(A::RollR))+"补回横移，侧向速度超过 4 m/s 才计圈。";
            if(std::abs(jet.pos.z-s.height)>=100.)return "高度差超过 100 米。修正升力，先回到靶高附近。";
            if(dot(camera().aimDir,(s.anchor-camera().aimOrigin).unit())<std::cos(14.*rad))
                return "准星偏离靶心。压回靶上，偏差小于 14° 继续计圈。";
            return (s.left?k(A::Right):k(A::Left))+"持续反舵，横移绕靶一圈，别丢准星。";
        default:return "稳住机身。";
    }
}
