// Input fixtures for the offline simulation. No position/health overrides.
// The tests and the QA reel sample the same route at 120 Hz.
#pragma once
#include "RangeSession.h"
#include <cmath>

namespace air::exercise {
struct CheckFlight {
    double leg=1.;
    Command sample(const RangeSession& g) {
        const auto& a=g.arcade;
        const auto& j=g.jet;
        const auto& o=g.ord;
        const auto nose=j.rot.forward();
        const double yaw=std::atan2(nose.y,nose.x),pitch=std::asin(clamp(nose.z,-1.,1.));
        const double bank=std::atan2(-j.rot.right().z,j.rot.up().z);
        Command c;
        auto& f=c.flight;
        f.analogPitch=f.analogYaw=f.analogRoll=true;
        if(a.mode==Arcade::swarm){
            const bool incoming=std::any_of(o.alerts.begin(),o.alerts.end(),[](const Alert& s){
                return s.stage==AlertStage::Incoming;
            });
            double nearest=1.e8;
            int count=0;
            for(const auto& s:o.shots)if(s.enemy&&!s.diverted){
                nearest=std::min(nearest,(s.pos-j.pos).length());++count;
            }
            const int threshold=a.tier==0?2:a.tier==1?4:7;
            c.repair=o.hp<67.&&o.repairCool<dt;
            if(a.craft==0){
                c.flare=incoming&&o.flareCool<dt&&(o.time<14.?o.time>7.27:nearest<60.||count>=threshold);
                constexpr double span=1390.;
                if((j.pos.x-a.focus.x)*leg>span)leg=-leg;
                const Vec3 goal{a.focus.x+leg*span,a.focus.y,a.start.z-(o.time<15.?0.:115.)};
                const auto d=goal-j.pos;
                const double desired=std::remainder(std::atan2(d.y,d.x)-yaw,2.*pi);
                f.yaw=clamp(4.*desired-.34*j.yawRate,-1.,1.);
                f.pitch=clamp(4.*(clamp(d.z/260.,-.18,.25)-pitch)-.45*j.pitchRate,-1.,1.);
                f.roll=clamp(3.*(clamp(desired*.65,-.89,.89)-bank)-.36*j.rollRate,-1.,1.);
                f.throttle=.74;
                f.boost=o.time>6.6&&(j.pos-a.focus).length()<670.;
            }else{
                const double t=o.time;
                f.brake=t<6.7;
                const double dx=a.focus.x-(t<6.7?387.:t<28.?665.:t<(a.craft==1?36.:42.5)?215.:705.);
                const double angle=clamp(.009*(j.pos.x-dx)+.023*j.vel.x,-.60,.64);
                f.pitch=clamp(3.*(angle-pitch)-.39*j.pitchRate,-1.,1.);
                f.throttle=clamp(.1+.036*(a.start.z-j.pos.z-(t<22.?0.:90.))-.052*j.vel.z,-1.,1.);
                c.flare=incoming&&o.flareCool<dt&&(nearest<70.||count>=threshold||t>44.);
            }
        }else if(a.goal()){
            // Drive the real, independent controls along a smooth reference
            // spline. This test pilot cannot move the aircraft directly.
            const auto at=[&](int i){
                if(i==-1)return a.start;
                if(i<0)return 2.*a.start-a.gates[0].centre;
                if(i>=a.rules.rings)return a.gates[a.rules.rings-1].centre+a.gates[a.rules.rings-1].normal*255.;
                const auto& gate=a.gates[i];
                if(a.mode!=Arcade::blockade||a.tier!=2||a.craft!=2)return gate.centre;
                // Long exposure on the attack helicopter: take the outer part of the
                // hoop facing a gun. No changes to health, route or accepted radius.
                double gap=320.;
                Vec3 offset{};
                for(const auto& aa:g.traffic.targets)if(aa.hp>0.){
                    const auto d=gate.centre-aa.pos;
                    if(d.length()<gap){gap=d.length();offset=d;}
                }
                const auto out=(gate.side*dot(offset,gate.side)+gate.up*dot(offset,gate.up)).unit();
                return gate.centre+out*(26.*(1.-smooth(120.,320.,gap)));
            };
            const auto point=[&](int i,double u){
                const auto p0=at(i-2),p1=at(i-1),p2=at(i),p3=at(i+1);
                return p1+.5*u*((p2-p0)+u*((p0*2.-p1*5.+p2*4.-p3)+u*(p1*3.-p0-p2*3.+p3)));
            };
            const auto look=[&](double distance){
                int n=a.cursor;
                const auto start=at(n-1),end=at(n),dir=(end-start).unit();
                double u=clamp(dot(j.pos-start,dir)/(end-start).length(),0.,1.);
                for(int q=0;q<2;++q){
                    const auto along=(point(n,u+.002)-point(n,u-.002))/.004;
                    u=sat(u+dot(j.pos-point(n,u),along)/std::max(1.,along.length2()));
                }
                u+=distance/(end-start).length();
                if(u>1.&&n+1<a.rules.rings){u-=1.;++n;}
                return point(n,std::min(1.8,u));
            };
            if(a.craft==0){
                const auto d=(look(88.)-j.pos).unit();
                const auto bend=(look(186.)-look(91.)).unit();
                const double angle=std::remainder(std::atan2(bend.y,bend.x)-yaw,2.*pi);
                const double roll=clamp(1.92*angle,-.88,.88);
                const auto local=j.rot.conj().rotate(d);
                f.yaw=clamp(6.0*std::atan2(local.y,local.x)-.39*j.yawRate,-1.,1.);
                f.roll=clamp(2.8*(roll-bank)-.32*j.rollRate,-1.,1.);
                f.pitch=clamp(5.*local.z-.24*j.pitchRate,-1.,1.);
                f.throttle=clamp(.12-.84*std::abs(angle),-.52,.12);
            }else{
                const auto d=look(a.craft==1?100.:66.)-j.pos;
                const auto direction=Vec3{std::cos(yaw),std::sin(yaw),0.};
                const auto right=Vec3{-direction.y,direction.x,0.};
                const double drift=dot(right,j.vel),lateral=dot(right,d);
                const double lean=clamp(.010*lateral-.065*drift,-.45,.45);
                const double turn=std::remainder(std::atan2(d.y,d.x)-yaw,2.*pi);
                // The scout needs to trade forward speed for climb at the two steepest
                // crests. Ease the nose early instead of changing lift or moving a gate.
                const double slope=(look(170.)-look(52.)).z/118.;
                const bool scout=a.craft==1;
                const double forward=scout?-.18+.097*smooth(.16,.42,slope):-.47;
                const double noseAngle=clamp(forward+.0016*std::max(0.,d.z)+.20*std::abs(turn),-.50,scout?-.09:-.14);
                f.roll=clamp(2.8*(lean-bank)-.37*j.rollRate,-1.,1.);
                f.yaw=clamp(2.5*turn-.4*j.yawRate,-1.,1.);
                f.pitch=clamp(3.*(noseAngle-pitch)-.4*j.pitchRate,-1.,1.);
                f.throttle=clamp(.09+.022*d.z-.065*j.vel.z,-.60,1.);
            }
            c.flare=!o.alerts.empty()&&o.alerts.front().stage==AlertStage::Incoming&&o.flareCool<.001;
            c.repair=o.hp<95.&&o.repairCool<.001;
        }
        return c;
    }
};
} // namespace air::exercise
