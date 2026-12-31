// Standalone C++20 regression runner. The only external inputs are the
// prepared, source-checked tables and observations, never a JS simulation.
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

namespace fs=std::filesystem;
using namespace air;

namespace {
int assertions=0;
void require(bool ok,const std::string& what) {
    ++assertions;
    if(!ok) throw std::runtime_error(what);
}
bool close(double a,double b,double tolerance=1e-9) {
    return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=tolerance;
}
bool same(Quat a,Quat b) { return close(std::abs(dot(a,b)),1.,1e-10); }
double turnAngle(double v) { return std::atan2(std::sin(v),std::cos(v)); }
std::ofstream report(const fs::path& path) {
    std::ofstream out(path);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<std::setprecision(17);
    return out;
}
const char* modeName(JetMode m) {
    switch(m) {
    case JetMode::Cruise:return "cruise";
    case JetMode::Entering:return "entering";
    case JetMode::Hover:return "hover";
    case JetMode::Leaving:return "leaving";
    }
    return "?";
}
struct Span { std::string key; double start=0,end=0; };
struct Run {
    std::string name;
    double begin=0;
    std::vector<Span> keys;
    std::vector<std::pair<double,double>> samples;
    JetInput input(double time) const {
        JetInput u;
        for(const auto& k:keys) {
            if(time<k.start||time>=k.end) continue;
            if(k.key=="ArrowDown") u.pitch=1;
            else if(k.key=="ArrowUp") u.pitch=-1;
            else if(k.key=="KeyA") u.yaw=-1;
            else if(k.key=="KeyW") u.throttle=1;
            else if(k.key=="ShiftLeft") u.boost=true;
            else throw std::runtime_error("Unknown reference key "+k.key);
        }
        return u;
    }
};
struct References {
    std::vector<Run> runs;
    std::vector<double> heading,bank;
    int turnHz=0,rollHz=0;
};
References read(const fs::path& path) {
    References refs;
    std::ifstream in(path);
    std::string row;
    require(bool(std::getline(in,row)) && row=="ASREPLAY\t1\t120","replay format");
    while(std::getline(in,row)) {
        std::istringstream line(row);
        std::string kind;
        line>>kind;
        if(kind=="RUN") {
            auto& r=refs.runs.emplace_back();
            line>>r.name>>r.begin;
        } else if(kind=="INPUT") {
            auto& k=refs.runs.back().keys.emplace_back();
            line>>k.key>>k.start>>k.end;
        } else if(kind=="OBS") {
            auto& sample=refs.runs.back().samples.emplace_back();
            line>>sample.first>>sample.second;
        } else if(kind=="TURN"||kind=="ROLL") {
            line>>(kind=="TURN"?refs.turnHz:refs.rollHz);
            auto& values=kind=="TURN"?refs.heading:refs.bank;
            double v=0;
            while(line>>v) values.push_back(v);
        } else if(kind!="END") throw std::runtime_error("Unexpected observation");
    }
    require(refs.runs.size()==3 && refs.runs[0].samples.size()==8 && refs.runs[1].samples.size()==10 &&
            refs.runs[2].samples.size()==8 && refs.heading.size()==71 && refs.bank.size()==13 &&
            refs.turnHz==5 && refs.rollHz==10,"incomplete observation set");
    return refs;
}
double sight(const Camera& c,double width=1920,double height=1080) {
    double x=0,y=0;
    require(c.project(c.aimOrigin+c.aimDir*300,width,height,x,y),"sight behind camera");
    return y*1080/height;
}
struct Score {
    int count=0;
    double total=0,peak=0;
    void sample(double e) {
        require(std::isfinite(e),"finite residual");
        ++count;
        total+=std::abs(e);
        peak=(std::max)(peak,std::abs(e));
    }
    double mean() const { return total/count; }
};
void playback(Jet j,const References& refs,const fs::path& out) {
    auto details=report(out/"sight.csv");
    auto summary=report(out/"replay.csv");
    details<<"run,seconds,observation_y_px,simulated_y_px,error_px,pitch_dps,kmh\n";
    summary<<"run,unit,observations,mae,peak,release_seconds,settle_seconds_after_release,stable_y_px\n";
    int n=0;
    for(auto& r:refs.runs) {
        j.reset({-698,0,600});
        int tick=0;
        std::size_t next=0;
        double release=r.begin;
        for(auto& k:r.keys) if(k.key.starts_with("Arrow")) release=(std::max)(release,k.end);
        const int end=static_cast<int>(std::ceil((release-r.begin+5.)/dt));
        Score e;
        std::vector<double> ySeries,rateSeries;
        for(;tick<=end;++tick) {
            if(tick>0) j.step(r.input(r.begin+(tick-.5)*dt));
            const double y=sight(j.camera());
            require(close(y,sight(j.camera(),2520,1080),1.e-7)&&close(y,sight(j.camera(),1211,787),1.e-7),
                    "aspect-dependent vertical reference");
            ySeries.push_back(y); rateSeries.push_back(j.pitchRate/rad);
            if(next<r.samples.size() && tick==std::lround((r.samples[next].first-r.begin)/dt)) {
                const auto [stamp,ref]=r.samples[next++];
                e.sample(y-ref);
                details<<r.name<<','<<stamp<<','<<ref<<','<<y<<','<<y-ref<<','<<j.pitchRate/rad<<','<<j.vel.length()*3.6<<'\n';
            }
        }
        require(next==r.samples.size(),"all sight observations evaluated");
        // An inverted exit settles at a different pitch offset. Require the
        // ring to remain within 2 pixels of its post-manoeuvre value AND pitch
        // rate to stay below 1 degree/s, through the entire 5 s observation.
        int first=end;
        while(first>0 && std::abs(ySeries[first-1]-ySeries.back())<=2 &&
              std::abs(rateSeries[first-1])<=1 && r.begin+(first-1)*dt>=release) --first;
        const double recovery=r.begin+first*dt-release;
        summary<<r.name<<",px,"<<e.count<<','<<e.mean()<<','<<e.peak<<','<<release<<','<<recovery<<','<<ySeries.back()<<'\n';
        std::cout<<r.name<<" MAE "<<e.mean()<<" px, peak "<<e.peak<<" px, settled "<<recovery<<" s\n";
        const std::array<double,3> limits={2.90,1.10,2.10};
        require(e.mean()<limits[n++]&&e.peak<8.&&recovery<2.5,"pitch reference "+r.name);
    }
    auto angles=report(out/"turn-roll.csv");
    angles<<"key,elapsed_seconds,observation_deg,simulated_deg,error_deg\n";
    Score turn,roll;
    j.reset({0,0,600});
    double angle=0,origin=0;
    for(int tick=-90;tick<=static_cast<int>(refs.heading.size()-1)*120/refs.turnHz;++tick) {
        if(tick>=0&&tick%(120/refs.turnHz)==0) {
            const auto i=tick/(120/refs.turnHz);
            if(i) angle+=turnAngle((refs.heading[i]-refs.heading[i-1])*rad);
            const double model=turnAngle(std::atan2(j.rot.forward().y,j.rot.forward().x));
            const double offset=turnAngle(model-angle);
            if(i==0) origin=offset;
            const double error=turnAngle(offset-origin)/rad;
            turn.sample(error);
            angles<<"D,"<<tick*dt<<','<<angle/rad<<','<<angle/rad+error<<','<<error<<'\n';
        }
        JetInput u;u.yaw=1;j.step(u);
    }
    j.reset({0,0,600},Quat::euler(0,0,refs.bank[0]*rad));
    for(int tick=0;tick<=static_cast<int>(refs.bank.size()-1)*120/refs.rollHz;++tick) {
        if(tick%(120/refs.rollHz)==0) {
            const double b=std::atan2(-j.rot.right().z,j.rot.up().z)/rad;
            const double ref=refs.bank[tick/(120/refs.rollHz)];
            roll.sample(b-ref);
            angles<<"Q,"<<tick*dt<<','<<ref<<','<<b<<','<<b-ref<<'\n';
        }
        JetInput u;
        const double frame=(tick+.5)*.5;
        u.view=tick==0; u.roll=frame>=5&&frame<23?-1:0;
        u.throttle=frame<64?1:0; u.boost=frame>=35&&frame<55;
        j.step(u);
    }
    summary<<"turn,deg,"<<turn.count<<','<<turn.mean()<<','<<turn.peak<<",,,\n";
    summary<<"roll,deg,"<<roll.count<<','<<roll.mean()<<','<<roll.peak<<",,,\n";
    std::cout<<"D heading MAE "<<turn.mean()<<" deg, Q bank MAE "<<roll.mean()<<" deg\n";
    require(turn.mean()<1.2 && roll.mean()<.65,"turn or bank observation regression");
}

void testMode(Jet j,const fs::path& out) {
    auto trace=report(out/"mode.csv");
    trace<<"case,tick,seconds,Z,input_boost,mode,blend,cool_s,x,y,z,vx,vy,vz,kmh,rpm,thrust,heat,qw,qx,qy,qz\n";
    const std::array<std::string,4> tags={"level","boost","climb","bank"};
    for(int k=0;k<4;++k) {
        j.reset({0,0,600},Quat::euler(0,k==2?20*rad:0,k==3?55*rad:0));
        JetInput u;
        u.boost=k==1;
        for(int i=0;i<120;++i) j.step(u);
        Jet control=j;
        bool target=false;
        double expect=0;
        for(int i=0;i<720;++i) {
            const auto before=j;
            JetInput single=u;
            single.mode=i==0||i==60||i==150||i==355;
            if(i==0||i==355)target=!target;
            // A hold has one rising edge. Two early attempts must be rejected.
            u.mode=single.mode||i<45||(i>=60&&i<145)||(i>=150&&i<350)||(i>=355&&i<610);
            j.step(u);control.step(single);
            expect=sat(expect+(target?1.:-1.)*dt/1.55);
            if(expect<1.e-9)expect=0;
            if(expect>1.-1.e-9)expect=1;
            const int left=i<185?0:i<355?std::max(0,329-i):i<540?0:std::max(0,684-i);
            require(close(j.cool,left*dt)&&j.switchBlocked==(i==60||i==150),"cooldown or interlock");
            const auto goal=target?(expect==1?JetMode::Hover:JetMode::Entering):
                                   (expect==0?JetMode::Cruise:JetMode::Leaving);
            require(j.mode==control.mode&&j.cool==control.cool&&j.blend==control.blend&&
                    (j.vel-control.vel).length()==0&&(j.pos-control.pos).length()==0&&
                    j.heat==control.heat&&same(j.rot,control.rot),"held Z auto-repeated");
            require(j.mode==goal&&j.blend==expect&&j.vertical==target,"flight.js transition state");
            require((j.pos-before.pos-j.vel*dt).length()<1.e-9,"position continuity");
            require(std::abs(j.heat-before.heat)<=dt/4.+1.e-10,"heat discontinuity");
            require(!target||!j.boost,"boost while entering vertical flight");
            const bool engine=j.cfg.legacyConversion?(!target&&expect==0):expect<1.;
            require(engine?j.rpm>0:j.rpm==0,"engine spool through VTOL");
            trace<<tags[k]<<','<<i+1<<','<<(i+1)*dt<<','<<u.mode<<','<<u.boost<<','<<modeName(j.mode)
                 <<','<<j.blend<<','<<j.cool<<','<<j.pos.x<<','<<j.pos.y<<','<<j.pos.z<<','<<j.vel.x<<','<<j.vel.y<<','<<j.vel.z
                 <<','<<j.vel.length()*3.6<<','<<j.rpm<<','<<j.thrust<<','<<j.heat<<','<<j.rot.w<<','<<j.rot.x<<','<<j.rot.y<<','<<j.rot.z<<'\n';
        }
        require(j.mode==JetMode::Cruise&&j.blend==0,"return to cruise");
    }
    // Stored transition never replaces craft timing. Cooldown is independent.
    j.cfg.transition=.775;j.cfg.cooldown=.375;j.reset({});
    JetInput u;u.mode=true;
    for(int i=0;i<93;++i)j.step(u);
    require(j.mode==JetMode::Entering&&close(j.blend,.5)&&!j.cool,"legacy P3 timing override");
    const auto pose=j.pos;
    for(int f=0;f<100;++f)(void)j.camera(f/100.);
    require(close(j.blend,.5)&&(j.pos-pose).length()==0,"pause mutated state");
    for(int i=0;i<340;++i)j.step(u);
    require(j.mode==JetMode::Hover&&j.cool==0,"held key auto-repeated");
    j.step({});j.step(u);
    require(j.mode==JetMode::Leaving,"released and pressed again");
    j.reset({});
    require(j.mode==JetMode::Cruise&&j.cool==0&&j.blend==0&&j.heat==0&&
            j.ticks==0&&!j.pilot,"reset kept transition data");
    u.mode=true;j.step(u);j.step({});j.step(u);
    require(j.vertical&&j.mode==JetMode::Entering&&j.switchBlocked,"mid-transition reversal");
    for(int i=0;i<183;++i)j.step(u);
    require(j.mode==JetMode::Hover&&close(j.cool,.375),"cooldown starts on completion");
    j.step({});j.step(u);
    require(j.switchBlocked&&j.vertical,"cooldown allowed reversal");
    for(int i=0;i<55;++i)j.step(u);
    require(j.mode==JetMode::Hover&&!j.cool,"deferred Z on held key");
    j.step({});j.step(u);
    require(j.mode==JetMode::Leaving,"fresh press after cooldown");
}
void testSpeed(Jet j) {
    j.reset({0,0,600});
    JetInput u;
    for(double speed:{320.4,350.,450.}) {
        u.throttle=speed>330?1:0;u.boost=speed>400;
        for(int t=0;t<400;++t) j.step(u);
        const Vec3 start=j.pos;
        for(int t=0;t<120;++t) j.step(u);
        require(close(j.vel.length()*3.6,speed,1.e-6) && close((j.pos-start).length()*3.6,speed,1.e-6),
                "speed and distance mismatch");
    }
    for(int i=0;i<80;++i) j.step(u);
    require(j.hot&&j.heat==1&&!j.boost,"five-second burn limit");
    for(int i=0;i<480;++i) j.step({});
    require(!j.hot&&j.heat==0&&!j.boost,"four-second recovery");
    std::cout<<"Level trim/W/boost verified at 320.4, 350, 450 km/h by displacement and velocity\n";
}

void testCameras(Jet j,const fs::path& out) {
    auto log=report(out/"camera.csv");
    log<<"phase,tick,width,height,vfov,hfov,pilot,zoom,x,y,z,qw,qx,qy,qz,aim_x,aim_y,aim_z,aspect_error_px\n";
    double worst=0;
    auto measure=[&](const char* phase,int tick,const Camera& c,double w,double h) {
        double x=0,y=0,s=0,t=0;
        const auto axis=c.pos+c.rot.forward()*150.;
        require(c.project(axis+c.rot.right()*20,w,h,x,y)&&c.project(axis+c.rot.up()*20,w,h,s,t),
                "circle projection");
        const double e=std::abs((x-s)-(y-t));
        worst=(std::max)(worst,e);
        require(e<1.e-7,"aspect ratio distortion");
        require(!c.project(c.pos-c.rot.forward(),w,h,x,y),"behind-camera rejection");
        require(close(std::tan(.5*c.hfov(w/h)*rad),std::tan(.5*c.vfov*rad)*w/h),"FOV conversion");
        if(tick%10==0) log<<phase<<','<<tick<<','<<w<<','<<h<<','<<c.vfov<<','<<c.hfov(w/h)<<','<<c.pilot<<','<<c.zoom
            <<','<<c.pos.x<<','<<c.pos.y<<','<<c.pos.z<<','<<c.rot.w<<','<<c.rot.x<<','<<c.rot.y<<','<<c.rot.z
            <<','<<c.aimDir.x<<','<<c.aimDir.y<<','<<c.aimDir.z<<','<<e<<'\n';
    };
    for(double tilt:{-89.999,-60.,-30.,30.,60.,89.999}) for(double elevation:{0.,90.,105.,179.}) {
        j.reset({0,0,600},Quat::euler(.1,elevation*rad,tilt*rad));
        JetInput u;u.view=true;
        j.step(u);
        for(double a:{0.,.5,1.}) {
            const auto c=j.camera(a);
            require(c.pilot && same(c.rot,c.bodyRot),"first frame cockpit bank");
            require((c.pos-c.bodyPos-c.bodyRot.rotate({4.8613633,0,.83875435})).length()<1.e-9,
                    "eye alignment");
            require(close(c.vfov,65.),"default seat FOV");
            measure("seat",0,c,1920,1080);
            for(double side:{-.256497,.256497}) {
                double x=0,y=0;
                require(c.project(c.cabinOrigin()+(c.bodyRot*c.cabinRotation).rotate({.459874,side,-.415654}),1920,1080,x,y)
                        &&x>0&&x<1920&&y>1080,"dark instrument panel pulled into field of view");
            }
        }
        j.step(u);require(j.pilot,"held C repeats");
    }
    j.reset({0,0,600});
    Jet quiet=j;
    j.cfg.shake=true;
    bool inverted=false;
    for(int tick=0;tick<1500;++tick) {
        JetInput u;
        u.pitch=tick<700?1.:-1.;
        u.roll=tick>800&&tick<1000?1.:0.;
        u.zoom=tick>=240&&tick<460;
        u.view=tick==700||tick==1120;
        u.boost=tick<420;
        const Vec3 oldPos=j.pos;
        j.step(u);quiet.step(u);
        if(j.rot.up().z<-.95) inverted=true;
        require((j.pos-quiet.pos).length()==0&&same(j.rot,quiet.rot),"shake displaced aircraft");
        const auto c=j.camera(.37),a=quiet.camera(.37);
        require((c.aimOrigin-a.aimOrigin).length()==0&&(c.aimDir-a.aimDir).length()==0,"shake displaced aim ray");
        require((c.bodyPos-mix(oldPos,j.pos,.37)).length()<1.e-12,"temporal alignment");
        require(close(c.bodyRot.length2(),1)&&close(c.rot.length2(),1),"normalised orientation");
        measure("loop",tick,c,1920,1080);
        measure("loop",tick,c,2520,1080);
        measure("resize",tick,c,923+(tick%118),697+(tick%97));
    }
    require(inverted,"loop did not invert");
    j.cfg.shake=false;
    for(bool pilot:{false,true}) {
        j.reset({0,0,600});
        JetInput u;u.view=pilot;j.step(u);
        quiet=j;
        u={};u.look=true;u.dx=12;u.dy=-3;
        JetInput axis=u;axis.look=false;
        for(int t=0;t<40;++t){j.step(u);quiet.step(pilot?JetInput{}:axis);}
        require(!same(j.camera().rot,quiet.camera().rot),"observation view not responding");
        require(j.rear!=pilot&&j.camera().rear!=pilot,"seat free look vs exterior rear view");
        require((j.camera().aimDir-quiet.camera().aimDir).length()==0,"look changed unshaken ray");
        for(int t=0;t<29;++t) { j.step({}); quiet.step({}); }
        require(same(j.camera().rot,quiet.camera().rot) && (j.vel-quiet.vel).length()==0,"free look failed to return");
    }
    std::cout<<"24 cockpit entries, loop/shoulder/V/shake/resize, peak unequal axis "<<worst<<" px\n";
}
void testInputs(Jet j) {
    j.reset({0,0,600});JetInput u;
    double sum=0;u.dy=60;
    for(int i=0;i<1800;++i) {
        j.step(u);
        require(j.pitchRate<=32*rad+1e-8,"pitch mouse rate");
        sum+=j.pitchRate*dt/rad;
    }
    require(sum>360,"accumulated pitch constraint");
    u.dy=-60;j.step(u);require(j.pitchRate<0,"mouse reversal left a backlog");
    j.reset({});u={};u.dx=3;
    for(int i=0;i<240;++i) j.step(u);
    require(j.yawRate>0&&j.yawRate<21.7*rad&&j.rollRate==0,"fine yaw");
    j.cfg.autoLevel=true;j.reset({},Quat::euler(0,.24,.73));
    j.step({});
    require(close(std::asin(j.rot.forward().z),.24*std::exp(-.08*.82*dt)),"profile level 8 pitch");
    j.cfg.level=100;j.reset({},Quat::euler(0,.24,.73));
    for(int i=0;i<530;++i) j.step({});
    require(j.rot.up().z>.9999,"auto-level");
    j.cfg.autoLevel=false;
    for(int id:{1,2,3}) {
        j.cfg.aircraft=id;j.reset({0,0,400});
        require(j.mode==JetMode::Hover&&j.vel.length()==0,"rotor spawn");
        u={};u.mode=true;u.throttle=1;
        for(int i=0;i<120;++i) j.step(u);
        if(id<3) {
            require(j.mode==JetMode::Hover && j.pos.z>402,"rotor lift");
            u.mode=false;u.roll=1;u.yaw=-1;
            for(int i=0;i<70;++i) j.step(u);
            require(j.yawRate<0&&j.rollRate>0,"rotor axes");
        } else {
            require(j.mode==JetMode::Cruise&&j.cool==0,"CSV-35 transition should stay independent");
            u.mode=false;u.boost=true;for(int i=0;i<1440;++i) j.step(u);
            require(!j.boost&&close(j.vel.length()*3.6,319.,1.e-5),"transport governor");
        }
    }
    std::cout<<"Continuous mouse travel "<<sum<<" deg, auto-level, MH6/AH64/CSV-35 controls verified\n";
}
void testFrames(Jet j,const fs::path& out) {
    auto frames=report(out/"frame-rates.csv");
    frames<<"hz,steps,seconds,x,y,z,qw,qx,qy,qz,position_error_m,rotation_error_deg\n";
    Jet baseline;
    struct Pose { Vec3 pos,vel; Quat rot; double blend,heat,cool; };
    std::vector<Pose> trail;
    for(int hz:{30,60,120,144}) {
        j.reset({-698,0,600});
        int pending=0,tick=0;
        for(int frame=0;frame<hz*12;++frame) {
            pending+=120;
            while(pending>=hz) {
                JetInput u;
                u.throttle=tick<420?1.:0.;u.boost=tick>=110&&tick<340;
                u.yaw=tick<450?.6:tick<981?-.35:.2;
                u.pitch=tick<120?.5:tick<230?-.68:.08;
                u.roll=tick>=310&&tick<403?1.:0.;
                u.view=tick==92||tick==415;
                u.mode=tick==410||tick==530||tick==832;
                u.zoom=tick>=220&&tick<504;
                u.dx=tick%7-3;u.dy=tick%5-2;
                j.step(u);
                if(hz==30) trail.push_back({j.pos,j.vel,j.rot,j.blend,j.heat,j.cool});
                else {
                    const Pose& ref=trail.at(tick);
                    require((j.pos-ref.pos).length2()==0 && (j.vel-ref.vel).length2()==0 &&
                        same(j.rot,ref.rot) && j.blend==ref.blend && j.heat==ref.heat &&
                        j.cool==ref.cool,"per-tick frame scheduling changed simulation");
                }
                ++tick;
                pending-=hz;
            }
            const auto c=j.camera(double(pending)/hz);
            require(c.pos.valid(),"finite interpolated camera");
        }
        if(hz==30) baseline=j;
        const double distance=(j.pos-baseline.pos).length();
        const auto relative=(baseline.rot.conj()*j.rot).unit();
        const double angle=2*std::atan2(std::hypot(relative.x,relative.y,relative.z),std::abs(relative.w))/rad;
        frames<<hz<<','<<tick<<','<<tick*dt<<','<<j.pos.x<<','<<j.pos.y<<','<<j.pos.z<<','
              <<j.rot.w<<','<<j.rot.x<<','<<j.rot.y<<','<<j.rot.z<<','<<distance<<','<<angle<<'\n';
        require(tick==1440&&distance==0&&angle<1.e-10,"physics depends on render rate");
    }
    std::cout<<"Identical 1440-step traces at 30, 60, 120, 144 Hz render schedules\n";
}
} // namespace

