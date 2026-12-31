// Replay spectator regressions. The portable runner supplies Content/Flight
// and a scratch directory. This test does not load or save a user recording.
#include "ReplayDirector.h"
#include "RangeSession.h"
#include "Hangar.h"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
using namespace air;
using Mode=ReplayDirector::Mode;
constexpr double wide=16./9.;
int samples=0;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
bool same(Vec3 a,Vec3 b){return (a-b).length()<1.e-7;}
bool same(Quat a,Quat b){return std::abs(dot(a,b))>1.-1.e-10;}

void inspect(const RangeSession& g,const Camera& c,double t){
    ++samples;
    const auto recorded=g.camera(t);
    require(c.pos.valid()&&std::abs(c.rot.length2()-1.)<1.e-9&&c.vfov>0.&&c.vfov<180.,"invalid view");
    require(!c.pilot&&!c.rear&&!c.offsetX&&!c.offsetY&&!c.pulseX&&!c.pulseY&&!c.zoom,"pilot optics leaked");
    require(same(c.bodyPos,recorded.bodyPos)&&same(c.bodyRot,recorded.bodyRot)&&c.blend==recorded.blend,
            "moved player model");
    require(same(c.aimOrigin,recorded.aimOrigin)&&same(c.aimDir,recorded.aimDir)&&same(c.aimUp,recorded.aimUp),
            "changed physical sight");
    require(g.terrain.room(c.pos)>=0.&&c.pos.z>g.terrain.floor(c.pos.x,c.pos.y)&&
            !g.terrain.sweep(c.pos,c.pos,.35),"camera inside scenery or outside map");
}

void framed(const Camera& c,Vec3 p,double aspect,double border=.09){
    double x=0.,y=0.;
    require(c.project(p,aspect,1.,x,y)&&x>border*aspect&&x<(1.-border)*aspect&&y>border&&y<1.-border,
            "subject outside frame");
}

void scene(RangeSession& g,Vec3 a,Vec3 b,Quat attitude={}){
    g.jet.reset(a,attitude);
    auto& other=g.traffic.targets.front();
    other.pos=b;
    other.rot=attitude.conj();
    g.previous=g.traffic.targets;
}

void framing(RangeSession& g){
    for(double aspect:{9./16.,1.,4./3.,wide,21./9.,32./9.}){
        ReplayDirector d;
        const Vec3 centre{0,0,800};
        scene(g,centre-Vec3{750,0,0},centre+Vec3{750,0,0});
        d.select(Mode::Pair,g,g.camera(),1.,aspect);
        const auto initial=d.camera(g,1.,aspect);
        require((initial.pos-centre).length()<1400.,"excessive distance at merge entry");
        auto last=initial;
        for(int i=-750;i<=750;i+=2){
            const double t=i*rad;
            const auto offset=Vec3{double(i),3.*std::sin(t),4.*std::sin(t)};
            scene(g,centre+offset,centre-offset,Quat::euler(t,pi*.5*std::sin(t),t*2.));
            const auto view=d.camera(g,1.,aspect);
            inspect(g,view,1.);
            framed(view,centre+offset,aspect);
            framed(view,centre-offset,aspect);
            require(same(view.rot,initial.rot)&&(view.pos-last.pos).length()<5.,"crossing jump");
            last=view;
        }
        require((last.pos-initial.pos).length()<5.,"reversal drift");
        // The default two-ship orbit reserves space for both HUD strips,
        // including the callouts that previously dropped out at the bottom.
        scene(g,{0.,0.,180.},{0.,0.,1020.});
        const auto vertical=d.camera(g,1.,aspect);
        for(auto point:{g.jet.pos,g.traffic.targets.front().pos}){
            double x,y;
            require(vertical.project(point,aspect,1.,x,y)&&y>.149&&y<.851,"aircraft behind replay controls");
        }
        // The baseline itself pitches through both poles while the two
        // bodies roll. Zoom in, then orbit through edge-on and end-on shots.
        d.move(g,1.,aspect,0.,0.,0.,10.,0.,0.,0.,false);
        for(int i=0;i<360;++i){
            const auto offset=Quat::euler(.7,i*rad,0.).forward()*730.;
            scene(g,centre+offset,centre-offset,Quat::euler(0.,i*rad,pi));
            d.move(g,1.,aspect,1./60.,6.25,0.,0.,0.,0.,0.,false);
            const auto c=d.camera(g,1.,aspect);
            inspect(g,c,1.);
            framed(c,centre+offset,aspect,.01);
            framed(c,centre-offset,aspect,.01);
        }
        scene(g,{2300,-2390,700},{2985,-2390,700});
        d.reset();
        const auto edge=d.camera(g,1.,aspect);
        inspect(g,edge,1.);
        for(auto p:{g.jet.pos,g.traffic.targets.front().pos})framed(edge,p,aspect);
    }
    // The ridge occludes both the requested low shot and the first
    // overhead solution. Clamping the low shot alone loses the rival.
    constexpr double portrait=9./16.;
    scene(g,{258.776,-687.849,304.971},{813.824,-853.665,70.7672});
    ReplayDirector ridge;
    ridge.select(Mode::Pair,g,g.camera(),1.,portrait);
    ridge.move(g,1.,portrait,0.,241.716,-590.365,0.,0.,0.,0.,false);
    const auto high=ridge.camera(g,1.,portrait);
    inspect(g,high,1.);
    for(auto p:{g.jet.pos,g.traffic.targets.front().pos}){
        framed(high,p,portrait);
        require(std::isinf(g.terrain.trace(p,high.pos)),"ridge obscured subject");
    }
}

