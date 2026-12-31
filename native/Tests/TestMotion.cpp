// Airshift | motion optics regression, independent of the UE renderer.
// Compare the exact same controls against a saved build and the current code.
// See Docs/MOTION.md for arguments, fixture provenance and units.
#include "Jet.h"
#include "FlightModels.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
using namespace air;
namespace fs=std::filesystem;
using std::abs;
using std::max;
constexpr double height=1080.;
int checks=0;
void require(bool ok,const char* err){
    ++checks;
    if(!ok)throw std::runtime_error(err);
}
struct Range {
    double low=1.e50,high=-1.e50;
    void add(double x){low=std::min(x,low);high=max(x,high);}
    double span()const{return high-low;}
};
struct XY {double x,y;};
Vec3 localEye(const Camera& c){return c.bodyRot.conj().rotate(c.pos-c.bodyPos);}
double angle(Quat q){
    return 2*std::atan2(std::hypot(q.x,q.y,q.z),abs(q.w))/rad;
}
XY project(const Camera& c,Vec3 p,double w=1920.,double h=height){
    XY pixel{};
    require(c.project(p,w,h,pixel.x,pixel.y),"reference not in front");
    return pixel;
}
using Points=std::vector<Vec3>;
Points points(const fs::path& data,int id){
    const char* names[]={"jet","Viewer_scout","Viewer_heavy","Viewer_transport"};
    Model model;
    require(model.load(data/"Models"/(std::string(names[id])+".asmesh"),id==0),"load airframe");
    const Part* body=model.find("body");
    if(!body)for(const auto& part:model.parts){
        if(part.keys.empty()&&part.flex.empty()&&!part.start&&!part.end&&
           (!body||part.geo.vertices.size()>body->geo.vertices.size()))body=&part;
    }
    require(body&&body->keys.empty()&&body->flex.empty()&&!body->start&&!body->end,"rigid mesh");
    Points result;
    for(const auto& v:body->geo.vertices)result.push_back({v.x,v.y,v.z});
    std::cout<<names[id]<<' '<<body->geo.name<<' '<<result.size()<<" vertices\n";
    return result;
}

