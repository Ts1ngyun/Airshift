// Render regression for the original LAV-AA mesh and the player's eight wheels.
#include "RangeSession.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;
constexpr double radius=.8868;
constexpr double angle[]={40.,25.,0.,0.};
constexpr double axle[]={3.12696,1.18226,-1.41139,-3.19203};
using Bits=std::array<uint32_t,9>;
using Triangle=std::array<Bits,3>;
void require(bool ok,const std::string& label){if(!ok)throw std::runtime_error(label);}
bool near(double a,double b,double eps=1.e-8){return std::abs(a-b)<eps;}
bool same(const Transform& a,const Transform& b){
    return (a.pos-b.pos).length()<1.e-8&&near(std::abs(dot(a.rot,b.rot)),1.)&&near(a.scale,b.scale);
}

// Preserve winding and every bit of position, UV, normal and baked visibility.
// Sort only the outer sequence as the new draw calls regroup triangles.
void collect(const Surface& s,std::vector<Triangle>& out){
    for(size_t i=0;i<s.indices.size();i+=3){
        Triangle t;
        for(size_t j=0;j<3;++j)t[j]=std::bit_cast<Bits>(s.vertices.at(s.indices.at(i+j)));
        out.push_back(t);
    }
}
size_t shells(const Surface& s){
    // For the connectivity check alone, reconnect coincident UV seam vertices.
    std::map<std::array<float,3>,size_t> positions;
    std::vector<size_t> parent;
    for(const auto& v:s.vertices)
        parent.push_back(positions.emplace(std::array{v.x,v.y,v.z},parent.size()).first->second);
    auto root=[&](size_t k){while(k!=parent[k])k=parent[k];return k;};
    for(size_t i=0;i<s.indices.size();i+=3){
        const auto a=root(s.indices[i]);
        for(size_t j=1;j<3;++j)parent[root(s.indices[i+j])]=a;
    }
    std::set<size_t> found;
    for(auto i:s.indices)found.insert(root(i));
    return found.size();
}

