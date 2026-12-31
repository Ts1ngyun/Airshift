// C++20 headless probe using the production flight solver, without the UE
// launcher. Reference data are opened by compare.py only after the native run.
#include "Jet.h"
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace air;
namespace fs=std::filesystem;
using State=std::array<double,33>;
namespace air {
struct FlightComparison {
    static State state(const Jet& j) {
        return {j.pos.x,j.pos.y,j.pos.z,j.vel.x,j.vel.y,j.vel.z,j.heading,j.anglePitch,j.bank,
            j.rawPitch,j.turn,j.rawRoll,j.pitchRate,j.yawRate,j.rollRate,j.throttle,double(j.vertical),
            j.blend,double(j.boost),j.heat,double(j.hot),double(j.lowSpeed),double(j.pilot),double(j.rear),
            j.lookYaw,j.lookPitch,j.zoom,double(j.returning),double(j.grounded),double(j.crashed),
            j.optics.viewBank,j.optics.wingLag,j.cfg.aircraft==3?j.rotorPhase:0.};
    }
};
}
struct Event{JetInput input;bool wall=false;};
struct Trial{
    std::string name;
    JetConfig opt;
    bool exposed=false;
    Vec3 start,velocity;
    Quat pose;
    std::vector<Event> inputs;
};
std::vector<Trial> load(const fs::path& folder){
    std::vector<Trial> trials;
    std::ifstream configs(folder/"cases.txt"),events(folder/"steps.bin",std::ios::binary);
    for(std::string line;std::getline(configs,line);){
        Trial t;
        auto& f=t.opt;
        auto& p=t.start;
        auto& v=t.velocity;
        int count=0;
        double yaw=0,pitch=0,bank=0;
        std::istringstream s(line);
        if(!(s>>t.name>>f.aircraft>>count>>t.exposed>>p.x>>p.y>>p.z>>v.x>>v.y>>v.z>>yaw>>pitch>>bank>>
             f.recorded>>f.rotor64>>f.data210>>f.data212>>f.keyMouse>>f.mouseRoll>>f.mixedAxis>>f.bodyAim>>
             f.cameraReturn>>f.zoomTap>>f.aspect04>>f.seat04>>f.autoLevel>>f.invertY>>f.cruise16>>
             f.scoutKeyRoll>>f.opticalZoom>>f.zoomTable>>f.inertia>>f.level>>f.sink>>f.descentPower>>f.flightSpeed>>
             f.liftPower>>f.mouseResponse>>f.firstSens>>f.zoomSens>>f.pitchCockpitSens>>f.rollCockpitSens>>
             f.yawCockpitSens>>f.follow>>f.drift>>f.fov>>f.sensitivity>>f.mousePitchRate>>f.pitchGain>>f.yawGain>>f.rollGain)
             ||count<1||count>20000)throw std::runtime_error("invalid case "+t.name);
        t.pose=Quat::euler(yaw,pitch,bank);
        f.shake=true;
        t.inputs.resize(count);
        for(auto& e:t.inputs){
            std::array<double,17> u{};
            if(!events.read(reinterpret_cast<char*>(u.data()),sizeof(u)))throw std::runtime_error("truncated step");
            e.input={u[0],u[1],u[2],u[3],u[4],u[5],bool(u[6]),bool(u[7]),bool(u[8]),bool(u[9]),
                     bool(u[10]),bool(u[11]),bool(u[12]),bool(u[13]),bool(u[14]),bool(u[15])};
            e.wall=bool(u[16]);
        }
        trials.push_back(std::move(t));
    }
    if(trials.empty()||events.peek()!=EOF)throw std::runtime_error("case count");
    return trials;
}
template<class Sample>
void run(Jet& j,const Trial& t,Sample collect){
    j.cfg=t.opt;
    j.reset(t.start,t.pose);
    j.vel=t.velocity;
    FlightSurface world{1500,1200,[](double,double){return 0.;},{},false};
    int tick=0;
    for(const auto& e:t.inputs){
        ++tick;
        world.protectedSpawn=!t.exposed&&tick<150;
        world.collide=[blocked=e.wall](Vec3){return blocked;};
        j.step(e.input,j.pos.z,world);
        collect(j,tick);
    }
}
struct Reading { State state; Camera c; double ceiling; };
struct Changes{
    double flight=0,velocity=0,attitude=0,view=0,projection=0,limit=0,flags=0,blade=0;
    int first=0;
    std::string trial="-";
    void add(const Reading& base,const Jet& j,int tick,const std::string& name){
        const auto& o=base.state;
        const auto c=j.camera();
        const auto diff=[](Vec3 a,Vec3 b){return (a-b).length();};
        flight=std::max(flight,diff(j.pos,{o[0],o[1],o[2]}));
        velocity=std::max(velocity,diff(j.vel,{o[3],o[4],o[5]}));
        attitude=std::max({attitude,diff(c.bodyRot.forward(),base.c.bodyRot.forward()),
                           diff(c.bodyRot.up(),base.c.bodyRot.up())});
        view=std::max({view,diff(c.pos,base.c.pos),diff(c.rot.forward(),base.c.rot.forward()),
                       diff(c.rot.up(),base.c.rot.up()),diff(c.aimOrigin,base.c.aimOrigin),
                       diff(c.aimDir,base.c.aimDir),diff(c.cabinShift,base.c.cabinShift),
                       diff(c.cabinRotation.forward(),base.c.cabinRotation.forward()),
                       diff(c.cabinRotation.up(),base.c.cabinRotation.up())});
        projection=std::max({projection,std::abs(c.vfov-base.c.vfov),std::abs(c.offsetX-base.c.offsetX),
                             std::abs(c.offsetY-base.c.offsetY),std::abs(c.sightX-base.c.sightX),std::abs(c.sightY-base.c.sightY)});
        limit=std::max(limit,std::abs(j.ceiling()-base.ceiling));
        if(j.cfg.aircraft==3)blade=std::max(blade,std::abs(std::remainder(o[32]-j.rotorPhase,2*pi)));
        if(o[16]!=int(j.vertical)||o[18]!=int(j.boost)||o[20]!=int(j.hot)||o[21]!=int(j.lowSpeed)
            ||o[27]!=int(j.returning)||o[28]!=int(j.grounded)||o[29]!=int(j.crashed))flags=1;
        if(!j.pos.valid()||!j.vel.valid()||!c.pos.valid()||!std::isfinite(projection))
            throw std::runtime_error("nonfinite sample");
        if(!first&&std::max({flight,velocity,attitude,view,projection,limit,flags,blade})>1.e-9){
            first=tick;trial=name;
        }
    }
};
int main(int argc,char** argv)try{
    if(argc<3||argc>4)return 2;
    const fs::path dest=argv[1];
    const bool sensitivity=argc==4;
    const auto trials=load(dest);
    Jet j;
    if(!j.load(argv[2]))throw std::runtime_error("curves.dat");
    std::ofstream native(dest/"native.bin",std::ios::binary);
    std::vector<std::vector<Reading>> history(trials.size());
    std::size_t total=0;
    for(std::size_t i=0;i<trials.size();++i){
        run(j,trials[i],[&](const Jet& jet,int){
            const auto state=FlightComparison::state(jet);
            native.write(reinterpret_cast<const char*>(state.data()),sizeof(state));
            if(sensitivity)history[i].push_back({state,jet.camera(),jet.ceiling()});
            ++total;
        });
    }
    native.close();
    if(!native)throw std::runtime_error("write native data");
    std::cout<<trials.size()<<" trials, "<<total<<" ticks"<<std::endl;
    if(!sensitivity)return 0;
    std::ifstream list(dest/"variations.txt");
    std::ofstream out(dest/"influence.csv");
    out<<std::setprecision(17)<<"frame,name,variant,first_case,first_tick,position,velocity,orientation,view,projection,ceiling,flags,blade\n";
    int frame=0;
    std::string name,variant,file;
    while(list>>frame>>name>>variant>>file){
        Jet compare;
        if(!compare.load(dest/"copies"/file))throw std::runtime_error("invalid variation "+name);
        Changes gap;
        for(std::size_t i=0;i<trials.size();++i)if(trials[i].opt.aircraft==frame){
            run(compare,trials[i],[&](const Jet& jet,int tick){
                gap.add(history[i].at(tick-1),jet,tick,trials[i].name);
            });
        }
        out<<frame<<','<<name<<','<<variant<<','<<gap.trial<<','<<gap.first<<','<<gap.flight<<','
           <<gap.velocity<<','<<gap.attitude<<','<<gap.view<<','<<gap.projection<<','<<gap.limit<<','<<gap.flags<<','<<gap.blade<<'\n';
    }
    if(!out||!list.eof())throw std::runtime_error("variation I/O");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
