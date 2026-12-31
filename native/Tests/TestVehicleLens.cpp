// Run with Tools/core_check.py --only VehicleLens. No renderer or input focus required.
#include "RangeSession.h"
#include "Hangar.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;
void require(bool yes,const char* why){if(!yes)throw std::runtime_error(why);}
constexpr int height=1080;
constexpr int widths[]={1440,1728,1920,2580,3840};

// MacPreview::body adds these two hinges after Model::pose. Merely projecting
// the static AA leaves the antenna and barrel facing forward at every bearing.
Transform hinge(const Part& part,double angle){
    const auto q=Quat::axis(part.axis,angle);
    return {part.pivot-q.rotate(part.pivot),q};
}
std::vector<Vec3> vertices(const Model& aa,const RangeSession& game){
    const auto motion=game.animation(game.camera(),1.);
    const auto turret=hinge(*aa.find("turret"),motion.yaw);
    std::vector<Vec3> result;
    for(const auto& p:aa.parts){
        auto pose=aa.pose(p,motion);
        if(p.geo.name.starts_with("turret"))pose=turret;
        if(p.geo.name=="barrel")pose=turret*hinge(p,motion.pitch);
        for(const auto& v:p.geo.vertices)
            result.push_back(game.jet.pos+game.jet.rot.rotate(pose.point({v.x,v.y,v.z})));
    }
    return result;
}

double sight(const Camera& c,int width,bool live){
    double x=0.,y=0.;
    require(c.project(c.aimOrigin+c.aimDir*430.,width,height,x,y),"bore behind camera");
    require(std::hypot(x-.5*width,y-(.5-c.sightY)*height)<1.e-6,"reticle left bore");
    if(live){
        require(std::abs(y-height*.5)<1.e-6&&c.sightX==0.&&c.sightY==0.,"430 m bore must stay centred");
    }else require(y>=height*.199&&y<=height*.396,"reticle outside HUD clearance");
    return y/height;
}

void continuous(RangeSession& game,int width){
    auto& d=game.drill;
    Camera prior;
    auto sample=[&](int index){
        const auto c=game.displayCamera(1.,height,width);
        sight(c,width,d.centredSight);
        if(std::abs(d.hullPitch)+std::abs(d.hullBank)<1.e-9)
            require(std::abs(c.rot.right().z)<1.e-9,"horizon tilted on level ground");
        if(index){
            require((prior.pos-c.pos).length()<.4,"chase arm jumped at a crest");
            require(std::abs(dot(c.rot,prior.rot))>std::cos(.5*rad),"camera flipped near zenith");
            require(std::abs(c.sightY-prior.sightY)<.025,"reticle jumped");
        }
        prior=c;
    };
    for(double yaw:{0.,75.,180.,240.}){
        d.gunYaw=yaw*rad;
        for(int i=0;i<=450;++i){d.gunPitch=(-10.+i*.2)*rad;sample(i);}
    }
    for(double pitch:{10.,24.,58.,80.}){
        d.gunPitch=pitch*rad;
        for(int i=0;i<=1800;++i){d.gunYaw=i*.2*rad;sample(i);}
    }
}