// Compare all vertices in the fixed mesh *relative to projected body origin*.
// Translation shared by the sight, airframe and world is measured separately.
// Pixel focal length is independent of aircraft depth. The edge ratio is
// d(tan theta)/d theta relative to centre for the symmetric base frustum.
struct Metrics {
    Range fov,hfov,focal,armX,armY,armZ,sightX,sightY,width,tall,aspect,vertical;
    Range errorX,errorY;
    double rms=0,twist=0,edge=0;
    int count=0;
    std::vector<XY> first;
    void add(const Camera& c,const Points* body,double ratio=16./9.){
        ++count;
        const auto local=localEye(c);
        const double lens=.5*height/std::tan(.5*c.vfov*rad);
        const double slope=.5*ratio*height/lens;
        const auto sight=project(c,c.aimOrigin+c.aimDir*300);
        fov.add(c.vfov);hfov.add(c.hfov(ratio));focal.add(lens);
        armX.add(local.x);armY.add(local.y);armZ.add(local.z);
        sightX.add(sight.x);sightY.add(sight.y);
        // The ASUE mark intentionally follows steering on both axes.
        // Preserve the absolute displacement in the CSV. The motion
        // invariant is the error relative to that mark, verified against
        // the original JS independently in sourceOptics().
        errorX.add(sight.x-960.-height*c.sightX);
        errorY.add(sight.y-height*(.5-c.sightY));
        twist=max(twist,angle(c.bodyRot.conj()*c.rot));
        edge=max(edge,1+slope*slope);
        if(!body)return;
        Range x,y;
        auto center=project(c,c.bodyPos);
        const auto q=c.rot.conj()*c.bodyRot;
        const bool initial=first.empty();
        double sum=0;
        for(size_t i=0;i<body->size();++i){
            // Same rectilinear projection as Camera::project, with the
            // relative body transform factored out of the vertex loop.
            const Vec3 p=q.rotate((*body)[i]-local);
            if(p.x<=0.)throw std::runtime_error("fixed body vertex behind eye");
            const XY uv{960.+height*c.offsetX+lens*p.y/p.x-center.x,
                        height*(.5-c.offsetY)-lens*p.z/p.x-center.y};
            x.add(uv.x);y.add(uv.y);
            if(initial)first.push_back(uv);
            const double dx=uv.x-first[i].x,dy=uv.y-first[i].y;
            sum+=dx*dx+dy*dy;
        }
        width.add(x.span());tall.add(y.span());aspect.add(x.span()/y.span());
        vertical.add(y.low+center.y);vertical.add(y.high+center.y);
        rms=max(rms,std::sqrt(sum/double(body->size())));
    }
    void save(std::ostream& log,const std::string& title,bool verify,bool shake=false)const{
        require(count>0,"empty sample window");
        log<<title<<','<<count<<','<<fov.low<<','<<fov.high<<','<<hfov.low<<','<<hfov.high
           <<','<<100.*focal.span()/focal.high<<','<<edge<<','<<armX.span()<<','<<armY.span()
           <<','<<armZ.span()<<','<<twist<<','<<sightX.span()<<','<<sightY.span()<<',';
        if(first.empty())log<<",,,,,,,,";
        else log<<width.low<<','<<width.high<<','<<tall.low<<','<<tall.high<<','
                <<aspect.low<<','<<aspect.high<<','<<rms<<','<<vertical.low<<','<<vertical.high;
        log<<','<<errorX.span()<<','<<errorY.span()<<'\n';
        if(!verify)return;
        require(fov.span()<1.e-8&&focal.span()<1.e-6,"uncommanded magnification");
        require(max({armX.span(),armY.span(),armZ.span()})<1.e-8,"uncommanded dolly");
        require(twist<1.e-7,"uncommanded camera rotation");
        require(errorX.span()<(shake?4.01:1.e-6),"horizontal drift");
        require(errorY.span()<(shake?4.01:1.e-6),"vertical drift");
        const double limit=shake?2.000001:1.e-6;
        require(max({abs(errorX.low),abs(errorX.high),abs(errorY.low),abs(errorY.high)})<limit,
                "absolute sight error");
        if(!first.empty()){
            require(rms<1.e-6,"mesh changes shape in steady view");
            require(width.span()<1.e-6&&tall.span()<1.e-6,"uncommanded body scale");
            require(vertical.low>0.&&vertical.high<height,"dynamic vertical clipping");
        }
    }
};

