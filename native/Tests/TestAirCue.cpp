// The small flight lead indicator must stay a read-only observer.
#include "RangeSession.h"
#include "Hangar.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
using namespace air;
using U=Unit;using W=Weapon;
namespace fs=std::filesystem;
int n=0;
void check(bool v,const char* note){++n;if(!v)throw std::runtime_error(note);}
void sight(const fs::path& data,const fs::path& out){
    Ordnance o;check(o.load(data/"ordnance.dat"),"catalogue");
    o.configure(true,true,false,1,100,100,100,true,true,true,true);
    CombatInput c;c.craft=U::Jet;c.weapon=W::Cannon25;c.customAim=true;
    c.aimOrigin=c.muzzle=c.pos={0.,0.,380.};
    std::vector<Target> v{{11,U::Scout,{365,6.,383.},{0,24.,0.},4.,100.}};
    auto q=[&](TerrainQuery scene={},int keep=0){return o.aircraftCue(c,v,scene,keep);};
    auto p=q();
    check(p&&p.target==11&&p.future.y>6.&&p.seconds>0.,"no crossing lead");
    check((p.future-(v[0].pos+v[0].vel*p.seconds)).length()<1.e-7,"speed not used");
    check(!o.lock&&!o.lockId&&!o.fired&&o.shots.empty(),"generated a lock");
    TerrainQuery wall;wall.trace=[](Vec3,Vec3){return 1.;};
    check(!q(wall),"through terrain");
    c.rear=true;check(!q(),"rear cue");c.rear=false;
    auto save=v;
    v[0].hp=0.;check(!q(),"dead");v=save;
    v[0].kind=U::Infantry;check(!q(),"soldier marked");v=save;
    v[0].pos={365.,60.,380.};check(!q()&&q({},11),"retention band");
    v[0].pos={365.,80.,380.};check(!q({},11),"lingering mark");
    v[0].pos={-345.,0.,380.};check(!q(),"behind");v=save;
    v[0].pos.x=o.spec(W::Cannon25).range+8.;check(!q(),"range ignored");v=save;
    v[0].vel={o.spec(W::Cannon25).speed*2.,0.,0.};check(!q(),"no valid solution");v=save;
    for(auto w:{W::JetRadar,W::JetAir,W::Ground}){c.weapon=w;check(!q(),"guided overlap");}
    c.craft=U::Transport;c.weapon=W::Cannon25;check(!q(),"transport aiming lead");
    std::ofstream csv(out/"sight.csv");
    csv<<"craft,weapon,target,seconds,droplift,lead_m,range_m\n";
    for(auto [craft,w]:{std::pair{U::Scout,W::MG762},{U::Scout,W::Cannon20},
        {U::Jet,W::Cannon25},{U::Jet,W::Cannon30},{U::Jet,W::Rocket70},
        {U::Heavy,W::Vehicle},{U::Heavy,W::Wire}}){
        o.mount(craft);o.reset(45);c.craft=craft;c.weapon=w;
        v[0].kind=w==W::MG762?U::Scout:U::Light;
        if(o.spec(w).damage[int(v[0].kind)]<=0.)v[0].kind=U::AA;
        v[0].pos.x=std::min(380.,o.spec(w).range*.68);v[0].vel={0.,12.,0.};
        const auto cue=q();
        if(!cue)throw std::runtime_error(std::string("no solution ")+weaponName(w));
        check(cue.drop>=0.&&cue.seconds>0.&&cue.direction.y>0.,"wrong lead quadrant");
        if(w==W::Wire)check(cue.drop==0.&&std::abs(cue.seconds*100.-(cue.future-cue.origin).length())<.002,"wire drop");
        csv<<int(craft)<<','<<int(w)<<','<<cue.target<<','<<cue.seconds<<','<<cue.drop<<','<<cue.future.y<<','<<(cue.future-cue.origin).length()<<'\n';
    }
    c.craft=U::Scout;c.weapon=W::MG762;o.mount(c.craft);v[0].kind=U::Tank;
    if(o.spec(c.weapon).damage[int(U::Tank)]==0.)check(!q(),"invalid damage recipient");
}
void isolate(const fs::path& data){
    auto a=std::make_unique<RangeSession>(),b=std::make_unique<RangeSession>();
    std::string reason;
    check(a->load(data,reason)&&b->load(data,reason),"session");
    Options o;hangar::firstFlight(o);check(o.flightAssist,"assist default");
    o.course=2;o.threats=0;o.enemyFire=false;o.volume=0;o.setAircraft(0);o.startRange=500;
    a->reset(o);o.flightAssist=false;b->reset(o);
    // A real, damageable vehicle on a fixed target lane a few degrees
    // off-centre exercises the visible branch as well as the hidden branch.
    for(auto* sim:{a.get(),b.get()}){
        auto& marker=sim->traffic.targets.at(14);
        marker.kind=U::Scout;marker.hp=1000.;marker.radius=3.;
        marker.pos=sim->jet.pos+sim->jet.rot.rotate({360.,18.,0.});
    }
    int shown=0,shots=0;
    for(int i=0;i<120*7;++i){
        Command cmd;cmd.fire=i<60||(i>140&&i<220);
        cmd.flight.view=i==50||i==194;
        cmd.flight.pitch=i<14?-.5:i<32?.54:0.;
        a->step(cmd);b->step(cmd);
        check((a->jet.pos-b->jet.pos).length2()==0.&&a->ord.hp==b->ord.hp&&
              a->ord.fired==b->ord.fired&&a->ord.hits==b->ord.hits&&a->ord.shots.size()==b->ord.shots.size(),"assist changed live state");
        check(!b->cue,"disabled mark visible");
        shown+=int(bool(a->cue));
        for(size_t j=0;j<a->ord.shots.size();++j){
            auto& x=a->ord.shots[j];auto& y=b->ord.shots[j];
            check((x.pos-y.pos).length2()==0.&&(x.dir-y.dir).length2()==0.&&x.id==y.id,"assist modified dispersion/trajectory");
            ++shots;
        }
    }
    check(shots>30&&shown>5,"did not exercise live firing aid");
    std::cout<<"trajectory comparisons "<<shots<<" visible ticks "<<shown<<'\n';
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;fs::create_directories(argv[2]);
    sight(argv[1],argv[2]);isolate(argv[1]);
    std::cout<<"PASS AirCue "<<n<<" checks\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL AirCue "<<e.what()<<'\n';return 1;}
