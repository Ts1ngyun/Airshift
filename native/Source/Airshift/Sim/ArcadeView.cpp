// Segmented, depth-tested flight gates. These are course signage rather than
// optional combat particles. Both graphics back ends consume the same buffers.
#include "Arcade.h"

namespace air {
void Arcade::guide(Surface& solid,Surface& glow,Vec3 camera,double clock)const {
    if(!race()||done())return;
    using Tint=std::uint32_t;
    auto rgba=[](Tint c,double opacity) {
        return ((c&255u)<<16)|(c&0xff00u)|((c>>16)&255u)|(Tint(255.*sat(opacity)+.5)<<24);
    };
    Vec3 axis{1,0,0};
    auto face=[&](Surface& out,Vec3 a,Vec3 b,Vec3 c,Vec3 d,Tint col,double alpha) {
        const auto index=std::uint32_t(out.vertices.size());
        const auto tint=rgba(col,alpha);
        for(auto v:{a,b,c,d})out.vertices.push_back({float(v.x),float(v.y),float(v.z),float(-axis.x),float(-axis.y),float(-axis.z),.5f,.5f,tint});
        out.indices.insert(out.indices.end(),{index,index+1,index+2,index,index+2,index+3});
    };
    const int last=std::min(rules.rings,cursor+4);
    for(int i=cursor;i<last;++i){
        const auto& g=gates[i];
        axis=g.normal;
        const bool activeGate=i==cursor;
        const double dist=(g.centre-camera).length();
        if(dist>1500.)continue;
        const bool end=i+1==rules.rings;
        const double radius=g.radius;
        const double scale=clamp(dist/440.,.74,2.1);
        const Tint stripe=activeGate?(end?0xffae48:mode==coast?0x23edc3:0xff9546):0xa5c2c6;
        const Tint rim=activeGate?0x172e36:0x42565b;
        auto point=[&](double a,double r,double x=0.) {
            return g.point(r*std::cos(a),r*std::sin(a),x);
        };
        auto ring=[&](Surface& mesh,double r0,double r1,double a,double b,double x,Tint ink,double opacity) {
            face(mesh,point(a,r0,x),point(b,r0,x),point(b,r1,x),point(a,r1,x),ink,opacity);
        };
        const int count=activeGate?128:64;
        for(int q=0;q<count;++q){
            const double a=q*2.*pi/count,b=(q+1)*2.*pi/count;
            if(!activeGate&&q%4==3)continue;
            const double strip=(activeGate?1.07:.58)*scale;
            const double w=radius+strip;
            ring(solid,radius,w,a,b,0.,rim,1.);
            ring(solid,radius+.15*strip,radius+.76*strip,a,b,-.046,stripe,1.);
            // A few brighter pixels travel around the rim. The aperture remains
            // clear so even the innermost lane is usable from the cockpit.
            if(activeGate) {
                const double bead=std::pow(std::max(0.,std::cos(4.*a-3.4*clock)),10.);
                ring(glow,radius+.15*strip,radius+.72*strip,a,b,-.063,stripe,.11+.43*bead);
                ring(glow,radius-strip*.24,w+strip*.26,a,b,-.069,stripe,.048+.042*bead);
                if(q%4==0)ring(solid,w+.22*scale,w+(q%16==0?1.56:.96)*scale,a,a+.008,-.04,0xe6f7ef,1.);
            }
        }
        if(!activeGate)continue;
        for(int k=0;k<4;k++){
            const double a=k*.5*pi;
            for(int side:{-1,1}){
                const Vec3 d=g.side*std::cos(a)+g.up*std::sin(a),s=g.up*std::cos(a)-g.side*std::sin(a);
                auto p=[&](double r,double t){return g.centre+d*(radius+scale*r)+s*(scale*side*t)-g.normal*.11;};
                face(solid,p(1.,0.),p(4.9,4.25),p(6.7,4.25),p(2.8,0.),0x09252a,1.);
                face(solid,p(1.65,0.),p(5.45,4.25),p(6.2,4.25),p(2.4,0.),stripe,1.);
                // Four short registration ticks identify the centre bonus.
                const double inner=radius*.38;
                ring(glow,inner-.22*scale,inner+.22*scale,a,a+.097*side,-.08,stripe,.43);
            }
        }
    }
}
} // namespace air
