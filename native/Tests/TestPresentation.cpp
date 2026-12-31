// Airshift 0.2.3. Test the actual viewport camera, cockpit transforms,
// projected reticle and UE parameter conversion, not just the ballistic eye.
#include "RangeSession.h"
#include "FlightModels.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <cmath>

namespace {
using namespace air;
namespace fs=std::filesystem;
void expect(bool b,const char* what){if(!b)throw std::runtime_error(what);}
struct Resolution {int w,h;};
constexpr Resolution sizes[]={{1024,768},{1280,720},{1366,768},{1600,1000},{1920,1080},{2560,1440},
                              {3440,1440},{3840,1080},{5120,1440},{1537,913}};
double aspect(Resolution d){return double(d.w)/d.h;}
// A small cone around the optical centre must see through the supplied
// windshield. Test the real opaque triangles, not the projected panel quad.
bool blocked(const Camera& c,const Model& model,double x,double y) {
    const auto inv=(c.bodyRot*c.cabinRotation).conj();
    const auto start=inv.rotate(c.pos-c.cabinOrigin());
    const auto ray=inv.rotate((c.aimDir+c.rot.right()*x+c.rot.up()*y).unit());
    for(const auto& part:model.parts) {
        if(part.geo.texture=="Glass")continue; // skipped by both interior renderers
        const auto pose=model.pose(part,{});
        const auto local=pose.rot.conj().rotate(start-pose.pos)/pose.scale;
        const auto forward=pose.rot.conj().rotate(ray)/pose.scale;
        const auto& id=part.geo.indices;
        auto at=[&](size_t k){const auto& v=part.geo.vertices[id[k]];return Vec3{v.x,v.y,v.z};};
        for(size_t k=0;k+2<id.size();k+=3){
            const auto a=at(k),ab=at(k+1)-a,ac=at(k+2)-a;
            const auto normal=cross(forward,ac);
            const double det=dot(ab,normal);
            if(std::abs(det)<1.e-13)continue;
            const Vec3 origin=local-a;
            const double u=dot(origin,normal)/det;
            if(u<0.||u>1.)continue;
            const auto q=cross(origin,ab);
            const double v=dot(forward,q)/det;
            if(v<0.||u+v>1.)continue;
            if(dot(ac,q)/det>.015)return true;
        }
    }
    return false;
}
double centerError(const Camera& c,Resolution d,double range){
    double x,y;
    expect(c.project(c.aimOrigin+c.aimDir*range,d.w,d.h,x,y),"lost pilot sight");
    return std::hypot(x-.5*d.w,y-.5*d.h);
}
void centered(RangeSession& g,const FlightModels& models,const fs::path& dest){
    std::ofstream out(dest/"seat-sight.csv");
    out<<"craft,width,height,vfov,scope,roll_deg,seat_axis_m,err_10_px,err_25_px,err_100_px,err_300_px,err_1000_px,coach_300_px\n"<<std::setprecision(10);
    double worst=0,coach=0;int n=0,rays=0,active=0;
    for(int id=0;id<4;++id){
        Options opt;opt.setAircraft(id);g.reset(opt);
        auto& j=g.jet;const auto& m=*models.airframe(Unit(id),true);
        for(auto d:sizes)for(double fov:{45.,55.,65.,88.,110.})for(int scope:{1,2,5}){
            j.cfg.fov=fov;j.cfg.opticalZoom=std::max(scope,2);j.cfg.shake=true;
            for(double roll:{-160.,0.,87.,180.}){
                j.reset({-643.,-137.,490.},Quat::euler(.22,-.16,roll*rad));
                const auto outside=g.displayCamera(1.,d.h,d.w);
                auto alt=j;alt.cfg.legacyScoutAxis=true;
                const auto alternate=alt.camera(1.,{},aspect(d));
                expect((outside.aimOrigin-alternate.aimOrigin).length()<1.e-8,"left seat changed outside sight");
                const auto demo=g.displayCamera(1.,d.h,d.w,1);
                const double error=centerError(demo,d,300.);
                coach=std::max(coach,error);
                j.pilot=true;j.zoom=scope==1?0.:1.;
                const auto c=g.displayCamera(1.,d.h,d.w);
                const double axis=dot(c.pos-c.bodyPos,c.bodyRot.right());
                expect(std::abs(axis-(id==1?-.35911079406738283:0.))<1.e-7,"lateral pilot anchor");
                expect(std::abs(dot(c.rot,c.bodyRot))>1.-1.e-11,"pilot bank mismatch");
                if(id==1){
                    const auto* p=m.find("panel");
                    expect(p&&!p->geo.vertices.empty(),"no scout console");
                    for(const auto& v:p->geo.vertices)expect(v.y>0.,"console must lie right of pilot");
                }
                out<<id<<','<<d.w<<','<<d.h<<','<<fov<<','<<scope<<','<<roll<<','<<axis;
                for(double range:{10.,25.,100.,300.,1000.}){
                    const double diff=centerError(c,d,range);
                    worst=std::max(worst,diff);out<<','<<diff;++n;
                }
                out<<','<<error<<'\n';
            }
        }
        j.cfg.fov=55.;j.cfg.shake=true;j.cfg.opticalZoom=5;j.cfg.zoomTap=true;
        j.reset({-600.,0.,750.});
        for(int k=0;k<620;++k){
            JetInput in;in.view=k==4;
            in.roll=k<185?.8:-.2;in.yaw=k<310?-.6:.45;
            in.pitch=k<255?-.21:.54;in.boost=k<=400;
            in.zoom=k==115||k==387;in.look=k>=472&&k<511;
            in.dx=in.look?1.6:0.;in.dy=in.look?-.8:0.;
            j.step(in);g.ord.time=k*dt;
            if(k==165||k==418)g.lastDamage=g.ord.time;
            if(!j.pilot||j.observing()||j.rear)continue;
            const auto d=sizes[k%std::size(sizes)];
            for(double a:{0.,.38,1.}){
                const auto c=g.displayCamera(a,d.h,d.w);
                for(double r:{10.,300.,1000.}){worst=std::max(worst,centerError(c,d,r));++active;}
                if(k%60==10&&a==1.){
                    for(double dx:{-.025,0.,.025})for(double dy:{-.025,0.,.025}){
                        ++rays;
                        expect(!blocked(c,m,dx,dy),"opaque cockpit component over reticle");
                    }
                }
            }
        }
    }
    std::cout<<"Pilot centre: "<<n<<" static, "<<active<<" live, "<<rays<<" clear rays, max "<<worst
             <<" px, observer "<<coach<<" px\n";
    expect(out.good()&&n==12000&&active>16000&&rays>250,"incomplete seat coverage");
    expect(worst<1.e-6&&coach<1.e-6,"off-centre pilot aim");
}
struct Stats {
    double square=0,drift=0,axis=0,reticle=0,range=0;
    int views=0,vertices=0;
    void check(const Camera& c,const Camera& ref,Resolution d,bool steady) {
        ++views;
        const auto a=c.viewAngles();
        const auto q=Quat::euler(a.y*rad,a.x*rad,a.z*rad);
        axis=std::max({axis,(c.rot.forward()-q.forward()).length(),(c.rot.up()-q.up()).length(),
                      (c.rot.right()-q.right()).length()});
        expect(c.pos.valid()&&std::isfinite(c.vfov+c.offsetX+c.offsetY)&&c.vfov>1.&&c.vfov<120.,"invalid view");
        expect((c.aimOrigin-ref.aimOrigin).length()<1.e-9&&(c.aimDir-ref.aimDir).length()<1.e-12,
            "display aspect changed physical firing ray");
        const auto axisPt=c.pos+c.rot.forward()*45.;
        double x=0,y=0,u=0,v=0;
        expect(c.project(axisPt+c.rot.right()*9.,d.w,d.h,x,y)&&c.project(axisPt+c.rot.up()*9.,d.w,d.h,u,v),
            "failed projection");
        square=std::max(square,std::abs((x-u)-(y-v)));
        // Reconstruct the perspective part of the UE MaintainXFOV matrix from
        // the actual rotator, float FOV and signed off-centre lens offsets.
        const double cotX=1./std::tan(double(float(c.hfov(aspect(d))))*.5*rad);
        const double px=-2.*c.offsetX/aspect(d),py=-2.*c.offsetY;
        const auto point=c.aimOrigin+c.aimDir*300.;
        if(c.project(point,d.w,d.h,x,y)){
            const auto p=q.conj().rotate(point-c.pos);
            const double a1=.5*d.w*(1.-px+p.y*cotX/p.x);
            const double b1=.5*d.h*(1.+py-p.z*aspect(d)*cotX/p.x);
            drift=std::max(drift,std::hypot(x-a1,y-b1));
            if(steady)reticle=std::max(reticle,std::hypot(x-.5*d.w-c.sightX*d.h,y-(.5-c.sightY)*d.h));
        }
    }
};
void suite(const fs::path& data,const fs::path& dest) {
    fs::create_directories(dest);
    RangeSession game;FlightModels models;std::string error;
    if(!game.load(data,error)||!models.load(data,error))throw std::runtime_error(error);
    std::ofstream csv(dest/"viewport.csv");csv<<std::setprecision(12);
    csv<<"aircraft,width,height,vertical_deg,horizontal_deg,old_corner_stretch,new_corner_stretch,top,bottom,left,right\n";
    Stats stats;
    for(int id=0;id<4;++id){
        Options o;o.setAircraft(id);o.craft[id].shake=false;o.course=0;game.reset(o);
        const auto* aircraft=models.airframe(Unit(id),true);
        expect(aircraft,"missing seat mesh");
        expect(!aircraft->find("avionics")&&!aircraft->find("instruments"),
               "a bolt-on dashboard has returned to a combat cockpit");
        if(id==1){
            const auto* shell=aircraft->find("cockpit");
            expect(shell&&shell->geo.indices.size()==39360-3*489,"scout windshield clock/bracket");
        }
        const auto* display=aircraft->find(id==3?"panel_left":"panel");
        expect(display&&!display->geo.vertices.empty(),"missing instrument geometry");
        for(auto d:sizes){
            auto& jet=game.jet;
            jet.reset({0.,0.,750.},Quat::euler(.137,.61,.75));
            const auto outside=game.displayCamera(1.,d.h,d.w);
            jet.pilot=true;
            const auto c=game.displayCamera(1.,d.h,d.w);
            expect(std::abs(outside.hfov(aspect(d))-o.training.airFov)<1.e-9&&
                   std::abs(c.vfov-jet.camera(1.,{},aspect(d)).vfov)<1.e-9,"separate chase and cockpit lenses");
            expect(c.hfov(aspect(d))<106.0001,"excessive horizontal field");
            expect(std::abs(dot(c.rot,c.bodyRot))>1.-1.e-11,"bank lost on cockpit cut");
            double left=1.e9,top=1.e9,right=-1.e9,bottom=-1.e9;
            for(const auto& v:display->geo.vertices){
                const auto p=aircraft->pose(*display,{}).point({v.x,v.y,v.z});
                const auto world=c.cabinOrigin()+(c.bodyRot*c.cabinRotation).rotate(p);
                double x=0,y=0;expect(c.project(world,d.w,d.h,x,y),"panel behind the eye");
                ++stats.vertices;
                left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);
            }
            const auto stretch=[&](double angle){
                return std::sqrt(1.+(1.+aspect(d)*aspect(d))*std::pow(std::tan(.5*angle*rad),2.));
            };
            csv<<id<<','<<d.w<<','<<d.h<<','<<c.vfov<<','<<c.hfov(aspect(d))<<','<<stretch(id==0?86.:65.)
               <<','<<stretch(c.vfov)<<','<<top/d.h<<','<<bottom/d.h<<','<<left/d.w<<','<<right/d.w<<'\n';
            if(id==0)expect(stretch(c.vfov)<stretch(86.)*.82,"corner projection unchanged");
            expect(top>.80*d.h&&bottom>d.h,"dark main display intrudes into aiming area");
            stats.check(c,game.camera(),d,true);
            jet.pilot=false;stats.check(outside,game.camera(),d,true);
        }
        auto& jet=game.jet;
        for(double elevation:{-180.,-90.001,-90.,-89.999,0.,89.999,90.,90.001,180.})
            for(double bank:{-158.,-75.,0.,69.,139.}){
                jet.reset({0,0,800},Quat::euler(.33,elevation*rad,bank*rad));
                for(auto d:sizes){
                    jet.pilot=false;const auto chase=game.displayCamera(1.,d.h,d.w);
                    stats.check(chase,game.camera(),d,true);
                    jet.pilot=true;const auto seat=game.displayCamera(1.,d.h,d.w);
                    stats.check(seat,game.camera(),d,true);
                    expect(std::abs(dot(chase.rot,seat.rot))>1.-1.e-11,"roll or pitch cut");
                }
            }
        jet.reset({0.,0.,750.});jet.cfg.shake=true;
        for(int k=0;k<1400;++k){
            JetInput in;in.pitch=k<440?1.:-.72;in.roll=k<450?.7:-.4;in.boost=k<690;
            in.view=k==175||k==802;in.zoom=k==410||k==626||k==944||k==1212;
            in.look=k>=278&&k<334;in.dx=in.look?4.:0.;in.dy=in.look?-1.:0.;
            jet.step(in);
            for(double alpha:{0.,.48,1.}){
                const auto d=sizes[k%std::size(sizes)];
                const auto c=game.displayCamera(alpha,d.h,d.w);
                stats.check(c,game.camera(alpha),d,false);
                expect(c.hfov(aspect(d))<=106.001,"pitch/boost changed FOV");
            }
        }
    }
    std::cout<<std::setprecision(9)<<"view samples "<<stats.views<<", instrument vertices "<<stats.vertices
        <<", axis mismatch "<<stats.square<<" px, engine matrix estimate "<<stats.drift
        <<" px, angular basis mismatch "<<stats.axis<<", aim displacement "<<stats.reticle<<" px\n";
    expect(stats.square<1.e-7&&stats.drift<.004&&stats.axis<1.e-7&&stats.reticle<.71,"projection regression");
    expect(csv.good(),"report write");
    centered(game,models,dest);
}
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    try {suite(argv[1],argv[2]);return 0;}
    catch(const std::exception& error){std::cerr<<"FAIL "<<error.what()<<'\n';return 1;}
}
