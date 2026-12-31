#include "Chart.h"
namespace air {
bool Chart::update(const Camera& eye,double time,double radius,bool north,double extent,const MapLayout* local){
    if(radius<=0||extent<=0||atlas.size()!=size_t(atlasSide*atlasSide))return false;
    const auto f=eye.bodyRot.forward();
    const double a=north?0.:-std::atan2(f.y,f.x);
    const auto motion=eye.bodyPos-origin;
    if(radius==half&&time>=stamp&&motion.length2()<10000.){
        if(time-stamp<1./42. && std::abs(a-rotation)<.035)return false;
        if(std::abs(a-rotation)<.00045&&std::hypot(motion.x,motion.y)<.18)return false;
    }
    origin=eye.bodyPos;stamp=time;half=radius;
    rotation=a;cosine=std::cos(a);sine=std::sin(a);
    const TacticalLayer overlay(local);
    constexpr double r=side*.5;
    const double px=radius/r,scale=atlasSide/(extent*2.);
    for(int row=0;row<side;++row){
        const double dy=row+.5-r;
        for(int col=0;col<side;++col){
            const double dx=col+.5-r,d2=dx*dx+dy*dy;
            auto& pixel=disc[row*side+col];
            if(d2>(r+.4)*(r+.4)){pixel=0;continue;}
            const auto p=location(dx*px,dy*px);
            const double u=p.y*scale+atlasSide*.5-.5,v=-p.x*scale+atlasSide*.5-.5;
            const double fade=d2<(r-1)*(r-1)?1.:sat(r+.4-std::sqrt(d2));
            const auto alpha=std::uint32_t(255.*fade+.5)<<24;
            if(u<0||v<0||u>=atlasSide-1||v>=atlasSide-1){pixel=0x002a1f0du|alpha;continue;}
            const int x=int(u),y=int(v),i=y*atlasSide+x;
            const double sx=u-x,sy=v-y;
            auto channel=[&](int shift){
                auto read=[&](int at){return double((atlas[at]>>shift)&255u);};
                return std::uint32_t(.5+mix(mix(read(i),read(i+1),sx),
                    mix(read(i+atlasSide),read(i+atlasSide+1),sx),sy))<<shift;
            };
            pixel=alpha|channel(0)|channel(8)|channel(16);
            // Sample the source, not the downsampled whole-world map, inside
            // the photographed area. Blend at the rim only in the atlas.
            if(overlay.tile&&std::max(std::abs(p.x),std::abs(p.y))<.94*overlay.half)
                pixel=overlay.composite(p.x,p.y,pixel);
        }
    }
    return true;
}
}
