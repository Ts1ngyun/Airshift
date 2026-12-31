// Airshift | static projection and line-of-sight probe for the zoom trajectory.
// Exercise the lens parameter directly, not the control filter (TestMotion).
#include "Jet.h"
#include "FlightModels.h"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <stdexcept>

namespace {
using namespace air;
namespace fs=std::filesystem;
struct Triangle {Vec3 a,b,c;};
struct Geometry {
    std::string part;
    std::vector<Triangle> triangles;
};
std::vector<Geometry> posed(const Model& model,const Motion& move){
    std::vector<Geometry> mesh;
    for(const auto& part:model.parts){
        if(part.geo.texture=="Glass")continue;
        auto& geom=mesh.emplace_back();
        geom.part=part.geo.name;
        std::vector<Vertex> source;
        part.deform(source,part.track(move));
        auto transform=model.pose(part,move);
        std::vector<Vec3> points;
        for(auto v:source)points.push_back(transform.point({v.x,v.y,v.z}));
        const auto& indices=part.geo.indices;
        for(size_t i=0;i<indices.size();i+=3)
            geom.triangles.push_back({points[indices[i]],points[indices[i+1]],points[indices[i+2]]});
    }
    return mesh;
}
bool intersects(Vec3 eye,Vec3 direction,const Triangle& face) {
    const Vec3 e1=face.b-face.a,e2=face.c-face.a,h=cross(direction,e2);
    const double det=dot(e1,h);
    if(std::abs(det)<1.e-12)return false;
    const Vec3 s=eye-face.a;
    const double u=dot(s,h)/det;
    if(u<0.||u>1.)return false;
    const Vec3 q=cross(s,e1);
    const double v=dot(direction,q)/det;
    if(v<0.||u+v>1.)return false;
    const double t=dot(e2,q)/det;
    return t>.015&&t<300.;
}
// Lower bounds. The linearly transformed triangles are contained by their
// per-axis intervals; dividing by maximum positive depth gives a conservative
// clearance in projected pixels even for faces straddling the eye plane.
struct Probe {double nearM=1.e9,gapPx=1.e9,top=1.e9,bottom=-1.e9;std::string part;};
double gap(double a,double b,double c){return std::max({0.,std::min({a,b,c}),-std::max({a,b,c})});}
Probe probe(const std::vector<Geometry>& mesh,const Camera& c){
    const Vec3 dir=(c.aimOrigin+c.aimDir*300-c.pos).unit();
    const double f=540./std::tan(.5*c.vfov*rad);
    Probe result;
    double near2=1.e9,radius2=1.e9;
    for(const auto& group:mesh)for(const auto& tri:group.triangles){
        const Vec3 a=tri.a-c.pos,b=tri.b-c.pos,d=tri.c-c.pos;
        const Vec3 delta{gap(a.x,b.x,d.x),gap(a.y,b.y,d.y),gap(a.z,b.z,d.z)};
        near2=std::min(near2,delta.length2());
        const double depth=std::max({a.x,b.x,d.x});
        if(depth<=.015)continue;
        const double y=dir.y/dir.x,z=dir.z/dir.x;
        const double ty=gap(a.y-y*a.x,b.y-y*b.x,d.y-y*d.x);
        const double tz=gap(a.z-z*a.x,b.z-z*b.x,d.z-z*d.x);
        radius2=std::min(radius2,(ty*ty+tz*tz)/(depth*depth));
        if(!ty&&!tz&&intersects(c.pos,dir,tri))result.part=group.part;
        if(!c.zoom){
            for(const auto& p:{a,b,d}){
                if(p.x<=.015)throw std::runtime_error("chase near clip");
                const double v=1080*(.5-c.offsetY)-f*p.z/p.x;
                result.top=std::min(result.top,v);
                result.bottom=std::max(result.bottom,v);
            }
        }
    }
    result.nearM=std::sqrt(near2);result.gapPx=f*std::sqrt(radius2);
    return result;
}
// Bound the whole camera path between samples, not just the sampled eyes.
// For the F-45A segment, x and y are linear in smoothstep. The z arc has
// |d²z/ds²| <= 1.35*pi², so the secant error is at most that times ds²/8.
double sweep(const std::vector<Geometry>& mesh,Vec3 left,Vec3 right,double ds){
    const double arc=1.35*pi*pi*ds*ds/8.;
    const auto center=(left+right)*.5;
    const Vec3 half{.5*std::abs(right.x-left.x),.5*std::abs(right.y-left.y),
                    .5*std::abs(right.z-left.z)+arc};
    double d2=1.e9;
    for(const auto& group:mesh)for(const auto& tri:group.triangles){
        const Vec3 a=tri.a-center,b=tri.b-center,c=tri.c-center;
        const Vec3 delta{std::max(0.,gap(a.x,b.x,c.x)-half.x),std::max(0.,gap(a.y,b.y,c.y)-half.y),
                         std::max(0.,gap(a.z,b.z,c.z)-half.z)};
        d2=std::min(d2,delta.length2());
    }
    return std::sqrt(d2);
}
void frame(const Camera& c,const Model& m){
    auto body=m.find("body");
    if(!body)throw std::runtime_error("body missing");
    double x0=1.e5,y0=x0,x1=-x0,y1=-x0;
    Vec3 tip{};
    for(const auto& v:body->geo.vertices){
        const Vec3 p{v.x,v.y,v.z};
        double x=0,y=0;
        if(!c.project(p,1920,1080,x,y))throw std::runtime_error("body behind lens");
        x0=std::min(x,x0);y0=std::min(y,y0);
        if(x>x1)tip=p;
        x1=std::max(x,x1);y1=std::max(y,y1);
    }
    std::cout<<"neutral "<<c.vfov<<" deg "<<c.pos.x<<' '<<c.pos.z<<" m tipXY "<<tip.x<<' '<<tip.y
             <<" m bbox "<<x0<<' '<<x1<<' '<<y0<<' '<<y1<<" size "<<x1-x0<<' '<<y1-y0<<'\n';
}
}
int main(int argc,char** argv){
    try{
        if(argc<3)throw std::invalid_argument("TestMotionClearance Content/Flight output [curves.dat] [baseline]");
        const bool verify=argc<5||std::string(argv[4])!="baseline";
        int obstructed=0,samples=0;
        double minimum=1.e9,freePixels=1.e9,maxDiveDelta=0;
        double swept=1.e9,spinGap=1.e9;
        int phases=0;
        const fs::path data=argv[1],dest=argv[2];
        fs::create_directories(dest);
        std::ofstream out(dest/"path.csv");
        out<<"plane,blend,fov,zoom,arm_x,arm_y,arm_z,lens_deg,occluder,near_m,radial_px,chase_top,chase_bottom\n"<<std::setprecision(10);
        Jet j;
        if(!j.load(argc>3?fs::path(argv[3]):data/"curves.dat"))throw std::runtime_error("curves.dat");
        const char* names[]={"jet","Viewer_scout","Viewer_heavy","Viewer_transport"};
        for(int id=0;id<4;++id){
            j.cfg.aircraft=id;
            Model model;
            if(!model.load(data/"Models"/(std::string(names[id])+".asmesh"),id==0))throw std::runtime_error("model");
            for(double blend:{0.,.5,1.}){
                if(id>0&&id<3&&blend<1.)continue;
                auto geometry=posed(model,{.125,blend});
                for(double fov:{35.,45.,55.,65.,95.,110.}){
                    j.cfg.fov=fov;j.reset({});
                    Jet dive=j;
                    dive.reset({},Quat::euler(.43,-89.999*rad,.78));
                    if(!id&&!blend)frame(j.camera(),model);
                    int count=0;
                    double gapPx=1.e9,nearM=1.e9;
                    Vec3 previous{};
                    for(int i=0;i<=80;++i){
                        j.zoom=i/80.;
                        const auto c=j.camera();
                        dive.zoom=j.zoom;
                        const auto dc=dive.camera();
                        const double armDelta=(dc.bodyRot.conj().rotate(dc.pos-dc.bodyPos)-c.pos).length();
                        maxDiveDelta=std::max(maxDiveDelta,armDelta);
                        if(verify&&(std::abs(dc.vfov-c.vfov)>1.e-9||
                           std::abs(dot(dc.rot,dc.bodyRot))<1.-1.e-10))throw std::runtime_error("dive lens");
                        // The rigid rotor eye stays fixed, but the ASUE aiming
                        // line sweeps from chase to cockpit while zooming.
                        if(id&&verify&&i&&(c.pos-j.camera(0.).pos).length()>1.e-9)
                            throw std::runtime_error("rotor dolly");
                        const Probe result=probe(geometry,c);
                        if(!i){
                            if(verify&&(result.top<0.||result.bottom>=1080.))throw std::runtime_error("chase framing");
                        }else if(verify&&!id){
                            const double ds=smooth(0,1,j.zoom)-smooth(0,1,(i-1)/80.);
                            swept=std::min(swept,sweep(geometry,previous,c.pos,ds));
                        }
                        previous=c.pos;
                        ++samples;
                        count+=!result.part.empty();
                        nearM=std::min(nearM,result.nearM);
                        gapPx=std::min(gapPx,result.gapPx);
                        out<<names[id]<<','<<blend<<','<<fov<<','<<j.zoom<<','<<c.pos.x<<','<<c.pos.y
                           <<','<<c.pos.z<<','<<c.vfov<<','<<result.part<<','<<result.nearM<<','<<result.gapPx;
                        if(!i)out<<','<<result.top<<','<<result.bottom;
                        else out<<",,";
                        out<<'\n';
                    }
                    obstructed+=count;
                    minimum=std::min(minimum,nearM);freePixels=std::min(freePixels,gapPx);
                    std::cout<<names[id]<<" blend="<<blend<<" FOV="<<fov<<" obstructed="<<count
                             <<"/81 gapPx="<<gapPx<<" nearM="<<nearM<<'\n';
                }
                // Recheck the full range at other rotor phases. The virtual
                // line moves even though the rendered eye does not.
                if(verify&&id)for(int spin=0;spin<12;++spin){
                    auto rotated=posed(model,{spin*.029,blend});
                    for(double fov:{35.,45.,55.,65.,95.,110.}){
                        j.cfg.fov=fov;j.reset({});
                        for(int z=0;z<=8;++z) {
                            j.zoom=z/8.;
                            const auto r=probe(rotated,j.camera());
                            if(!r.part.empty()||r.nearM<.015)throw std::runtime_error("rotating blade obstruction");
                            spinGap=std::min(spinGap,r.gapPx);
                            ++phases;
                        }
                    }
                }
            }
        }
        std::cout<<(verify?"VERIFY":"BASELINE")<<" samples="<<samples<<" obstructed="<<obstructed
                 <<" min_eye_m="<<minimum<<" min_clearance_px="<<freePixels<<" max_dive_arm_m="<<maxDiveDelta<<'\n';
        if(!out)throw std::runtime_error("path report");
        if(verify){
            std::cout<<"swept_eye_m="<<swept<<" rotor_samples="<<phases<<" rotor_gap_px="<<spinGap<<'\n';
            if(swept<.015||spinGap<24.)throw std::runtime_error("sweep clearance");
        }
        if(verify&&(obstructed||minimum<.015||freePixels<24.||maxDiveDelta>1.e-9))
            throw std::runtime_error("occlusion or automatic dive dolly");
    }catch(const std::exception& e){std::cerr<<"FAIL clearance "<<e.what()<<'\n';return 1;}
}