void subjects(RangeSession& g){
    ReplayDirector d;
    scene(g,{-82,0,650},{280,60,440},Quat::euler(-.4,pi*.5,pi));
    auto& other=g.traffic.targets.front();
    g.jet.pos.x+=2.;
    other.pos.y+=4.;
    for(Mode mode:{Mode::Player,Mode::Rival,Mode::Pair}){
        d.select(mode,g,g.camera(),.25,wide);
        const auto target=mode==Mode::Player?Vec3{-81.5,0,650}:Vec3{280,61,440};
        const auto focus=mode==Mode::Pair?mix(Vec3{-81.5,0,650},target,.5):target;
        const auto original=d.camera(g,.25,wide);
        inspect(g,original,.25);
        require(same(original.rot.forward(),(focus-original.pos).unit()),"wrong interpolated centre");
        if(mode!=Mode::Pair)require((focus-original.pos).length()<35.,"close orbit too distant");
        d.move(g,.25,wide,0.,40.,30.,0.,0.,0.,0.,false);
        const auto swivel=d.camera(g,.25,wide);
        require(dot(swivel.rot.forward(),original.rot.right())>0.&&
                dot(swivel.rot.forward(),original.rot.up())<0.,"orbit mouse direction");
        d.move(g,.25,wide,0.,0.,0.,1.,0.,0.,0.,false);
        const auto nearView=d.camera(g,.25,wide);
        require((nearView.pos-focus).length()<(swivel.pos-focus).length(),"positive wheel should approach");
        d.move(g,.25,wide,0.,0.,0.,-1.,0.,0.,0.,false);
        require(same(swivel.pos,d.camera(g,.25,wide).pos),"wheel drift");
        if(mode==Mode::Player)continue;
        other.hp=0.;
        const auto alone=d.camera(g,.25,wide);
        require(same(alone.rot.forward(),(alone.bodyPos-alone.pos).unit()),"tracking dead rival");
        other.hp=100.;++other.id;
        const auto fresh=d.camera(g,0.,wide);
        const auto aim=mode==Mode::Pair?mix(fresh.bodyPos,other.pos,.5):other.pos;
        require(same(fresh.rot.forward(),(aim-fresh.pos).unit()),"interpolated across respawn");
        g.previous.front().id=other.id;
    }
}

