// Numeric comparison against four families of handed-off rotor observations.
// No replay data enters the simulator's flight profiles or production code.
#include "Jet.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace air {
struct FlightComparison {
    static void setAngles(Jet& j,double heading,double pitch,double bank) {
        j.heading=heading;j.anglePitch=pitch;j.bank=bank;
        j.rot=Quat::euler(heading,pitch,bank);
    }
    static void pitchOnly(Jet& j,double value) {setAngles(j,j.heading,value,j.bank);}
    static double chaseRoll(const Jet& j) {return j.bank-j.optics.viewBank;}
    static void advance(Jet& j,const JetInput& u,bool drift) {
        j.previous=j.snapshot();
        ++j.ticks;
        if(drift)j.propulsion(u,j.pos.z);
        else {j.attitude(u,{});j.opticsEnd(false,0); }
    }
};
}

namespace fs = std::filesystem;
using namespace air;

namespace {
constexpr int hz=120;
static_assert(dt==1./hz);
using Sample=std::array<double,5>;

void require(bool ok,const std::string& label) {
    if(!ok) throw std::runtime_error(label);
}
struct Hold { char key; int first,stop; };
struct Run {
    std::string group,name,craft;
    bool pilot=false;
    double start=0;
    int stride=0,width=0,count=0;
    std::vector<Hold> holds;
    std::vector<Sample> observations;
    std::array<double,4> crossings{};
    JetInput input(int tick) const {
        JetInput u;
        for(const auto& h:holds) if(tick>=h.first && tick<h.stop) {
            if(h.key=='W') u.throttle=1;
            else if(h.key=='A') u.yaw-=1;
            else if(h.key=='D') u.yaw+=1;
            else if(h.key=='Q') u.roll-=1;
            else if(h.key=='E') u.roll+=1;
        }
        return u;
    }
};
std::vector<Run> parse(const fs::path& path) {
    std::ifstream in(path);
    std::string text;
    require(bool(std::getline(in,text)) && text=="ASROTOR\t1\t120","rotor fixture header");
    std::vector<Run> runs;
    Run r;
    bool active=false,markers=false;
    std::set<std::string> names;
    std::map<std::string,int> groups;
    int total=0;
    while(std::getline(in,text)) {
        std::istringstream row(text);
        std::string tag;
        row>>tag;
        if(tag=="RUN") {
            require(!active,"unterminated run");
            active=true;
            markers=false;
            r=Run{};
            row>>r.group>>r.name>>r.craft>>r.pilot>>r.start>>r.stride>>r.width>>r.count;
            require(r.craft=="scout" || r.craft=="heavy","unknown aircraft");
            require(names.insert(r.name).second && r.name.find_first_not_of(
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==std::string::npos,
                "duplicate or invalid track");
            require(r.count>1 && r.count<10000 && (r.stride==4 || r.stride==6 || r.stride==8)
                && r.width==(r.group=="drift"?5:r.group=="keys" && r.pilot?3:1)
                && std::isfinite(r.start),"bad track metadata");
        } else if(tag=="HOLD" && active) {
            Hold h{};
            row>>h.key>>h.first>>h.stop;
            require(std::string("ADQEW").find(h.key)!=std::string::npos && h.first>=0 && h.first<h.stop
                && h.stop<=r.stride*r.count,"bad half-open key span");
            r.holds.push_back(h);
        } else if(tag=="CROSS" && active) {
            require(!markers && r.group=="roll","misplaced roll markers");
            double prior=0;
            for(double& v:r.crossings) {
                row>>v;
                require(std::isfinite(v) && v>prior,"roll markers out of order");
                prior=v;
            }
            markers=true;
        } else if(tag=="OBS" && active) {
            int tick=-1;
            Sample s{};
            row>>tick;
            require(tick==static_cast<int>(r.observations.size())*r.stride,"observation tick mismatch");
            for(int i=0;i<r.width;++i) {
                row>>s[i];
                require(std::isfinite(s[i]),"nonfinite observation");
            }
            r.observations.push_back(s);
        } else if(tag=="END" && active) {
            require(static_cast<int>(r.observations.size())==r.count && markers==(r.group=="roll"),
                    "incomplete observation stream");
            require((r.group=="drift")==r.holds.empty(),"incomplete input stream");
            ++groups[r.group];
            total+=r.count;
            runs.push_back(std::move(r));
            active=false;
        } else throw std::runtime_error("unknown or misplaced fixture row");
        require(!row.fail(),"bad fixture token");
        std::string extra;
        require(!(row>>extra),"trailing fixture token");
    }
    const std::map<std::string,int> expected{{"roll",1},{"keys",3},{"heavyRoll",4},{"drift",3}};
    require(!active && groups==expected && total==850,"expected four families and 850 rotor samples");
    return runs;
}

double yaw(Quat q) {
    const auto f=q.forward();
    return std::atan2(f.y,f.x);
}
double bank(Quat q) { return std::atan2(-q.right().z,q.up().z); }
double arc(double degrees) { return std::remainder(degrees,360.); }
Quat driftAttitude(const Sample& v) { return Quat::euler(v[4]*rad,v[2]*rad,v[3]*rad); }
Vec3 legacyVelocity(const Sample& v) { return {-v[1],v[0],0}; }

struct Metric {
    std::string family,track,variant,channel,unit;
    std::vector<double> absolute;
    double squares=0,base=0;
    void add(double error,double stationary) {
        require(std::isfinite(error) && std::isfinite(stationary),"invalid comparison");
        absolute.push_back(std::abs(error));
        squares+=error*error;
        base+=std::abs(stationary);
    }
    void write(std::ostream& stream) const {
        require(!absolute.empty(),"empty comparison");
        auto sorted=absolute;
        std::sort(sorted.begin(),sorted.end());
        double sum=0;
        for(double x:sorted) sum+=x;
        const auto n=sorted.size();
        const auto count=static_cast<double>(n);
        stream<<family<<','<<track<<','<<variant<<','<<channel<<','<<unit<<','<<n<<','
              <<sum/count<<','<<std::sqrt(squares/count)<<','<<sorted[(95*n-1)/100]<<','
              <<sorted.back()<<','<<absolute.back()<<','<<base/count<<'\n';
    }
};

struct Reports {
    std::ostringstream details,crossing;
    std::map<std::string,Metric> tracks,groups;
    explicit Reports() {
        details<<std::setprecision(17)<<"family,track,variant,channel,unit,source_s,local_s,observed,simulated,abs_error,stationary_error\n";
        crossing<<std::setprecision(17)<<"track,roll_deg,observed_s,simulated_s,error_s,reached\n";
    }
    void record(const Run& run,const std::string& variant,const std::string& channel,
                const std::string& unit,int tick,double observed,double result,double error,double stationary) {
        require(std::isfinite(observed) && std::isfinite(result),"nonfinite value");
        const auto id=run.group+"/"+variant+"/"+channel;
        const auto add=[&](Metric& m,const std::string& track) {
            if(m.absolute.empty()) {
                m.family=run.group;
                m.track=track;
                m.variant=variant;
                m.channel=channel;
                m.unit=unit;
            }
            m.add(error,stationary);
        };
        add(tracks[id+"/"+run.name],run.name);
        add(groups[id],"all");
        details<<run.group<<','<<run.name<<','<<variant<<','<<channel<<','<<unit<<','
               <<run.start+dt*tick<<','<<dt*tick<<','<<observed<<','<<result<<','
               <<std::abs(error)<<','<<std::abs(stationary)<<'\n';
    }
    void angle(const Run& r,const std::string& variant,const std::string& label,int tick,
               double observed,double actual,double seed) {
        record(r,variant,label,"deg",tick,observed,actual,arc(actual-observed),arc(seed-observed));
    }
    static std::string metrics(const std::map<std::string,Metric>& table) {
        std::ostringstream out;
        out<<std::setprecision(17)<<"family,track,variant,channel,unit,n,mae,rmse,p95,peak,final_abs,stationary_mae\n";
        for(const auto& pair:table) pair.second.write(out);
        return out.str();
    }
    std::map<std::string,std::string> reports() const {
        return {{"samples.csv",details.str()},{"tracks.csv",metrics(tracks)},
                {"groups.csv",metrics(groups)},{"roll_crossings.csv",crossing.str()}};
    }
};

// For seat observations only, input vertical mouse counts were never supplied.
// Run both the unaided key stream and a pitch-conditioned comparison. No later
// measured yaw, bank or velocity is fed back into either key replay.
void replay(const Jet& initial,const Run& r,Reports& out,bool proxy=false) {
    Jet j=initial;
    j.cfg=JetConfig{};
    j.cfg.aircraft=r.craft=="scout"?1:2;
    const bool roll=r.group=="roll", drift=r.group=="drift", keys=r.group=="keys";
    const auto& seed=r.observations.front();
    require(!proxy || (keys && r.pilot),"invalid proxy");
    Quat pose;
    if(drift) pose=driftAttitude(seed);
    else if(keys) pose=Quat::euler(seed[0]*rad,seed[1]*rad,seed[2]*rad);
    else if(roll) pose=Quat::euler(0,-.31,0); // comparison trial initial pose, not a measurement
    j.reset({0,0,400},pose,0);
    j.pilot=r.pilot;
    if(drift) j.vel=legacyVelocity(seed);
    if(roll) {
        j.throttle=1;
        j.vel={6,0,14}; // original comparison convention in the new coordinate frame
    }
    std::array<double,4> crossed{};
    double integrated=0;
    int marker=0;
    const int last=r.stride*(r.count-1);
    const int finish=roll?5*hz/2:last;
    for(int tick=0;tick<=finish;++tick) {
        const int index=std::min(r.count-1,tick/r.stride);
        const auto& sample=r.observations[index];
        const auto& next=r.observations[std::min(index+1,r.count-1)];
        if(drift && tick%r.stride==0) {
            // Hold the recorded attitude for its 1/15 s interval. Velocity is
            // advanced by Jet for the full track from just the initial pair.
            FlightComparison::setAngles(j,sample[4]*rad,sample[2]*rad,sample[3]*rad);
        }
        if(proxy) {
            const double t=double(tick%r.stride)/r.stride;
            FlightComparison::pitchOnly(j,mix(sample[1],next[1],t)*rad);
        }
        if(tick<=last && tick%r.stride==0) {
            if(roll) {
                out.record(r,"hold","integrated_roll","deg",tick,sample[0],integrated,
                           integrated-sample[0],seed[0]-sample[0]);
            } else if(keys) {
                const std::string type=proxy?"pitch_proxy":"keys_only";
                out.angle(r,type,"heading",tick,sample[0],yaw(j.rot)/rad,seed[0]);
                if(r.pilot) out.angle(r,type,"bank",tick,sample[2],bank(j.rot)/rad,seed[2]);
            } else if(drift) {
                const auto ref=legacyVelocity(sample);
                const auto start=legacyVelocity(seed);
                const double err=std::hypot(j.vel.x-ref.x,j.vel.y-ref.y);
                const double fixed=std::hypot(start.x-ref.x,start.y-ref.y);
                out.record(r,"attitude_held","velocity_error_norm","m/s",tick,0,err,err,fixed);
                out.record(r,"attitude_held","sim_x","m/s",tick,ref.x,j.vel.x,j.vel.x-ref.x,start.x-ref.x);
                out.record(r,"attitude_held","sim_y","m/s",tick,ref.y,j.vel.y,j.vel.y-ref.y,start.y-ref.y);
            } else if(r.pilot) {
                out.angle(r,"cockpit","bank",tick,sample[0],bank(j.rot)/rad,seed[0]);
            } else {
                // flight-comparison.js:109 compares bank-viewBank. Preserve
                // that reference alongside the stabilised UE render result.
                out.angle(r,"source_chase","relative_bank",tick,sample[0],FlightComparison::chaseRoll(j)/rad,seed[0]);
                auto rendered=j.camera();
                j.frameView(rendered,1.);
                const auto relative=rendered.rot.conj()*j.rot;
                out.angle(r,"chase_camera","relative_bank",tick,sample[0],bank(relative)/rad,seed[0]);
                out.angle(r,"chase_body_diagnostic","bank",tick,sample[0],bank(j.rot)/rad,seed[0]);
            }
        }
        if(tick==finish) break;
        auto u=r.input(tick);
        if(roll && tick>last) u.throttle=1;
        FlightComparison::advance(j,u,drift);
        require(j.ticks==static_cast<std::uint64_t>(tick)+1 && j.mode==JetMode::Hover &&
                j.pos.valid() && j.vel.valid() && std::abs(j.rot.length2()-1)<1e-8 &&
                std::isfinite(j.rpm) && std::isfinite(j.rollRate),"nonfinite or invalid rotor state");
        if(roll) {
            const double prior=integrated;
            integrated+=j.rollRate*dt/rad;
            if(marker<4 && integrated>=90.*(marker+1)) {
                require(integrated>prior,"invalid roll crossing");
                crossed[marker]=dt*(tick+(90.*(marker+1)-prior)/(integrated-prior));
                ++marker;
            }
        }
    }
    if(roll) {
        require(integrated>0 && marker>0,"right roll command produced no positive quarter turn");
        for(int i=0;i<4;++i) {
            out.crossing<<r.name<<','<<90*(i+1)<<','<<r.crossings[i]<<',';
            if(crossed[i]) out.crossing<<crossed[i]<<','<<crossed[i]-r.crossings[i]<<",1\n";
            else out.crossing<<",,0\n";
        }
    }
}

std::map<std::string,std::string> score(const Jet& initial,const std::vector<Run>& runs) {
    Reports out;
    for(const auto& r:runs) {
        replay(initial,r,out);
        if(r.pilot && r.group=="keys") replay(initial,r,out,true);
    }
    require(out.groups.size()==12,"missing channel group");
    return out.reports();
}

} // namespace

int main(int argc,char** argv) {
    try {
        require(argc==4,"TestRotorReplay <curves.dat> <rotor.tsv> <new report directory>");
        Jet initial;
        require(initial.load(argv[1]),"could not load curves.dat");
        const auto runs=parse(argv[2]);
        const auto results=score(initial,runs);
        require(results==score(initial,runs),"replay nondeterminism");
        const fs::path folder=argv[3];
        for(const auto& [name,body]:results) {
            require(!body.empty() && !fs::exists(folder/name),"report exists or empty result, choose a new run");
        }
        fs::create_directories(folder);
        for(const auto& [name,body]:results) {
            std::ofstream file(folder/name,std::ios::binary);
            file.exceptions(std::ios::badbit|std::ios::failbit);
            file<<body;
            file.close();
        }
        std::cout<<"Fit diagnostics are in tracks.csv and groups.csv. Chase geometry is scored separately.\n";
        std::cout<<"PASS RotorReplay: 4 families, 11 tracks, 850 source observations, deterministic at 120 Hz\n";
        return 0;
    } catch(const std::exception& ex) {
        std::cerr<<"RotorReplay: "<<ex.what()<<'\n';
        return 1;
    }
}
