#include "AirShadow.h"
#include <algorithm>
#include <cmath>
namespace air {
// Half-open scanline convention. A shared edge covers a sample exactly once.
void AirShadow::fill(Sample a,Sample b,Sample c){
    if(b.y<a.y)std::swap(a,b);
    if(c.y<b.y)std::swap(b,c);
    if(b.y<a.y)std::swap(a,b);
    const int lo=(std::max)(0,int(std::ceil(a.y))),hi=(std::min)(side,int(std::ceil(c.y)));
    if(hi<=lo)return;
    const double slope=(c.x-a.x)/(c.y-a.y);
    const double dy=(c.z-a.z)/(c.y-a.y);
    for(int row=lo;row<hi;++row) {
        double l=a.x+(double(row)-a.y)*slope;
        const auto p=row<b.y?a:b,q=row<b.y?b:c;
        double r=p.x+(double(row)-p.y)*(q.x-p.x)/(q.y-p.y);
        double z0=a.z+(double(row)-a.y)*dy;
        double z1=p.z+(double(row)-p.y)*(q.z-p.z)/(q.y-p.y);
        if(l>r){std::swap(l,r);std::swap(z0,z1);}
        const int from=(std::max)(0,int(std::ceil(l)));
        const int to=(std::min)(side,int(std::ceil(r)));
        if(to<=from)continue;
        // Alpha carries coverage. The red and green bytes encode the
        // nearest sun-facing height in local metres (biased 8.8 fixed point).
        const double step=(z1-z0)/(r-l);
        double height=z0+(from-l)*step;
        for(int k=from;k<to;++k,height+=step){
            auto& dst=pixels[row*side+k];
            const auto code=uint32_t(clamp((height+32.)*256.+.5,1.,65535.));
            dst=std::max(dst,0xff000000u|code);
        }
    }
}

bool AirShadow::update(const Model& model,Quat orientation,const Motion& motion,double width){
    const bool same=previous==&model&&priorSpan==width;
    if(same&&motion.seconds>=prior.seconds){
        const bool rotating=std::abs(dot(orientation,priorRot))<.99999;
        const bool mechanism=std::abs(prior.blend-motion.blend)>.01||std::abs(prior.gear-motion.gear)>.01||
            std::abs(prior.roll-motion.roll)>.08||std::abs(prior.pitch-motion.pitch)>.08||
            std::abs(prior.yaw-motion.yaw)>.08;
        const bool rotors=model.find("body")==nullptr;
        const double age=motion.seconds-prior.seconds;
        // Never reuse a previous mask after a zero-time hangar switch
        // or when an attitude change is wider than a shadow tap.
        if(!rotating&&!mechanism&&(!rotors||age<1./45.-1.e-7))return false;
    }
    previous=&model;
    prior=motion;priorRot=orientation;priorSpan=width;
    pixels.assign(side*side,0u);
    const double density=side/width,center=.5*(side-1);
    for(const auto& part:model.parts){
        if(part.geo.texture=="Glass")continue;
        const auto pose=model.pose(part,motion);
        const auto q=orientation*pose.rot;
        const auto origin=footprint(orientation.rotate(pose.pos));
        const auto x=footprint(q.forward())*(density*pose.scale);
        const auto y=footprint(q.right())*(density*pose.scale);
        const auto z=footprint(q.up())*(density*pose.scale);
        if(!part.flex.empty())part.deform(displaced,part.track(motion));
        const auto& vertices=part.flex.empty()?part.geo.vertices:displaced;
        points.resize(vertices.size());
        const double u=center+density*origin.x,v=center+density*origin.y;
        for(size_t i=0;i<vertices.size();++i){
            const auto& p=vertices[i];
            points[i]={u+x.x*p.x+y.x*p.y+z.x*p.z,v+x.y*p.x+y.y*p.y+z.y*p.z,
                       origin.z+q.rotate({p.x,p.y,p.z}).z*pose.scale};
        }
        const auto& tris=part.geo.indices;
        for(size_t i=0;i<tris.size();i+=3)fill(points[tris[i]],points[tris[i+1]],points[tris[i+2]]);
    }
    return true;
}
} // namespace air
