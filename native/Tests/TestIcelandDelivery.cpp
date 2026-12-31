// Airshift | load just the bundled Iceland collision mesh. The native
// MacPreview smoke test covers package decoding, materials and the UI.
#include "IcelandFixture.h"
#include "StrikePilot.h"
#include "DeliveryRig.h"
#include "Hangar.h"
#include <array>
#include <iomanip>
#include <memory>
#include <string>
#include <stdexcept>
namespace {
using namespace air;
namespace fs=std::filesystem;
using R=Drills::Result;
bool near(double a,double b){return std::abs(a-b)<1.e-6;}
Vec3 point(const Vertex& v){return {v.x,v.y,v.z};}
struct Run {
    RangeSession g;
    FlightModels models;
    MapLayoutPtr map;
    Options options;
    std::ofstream drops,geometry,sight,hits,aa;
    int location=0,craft=0,type=0,samples=0,total=0,intercepts=0;
    bool dense=false;
    void check(bool ok,const char* reason)const{
        if(!ok)throw std::runtime_error("site "+std::to_string(location)+" craft "+std::to_string(craft)+
           " vehicle "+std::to_string(type)+" tick "+std::to_string(g.ticks)+": "+reason);
    }
    Run(const fs::path& path,const fs::path& dest,bool everyFrame):dense(everyFrame){
        map=ice::fixture(path/"Maps/Iceland.airmap");
        Pilot pilot;std::string error;
        if(!g.load(path,error)||!models.load(path,error))throw std::runtime_error(error);
        check(pilot.load(path,{}),"pilot");
        hangar::firstFlight(pilot.opt);options=pilot.opt;options.course=Training::delivery;
        options.training.iceland=true;options.duration=0;
        fs::create_directories(dest);
        check(fs::is_empty(dest),"fresh output directory");
        auto output=[&](std::ofstream& s,const char* name){
            s.open(dest/name);check(bool(s),"CSV output");s<<std::fixed<<std::setprecision(7);
        };
        output(drops,"drops.csv");output(geometry,"clearance.csv");
        output(sight,"angles.csv");output(hits,"shots.csv");
        output(aa,"landed-AA.csv");
        aa<<"site,manual,touch_s,first_launch_s,first_hit_s,kill_s,shots,hits,first_deg,second_deg,third_deg,damage\n";
        drops<<"site,craft,vehicle,manual,release_s,touch_s,x_m,y_m,z_m,min_aircraft_agl_m,min_boundary_m,AA_active\n";
        geometry<<"site,vehicle,rig_frames,cloth_vertical_m,rig_vertical_m,exhaust_vertical_m,tyre_min_m,tyre_max_m\n";
        sight<<"centre_height_m,elevation_deg,blocked_of_360,clear_of_360\n";
        hits<<"site,craft,guided,locks,launches,hits,highest_launch_relative_m,intercept_s,remaining_s\n";
    }
    void begin(bool manual,bool guided=false){
        auto o=options;o.setAircraft(craft);o.training.location=location;
        o.training.airdrop=type;o.training.manual=manual;
        if(guided)o.secondary[craft]=secondaryCount(craft)-1;
        g.reset(o,map);
        const auto& d=g.drill;
        check(d.delivery()&&g.opt.training.iceland&&g.terrain.imported()&&g.terrain.personal()==map,"wrong range");
        check(g.traffic.targets.empty()&&d.target==Drills::type(type),"extra deployments");
        check(std::abs(g.terrain.wheelSurface(d.pad.x,d.pad.y)-d.pad.z)<.01,"pad height");
        check(g.agl>100.&&g.terrain.room(d.start)>500.,"unsafe start");
        check(!std::isfinite(g.terrain.trace(d.start,d.pad+Vec3{0.,0.,215.})),"release occluded");
        if(location==0){
            check((d.pad-Vec3{126.69515625,-560.8290625,273.30}).length()<.002,"wrong volcano");
        }else if(location==1){
            check(d.pad.z>30.&&d.pad.z<45.&&g.terrain.floor(d.start.x,d.start.y)<23.,"coast approach");
        }else{
            check(d.start.z<d.pad.z&&d.pad.z>300.,"not below cliff");
            check(!std::isfinite(g.terrain.trace(d.start,d.pad+Vec3{0.,0.,80.})),"cliff blocks the target");
            const auto p=d.pad-Quat::euler(d.yaw,0.,0.).forward()*55.;
            check(g.terrain.floor(p.x,p.y)<d.pad.z-85.,"missing drop at ledge");
        }
    }
    void directions(){
        const auto& land=g.terrain;const auto pad=g.drill.pad;
        int towerHits=0;
        for(double h:{2.35,4.,10.,20.,35.,50.,65.,80.,125.,215.}){
            const auto p=pad+Vec3{0,0,h};
            for(int elev=0;elev<=90;elev+=5){
                int count=0;
                for(int az=0;az<360;++az){
                    const auto dir=Quat::euler(az*rad,elev*rad,0.).forward();
                    const auto distance=land.trace(p+dir*400.,p);
                    if(!std::isfinite(distance))continue;
                    ++count;
                    if(h>=80.){
                        // The intact radio mast rises above the rim. For a high
                        // release, only this narrow solid can block a sightline.
                        const auto hit=p+dir*(400.-distance);
                        check(hit.x>=337.07&&hit.x<=359.15&&hit.y>=-524.22&&hit.y<=-495.71&&
                              hit.z>=311.98&&hit.z<=486.86,"high shot hit outside mast");
                        ++towerHits;
                    }
                }
                sight<<h<<','<<elev<<','<<count<<','<<360-count<<'\n';
                if(h<=4.&&elev<=55)check(count==360,"side entry open at floor");
                if(elev>=85||h>=215.)check(!count,"clear sky blocked");
                if(h>=80.)check(count<=9,"tower obstructs an unexpectedly wide angle");
            }
            check(!land.sweep(p+Vec3{0,0,320.},p,.13),"vertical projectile obstructed");
        }
        check(towerHits>0,"mast missing");
        std::cout<<"Intact tower intercepted "<<towerHits<<" high side rays\n";
    }
    struct Limits {double cloth=1.e9,rig=1.e9,gas=1.e9;int frames=0;};
    void inspect(const Target& t,Limits& m){
        const auto& d=g.drill;
        Surface rig,jets;
        drawDelivery(rig,jets,t.pos,t.rot,t.kind,d.cargoTime,d.canopy,d.braking);
        ++samples;++m.frames;
        check(!rig.indices.empty(),"no rig");
        const auto clear=[&](const Vertex& v,double& least){
            const auto p=point(v);
            const auto gap=p.z-g.terrain.floor(p.x,p.y);
            least=std::min(least,gap);
        };
        for(auto& v:rig.vertices)clear(v,v.u< -1.5?m.cloth:m.rig);
        for(auto& v:jets.vertices)clear(v,m.gas);
        if(std::min({m.gas,m.rig,m.cloth})<-.0001){
            std::cerr<<"gap "<<m.rig<<" / "<<m.cloth<<" / "<<m.gas<<" at "<<d.cargoTime<<'\n';
            check(false,"rig or exhaust in rock");
        }
    }
    void contact(const Target& t,const Limits& limits){
        const auto model=models.airframe(t.kind);check(model,"missing model");
        double low=1.e9,high=-1.e9;
        auto sample=[&](Vec3 v){
            const auto p=t.pos+t.rot.rotate(v);
            const auto gap=p.z-g.terrain.floor(p.x,p.y);
            low=std::min(low,gap);
            // Select the entire tyre or track footprint in model space. A
            // world Z threshold drops the uphill wheels and adds sidewalls.
            if(v.z+Drills::clearance(t.kind)<.003)high=std::max(high,gap);
        };
        for(const auto& part:model->parts){
            const auto transform=model->pose(part,{});
            for(const auto& v:part.geo.vertices)sample(transform.point(point(v)));
            const auto& mesh=part.geo;
            // Also sample long tyre/track edges. The wheel mesh can cross a
            // seam even when both of the endpoint vertices clear the ground.
            for(size_t i=0;i<mesh.indices.size();i+=3)for(int j=0;j<3;++j){
                auto at=[&](int n){return transform.point(point(mesh.vertices[mesh.indices[i+n%3]]));};
                const auto a=at(j),b=at(j+1);
                if(std::min(a.z,b.z)+Drills::clearance(t.kind)>.12)continue;
                int n=int((a-b).length()/.04)+1;
                for(int k=1;k<n;++k)sample(mix(a,b,double(k)/n));
            }
        }
        geometry<<location<<','<<type<<','<<limits.frames<<','<<limits.cloth<<','<<limits.rig<<','
                <<limits.gas<<','<<low<<','<<high<<std::endl;
        check(low>=-.0001&&low<.011&&high>=low&&high<.035,"tyres off surface");
    }
    void drop(bool manual){
        begin(manual);
        auto& d=g.drill;const auto& list=g.traffic.targets;
        const int start=manual?73:360;
        const bool inspectMeshes=craft==0&&!manual;
        if(inspectMeshes&&location==0&&!type)directions();
        double agl=1.e9,room=1.e9;Limits limits;
        for(int k=1;k<=start+1380;++k){
            Command c;c.mark=manual&&(k==start||k==start+33);
            if(craft==2&&manual)c.flight.throttle=.11;
            g.step(c);
            agl=std::min(agl,g.agl);room=std::min(room,g.terrain.room(g.jet.pos));
            check(g.alive()&&room>50.&&agl>3.&&d.landingAge==0.,"flight or early dust");
            if(k<start){check(!d.released&&list.empty(),"early delivery");continue;}
            check(d.released&&list.size()==1&&list.front().kind==Drills::type(type),"duplicate or wrong vehicle");
            const auto& t=list.front();const int frame=k-start;
            check(near(d.cargoTime,frame*dt)&&near(t.pos.z-d.pad.z-Drills::clearance(t.kind),Drills::fall(frame*dt)),
                  "descent clock");
            if(!frame)check(d.canopy>.1&&d.canopy<.5,"initial opening");
            if(frame==600)check(d.canopy>.99,"not fully open above lip");
            if(frame==1080)check(location==0?(d.canopy>.1&&d.canopy<.4):d.canopy>.99,"reefing");
            if(frame==1200)check(near(d.braking,0.),"early braking");
            if(frame==1290)check(d.braking>.99&&!d.canopy,"flare");
            if(frame<1380){
                check(!g.finished()&&d.suspended(),"premature end");
                if(inspectMeshes&&(dense||frame%30==0||frame==1379||
                   (location==0&&frame>=840&&frame<=1060&&frame%6==0)))inspect(t,limits);
            }
        }
        check(d.landed&&!d.braking&&!d.canopy&&g.alive(),"touchdown");
        check(!type?!g.finished():(g.finished()&&d.result==R::Touchdown&&!g.passed),"landing rule");
        if(inspectMeshes)contact(list.front(),limits);
        if(!type){
            for(int k=0;k<75;++k)g.step({});
            check(g.alive()&&!g.finished()&&near(d.landingAge,75.*dt)&&list.front().vel.length2()==0.,"AA not active");
        }
        drops<<location<<','<<craft<<','<<type<<','<<manual<<','<<start*dt<<','<<(start+1380)*dt<<','
             <<d.pad.x<<','<<d.pad.y<<','<<d.pad.z<<','<<agl<<','<<room<<','<<!g.finished()<<std::endl;
        ++total;
    }
    void strike(bool guided){
        type=5;options.primary[0]=1;options.secondary[craft]=0;begin(false,guided);
        exercise::StrikePilot script{guided,true};
        int locks=0;double top=-1.e9;
        while(!g.finished()&&g.ticks<1740){
            g.step(script.sample(g));
            for(const auto& e:g.ord.events){
                if(e.kind==EventKind::Acquired)++locks;
                if(e.kind==EventKind::Launch)top=std::max(top,g.jet.pos.z-g.drill.pad.z);
            }
        }
        const auto& d=g.drill;
        hits<<location<<','<<craft<<','<<guided<<','<<locks<<','<<g.ord.fired<<','<<g.ord.hits<<','
            <<top<<','<<g.ord.time<<','<<d.remaining()<<std::endl;
        check(g.alive()&&g.passed&&d.result==R::Intercept&&d.suspended()&&d.targets==1,"interception");
        if(guided)check(locks>=2&&g.ord.fired==2,"paired AGM");
        if(craft==2&&location==2)check(top<0.,"helicopter did not fire from below");
        ++intercepts;
    }
    void landedAttack(bool manual){
        // Only pilot inputs. Hold fire until touchdown, acquire the stationary
        // AA, then remain in the exercise for the missile rack to reload.
        // The original 30-second reload exercise requires the historical
        // passive truck. The live landing and crew are in TestDropCounter.
        type=0;options.legacy211=true;begin(manual,true);options.legacy211=false;
        exercise::StrikePilot pilot{true,true};
        const auto& d=g.drill;
        double touchdown=0.,first=0.,hit=0.;
        std::array<double,3> angles{};size_t shots=0;
        while(!g.finished()&&g.ticks<48*120){
            auto c=pilot.sample(g);c.mark=manual&&g.ticks==10;
            if(location!=1&&g.ord.time<14.){
                c.flight.brake=true;c.flight.pitch=0.;c.flight.yaw=0.;
            }
            if(location==0)c.flight.throttle=clamp(.17+.027*(d.pad.z+295.-g.jet.pos.z)-.06*g.jet.vel.z,-.72,1.);
            if(!d.landed||g.ord.time+1.e-7<14.5)c.fire=false;
            g.step(c);
            if(d.landed&&!touchdown)touchdown=g.ord.time;
            for(const auto& e:g.ord.events){
                if(e.kind==EventKind::Launch){
                    check(d.landed&&!e.enemy&&shots<angles.size(),"unexpected launch");
                    const auto v=g.jet.pos-d.focus;
                    const auto elevation=std::atan2(v.z,std::hypot(v.x,v.y))/rad;
                    check(!std::isfinite(g.terrain.trace(g.jet.pos,d.focus)),"firing through rock");
                    if(!location)check(elevation>55.,"attack from outside the caldera opening");
                    angles[shots++]=elevation;
                    if(!first)first=g.ord.time;
                }
                if(e.kind==EventKind::Hit&&!hit)hit=g.ord.time;
            }
        }
        aa<<location<<','<<manual<<','<<touchdown<<','<<first<<','<<hit<<','<<g.ord.time<<','<<shots<<','
          <<g.ord.hits<<','<<angles[0]<<','<<angles[1]<<','<<angles[2]<<','<<d.dealt<<std::endl;
        check(near(touchdown,manual?11.*dt+Drills::flight:14.5)&&first>touchdown&&hit>first,"AA timing");
        check(g.passed&&g.alive()&&d.landed&&d.result==R::Intercept&&shots==3&&g.ord.hits==3&&near(d.dealt,100.),
              "landed AA kill");
    }
    void all(){
        for(location=0;location<3;++location)for(int f:{0,2}){
            craft=f;
            for(type=0;type<Training::count;++type)for(bool manual:{false,true})drop(manual);
            for(bool guided:{false,true})strike(guided);
            if(craft==2)for(bool manual:{false,true})landedAttack(manual);
        }
        auto o=options;o.training.iceland=false;
        for(int site=0;site<3;++site){
            o.training.location=site;g.reset(o,map);
            check(!g.terrain.imported()&&g.terrain.variant()==o.training.landscape(o.course),"custom map leaked");
            auto pad=site==1?Training::strip:Training::island;
            if(site==2)pad.x+=6.5;
            pad.z=g.terrain.wheelSurface(pad.x,pad.y);
            check((g.drill.pad-pad).length()<1.e-6,"custom pad lost");
        }
        std::cout<<"PASS "<<total<<" drop sessions, "<<intercepts<<" guided/unguided intercepts, 6 landed AA kills, "
                 <<samples<<" rig snapshots, 68400 rays, 18 landed vehicle meshes\n";
    }
};
}
int main(int argc,char** argv){
    try{
        if(argc<3)throw std::runtime_error("expected Content/Flight and output directory [--dense]");
        auto run=std::make_unique<Run>(argv[1],argv[2],argc>3&&std::string_view(argv[3])=="--dense");
        run->all();return 0;
    }catch(const std::exception& e){
        std::cerr<<"FAIL IcelandDelivery: "<<e.what()<<'\n';return 1;
    }
}
