// Rival replay: the camera may move, but a replay must keep the recorded
// path, combat ray, projectiles, heat and switching exactly as originally flown.
#include "RangeSession.h"
#include "Hangar.h"
#include <memory>
#include <iostream>
#include <stdexcept>
using namespace air;
namespace {
void check(bool ok,const char *reason){if(!ok)throw std::runtime_error(reason);}
struct Sample{
    Vec3 own,other;
    double health,heat;
    int rounds,alt,swaps;
    explicit Sample(const RangeSession& g){
        const auto& r=g.traffic.rivalPilot;
        own=g.jet.pos;other=r.body.pos;health=g.ord.hp;heat=r.rack.front().mag(r.primary).heat;
        rounds=r.review.primaryShots;alt=r.review.secondaryShots;swaps=r.review.swaps;
    }
    void same(const Sample& x)const{
        check((own-x.own).length()<1.e-8&&(other-x.other).length()<1.e-8,"camera changed either path");
        check(health==x.health&&heat==x.heat&&rounds==x.rounds&&alt==x.alt&&swaps==x.swaps,"changed replay events");
    }
};
int play(RangeSession& g,const std::filesystem::path& folder,int type){
    Options o;hangar::firstFlight(o);
    o.volume=0;o.course=3;o.opponent=type;o.rivalStyle=2;o.rivalStore=2;o.encounter=type;
    o.setAircraft(type==0?2:1);o.enemyFire=true;
    g.reset(o);Tape tape;tape.start=g.opt;
    std::vector<Sample> flight;
    for(int i=0;i<120*22&&g.alive();++i){
        Command c;c.flight.throttle=clamp((400.-g.agl)*.02-g.jet.vel.z*.08,-1.,1.);
        c.flight.yaw=i>360&&i<600?.13:0.;
        tape.data.push_back(c);g.step(c);
        check(g.watchingRival(),"lost test subject");
        flight.emplace_back(g);
    }
    const auto path=folder/("rival-"+std::to_string(type)+".flight");
    check(tape.save(path),"missing test tape");
    Tape live;check(live.load(path)&&!live.start.legacy212&&live.data.size()==flight.size(),"load test tape");
    g.reset(live.start);
    const int w[]={1280,1600,2560},h[]={800,900,1080};
    int samples=0;
    for(size_t i=0;i<flight.size();++i){
        g.step(live.data[i]);
        flight[i].same(Sample(g));
        if(i%4)continue;
        const int size=(i/4)%3;
        const auto& target=g.traffic.targets.front();
        for(int seat:{2,3})for(double alpha:{0.,.45,1.}){
            const auto original=g.camera(alpha);
            const auto v=g.displayCamera(alpha,h[size],w[size],seat);
            check(!v.pilot&&!v.rear&&v.pos.valid()&&std::abs(v.rot.length2()-1.)<1.e-7,"broken view transform");
            check((original.bodyPos-v.bodyPos).length()<1.e-7&&
                  (original.aimDir-v.aimDir).length()<1.e-7&&(original.aimOrigin-v.aimOrigin).length()<1.e-7,"moved player or firing ray");
            double x=0.,y=0.;
            check(v.project(target.pos,w[size],h[size],x,y)&&x>w[size]*.20&&x<w[size]*.80&&y>h[size]*.20&&y<h[size]*.80,
                  "rival outside central framing");
            ++samples;
        }
        flight[i].same(Sample(g));
    }
    check(samples>1400,"insufficient samples");
    auto& gone=g.traffic.targets.front();gone.hp=0.;
    check(!g.watchingRival(),"tracked absent rival");
    check((g.displayCamera(1.,900,1600,2).pos-g.displayCamera(1.,900,1600,0).pos).length()<1.e-7,"respawn fallback");
    o.legacy212=true;g.reset(o);g.step({});
    check(!g.rivalReplay()&&!g.watchingRival(),"new view leaked to old pilot");
    return samples;
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    std::filesystem::create_directories(argv[2]);
    auto session=std::make_unique<RangeSession>();std::string error;
    if(!session->load(argv[1],error))throw std::runtime_error(error);
    int frames=0;
    for(int i=0;i<3;++i)frames+=play(*session,argv[2],i);
    std::cout<<"PASS three real tapes, "<<frames<<" rival camera samples, 3 sizes, 2 positions, unchanged pilot and launch log\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