struct Test {
    std::ofstream log,csv;
    FlightModels models;
    const Model* driver=nullptr;
    std::array<const Part*,8> wheels{};
    void pass(const std::string& label){log<<"PASS "<<label<<'\n';std::cout<<"PASS "<<label<<'\n';}
    void mesh(const fs::path& data){
        std::string error;
        if(!models.load(data,error))throw std::runtime_error(error);
        const auto* stock=models.get("Viewer_aa");
        driver=models.airframe(Unit::AA);
        Target t;t.kind=Unit::AA;
        require(models.all().size()==25&&stock&&stock->parts.size()==7&&models.actor(t)==stock,"static catalogue");
        require(driver&&driver!=stock&&driver->parts.size()==14&&driver==models.airframe(Unit::AA),"stable AA driver");
        require(driver->silhouette.size()==stock->silhouette.size()&&!driver->silhouette.empty(),"silhouette count");
        for(size_t i=0;i<driver->silhouette.size();++i)
            require((driver->silhouette[i]-stock->silhouette[i]).length2()==0.,"silhouette changed");
        require(stock->find("body_6")&&!driver->find("body_6"),"original wheels");
        const auto& set=stock->find("body_6")->geo;
        require(set.texture=="Fleet_39"&&set.vertices.size()==1571&&set.indices.size()==5130&&shells(set)==16,"original mesh");
        for(const auto& p:stock->parts){
            if(&p.geo==&set)continue;
            const auto* q=driver->find(p.geo.name);
            require(q&&q->geo.texture==p.geo.texture&&q->geo.indices==p.geo.indices&&
                    q->geo.vertices.size()==p.geo.vertices.size(),"chassis or turret changed");
            for(size_t k=0;k<p.geo.vertices.size();++k)
                require(std::bit_cast<Bits>(p.geo.vertices[k])==std::bit_cast<Bits>(q->geo.vertices[k]),"chassis attributes");
            const Motion h{9.,0.,.49,-.83,.75,0.,246.};
            require(same(driver->pose(*q,h),stock->pose(p,h)),"chassis or turret pose");
        }
        pass("25 original models, static target, hull, turret and silhouette");
        size_t count=0;
        std::vector<Triangle> original,split;
        collect(set,original);
        for(size_t k=0;k<wheels.size();++k){
            const auto* w=wheels[k]=driver->find("aa_tyre_"+std::to_string(k/2+1)+(k%2?"_R":"_L"));
            require(w&&w->geo.texture==set.texture&&shells(w->geo)==2,"tyre and rim");
            require(near(w->pivot.x,axle[k/2])&&near(w->pivot.y,k%2?1.87490:-1.89157),"wheel placement");
            count+=w->geo.vertices.size();collect(w->geo,split);
        }
        std::sort(original.begin(),original.end());std::sort(split.begin(),split.end());
        require(count==set.vertices.size()&&original==split,"triangle payload");
        pass("8 tyres + 8 rims, 1571 vertices, 1710 triangles with exact UVs, normals, colours and winding");
    }
    void sweep(){
        double maxOffset=0.,maxError=0.;
        size_t samples=0;
        for(size_t k=0;k<wheels.size();++k){
            const auto& wheel=*wheels[k];
            for(double steer:{-1.5,-1.,-.5,0.,.5,1.,1.5}){
                const double a=clamp(steer,-1.,1.)*angle[k/2]*rad;
                for(int degree=-180;degree<=180;++degree){
                    const double spin=degree*rad;
                    Motion h;h.roll=steer;h.rollMetres=radius*spin;
                    const auto pose=driver->pose(wheel,h);
                    const auto p=pose.point(wheel.pivot);
                    require(near(p.x,wheel.pivot.x)&&near(p.y,wheel.pivot.y),"axle drift");
                    maxOffset=std::max(maxOffset,std::abs(p.z-wheel.pivot.z));
                    const auto axis=Vec3{-std::sin(a),std::cos(a),0.};
                    const auto top=Vec3{std::cos(a)*std::sin(spin),std::sin(a)*std::sin(spin),std::cos(spin)};
                    require((pose.rot.right()-axis).length()<1.e-8&&(pose.rot.up()-top).length()<1.e-8,"steer / signed roll");
                    double bottom=0.;
                    for(const auto& v:wheel.geo.vertices)bottom=std::min(bottom,pose.point({v.x,v.y,v.z}).z);
                    maxError=std::max(maxError,std::abs(bottom+4.));
                    h.seconds=270.;h.pitch=.73;h.yaw=-1.21;
                    require(same(pose,driver->pose(wheel,h)),"time or turret changes parked wheel");
                    h.rollMetres+=2.*pi*radius;
                    require(same(pose,driver->pose(wheel,h)),"full revolution");
                    ++samples;
                }
            }
        }
        require(maxOffset<.04&&maxError<1.e-7,"chassis contact");
        log<<std::setprecision(11)<<"sample_count="<<samples<<" max_settle_m="<<maxOffset<<" max_support_error_m="<<maxError<<'\n';
        pass("signed travel, 40/25/0/0 degree steering, fixed centres, chassis-plane contact, parked pose and wrap");
    }
    void drive(const fs::path& data){
        auto game=std::make_unique<RangeSession>();auto& s=*game;
        Pilot pilot;RawInput input;std::string error;
        if(!s.load(data,error))throw std::runtime_error(error);
        require(pilot.load(data,{}),"keys.dat");
        Options o;o.course=Training::defence;s.reset(o);pilot.opt=s.opt;
        require(s.craft()==Unit::AA,"AA practice");
        csv<<"tick,speed_mps,metres,steer,front_deg,second_deg,third_deg,fourth_deg,gun_yaw_deg,gun_pitch_deg\n"<<std::setprecision(10);
        auto run=[&](int ticks){
            for(int i=0;i<ticks;++i){
                const auto prior=s.drill.rollDistance,oldSteer=s.drill.steer;
                auto cmd=pilot.sampleTick(input,1,0,(s.ticks+1)*dt,0.,s.jet.pilot);
                input.consumed();s.step(cmd);
                require(!s.finished(),"early end");
                const auto& d=s.drill;
                require(near(d.rollDistance-prior,d.driveSpeed*dt),"signed displacement");
                for(double alpha:{0.,.37,1.}){
                    const auto m=s.animation(s.camera(alpha),alpha);
                    require(near(m.rollMetres,mix(prior,d.rollDistance,alpha))&&near(m.roll,mix(oldSteer,d.steer,alpha)),"motion interpolation");
                    require(near(m.pitch,d.gunPitch)&&near(m.yaw,d.gunYaw),"gun channel");
                    if(alpha==1.)csv<<s.ticks<<','<<d.driveSpeed<<','<<m.rollMetres<<','<<m.roll;
                    for(size_t k=0;k<wheels.size();++k){
                        const auto axis=driver->pose(*wheels[k],m).rot.right();
                        const auto degrees=std::atan2(-axis.x,axis.y)/rad;
                        require(near(degrees,angle[k/2]*m.roll),"key steering");
                        if(alpha==1.&&k%2)csv<<','<<degrees;
                    }
                    if(alpha==1.)csv<<','<<m.yaw/rad<<','<<m.pitch/rad<<'\n';
                }
            }
        };
        input.key('W',true);input.key('D',true);run(120);
        require(s.drill.driveSpeed>0.&&near(s.drill.steer,1.)&&s.drill.rollDistance>1.,"W+D");
        input.key('W',false);input.key('D',false);input.key(32,true);run(90);
        require(near(s.drill.driveSpeed,0.)&&near(s.drill.steer,0.),"brake");
        const auto parked=s.animation(s.camera(),1.);
        input.move(21.,-12.);run(30);
        const auto aimed=s.animation(s.camera(),1.);
        require(!near(parked.yaw,aimed.yaw)&&!near(parked.pitch,aimed.pitch),"mouse aim");
        for(auto* w:wheels)require(same(driver->pose(*w,parked),driver->pose(*w,aimed)),"park while aiming");
        input.key(32,false);input.key('S',true);input.key('A',true);run(120);
        require(s.drill.driveSpeed<0.&&near(s.drill.steer,-1.)&&s.drill.rollDistance<parked.rollMetres-1.,"S+A");
        input.key('S',false);input.key('A',false);input.key(32,true);run(90);
        require(near(s.drill.driveSpeed,0.)&&near(s.drill.steer,0.),"reverse brake");
        s.reset(o);const auto reset=s.animation(s.camera(),.37);
        require(near(reset.roll,0.)&&near(reset.rollMetres,0.),"reset");
        pass("default controls, W+D, brake, aim while stopped, S+A, brake, reset and interpolated Motion");
    }
};
} // namespace
int main(int argc,char** argv){
    Test test;
    try{
        if(argc!=3)throw std::runtime_error("usage: TestAAWheels Content/Flight fresh-directory");
        const std::filesystem::path out=argv[2];std::filesystem::create_directories(out);
        require(std::filesystem::is_empty(out),"use a fresh output directory");
        test.log.open(out/"checks.log");test.csv.open(out/"wheels.csv");
        require(bool(test.log&&test.csv),"cannot write wheel results");
        test.mesh(argv[1]);test.sweep();test.drive(argv[1]);
        return 0;
    }catch(const std::exception& e){
        test.log<<"FAIL "<<e.what()<<'\n';std::cerr<<"FAIL "<<e.what()<<'\n';return 1;
    }
}
