#include "AirframeContact.h"
#include <array>

namespace air {
namespace contact_detail {
using S=Station;
constexpr Vec3 up{0,0,1},fore{1,0,0},right{0,1,0};
struct Probe { Vec3 relative; double radius; S station; };
struct Shape {
    std::array<Probe,360> parts{};
    int count=0;
    void add(Vec3 p,double r,S k){parts[count++]={p,r,k};}
    void beam(Vec3 a,Vec3 b,double radius,S station,int n) {
        for(int i=0;i<=n;++i)add(mix(a,b,double(i)/n),radius,station);
    }
    void disk(Vec3 hub,Vec3 x,Vec3 y,double radius,int points,double thickness) {
        // Envelope of the swept blades, not the bounding sphere of a rotor.
        // The inner ring covers posts entering the plane while descending.
        for(int layer=0;layer<2;++layer){
            const int countOnRing=layer?points/2:points;
            const double size=layer?.54*radius:radius-thickness;
            for(int k=0;k<countOnRing;++k){
                const double a=2*pi*k/countOnRing;
                add(hub+(x*std::cos(a)+y*std::sin(a))*size,thickness,S::Rotor);
            }
        }
        add(hub,.37,S::Rotor);
    }
    explicit Shape(int kind,double blend,double gear) {
        switch(kind) {
        case 0:
            beam({-4.,0,-.04},{3.6,0,.05},1.04,S::Cabin,5);
            beam({3.9,0,.22},{6.25,0,.12},.72,S::Nose,3);
            beam({6.62,0,.05},{7.58,0,.08},.275,S::Nose,3);
            add({-5.66,0,-.15},.765,S::Tail);
            for(int s:{-1,1}) {
                beam({1.72,s*1.05,0},{-2.94,s*5.08,0},.302,S::Wing,12);
                beam({-2.95,s*1.,0},{-3.14,s*5.04,0},.32,S::Wing,8);
                beam({-4.,s*1.38,.2},{-5.42,s*2.02,1.53},.243,S::Tail,6);
                beam({-4.,s*1.18,-.18},{-5.56,s*3.22,-.14},.263,S::Tail,6);
                add({-2.4,s*2.17,-.41-1.18*gear},.38,S::Gear);
            }
            add({3.87,0,-.43-1.28*gear},.29,S::Gear);
            break;
        case 1:
            beam({-.68,0,-.22},{1.38,0,-.27},1.13,S::Cabin,2);
            add({2.15,0,-.32},.72,S::Nose);
            beam({-.9,0,.15},{-6.44,0,.18},.335,S::Tail,12);
            beam({-6.55,0,-.41},{-6.62,0,1.36},.22,S::Tail,6);
            for(int s:{-1,1}){
                beam({-1.22,s*.92,-1.75},{1.77,s*.92,-1.75},.18,S::Gear,10);
                beam({.2,s*.93,-.94},{.2,s*2.08,-.94},.246,S::Wing,4);
            }
            disk({.06,0,1.56},fore,right,5.15,56,.295);
            disk({-6.44,-.23,.11},fore,up,1.01,18,.18);
            break;
        case 2:
            beam({-2.52,0,-.12},{2.13,0,-.12},1.15,S::Cabin,4);
            beam({2.54,0,.06},{4.50,0,-.1},.705,S::Nose,3);
            beam({-2.6,0,.06},{-8.64,0,.51},.46,S::Tail,10);
            beam({-8.47,0,.62},{-9.12,0,2.18},.32,S::Tail,4);
            beam({0,0,1.16},{.33,0,2.44},.497,S::Cabin,3);
            for(int s:{-1,1}){
                beam({.19,s*.91,-.68},{.19,s*2.23,-.68},.35,S::Wing,3);
                add({1.32,s*1.14,-1.48},.369,S::Gear);
            }
            disk({.35,0,1.88},fore,right,5.39,56,.306);
            disk({-8.49,-.37,.89},fore,up,1.38,20,.218);
            break;
        default:
            beam({-7.89,0,-1.11},{7.62,0,-1.02},2.19,S::Cabin,6);
            beam({7.85,0,-1.26},{10.57,0,-1.69},1.601,S::Nose,2);
            beam({-8.,0,-.19},{-13.73,0,1.42},1.05,S::Tail,4);
            for(int s:{-1,1}){
                beam({-13.7,0,1.7},{-13.84,s*4.91,1.7},.48,S::Tail,7);
                beam({-13.84,s*4.91,1.32},{-14.38,s*4.91,4.16},.59,S::Tail,4);
                beam({1.65,s*1.34,.92},{2.95,s*9.39,2.24},.73,S::Wing,7);
                beam({-6.63,s*2.29,-2.32},{6.68,s*2.29,-2.32},1.117,S::Cabin,8);
                add({-4.,s*2.47,-3.38},.53,S::Gear);
                const Vec3 pivot{2.95,s*9.39,2.24};
                const auto turn=Quat::axis(-right,sat(blend)*pi*.5);
                const Vec3 axis=turn.forward();
                beam(pivot-axis*1.54,pivot+axis*2.48,1.105,S::Nacelle,4);
                disk(pivot+axis*2.88,right,turn.up(),7.14,76,.315);
            }
            add({8.67,0,-3.35},.56,S::Gear);
        }
    }
};
struct Result {
    Strike impact;
    double opposition=0;
    void test(S station,Vec3 start,Vec3 end,SurfaceContact hit,Vec3 p,Vec3 finish) {
        if(!hit)return;
        const Vec3 incoming=(end-start)/dt;
        const double closing=-dot(incoming,hit.normal);
        if(closing<=1.e-5&&hit.depth<=1.e-5)return;
        // Tie-break co-planar supports by penetration then closing velocity.
        const double rank=hit.depth+std::max(0.,closing)*dt;
        if(impact&&(hit.fraction>impact.surface.fraction+1.e-6||
            (hit.fraction>=impact.surface.fraction-1.e-6&&rank<=opposition)))return;
        opposition=rank;
        const Vec3 arm=hit.point-mix(p,finish,hit.fraction);
        impact={station,hit,incoming,arm,std::max(0.,closing),(incoming+hit.normal*closing).length()};
    }
};
}

#include "AirCollision.inl"
void AirframeContact::resolve(Jet& j,const Terrain& terrain,Vec3 before,Quat attitude,double blend,
                             double gear,double previousHorizontal,bool immune) {
    using namespace contact_detail;
    event={};
    const bool hadSupport=supported;
    supported=false;
    cooldown=std::max(0.,cooldown-dt);
    if(spin.length2()>1.e-9) {
        j.deflect(Quat::axis(spin,spin.length()*dt)*j.rot);
        spin*=std::exp(-7.2*dt);
    } else spin={};
    const int kind=j.cfg.aircraft;
    const double clearanceZ=clearance(kind);
    const Vec3 finish=j.pos,mid=(before+finish)*.5;
    const double r=(kind==3?19.:kind==2?11.:8.2)+.5*(finish-before).length();
    const bool structures=terrain.nearSolid(mid,r,false),ground=terrain.nearSolid(mid,r,true);
    if(!structures&&!ground)return;

    Result best;
    // Preserve the original landing strut reference for F-45A and the two
    // light helicopters. The larger transport has its own measured clearance.
    const Vec3 keel=up*clearanceZ;
    if(ground) {
        SurfaceContact h=terrain.sweep(before-keel,finish-keel,0.,false,true);
        if(h&&dot(finish-before,h.normal)<=1.e-7) {
            best.impact={S::Gear,h,j.vel,h.point-mix(before,finish,h.fraction),
                std::max(0.,-dot(j.vel,h.normal)),(j.vel-h.normal*dot(j.vel,h.normal)).length()};
            best.opposition=h.depth+best.impact.closing*dt;
        }
    }
    const Shape a(kind,blend,gear),b(kind,j.blend,gear);
    for(int i=0;i<a.count;++i) {
        const Probe& probe=a.parts[i];
        const Vec3 start=before+attitude.rotate(probe.relative),end=finish+j.rot.rotate(b.parts[i].relative);
        const auto hit=terrain.sweep(start,end,probe.radius,structures,ground);
        if(!hit)continue;
        // At low bank on a level landing use the strut contact to absorb
        // suspension travel instead of applying a different torque per tyre.
        if(!hit.structure()&&hit.normal.z>.93&&j.rot.up().z>.962&&
           (probe.station==S::Gear||probe.station==S::Cabin||probe.station==S::Nose)&&hit.skin!=ContactSkin::Water)
            continue;
        best.test(probe.station,start,end,hit,before,finish);
    }
    Strike h=best.impact;
    if(!h)return;
    const auto& surface=h.surface;
    const Vec3 n=surface.normal;
    const bool rotor=h.station==S::Rotor,water=surface.skin==ContactSkin::Water;
    const bool down=!surface.structure()&&n.z>.79;
    const bool landing=down&&!water&&!rotor&&h.station==S::Gear;
    const bool low=finish.z<=terrain.below(finish)+clearanceZ+.002;
    const double bank=std::abs(std::atan2(-j.rot.right().z,j.rot.up().z));
    const double speed=h.closing;
    const double severity=speed+(rotor?3.5:0.)+.055*std::min(100.,h.sliding);
    // Only fully deployed wheels support a rolling F-45A. Belly impacts,
    // rough ground, skids, landing on water, roof and blade hits keep the
    // original crash checks. A rolling speed is not a crash threshold.
    const bool wheels=kind==0&&!j.cfg.legacyEnergy&&gear>.985&&landing&&n.z>.93&&
                      j.rot.up().z>.962;
    const bool unsafe=down&&low&&((!wheels&&previousHorizontal>20.)||j.vel.z< -12.8||bank>1.2);
    const bool fatal=water||unsafe||(!landing&&(severity>=(rotor?12.:16.)||j.rot.up().z<-.2))||
                       (landing&&speed>12.8);
    j.wall=surface.structure();
    j.crashed=fatal&&!immune;
    // Only struts can take a landing load. Wing tips and spinning rotors
    // still rebound when gently lowered onto a hillside or into the runway.
    // Ground contact can be reported through the keel even when the
    // earliest or deepest contact instead belongs to a wing or nacelle.
    j.grounded=!water&&down&&(low||landing);
    if(landing) {
        j.grounded=true;
        supported=true;
        j.onWheels=wheels&&!j.crashed;
        if(j.onWheels&&!j.vertical){
            // Let the PC wheel damping act along the runway. Retain the
            // contact normal constraint, including for a sloping surface.
            j.vel-=n*std::min(0.,dot(j.vel,n));
            // User-observed (not an exported limit): keep supported
            // horizontal travel below 225 even on a downhill roll. On a
            // level runway OnGroundExtraDampingCurve settles below it.
            const double horizontal=std::hypot(j.vel.x,j.vel.y);
            const double rollLimit=std::nextafter(225./3.6,0.);
            if(horizontal>rollLimit)j.vel*=rollLimit/horizontal;
        }else if(!j.crashed)j.settleOnLand();
        const double base=terrain.below(finish)+clearanceZ;
        j.pos.z=std::max(base,j.pos.z);
        if(!fatal&&((hadSupport&&speed<=7.5)||speed<1.45))return;
        if(!fatal&&!immune&&speed>7.5)h.damage=std::min(33.,(speed-7.5)*5.);
    } else {
        // Resolve the contact in the frame of the part that touched. Reject
        // inward travel without discarding motion along the surface.
        const Vec3 arm=h.arm,step=finish-before;
        const double inertia=kind==3?60.:kind==0?13.:kind==2?10.:6.5;
        const double normalSpeed=dot(j.vel,n);
        const Vec3 tangential=j.vel-n*normalSpeed;
        const double bounce=water?0.:mix(.08,.23,smooth(1.,14.,speed));
        const double outward=std::max(normalSpeed,bounce*std::min(speed,25.));
        const double grip=water?.94:(surface.skin==ContactSkin::Metal?.19:.36);
        const double loss=std::min(tangential.length(),grip*(speed+1.)+(rotor?1.8:0.));
        j.vel=tangential-tangential.unit()*loss+n*outward;
        if(j.crashed)j.vel*=water?.06:.42;
        const double t=surface.fraction;
        j.pos=mix(before,finish,t)+n*(surface.depth+.006);
        if(!j.crashed) {
            const Vec3 remain=step*(1.-t);
            j.pos+=remain-n*std::min(0.,dot(remain,n));
            j.pos+=n*(std::max(0.,outward-std::max(0.,normalSpeed))*(1.-t)*dt);
        }
        // Clip rotation at contact, then release the angular impulse gradually.
        if(t<1.)j.deflect(slerp(attitude,j.rot,t));
        const Vec3 lever=cross(arm,n);
        const double impulse=(1.+bounce)*speed/(1.+lever.length2()/inertia);
        spin+=lever*(impulse/inertia);
        if(spin.length2()>1.96)spin=spin.unit()*1.4;
        if(!immune&&!fatal)h.damage=clamp((severity-2.1)*(rotor?4.6:3.35),0.,74.);
        if(!fatal&&speed<.65&&h.sliding<1.8&&!rotor)return;
    }
    h.severe=j.crashed;
    if(h.severe)h.damage=100.;
    if(!h.severe&&cooldown>0.&&speed<lastSpeed+5.)return;
    cooldown=.32;lastSpeed=speed;
    event=h;
}
}
