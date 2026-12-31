// Independent high-rate lens test. Sweep both flight poles, yaw and bank in
// one continuous pass. A rigid span must remain rigid in the chase frame.
#include "RangeSession.h"
#include "FlightModels.h"
#include "Hangar.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <limits>
namespace {
using namespace air;
namespace fs=std::filesystem;
struct Size{int w,h;};
void require(bool result,const char* label){if(!result)throw std::runtime_error(label);}
double edge(double vfov,double aspect){
    return std::hypot(1.,std::tan(.5*rad*vfov)*std::hypot(aspect,1.));
}
void run(const fs::path& root,const fs::path& folder){
    fs::create_directories(folder);
    RangeSession g;FlightModels models;Pilot p;
    std::string e;
    if(!g.load(root,e)||!models.load(root,e))throw std::runtime_error(e);
    require(p.load(root,{}),"profile");
    hangar::firstFlight(p.opt);
    std::ofstream report(folder/"sweep.csv");
    report<<std::setprecision(11)
          <<"craft,width,height,samples,vfov,hfov,body_width_px,body_height_px,shape_drift_px,world_axis_error_px,old_corner_ratio,new_corner_ratio\n";
    unsigned total=0;
    double worst=0,worstWorld=0,angular=0;
    for(int craft=0;craft<4;++craft){
        p.opt.setAircraft(craft);
        hangar::apply(p.opt,0);g.reset(p.opt);
        const auto* model=models.airframe(Unit(craft));
        require(model!=nullptr,"mesh missing");
        std::vector<Vec3> refs;
        for(const Part& part:model->parts){
            if(!part.geo.name.starts_with("body"))continue;
            const auto transform=model->pose(part,{});
            const auto& points=part.geo.vertices;
            for(size_t k=0;k<points.size();k+=std::max<size_t>(1,points.size()/90)){
                const auto& v=points[k];
                refs.push_back(transform.point({v.x,v.y,v.z}));
            }
        }
        require(refs.size()>=8,"no static aircraft geometry");
        for(auto d:{Size{1280,960},Size{1920,1080},Size{1680,1050},Size{3440,1440},Size{5120,1440}}){
            const double aspect=double(d.w)/d.h;
            // Exercise live changes on every airframe, including the two
            // extremes. Only the exterior picture may change.
            g.jet.reset({100.,80.,650.},Quat::euler(.6,.2,-.4));
            const auto reference=g.displayCamera(1.,d.h,d.w);
            g.jet.pilot=true;
            const auto cabin=g.displayCamera(1.,d.h,d.w);
            for(int angle:{80,101,120}){
                auto settings=p.opt;
                settings.training.airFov=angle;
                settings.training.aaFov=200-angle;
                g.configure(settings);
                const auto inside=g.displayCamera(1.,d.h,d.w);
                require(inside.pilot&&std::abs(inside.vfov-cabin.vfov)<1.e-9,"aircraft FOV changed cabin");
                g.jet.pilot=false;
                const auto outside=g.displayCamera(1.,d.h,d.w);
                require(std::abs(outside.hfov(aspect)-angle)<1.e-9,"aircraft FOV setting ignored");
                require((outside.aimDir-reference.aimDir).length()<1.e-9&&
                        (outside.aimOrigin-reference.aimOrigin).length()<1.e-9,"aircraft FOV steered weapon");
                g.jet.pilot=true;
            }
            g.configure(p.opt);
            std::vector<Vec3> initial;
            double horizontal=0,vertical=0,drift=0,isotropy=0;
            double l=d.w,r=0,t=d.h,b=0;
            constexpr int count=720;
            for(int tick=0;tick<=count;++tick){
                const double a=2.*pi*tick/count;
                const Quat attitude=Quat::euler(.67*a+.31*std::sin(2.*a),a,2.*a+.44*std::cos(a));
                g.jet.reset({137.+220.*std::cos(a),550.*std::sin(a),753.+140.*std::sin(3.*a)},attitude);
                const auto c=g.displayCamera(1,d.h,d.w);
                if(!tick){vertical=c.vfov;horizontal=c.hfov(aspect);}
                require(std::abs(c.vfov-vertical)<1.e-10&&horizontal<=94.01,"unexpected change of focal length");
                const auto world=[&](Vec3 v){
                    double x=0,y=0;
                    require(c.project(v,d.w,d.h,x,y),"point behind chase eye");
                    require(std::isfinite(x+y),"non-finite projection");
                    return Vec3{x,y,0};
                };
                const auto origin=world(c.bodyPos);
                for(size_t index=0;index<refs.size();++index){
                    const auto at=world(c.bodyPos+c.bodyRot.rotate(refs[index]))-origin;
                    if(!tick){
                        initial.push_back(at);
                        l=std::min(l,at.x);r=std::max(r,at.x);t=std::min(t,at.y);b=std::max(b,at.y);
                    }else drift=std::max(drift,(at-initial[index]).length());
                }
                for(double distance:{16.,400.,3000.}){
                    const Vec3 at=c.pos+c.rot.rotate({distance,distance*.21,-distance*.14});
                    const Vec3 right=world(at+c.rot.right()*(distance*.03))-world(at);
                    const Vec3 up=world(at+c.rot.up()*(distance*.03))-world(at);
                    isotropy=std::max(isotropy,std::abs(up.length()-right.length()));
                    angular=std::max(angular,std::abs(dot(right.unit(),up.unit())));
                }
                g.jet.pilot=true;
                const Camera in=g.displayCamera(1,d.h,d.w);
                require(in.pilot&&std::abs(in.vfov-g.jet.camera(1.,{},aspect).vfov)<1.e-10&&
                        std::abs(c.hfov(aspect)-p.opt.training.airFov)<1.e-10,"seat or exterior zoom leaked");
                require((c.rot.up()-in.rot.up()).length()<1.e-8,"roll lost on seat change");
                ++total;
            }
            require(drift<1.e-6&&isotropy<1.e-6&&angular<1.e-8,"projection changed shape");
            worst=std::max(worst,drift);worstWorld=std::max(worstWorld,isotropy);
            const double before=edge(65.,aspect),after=edge(vertical,aspect);
            // At 4:3 a requested 86 horizontal degrees is wider than 65
            // vertical. Check the actual angular projection there as well.
            if(cos(65.*rad/2.)<cos(vertical*rad/2.))require(after<before,"no reduction in peripheral projection stretch");
            require(std::abs(after-edge(2.*std::atan(std::tan(.5*p.opt.training.airFov*rad)/aspect)/rad,aspect))<1.e-9,"horizontal field changed");
            report<<craft<<','<<d.w<<','<<d.h<<','<<(count+1)<<','<<vertical<<','<<horizontal<<','<<r-l<<','<<b-t
                  <<','<<drift<<','<<isotropy<<','<<before<<','<<after<<'\n';
        }
    }
    std::cout<<"PASS "<<total<<" attitudes + seat changes; maximum shape error "<<worst<<" px, world axis error "<<worstWorld<<" px, perpendicular dot "<<angular<<'\n';
}
}
int main(int argc,char** argv){
    try{require(argc==3,"TestLensSweep <Flight> <destination>");run(argv[1],argv[2]);return 0;}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
