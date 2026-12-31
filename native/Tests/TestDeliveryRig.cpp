// Seven original vehicle meshes, airborne rigging and separate additive jets.
// Exercise the draw path directly, with no graphics API or playable session.
#include "DeliveryRig.h"
#include "FlightModels.h"
#include "Ordnance.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

namespace {
using namespace air;
void verify(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
Vec3 point(const Vertex& v){return {v.x,v.y,v.z};}
bool same(const Surface& a,const Surface& b){
    return a.vertices.size()==b.vertices.size() && a.indices==b.indices &&
           (a.vertices.empty()||!std::memcmp(a.vertices.data(),b.vertices.data(),a.vertices.size()*sizeof(Vertex)));
}
void validate(const Surface& s,Vec3 origin,double bound){
    verify(s.indices.size()%3==0,"incomplete triangle");
    for(const auto& v:s.vertices){
        const auto p=point(v)-origin;
        const Vec3 normal{v.nx,v.ny,v.nz};
        verify(p.valid()&&p.length2()<bound*bound,"rig outside vehicle bounds");
        verify(std::abs(normal.length2()-1.)<.00001,"non-unit normal");
        verify(std::isfinite(v.u)&&std::isfinite(v.v),"invalid texcoord");
    }
    for(auto i:s.indices)verify(i<s.vertices.size(),"invalid vertex index");
}
void fitted(const Model& model,Unit type){
    double wheel=999.,roof=-999.;
    for(const auto& part:model.parts)for(const auto& v:part.geo.vertices){
        wheel=std::min(wheel,double(v.z));
        roof=std::max(roof,double(v.z));
    }
    Surface rig,jets;
    drawDelivery(rig,jets,{},Quat{},type,.95,1.,1.);
    double floor=999.,top=0.,radius=0.;
    for(const auto& v:rig.vertices){
        floor=std::min(floor,double(v.z));
        if(v.u>=-1.5)continue;
        top=std::max(top,double(v.z));
        radius=std::max(radius,double(std::hypot(v.x,v.y)));
        verify(v.z>roof+9.,"inflated canopy intersects vehicle");
        verify(v.u>=-3.001&&v.u<=-1.999&&v.v>=0.&&v.v<=1.,"cloth outside material UVs");
    }
    verify(wheel>floor&&wheel-floor<.4,"pallet offset from original mesh");
    // Frame 18.905 of the three supplied LOD0 canopies, with vehicle-dependent
    // spreader height and longitudinal centre. The old single-dome radius
    // would truncate the outer two parachutes.
    verify(top>36.3&&top<38.2&&radius>16.7&&radius<17.9,"three-canopy dimensions");
    verify(!jets.indices.empty(),"missing ignition");
    for(const auto& v:jets.vertices)verify(v.z<wheel,"retro exhaust above deck");
}
void threeCanopies(){
    auto rig=[](double seconds){
        Surface s,g;
        drawDelivery(s,g,{},Quat{},Unit::AA,seconds,1.,0.);
        return s;
    };
    const auto rest=rig(0.);
    std::vector<size_t> parent(rest.vertices.size());
    std::map<std::array<int,3>,size_t> weld;
    std::size_t fabric=0,triangles=0;
    Vec3 lo{100,100,100},hi{-100,-100,-100};
    for(size_t i=0;i<rest.vertices.size();++i){
        parent[i]=i;
        const auto& v=rest.vertices[i];if(v.u>=-1.5)continue;
        const auto key=std::array{int(std::round(v.x*1000.)),int(std::round(v.y*1000.)),int(std::round(v.z*1000.))};
        parent[i]=weld.emplace(key,i).first->second;
        lo={std::min(lo.x,double(v.x)),std::min(lo.y,double(v.y)),std::min(lo.z,double(v.z))};
        hi={std::max(hi.x,double(v.x)),std::max(hi.y,double(v.y)),std::max(hi.z,double(v.z))};
        ++fabric;
    }
    const auto find=[&](size_t i){while(parent[i]!=i)i=parent[i];return i;};
    for(size_t k=0;k<rest.indices.size();k+=3){
        const auto a=rest.indices[k];if(rest.vertices[a].u>=-1.5)continue;
        for(int j=1;j<3;++j){
            const auto b=rest.indices[k+j];
            verify(rest.vertices[b].u< -1.5,"mixed canopy and chassis face");
            parent[find(b)]=find(a);
        }
        ++triangles;
    }
    std::set<size_t> groups;
    for(size_t i=0;i<parent.size();++i)if(rest.vertices[i].u< -1.5)groups.insert(find(i));
    verify(groups.size()==3&&fabric==2697&&triangles==4708,"source LOD0 count or disconnected fabric");
    verify((hi-lo-Vec3{23.46256,26.80718,11.78022}).length()<.0025,"unscaled source canopy bounds");
    // Check every frame boundary and its interpolation midpoint, including
    // the last visible sample under the completion skin.
    for(unsigned k=0;k<430;++k) {
        const double t=k<398?5.*k/199.:k==398?10.-1.e-7:10.+(k-399)/60.;
        const auto current=rig(t);
        validate(current,{},44.);
        verify(current.indices==rest.indices,"changes to LOD0 during animation");
    }
    const auto mid=rig(3.44),last=rig(10.-1.e-7),release=rig(10.);
    double drift=0.,jointError=0.;
    for(const auto* sample:{&mid,&last,&release}){
        validate(*sample,{},40.);
        verify(sample->indices==rest.indices&&sample->vertices.size()==rest.vertices.size(),"animation changed topology");
    }
    for(size_t i=0;i<parent.size();++i){
        if(rest.vertices[i].u< -1.5)drift=std::max(drift,(point(rest.vertices[i])-point(mid.vertices[i])).length());
        jointError=std::max(jointError,(point(last.vertices[i])-point(release.vertices[i])).length());
    }
    verify(drift>.20&&jointError<.10,"frozen cloth or discontinuous completion skeleton");
    std::cout<<"PASS "<<groups.size()<<" connected canopies, "<<fabric<<" fabric vertices, "<<triangles
             <<" triangles, maximum transition displacement "<<jointError<<" m\n";
}
void landing(){
    const Vec3 pad{10.,4.,32.};
    const auto view=Quat::euler(1.4,-.34,.18);
    const auto eye=pad-view.forward()*23.;
    const auto plume=[&](double seconds,Quat angle){
        Surface s;
        drawLandingDust(s,pad,eye,angle,seconds);
        return s;
    };
    const double nan=std::numeric_limits<double>::quiet_NaN();
    for(double seconds:{-2.,0.,.05,2.051,3.,nan})
        verify(plume(seconds,view).vertices.empty(),"out-of-window landing dust");
    verify(plume(.25,Quat{nan,0,0,0}).vertices.empty(),"invalid camera emitted dust");
    int samples=0;double farthest=0.;
    for(auto rot:{view,Quat::euler(.17,-pi*.5,0.),Quat::euler(-.7,.13,1.)}) {
        for(int frame=0;frame<=252;++frame) {
            const auto seconds=frame*dt;
            const auto s=plume(seconds,rot);
            validate(s,pad,32.);
            verify(same(s,plume(seconds,rot)),"landing renderer changed between invocations");
            if(seconds>=.12&&seconds<=.98)verify(s.indices.size()>=20u*6u,"missing smoke burst");
            for(const auto& vertex:s.vertices){
                const auto p=point(vertex)-pad;
                verify(p.z>=-.00001,"unclipped landing billboard");
                verify(vertex.u>=-3.f&&vertex.u<=-2.f&&vertex.v>=0.f&&vertex.v<=1.f,"dust atlas bounds");
                if(p.z<.00001)verify((vertex.color>>24)==0,"hard edge at ground");
                farthest=std::max(farthest,std::hypot(p.x,p.y));
            }
            ++samples;
        }
    }
    verify(farthest>6.&&farthest<31.,"landing plume spread");
    std::cout<<"PASS "<<samples<<" grounded smoke frames, bounded cutout UVs and deterministic timing\n";
}
void append(){
    Surface s,g;
    const auto nan=std::numeric_limits<double>::quiet_NaN();
    drawDelivery(s,g,{},Quat{},Unit::Jet,0.,1.,1.);
    drawDelivery(s,g,{nan,0.,0.},Quat{},Unit::Tank,0.,1.,1.);
    drawDelivery(s,g,{},Quat{},Unit::Tank,0.,nan,1.);
    verify(s.vertices.empty()&&g.vertices.empty(),"invalid load emitted geometry");
    drawDelivery(s,g,{},Quat{},Unit::Light,1.,1.,1.);
    Surface before=s,burn=g;
    drawDelivery(s,g,{},Quat{},Unit::Light,1.,1.,1.);
    const auto check=[](const Surface& a,const Surface& both){
        verify(both.indices.size()==2*a.indices.size()&&both.vertices.size()==2*a.vertices.size(),"batch overwritten");
        for(std::size_t i=0;i<a.indices.size();++i)
            verify(both.indices[i]==a.indices[i]&&both.indices[i+a.indices.size()]==a.indices[i]+a.vertices.size(),"index offset");
    };
    check(before,s);check(burn,g);
}
}
int main(int argc,char** argv){
    try{
        FlightModels models;
        std::string error;
        if(!models.load(argc>1?argv[1]:"AirshiftUE/Content/Flight",error))throw std::runtime_error(error);
        const Vec3 origin{250.,-400.,602.};
        int trials=0;
        for(auto type:{Unit::Light,Unit::Runner,Unit::AA,Unit::Armor,Unit::Tank,Unit::LightTank,Unit::Hauler}){
            auto model=models.airframe(type);
            verify(model!=nullptr,"missing vehicle");
            fitted(*model,type);
            for(double deploy:{-.25,0.,.001,.002,.04,.23,.57,.80,.91,1.,1.5})
            for(double thrust:{0.,.001,.4,1.35})
            for(double bank:{0.,.23,-.4}){
                const auto rot=Quat::euler(.39,bank*.8,bank);
                Surface s,g,reference,flame;
                drawDelivery(s,g,origin,rot,type,3.42,deploy,thrust);
                drawDelivery(reference,flame,origin,rot,type,3.42,sat(deploy),sat(thrust));
                verify(same(s,reference)&&same(g,flame),"non-deterministic or unclamped draw");
                validate(s,origin,40.);validate(g,origin,15.);
                verify(g.vertices.empty()==(thrust<.002),"thrust switch");
                const bool cloth=std::any_of(s.vertices.begin(),s.vertices.end(),[](const Vertex& v){return v.u<-1.5;});
                verify(cloth==(deploy>.001),"deployment switch");
                ++trials;
            }
        }
        threeCanopies();landing();append();
        std::cout<<"PASS 7 original vehicles, "<<trials<<" airborne states and consecutive batches\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<"FAIL "<<e.what()<<'\n';
        return 1;
    }
}