JetInput script(int tick,bool loop){
    // Match the Win64 optimized reciprocal at the 1.85 and 7.4 s edges.
    const double time=tick*dt;
    auto in=[&](double a,double b){return time>=a&&time<b;};
    JetInput u;
    if(loop){
        u.pitch=in(.5,7.4)?1:0;u.boost=time<6.5;
        u.view=tick==250||tick==592;u.balance=time>7.5;
    }else{
        u.roll=in(.3,1.06)?.69:in(2.48,3.6)?-.69:0;
        u.pitch=in(1.06,1.75)?.58:in(1.85,2.45)?-.64:0;
        u.view=tick==139||tick==373;
        u.zoom=in(3.76,4.96);u.boost=in(3.8,5.6);
        u.look=in(5.55,6.35);u.dx=u.look?2.7:0;u.dy=u.look?-.68:0;
        u.balance=time>6.42;
    }
    return u;
}
std::vector<double> row(const std::string& raw){
    std::istringstream src(raw);
    std::string cell;
    std::vector<double> values;
    while(std::getline(src,cell,','))values.push_back(std::stod(cell));
    require(values.size()>=63,"truncated Win64 flight row");
    return values;
}
struct Job {const char* name;bool loop,shake;};
void replay(Jet j,const Points& mesh,const fs::path& jobs,const Job& job,
            std::ostream& log,std::ostream& frames,std::ostream& samples,bool verify){
    const std::string name=job.name;
    std::ifstream raw(jobs/name/"User"/"Saved"/"Jobs"/name/"evidence"/"frames.csv");
    std::string line;
    require(std::getline(raw,line)&&line.starts_with("frame,sim_s,x,y,z,agl,speed"),"flight fixture");
    j.cfg.shake=job.shake;j.cfg.zoomTap=false;
    j.reset({-698,0,627.5851806005});
    Metrics chase,pilot,shoulder;
    int tick=0;
    double pose=0,ray=0,optics=0,iso=0,host=0;
    while(std::getline(raw,line)){
        const auto v=row(line);
        auto vec=[&](int n){return Vec3{v[n],v[n+1],v[n+2]};};
        auto quat=[&](int n){return Quat{v[n],v[n+1],v[n+2],v[n+3]};};
        const int stop=int(std::lround(v[1]*120));
        require(tick<stop,"non-monotone recording");
        while(tick<stop) {
            j.step(script(tick++,job.loop));
            // The independent ASUE numerical reference is read at 120 Hz
            // before interpolation. Keep the legacy 60 Hz frame below too.
            const auto end=j.camera();
            samples<<name<<','<<job.loop<<','<<tick;
            for(const auto point:{j.pos,j.vel,end.bodyRot.forward(),end.bodyRot.up(),end.aimOrigin,end.aimDir})
                samples<<','<<point.x<<','<<point.y<<','<<point.z;
            samples<<','<<end.sightX<<','<<end.sightY<<'\n';
        }
        // FlightAudit uses the previous fixed tick at integral frame times.
        const Camera c=j.camera(0.);
        const double ratio=v[32]/v[33];
        pose=max({pose,(j.pos-vec(2)).length(),angle(quat(20).conj()*c.bodyRot),abs(j.vel.length()-v[6])});
        ray=max({ray,(vec(24)-c.aimDir).length(),(vec(27)-c.aimOrigin).length()});
        optics=max({optics,(vec(13)-c.pos).length(),angle(quat(16).conj()*c.rot),
                    abs(v[30]-c.vfov),abs(v[31]-c.hfov(ratio)),abs(v[34]-c.offsetX),abs(v[35]-c.offsetY)});
        Camera archived;
        archived.pos=vec(13);archived.rot=quat(16);archived.vfov=v[30];
        archived.offsetX=v[34];archived.offsetY=v[35];
        const auto original=project(archived,vec(27)+vec(24)*300,v[32],v[33]);
        require(std::hypot(original.x-v[36],original.y-v[37])<1.e-6,"archive projection mismatch");
        require((vec(24)-quat(20).forward()).length()<1.e-7,"archive direction mismatch");
        host=max(host,v[40]);iso=max(iso,v[41]);
        require(c.pilot==bool(v[42])&&abs(c.zoom-v[43])<1.e-9,"control phase mismatch");
        const bool forward=dot(c.rot.forward(),c.bodyRot.forward())>1.-1.e-13;
        const char* phase="manual";
        if(forward&&!c.zoom&&!c.pilot){chase.add(c,&mesh,ratio);phase="chase";}
        if(forward&&!c.zoom&&c.pilot){pilot.add(c,nullptr,ratio);phase="cockpit";}
        if(forward&&c.zoom==1&&!c.pilot){shoulder.add(c,nullptr,ratio);phase="shoulder";}
        const auto arm=localEye(c);
        frames<<name<<','<<v[0]<<','<<v[1]<<','<<phase<<','<<v[32]<<','<<v[33]<<','<<c.vfov<<','
              <<c.hfov(ratio)<<','<<arm.x<<','<<arm.y<<','<<arm.z<<','<<c.offsetX<<','<<c.offsetY<<','
              <<angle(c.bodyRot.conj()*c.rot)<<','<<c.zoom<<','<<v[40]<<','<<v[41]<<'\n';
    }
    std::cout<<name<<" ticks="<<tick<<" pose="<<pose<<" ray="<<ray<<" opticsVs010="<<optics
             <<" hostSight010="<<host<<" hostIso010="<<iso<<'\n';
    // The archived executable used a different integrator and emitted
    // along the fuselage. Verify those exact values in baseline mode.
    // The current path has independent JS pose/ray goldens below.
    if(!verify)require(pose<1.e-7&&ray<1.e-7,"Win64 motion or sight ray mismatch");
    require(host<.01&&iso<.01,"Win64 reference projection inconsistent");
    if(!verify)require(optics<1.e-7,"legacy optics mismatch");
    chase.save(log,name+"/chase",verify,job.shake);
    pilot.save(log,name+"/cockpit",verify,job.shake);
    if(!job.loop)shoulder.save(log,name+"/shoulder",verify,job.shake);
}