void rotorPitchSweep(const Jet& original,const fs::path& out){
    auto log=report(out/"rotor-support.csv");
    log<<"aircraft,source_lift,initial_pitch_deg,secs,observed_pitch_deg,rpm,xy_mps,z_mps,rise_m\n";
    for(int aircraft:{1,2})for(int pitch:{15,0,-15,-20,-30,-40,-45,-50,-55,-60,-65,-75,-85}){
        double slopes[2]{};
        for(int option:{0,1}){
            Jet j=original;
            j.cfg=JetConfig{};j.cfg.aircraft=aircraft;j.cfg.steepLift=option!=0;
            j.reset({0.,0.,400.},Quat::euler(0,pitch*rad,0.),0.);
            JetInput u;u.throttle=1.;
            for(int i=1;i<=1200;++i){
                j.step(u);
                if(i%120==0)log<<aircraft<<','<<option<<','<<pitch<<','<<i/120<<','
                    <<std::asin(j.rot.forward().z)/rad<<','<<j.rpm<<','<<std::hypot(j.vel.x,j.vel.y)
                    <<','<<j.vel.z<<','<<j.pos.z-400.<<'\n';
                require(j.vel.valid()&&j.pos.valid(),"rotor finite");
            }
            slopes[option]=j.vel.z;
        }
        if(pitch>=-15)require(close(slopes[0],slopes[1])&&slopes[1]>0,"+/-15 hover band");
        if(pitch<=-60)require(slopes[1]<slopes[0]&&slopes[1]<0,"W overrides tilt curve");
    }
}
int main(int argc,char** argv) {
    try {
        const fs::path data=argc>1?argv[1]:"AirshiftUE/Content/Flight/curves.dat";
        const fs::path replay=argc>2?argv[2]:"AirshiftUE/Reports/jet/replay.tsv";
        const fs::path output=argc>3?argv[3]:"AirshiftUE/Reports/jet";
        fs::create_directories(output);
        std::cout<<std::fixed<<std::setprecision(6);
        Jet j;
        require(j.load(data),"flight data load");
        require(!j.load(replay)&&j.loaded(),"invalid file replaced flight data");
        playback(j,read(replay),output);
        testMode(j,output);
        testSpeed(j);
        testCameras(j,output);
        testInputs(j);
        testFrames(j,output);
        rotorPitchSweep(j,output);
        std::cout<<"PASS Jet (C++20 core, no renderer): "<<assertions<<" assertion evaluations\n";
    } catch(const std::exception& err) {
        std::cerr<<"FAIL Jet: "<<err.what()<<'\n';
        return 1;
    }
    return 0;
}