void run(const fs::path& data,const fs::path& output,bool live){
    auto session=std::make_unique<RangeSession>();
    auto& game=*session;auto& d=game.drill;
    FlightModels models;std::string error;
    if(!game.load(data,error)||!models.load(data,error))throw std::runtime_error(error);
    const auto* aa=models.airframe(Unit::AA);
    require(aa&&aa->find("turret")&&aa->find("barrel")&&aa->find("aa_tyre_4_R"),"AA mesh");
    fs::create_directories(output);
    std::ofstream log(output/"vehicle-lens.csv");
    log<<"road_m,heading,hull_pitch,hull_bank,pitch,yaw,hfov,width,left,top,right,bottom,aim_y,clipped,total\n";
    Options o;hangar::firstFlight(o);o.course=Training::defence;o.legacy215=!live;
    game.reset(o);
    const double opening=d.gunPitch/rad;
    const auto start=game.camera();
    require(d.centredSight==live,"lens compatibility switch");
    const double initialY=sight(start,1920,live);
    require(std::abs(initialY-(live?.5:.3806))<.001,"default 96 degree opening moved");
    for(int f:{80,96,120}){
        o.training.aaFov=f;o.training.airFov=200-f;
        game.configure(o);
        for(int w:widths){
            const auto chase=game.displayCamera(1.,height,w);
            const auto cabin=game.displayCamera(1.,height,w,1);
            require(std::abs(chase.hfov(double(w)/height)-f)<1.e-8&&
                    std::abs(cabin.hfov(double(w)/height)-f-8.)<1.e-8,"AA exterior / cabin angle");
            require((chase.aimOrigin-start.aimOrigin).length()<1.e-8&&
                    (chase.aimDir-start.aimDir).length()<1.e-8,"AA FOV changed firing ray");
        }
    }
    unsigned frames=0,whole=0,required=0;
    double gap=1.,bottom=0.;
    for(int heading:{0,24}){
        game.reset(o);d.heading=heading*rad;
        for(int distance:{0,17,26,36,48,66,89}){
            if(heading&&distance>48)break;
            if(heading&&!distance)continue;
            JetInput drive;drive.throttle=1.;
            for(int tick=0;d.groundPoint.x-d.pad.x<distance;++tick){
                require(tick<1200,"stalled on test route");
                d.drive(game.jet,drive,o,game.terrain,game.selected());
            }
            d.directView=true;
            if(distance==0||distance==26||distance==48){
                d.exteriorFov=96;continuous(game,1920);
                d.exteriorFov=80;continuous(game,3840);
            }
            for(double pitch:{-25.,-10.,0.,10.,18.,opening,29.})for(int yaw=0;yaw<360;yaw+=30){
                if(pitch==-25.&&yaw!=90&&yaw!=270)continue;
                d.gunPitch=pitch*rad;d.gunYaw=yaw*rad;
                const auto points=vertices(*aa,game);
                for(int f:{80,96,120})for(int w:widths){
                    d.exteriorFov=f;
                    const auto c=game.displayCamera(1.,height,w);
                    const double y=sight(c,w,live);
                    require(c.pos.z>game.terrain.floor(c.pos.x,c.pos.y)+.15,"camera at ground");
                    double l=1.,t=10.,r=0.,b=0.;unsigned clipped=0;
                    for(auto point:points){
                        double px,py;
                        require(c.project(point,w,height,px,py),"eye inside vehicle");
                        px/=w;py/=height;
                        if(px<0.||px>1.||py<0.||py>1.)++clipped;
                        l=std::min(l,px);r=std::max(r,px);t=std::min(t,py);b=std::max(b,py);
                    }
                    log<<distance<<','<<heading<<','<<d.hullPitch/rad<<','<<d.hullBank/rad<<','
                       <<pitch<<','<<yaw<<','<<f<<','<<w<<','<<l<<','<<t<<','<<r<<','<<b
                       <<','<<y<<','<<clipped<<','<<points.size()<<'\n';
                    ++frames;if(!clipped)++whole;
                    gap=std::min(gap,t-y);
                    require(t-y>.022,"turret or hull obscured the sight");
                    // Keep both tyres and target for ordinary shots. Record
                    // the tradeoff at steeper elevations and narrower lenses.
                    const bool legacyFit=(!distance&&pitch<=opening&&(w<=2580||f>=96))||
                        (!heading&&(pitch<=10.||(pitch<=18.&&w<=2580)||(pitch<=opening&&c.vfov>=49.)))||
                        (w<=1920&&f>=96&&pitch<=opening&&c.aimDir.z<=std::sin(43.*rad));
                    // Centre takes precedence over the tyre contacts if an
                    // uphill shot or a narrow vertical field cannot fit both.
                    const bool normal=!distance&&(
                       (w<=1920&&(f>=96||pitch<=18.))||
                       (w<=2580&&((f>=96&&pitch<=18.)||f>=120||pitch<=0.))||
                       (f==120&&pitch<=18.));
                    const bool ramp=(!heading&&w<=1920&&f>=96&&pitch<=0.);
                    if(live?(normal||ramp):legacyFit){
                        ++required;bottom=std::max(bottom,b);
                        require(!clipped&&b<.999&&l>.03&&r<.97,"vehicle cut off at frame edge");
                    }
                }
            }
        }
    }
    require(bool(log),"lens report");
    std::cout<<"PASS "<<(live?"centred ":"archived ")<<frames<<" mesh projections, "<<whole<<" fully framed, "<<required
             <<" required full views, lowest required edge "<<bottom<<", minimum sight gap "<<gap<<'\n';
}
}
int main(int argc,char** argv){
    try{require(argc==3,"TestVehicleLens <Flight> <output>");run(argv[1],argv[2],true);run(argv[1],fs::path(argv[2])/"legacy",false);}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