// Independent fixed-tick samples from the unchanged ASUE 2.1.3 Flight.step,
// aim(), positionEye() and f35n.js. See Docs/RESTORE-CAMERA.md. Inputs below
// match ticks 0..139 of the four JS driver probes, including the cockpit cut.
// These values are observations for the test, never part of the runtime.
void sourceOptics(Jet j) {
    struct Reference { Vec3 origin,dir,up; double x,y; Vec3 cabin; };
    constexpr Reference fixture[]{
        {{64.30949368932976,1.213312736117004,431.48911238850155},
         {.9399983106777943,.3194983603317598,.1196828043964965},
         {-.3411187836316409,.8735134271894052,.3472927698261079},.009241812900695482,.01721840982684971,
         {-.00002359251085442085,.03122230388985262,.01974298905319994}},
        {{-15.46638086023975,-5.901576566507512,428.1997054611471},
         {.6929652611254089,.6813627398253078,.2356776689700233},
         {-.2656429605694149,-.06259421617134472,.9620373078014237},.12402643599263105,-.06555769799772868,
         {.01228725491958593,.01548958324091321,-.001649949227716552}},
        {{-20.78877064011517,-4.413174814029778,430.2936940524727},
         {.8601237072506544,.4371961577957968,.2627674405895513},
         {-.2728064166681932,-.0409964719793408,.9611950625704999},.1120262420977489,.05745691870532425,
         {.01382720296635671,.01555705193288349,-.001027165397579014}},
        {{-38.71214145746242,-8.708140352678592,427.6048546972654},
         {.8978902479316588,.2909041412309658,.330405634461488},
         {-.3220537572282404,-.07762019092470814,.9435340393520446},.05750673208401905,.10920308074293754,
         {.0006367594521281906,.02776550359158368,-.002862809927902478}}
    };
    for(int id=0;id<4;++id) {
        const Reference& source=fixture[id];
        // The JS probe is an archived flight, including its old lift law.
        // Keep validating its exact world-space ray. Current PC collective
        // reprojection against this same ray is covered in TestCollective.
        j.cfg={};j.cfg.aircraft=id;j.cfg.legacyCollective=true;
        j.reset({0,0,430},{},id?0.:89.);
        for(int t=0;t<140;++t) {
            JetInput u;
            u.roll=t>=8&&t<116?1.:t>=126?-1.:0.;
            u.yaw=t>=22;u.pitch=t>=1&&t<132;
            u.throttle=t<92?1.:-1.;
            u.boost=true;u.view=t==125;
            j.step(u,j.pos.z);
            const auto c=j.camera();
            if(t==105) {
                require((c.aimOrigin-source.origin).length()<1.e-7,"ASUE aim origin");
                require((c.aimDir-source.dir).length()<1.e-9,"ASUE aiming direction");
                require((c.aimUp-source.up).length()<1.e-9,"ASUE aiming up");
                const auto mark=project(c,c.aimOrigin+c.aimDir*300.);
                require(abs(mark.x-960.-height*source.x)<1.e-6&&abs(mark.y-height*(.5-source.y))<1.e-6,
                        "ASUE mark placement");
            }
            if(t==125)for(double alpha:{0.,.37,1.}) {
                const auto cut=j.camera(alpha);
                require(cut.pilot&&angle(cut.bodyRot.conj()*cut.rot)<1.e-7,"roll transfer on cockpit cut");
            }
            if(t==139)require((c.cabinShift-source.cabin).length()<1.e-9,"ASUE cabin shift");
        }
    }
}