void freeFlight(RangeSession& g){
    ReplayDirector d;
    Camera eye;
    eye.pos={-100,0,610};eye.rot=Quat::euler(.4,.25,pi);eye.vfov=48.;
    d.select(Mode::Free,g,eye,.2,wide);
    const auto cut=d.camera(g,.2,wide);
    require(same(cut.pos,eye.pos)&&same(cut.rot,eye.rot)&&cut.vfov==eye.vfov,"free handoff jumped");
    d.move(g,0.,wide,0.,50.,25.,1.,0.,0.,0.,false);
    const auto tilt=d.camera(g,1.,wide);
    require(dot(tilt.rot.forward(),cut.rot.right())>0.&&dot(tilt.rot.forward(),cut.rot.up())<0.&&
            tilt.vfov<cut.vfov&&same(tilt.pos,cut.pos),"banked mouse or zoom direction");
    eye.rot={};
    const auto travel=[&](bool fast,int hz){
        d.select(Mode::Free,g,eye,1.,wide);
        for(int i=0;i<hz;++i)d.move(g,.5,wide,1./hz,0.,0.,0.,1.,1.,1.,fast);
        return d.camera(g,1.,wide).pos-eye.pos;
    };
    const auto slow=travel(false,30),quick=travel(true,120);
    require(same(slow,travel(false,144))&&same(quick,travel(true,24)),"movement tied to frame rate");
    require(same(quick.unit(),Vec3{1,1,1}.unit())&&quick.length()>300.&&slow.length()<20.&&
            slow.length()>1.,"free movement axes or acceleration");

    const auto run=[&](Vec3 from,Quat look,double seconds){
        eye.pos=from;eye.rot=look;
        d.select(Mode::Free,g,eye,1.,wide);
        d.move(g,.1,wide,seconds,0.,0.,0.,1.,0.,0.,true);
        const auto c=d.camera(g,1.,wide);
        inspect(g,c,1.);
        return c.pos;
    };
    // The tower, bridge and water use actual Frost Bay collisions.
    const auto field=Quat::euler(8.*rad,0.,0.);
    const auto tower=Vec3{225,222,18}+field.rotate({-208,192,20});
    const auto blocked=run(tower,Quat::euler(98.*rad,0.,0.),.2);
    require((blocked-tower).length()>23.&&(blocked-tower).length()<24.65,"tunnelled through tower");
    require(run({728,713.5,11},Quat::euler(0.,pi*.5,0.),.15).z<33.,"underpass ceiling");
    require(run({-760,-635,15},Quat::euler(0.,-pi*.5,0.),.25).z<1.,"sea clearance");
    require(g.terrain.room(run({2900,0,650},{},1.))<1.,"map edge");
    d.reset();
    require(d.mode==Mode::Pair,"reset state");
}

void live(RangeSession& g,const Options& opt){
    g.reset(opt);
    ReplayDirector d;
    d.select(Mode::Pair,g,g.displayCamera(),1.,wide);
    std::vector<Vec3> player,rival;
    for(int i=0;i<720;++i){
        g.step({});
        player.push_back(g.jet.pos);
        rival.push_back(g.traffic.targets.front().pos);
        for(double t:{0.,.45,1.}){
            const auto view=d.camera(g,t,wide);
            inspect(g,view,t);
            framed(view,view.bodyPos,wide);
            const auto other=mix(g.previous.front().pos,g.traffic.targets.front().pos,t);
            framed(view,other,wide);
            require(same(view.pos,d.camera(g,t,wide).pos),"paused drift");
        }
    }
    const double health=g.ord.hp;
    g.reset(opt);
    for(int i=0;i<720;++i){
        g.step({});
        require(same(player[i],g.jet.pos)&&same(rival[i],g.traffic.targets.front().pos),"altered flight");
    }
    require(g.ord.hp==health,"changed combat");
}
} // namespace

int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    auto game=std::make_unique<air::RangeSession>();
    std::string error;
    if(!game->load(argv[1],error))throw std::runtime_error(error);
    air::Options opt;air::hangar::firstFlight(opt);
    opt.course=3;opt.opponent=0;opt.volume=0;
    game->reset(opt);
    framing(*game);
    subjects(*game);
    freeFlight(*game);
    live(*game,opt);
    std::cout<<"PASS "<<samples<<" replay camera samples, six aspects, crossings, respawn, free flight, "
                "Frost Bay collisions, unchanged 720-tick duel\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<samples<<" samples: "<<e.what()<<'\n';return 1;}