// Keep the control sequence independent of the camera. Includes heat limiting,
// two mode transitions, pitch reversal, yaw, rolling and a long nose-down hold.
JetInput manoeuvre(int t){
    JetInput u;
    u.boost=t<810||t>1250;
    u.throttle=t<800?1.:-.27;
    u.mode=t==850||t==1230;
    u.pitch=t<100?0.:t<315?1.:t<760?-1.:t<930?.84:t<1290?-.61:.34;
    u.roll=t>=745&&t<985?.81:t>=985&&t<1309?-.42:0;
    u.yaw=t>=702&&t<1040?.8:t>=1040&&t<1296?-.65:0;
    return u;
}
void physics(std::ostream& out,const Jet& j){
    out<<j.cfg.aircraft<<','<<j.ticks<<','<<j.pos.x<<','<<j.pos.y<<','<<j.pos.z
       <<','<<j.vel.x<<','<<j.vel.y<<','<<j.vel.z
       <<','<<j.rot.w<<','<<j.rot.x<<','<<j.rot.y<<','<<j.rot.z
       <<','<<j.pitchRate<<','<<j.yawRate<<','<<j.rollRate<<','<<int(j.mode)<<','<<j.blend<<','<<j.cool
       <<','<<j.rpm<<','<<j.thrust<<','<<j.heat<<','<<j.throttle<<','<<j.boost<<','<<j.hot
       <<','<<j.lift<<','<<j.acceleration<<','<<j.rotorPhase<<'\n';
}
void stress(Jet j,int id,const Points& mesh,std::ostream& log,std::ostream& states,bool verify){
    j.cfg.aircraft=id;j.cfg.zoomTap=false; // This script holds the optical lens open.
    const char* names[]={"jet","scout","heavy","transport"};
    for(int type=0;type<4;++type){
        const bool pilot=type==1,zoom=type==2,shake=type==3;
        j.cfg.shake=shake;
        j.reset({0,0,750});
        Metrics m;
        for(int t=0;t<1500;++t){
            auto u=manoeuvre(t);
            u.view=pilot&&t==0;u.zoom=zoom;
            j.step(u);
            if(type==0)physics(states,j);
            if((zoom&&t<400)||t%3)continue;
            const auto c=j.camera(.37);
            if(zoom)require(abs(c.zoom-1)<1.e-9,"zoom did not reach target");
            m.add(c,(!pilot&&!zoom)?&mesh:nullptr);
        }
        const char* views[]={"chase","cockpit","zoom","shake"};
        m.save(log,std::string(names[id])+"/"+views[type],verify,shake);
    }
}
void limits(Jet j,bool verify){
    j.cfg.zoomTap=false;
    double peak=0,maxZoomReturn=0,maxShake=0,maxFov=0,motionDolly=0,motionFov=0;
    for(int id=0;id<4;++id)for(bool seat:{false,true})for(double fov:{45.,65.,95.,110.}){
        j.cfg.aircraft=id;j.cfg.fov=fov;j.cfg.shake=false;
        j.reset({-546,4905,333},Quat::euler(-.45,91*rad,1.1));
        Jet shaken=j,level=j;shaken.cfg.shake=true;
        level.reset({0,0,650});
        JetInput u;u.view=seat;
        j.step(u);shaken.step(u);level.step(u);
        const auto start=j.camera();
        if(verify&&!seat)require(abs(start.vfov-fov)<1.e-8,"external FOV does not match setting");
        double last=start.vfov;
        for(int n=0;n<960;++n){
            u=manoeuvre(n);u.zoom=n>=50&&n<470;
            j.step(u);shaken.step(u);
            JetInput manual;manual.zoom=u.zoom;
            level.step(manual);
            for(double alpha:{0.,.37,1.}){
                const Camera c=j.camera(alpha),s=shaken.camera(alpha);
                const Camera ref=level.camera(alpha);
                motionDolly=max(motionDolly,(localEye(c)-localEye(ref)).length());
                motionFov=max(motionFov,abs(c.vfov-ref.vfov));
                require(c.pos.valid()&&c.rot.forward().valid()&&c.vfov>0.&&c.vfov<180.,"camera invalid");
                maxFov=max(maxFov,c.vfov);
                const auto aim=c.aimOrigin+c.aimDir*300;
                const auto p=project(c,aim),q=project(s,aim);
                require((s.aimOrigin-c.aimOrigin).length2()==0.&&(s.aimDir-c.aimDir).length2()==0.,
                        "shake moved physical sight");
                if(verify){
                    require(c.vfov==s.vfov&&(s.pos-c.pos).length2()==0.,"shake moved lens");
                    require((u.zoom?c.vfov-last:last-c.vfov)<=1.e-9,"zoom reversed unexpectedly");
                    require(abs(p.x-960.-height*c.sightX)<1.e-6,"sight lateral drift");
                    require(abs(p.y-height*(.5-c.sightY))<1.e-6,"steady convergence");
                }
                maxShake=max(maxShake,std::hypot(q.x-p.x,q.y-p.y));
                const auto axis=c.pos+c.rot.forward()*70.;
                for(double w:{1440.,1920.,2520.,3840.}){
                    const auto a=project(c,axis+c.rot.up()*15.,w);
                    const auto b=project(c,axis+c.rot.right()*15.,w);
                    peak=max(peak,abs((b.x-a.x)-(b.y-a.y)));
                }
                last=c.vfov;
            }
            if(n==469)require(last<start.vfov-10.,"manual zoom ineffective");
        }
        maxZoomReturn=max(maxZoomReturn,abs(last-start.vfov));
        j.reset({-9,407,92});
        require(abs(j.camera().vfov-j.camera(0).vfov)<1.e-10,"lens survived reset");
    }
    std::cout<<"axis_error_px="<<peak<<" released_fov_delta_deg="<<maxZoomReturn
             <<" shake_displacement_px="<<maxShake<<" max_vfov_deg="<<maxFov
             <<" motion_dolly_m="<<motionDolly<<" motion_fov_deg="<<motionFov<<'\n';
    if(verify)require(motionDolly<1.e-7&&motionFov<1.e-8,"motion alters manual zoom path");
    if(verify)require(maxFov<120.,"lens exceeds tested angle");
    require(peak<1.e-7,"non-square projection");
    if(verify)require(maxZoomReturn<1.e-8&&maxShake>.01&&maxShake<=2.,"zoom return or shake amplitude");
}
}
int main(int argc,char** argv){
    try{
        if(argc<3)throw std::invalid_argument("TestMotion Content/Flight output [Saved/Jobs|-] [verify|baseline] [curves.dat]");
        const fs::path data=argv[1],dest=argv[2];
        const bool verify=argc<5||std::string(argv[4])!="baseline";
        fs::create_directories(dest);
        std::ofstream metrics(dest/"metrics.csv"),frames(dest/"frames.csv"),states(dest/"physics.csv");
        std::ofstream samples(dest/"flight-samples.csv");
        samples<<std::setprecision(17)<<"job,loop,tick,px,py,pz,vx,vy,vz,nx,ny,nz,ux,uy,uz,ax,ay,az,dx,dy,dz,sx,sy\n";
        metrics<<std::fixed<<std::setprecision(9)
               <<"case,samples,vfov_min,vfov_max,hfov_min,hfov_max,focal_loss_pct,edge_ratio_max,"
                 "arm_dx_m,arm_dy_m,arm_dz_m,roll_abs_deg,reticle_dx_px,reticle_dy_px,"
                 "width_min_px,width_max_px,height_min_px,height_max_px,aspect_min,aspect_max,rms_max_px,"
                 "top_y_px,bottom_y_px,sight_error_dx_px,sight_error_dy_px\n";
        frames<<std::fixed<<std::setprecision(10)
              <<"job,frame,time,phase,w,h,vfov,hfov,arm_x,arm_y,arm_z,offset_x,offset_y,head_deg,zoom,"
                "legacy_sight_error_px,legacy_axis_error_px\n";
        states<<std::setprecision(17)<<"id,tick,x,y,z,vx,vy,vz,qw,qx,qy,qz,pitch,yaw,roll,mode,blend,cool,"
                                       "rpm,thrust,heat,throttle,boost,hot,lift,acceleration,rotorPhase\n";
        Jet j;
        require(j.load(argc>=6?fs::path(argv[5]):data/"curves.dat"),"flight curves");
        if(verify)sourceOptics(j);
        for(int id=0;id<4;++id){
            const auto mesh=points(data,id);
            if(id==0&&argc>=4&&std::string(argv[3])!="-"){
                constexpr Job jobs[]={{"20261226-184934-209-Win64-flight",false,false},
                                      {"20261226-184944-192-Win64-flight",false,true},
                                      {"20261226-185507-464-Win64-flight",false,false},
                                      {"20261226-184959-634-Win64-loop",true,false},
                                      {"20261226-185006-126-Win64-loop",true,false}};
                for(const auto& job:jobs)replay(j,mesh,argv[3],job,metrics,frames,samples,verify);
            }
            stress(j,id,mesh,metrics,states,verify);
        }
        limits(j,verify);
        require(metrics&&frames&&states&&samples,"report output failed");
        std::cout<<(verify?"PASS":"BASELINE")<<" motion checks="<<checks<<'\n';
    }catch(const std::exception& e){std::cerr<<"FAIL motion "<<e.what()<<'\n';return 1;}
}
