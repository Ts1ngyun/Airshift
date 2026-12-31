#include "DeliveryRig.h"
#include "Drills.h"
#include <algorithm>
#include <array>
#include <iterator>
#include <cmath>

namespace air {
namespace delivery_detail {
using RGB=std::uint32_t;
constexpr RGB webbing=0xa48d5f,steel=0x757d7b,olive=0x636447,hardware=0x41494a,
              rubber=0x22272a,paint=0xdb7c34,metal=0xb7b7aa;
constexpr Vec3 x{1,0,0},y{0,1,0},z{0,0,1};
// Extents of the supplied Viewer body sections, leaving the traversing barrel
// free of the pallet. The AA's model datum is higher than the wheel truck's.
struct Load {
    double center,halfLength,halfWidth,base,roof;
    double rearChock,frontChock,track;
};
bool profile(Unit kind,Load& p) {
    switch(kind){
    case Unit::AA:        p={0.,4.6,2.22,-4.,1.59,-3.77,3.72,1.85};break;
    case Unit::Light:     p={0.,5.73,2.53,-2.35,1.88,-3.84,4.17,1.94};break;
    case Unit::Runner:    p={0.,4.34,2.14,-2.35,3.21,-3.12,3.23,1.61};break;
    case Unit::Tank:
    case Unit::Armor:     p={-1.58,4.62,2.49,-2.35,.94,-4.96,1.88,1.67};break;
    case Unit::LightTank: p={-1.39,3.55,1.95,-2.35,1.68,-4.43,1.51,1.28};break;
    case Unit::Hauler:    p={0.,5.9,2.88,-2.35,4.73,-4.76,4.58,2.45};break;
    default:return false;
    }
    return true;
}
RGB pack(RGB rgb,double light,double opacity=1.) {
    const auto byte=[&](unsigned shift){
        return static_cast<RGB>(clamp(double((rgb>>shift)&255u)*light+.5,0.,255.));
    };
    return byte(16)|(byte(8)<<8)|(byte(0)<<16)|(RGB(255.*sat(opacity)+.5)<<24);
}
void quad(Surface& dst,unsigned a,unsigned b,unsigned c,unsigned d) {
    dst.indices.insert(dst.indices.end(),{a,b,c,a,c,d});
}
// The three canopies, 24 upper shrouds, central junction and lower tethers
// share the user's original vehicle parachute UVs and bind-to-pose transforms.
// This data stays in the drawing unit. No world or hit-test geometry is added.
namespace drop936 {
struct Point {
    std::int16_t px,py,pz;
    std::int8_t nx,ny,nz;
    std::uint16_t u,v;
    std::uint32_t rgb;
    Vec3 position()const{return Vec3{double(px),double(py),double(pz)}*.001;}
    Vec3 normal()const{return Vec3{double(nx),double(ny),double(nz)}*(1./127.);}
};
struct Skin {std::uint8_t joint[8],weight[8];};
struct PoseKey {
    std::int16_t qw,qx,qy,qz,tx,ty,tz;
    Quat rotation()const{return Quat{double(qw),double(qx),double(qy),double(qz)}.unit();}
    Vec3 translation()const{return Vec3{double(tx),double(ty),double(tz)}*.002;}
};
#include "DeliveryMesh.inl"
static_assert(std::size(domes)==2697&&std::size(domesIndex)==3*4708&&std::size(domesSkin)==std::size(domes));
static_assert(std::size(bridles)==531&&std::size(bridlesIndex)==3*336&&std::size(bridlesSkin)==std::size(bridles));
static_assert(std::size(releasedBridlesSkin)==std::size(bridles));
static_assert(std::size(junction)==1250&&std::size(junctionIndex)==3*1252);
static_assert(std::size(tether)==35&&std::size(tetherIndex)==144);
static_assert(std::size(keys)==216&&std::size(keys[0])==123);
struct Joint {
    Vec3 a,b,c,offset;
    Vec3 vector(Vec3 p)const{return a*p.x+b*p.y+c*p.z;}
};
struct Pose {
    Joint bones[123];
    explicit Pose(double seconds){
        // Retain all 200 paired samples across the sim's ten-second descent.
        // Use 30 Hz from the completion clip while cloth is still drawn.
        // The released shrouds have a separate palette and bind pose.
        const double frame=seconds<10.?199.*sat(seconds/10.):200.+clamp((seconds-10.)*30.,0.,15.);
        const auto a=static_cast<unsigned>(frame),b=std::min(a+1,a<200?199u:215u);
        const auto f=frame-a;
        for(unsigned j=0;j<std::size(bones);++j){
            const auto& from=keys[a][j];const auto& to=keys[b][j];
            const auto r=from.rotation(),s=to.rotation();
            // Blend the two complete point transforms together. The offset
            // belongs to the same basis as the root-relative rotation.
            bones[j]={mix(r.forward(),s.forward(),f),mix(r.right(),s.right(),f),
                      mix(r.up(),s.up(),f),mix(from.translation(),to.translation(),f)};
        }
    }
    void transform(Vec3& p,Vec3& n,const Skin& skin,unsigned base)const{
        Vec3 pos{},normal{};
        for(unsigned k=0;k<8&&skin.weight[k];++k){
            const auto& bone=bones[base+skin.joint[k]];
            const double w=skin.weight[k]*(1./255.);
            pos+=(bone.vector(p)+bone.offset)*w;
            normal+=bone.vector(n)*w;
        }
        p=pos;
        if(normal.length2()>.000001)n=normal;
    }
};
} // namespace drop936

struct Rig {
    Surface& solid;
    Surface& glow;
    Vec3 origin;
    Quat rot;
    Load load;
    double t,deployment,power,clearance;
    // The opaque effects batch is unlit. Shade at mesh generation with the
    // range's sun in vehicle coordinates, retaining the soft fabric folds.
    Vec3 sun;
    std::uint32_t add(Surface& dst,Vec3 p,Vec3 normal,RGB rgba,float s=.5f,float vCoord=.5f){
        // During braking the load is level. Clip the additively blended
        // exhaust at the landing surface and soften its last few centimetres.
        if(&dst==&glow){
            const double floor=load.base-clearance+.33;
            const auto alpha=std::uint32_t((rgba>>24)*smooth(floor,floor+.21,p.z));
            p.z=std::max(p.z,floor);
            rgba=(rgba&0xffffffu)|(alpha<<24);
        }
        const Vec3 v=origin+rot.rotate(p),n=rot.rotate(normal);
        const auto i=static_cast<std::uint32_t>(dst.vertices.size());
        dst.vertices.push_back({float(v.x),float(v.y),float(v.z),
            float(n.x),float(n.y),float(n.z),s,vCoord,rgba});
        return i;
    }
    void face(Vec3 a,Vec3 b,Vec3 c,Vec3 d,RGB rgb) {
        const auto n=cross(b-a,d-a).unit();
        const auto color=pack(rgb,.63+.42*sat(dot(sun,n))+.074*n.z);
        const auto i=add(solid,a,n,color);
        for(Vec3 p:{b,c,d})add(solid,p,n,color);
        quad(solid,i,i+1,i+2,i+3);
    }
    // Half axes in local metres. The same basis also works on spun straps.
    void box(Vec3 p,Vec3 a,Vec3 b,Vec3 c,RGB tint){
        for(double sign:{-1.,1.}){
            const Vec3 i=a*sign,j=b*sign,k=c*sign;
            face(p+i-j-k,p+i+j-k,p+i+j+k,p+i-j+k,tint);
            face(p+j-k-i,p+j+k-i,p+j+k+i,p+j-k+i,tint);
            face(p+k-i-j,p+k+i-j,p+k+i+j,p+k-i+j,tint);
        }
    }
    void strap(Vec3 a,Vec3 b,double width,double depth,RGB tint){
        const auto k=(b-a).unit(),u=cross(k,std::abs(k.y)<.92?y:x).unit();
        const auto v=cross(k,u);
        box((a+b)*.5,u*depth,v*width,(b-a)*.5,tint);
    }
    void tube(Vec3 a,Vec3 b,double base,double tip,RGB tint,int sides=8) {
        auto k=(b-a).unit(),u=cross(k,std::abs(k.x)<.9?x:y).unit(),v=cross(k,u);
        const auto first=static_cast<std::uint32_t>(solid.vertices.size());
        for(int i=0;i<sides;++i){
            const double angle=2.*pi*i/sides;
            const Vec3 n=u*std::cos(angle)+v*std::sin(angle);
            const auto col=pack(tint,.68+.40*sat(dot(n,sun)));
            add(solid,a+n*base,n,col);add(solid,b+n*tip,n,col);
        }
        for(int i=0;i<sides;++i){
            const auto j=first+2*i,m=first+2*((i+1)%sides);
            quad(solid,j,m,m+1,j+1);
        }
    }
    void jet(Vec3 root,Vec3 aim,double phase) {
        if(power<.002)return;
        const auto d=aim.unit(),a=cross(x,d).unit(),b=cross(d,a);
        const auto reach=(.45+3.9*power)*(.964+.073*std::sin(t*37.+phase));
        struct Layer {double length,radius,alpha;RGB rgb;};
        constexpr Layer bands[]={{0.,.148,.86,0xfff6d4},{.06,.185,.81,0xffeea8},
            {.19,.282,.32,0xffb34d},{.36,.24,.19,0xff9c4d},{.58,.3,.086,0xff8132},
            {.74,.23,.033,0xf85c27},{1.,.1,0.,0xe97438}};
        constexpr int sides=12;
        for(int pass=0;pass<2;++pass){
            bool first=true;
            for(auto band:bands){
                const auto start=static_cast<unsigned>(glow.vertices.size());
                for(int j=0;j<sides;++j){
                    const double angle=2.*pi*j/sides;
                    const auto n=a*std::cos(angle)+b*std::sin(angle);
                    const double flutter=1.+.13*band.length*std::sin(3.*angle+phase+t*42.);
                    const Vec3 v=root+d*(band.length*reach*flutter*(pass?.66:1.))
                               +n*(band.radius*(pass?.54:1.)*flutter);
                    add(glow,v,n,pack(pass?0xffe5a4:band.rgb,1.,power*band.alpha));
                }
                if(!first)for(int j=0;j<sides;++j){
                    const auto i=start+j,k=start+(j+1)%sides;
                    quad(glow,i-sides,k-sides,k,i);
                }
                first=false;
            }
        }
        // Intersecting planes use the same drifting turbulent-gas UV
        // domain as the jet exhaust. Their axes stay on the nozzle.
        for(int j=0;j<3;++j) {
            const auto spin=phase+2.3*t+pi*j/3.;
            const auto side=(a*std::cos(spin)+b*std::sin(spin))*(.48+.31*power);
            const auto tip=root+d*(reach*1.21);
            const auto low=pack(0xff8436,1.,.15*power),high=pack(0xffcd7a,1.,.33*power);
            auto i=add(glow,root-side,-d,high,.6f,0.f);
            add(glow,root+side,-d,high,1.f,0.f);
            add(glow,tip+side,-d,low,1.f,1.f);
            add(glow,tip-side,-d,low,.6f,1.f);
            quad(glow,i,i+1,i+2,i+3);
        }
    }
    void motor(Vec3 p,double fore,double side){
        const Vec3 d=Vec3{fore*.085,side*.15,-1.}.unit();
        const auto at=[&](double k){return p+d*k;};
        tube(at(-.99),at(-.97),.001,.13,hardware);
        tube(at(-.97),at(-.88),.13,.217,steel);
        tube(at(-.88),at(-.69),.217,.217,olive);
        tube(at(-.69),at(-.59),.219,.219,paint);
        tube(at(-.59),at(-.35),.217,.217,olive);
        tube(at(-.35),at(-.28),.23,.23,steel);
        tube(at(-.28),at(-.22),.216,.116,hardware);
        tube(at(-.22),at(-.04),.116,.193,rubber);
        tube(at(-.04),p,.199,.199,steel);
        tube(p,at(-.12),.177,.105,0x221a17);
        tube(at(-.12),at(-.14),.105,.001,0x100c0a);
        jet(p,d,fore*1.7+side*2.3);
    }
    void cradle(Vec3 hub){
        const double l=load.halfLength+.12,w=load.halfWidth+.15;
        // The pallet is lower than the tyres. Withdraw its two leaves into
        // the side rails, then raise the outboard motors clear of uneven rock.
        const double fold=1.-smooth(.98,2.72,clearance);
        const double lift=.68*(1.-smooth(.31,.98,clearance));
        const Vec3 middle{load.center,0,load.base-.113+lift};
        const double track=mix(load.track,w,fold);
        const auto plate=[&](Vec3 at,double length,double width,double depth,RGB color){
            if(fold<=0.){box(at,x*length,y*width,z*depth,color);return;}
            for(double side:{-1.,1.})
                box(at+y*(side*mix(.5*width,w,fold)),x*length,
                    y*mix(.5*width,.05,fold),z*depth,color);
        };
        plate(middle,l,w-.12,.103,olive);
        const Vec3 roof{load.center,0,load.roof+.22};
        // Steel spreader takes the horizontal bridle tension. Four vertical
        // webbing runs can now clear both the roof and the tracks.
        for(double s:{-1.,1.}){
            box(roof+x*(s*.77*l),x*.06,y*w,z*.072,steel);
            box(roof+y*(s*w),x*(.77*l),y*.055,z*.068,hardware);
            box(middle+y*(s*track)+z*.107,x*(l-.05),y*mix(.443,.06,fold),z*.015,rubber);
            for(double f:{-1.,1.}){
                const Vec3 pos{f<0.?load.rearChock:load.frontChock,s*track,load.base+.11+lift};
                box(pos,x*.14,y*mix(.394,.06,fold),z*.11,hardware);
                box(pos+z*.115,x*.09,y*mix(.382,.05,fold),z*.012,paint);
                const Vec3 corner=roof+Vec3{.77*l*f,s*w,0};
                strap(corner-y*(s*.61),corner-x*(f*.61),.054,.046,olive);
            }
        }
        for(int i=-4;i<=4;i++){
            const Vec3 beam=middle+x*(l*.211*i);
            plate(beam-z*.117,.092,w,.055,hardware);
            if(i%2==0)plate(beam+z*.104,.041,load.track-.44,.009,hardware);
        }
        for(double s:{-1.,1.}){
            const auto edge=middle+y*(w*s);
            box(edge,x*l,y*.12,z*.143,hardware);
            box(edge+z*.128,x*l,y*.15,z*.038,steel);
            for(double f:{-1.,1.}){
                const Vec3 eye=edge+x*(f*.77*l);
                const auto pod=edge+x*(f*.56*l)+y*(s*.39);
                box(pod-y*(s*.17)+z*.056,x*.29,y*.27,z*.115,hardware);
                motor(pod-z*.147,f,s);
                // Four load-bearing bridles keep the sling clear of the
                // tyres, hull and the model's elevated turret.
                const auto shoulder=Vec3{eye.x,eye.y,load.roof+.22};
                const auto end=hub+Vec3{f*.174,s*.104,0.};
                strap(eye,shoulder,.057,.054,webbing);
                lowerTether(shoulder,end);
                tube(shoulder-x*.123,shoulder+x*.123,.102,.102,hardware);
                strap(mix(eye,shoulder,.85),mix(eye,shoulder,.92),.069,.071,steel);
                strap(mix(eye,shoulder,.72),mix(eye,shoulder,.82),.067,.069,hardware);
                // Tie-down runs pull the chassis into the chocks.
                const auto foot=edge+x*(f*.94*l);
                const Vec3 anchor{(f<0.?load.rearChock:load.frontChock)-f*.70,
                                  s*track,load.base+.71+lift};
                strap(foot,anchor,.056,.038,webbing);
                strap(mix(foot,anchor,.31),mix(foot,anchor,.50),.07,.044,rubber);
                tube(eye+z*.04,eye+z*.41,.117,.09,steel);
                strap(mix(shoulder,end,.85),mix(shoulder,end,.94),.085,.059,hardware);
                strap(mix(shoulder,end,.79),mix(shoulder,end,.835),.08,.051,paint);
                for(int j=0;j<3;++j)
                    box(edge+x*(f*(.91*l-.242*j))+y*(s*.127),x*.067,y*.018,z*.082,j==1?metal:paint);
            }
        }
        box(hub,x*.276,y*.207,z*.126,hardware);
        tube(hub+z*.08,hub+z*.38,.17,.127,steel);
    }
    template<size_t N> void triangles(std::uint32_t base,const std::uint16_t (&indices)[N]){
        for(auto i:indices)solid.indices.push_back(base+i);
    }
    void lowerTether(Vec3 a,Vec3 b) {
        using namespace drop936;
        const auto along=b-a,k=along.unit(),u=cross(k,std::abs(k.x)<.9?x:y).unit(),v=cross(k,u);
        const auto base=static_cast<std::uint32_t>(solid.vertices.size());
        for(const auto& vertex:tether){
            const auto p=vertex.position(),raw=vertex.normal();
            const auto normal=(u*raw.x+v*raw.y+k*raw.z).unit();
            // Fit the measured 0.005..3.642 m local axis to each spreader.
            const auto at=a+along*((p.z-.005)/3.637)+(u*p.x+v*p.y)*2.2;
            add(solid,at,normal,pack(vertex.rgb,.70+.37*sat(dot(normal,sun))));
        }
        triangles(base,tetherIndex);
    }
    void cloth(Vec3 hub){
        if(deployment<=.001)return;
        using namespace drop936;
        const Pose pose(t);
        const double rise=.026+.974*smooth(0.,.57,deployment);
        const double spread=.026+.974*smooth(.16,1.,deployment);
        // Gravity steadies the suspension relative to the rolling vehicle.
        // Fabric motion comes entirely from the two matched animation tracks.
        const auto up=(rot.conj().rotate(z)*.78+z*.22).unit();
        const auto right=cross(up,x).unit(),forward=cross(right,up);
        const auto at=hub+z*.33;
        const auto draw=[&](const auto& points,const auto& indices,const Skin* skin,unsigned offset,bool fabric){
            const auto base=static_cast<std::uint32_t>(solid.vertices.size());
            for(unsigned i=0;i<std::size(points);++i){
                const auto& vertex=points[i];
                Vec3 p=vertex.position(),n=vertex.normal();
                if(skin)pose.transform(p,n,skin[i],offset);
                // Source cord radius is 20 mm. Match the previous 44 mm
                // display radius so long slanting lines survive rasterisation.
                if(skin&&!fabric)p+=n.unit()*.024;
                p=at+(forward*p.x+right*p.y)*spread+up*(p.z*rise);
                n=((forward*n.x+right*n.y)*rise+up*(n.z*spread)).unit();
                const auto value=pack(vertex.rgb,.68+.42*sat(dot(n,sun))+.07*n.z);
                // Keep the existing cloth shader selected for canopy fabric only.
                add(solid,p,n,value,(fabric?-3.f:0.f)+vertex.u/65535.f,vertex.v/65535.f);
            }
            triangles(base,indices);
        };
        draw(junction,junctionIndex,nullptr,0,false);
        draw(bridles,bridlesIndex,t<10.?bridlesSkin:releasedBridlesSkin,75,false);
        draw(domes,domesIndex,domesSkin,0,true);
    }
};
#include "DeliveryDust.inl"
} // namespace delivery_detail

void drawDelivery(Surface& solid,Surface& glow,Vec3 vehicleCentre,Quat vehicleRot,
                  Unit vehicle,double seconds,double deploy,double thrust){
    using namespace delivery_detail;
    Load load{};
    if(!profile(vehicle,load)||!vehicleCentre.valid()||!std::isfinite(vehicleRot.length2())||
       !std::isfinite(seconds)||!std::isfinite(deploy)||!std::isfinite(thrust))return;
    const auto rot=vehicleRot.unit();
    // Reserve the complete LOD0 in these same two frame-local batches.
    solid.vertices.reserve(solid.vertices.size()+(deploy>.001?9400u:4900u));
    solid.indices.reserve(solid.indices.size()+(deploy>.001?32300u:13500u));
    Rig rig{solid,glow,vehicleCentre,rot,load,seconds,sat(deploy),sat(thrust),Drills::fall(seconds),
        rot.conj().rotate(Vec3{.47,.58,.67}.unit())};
    const Vec3 hub{load.center,0.,mix(load.roof+.54,std::max(6.,load.roof+3.),smooth(0.,.43,deploy))};
    rig.cradle(hub);
    rig.cloth(hub);
}

// LandingEffectID -> Smoke_01_HD, SmokeOut LOD 0. Reuse the source timing,
// green-channel coverage, scale and opacity. This pass has no effect on play.
void drawLandingDust(Surface& vapor,Vec3 pad,Vec3 eye,Quat view,double elapsed) {
    using namespace delivery_detail;
    using namespace delivery_detail::dust936;
    if(!(elapsed>delay&&elapsed<delay+lifeMax)||!pad.valid()||!eye.valid()||
       !std::isfinite(view.length2())||view.length2()<1.e-12)return;
    const auto rot=view.unit();
    const auto age=elapsed-delay;
    struct Puff {Vec3 p; double distance,spin,radius,opacity,frame;};
    std::array<Puff,count> cloud{};
    std::size_t active=0;
    // Deterministic stratified azimuth and per-particle variation leave
    // ordnance, vehicle and replay random streams untouched.
    std::uint32_t state=936;
    const auto sample=[&](){state=1664525u*state+1013904223u;return double(state>>8)*(1./16777216.);};
    const auto at=[](const auto& curve,double u){
        const double pos=sat(u)*(std::size(curve)-1);
        const auto i=std::min(std::size_t(pos),std::size(curve)-2);
        return mix(curve[i],curve[i+1],pos-i);
    };
    for(unsigned k=0;k<count;++k){
        const double angle=(k+sample())*2.*pi/count;
        const double life=mix(lifeMin,lifeMax,sample());
        const double friction=mix(dragMin,dragMax,sample());
        const double speed=mix(speedMin,speedMax,sample());
        const double rise=mix(riseMin,riseMax,sample());
        const double diameter=mix(widthMin,widthMax,sample());
        const double orientation=sample()*2.*pi;
        const double rate=mix(turnMin,turnMax,sample())*2.*pi;
        const double dz=sample()*cylinderHeight;
        if(age>=life)continue;
        const double u=age/life;
        // Integrate constant upward acceleration and linear drag in metres.
        const double travel=(1.-std::exp(-friction*age))/friction;
        const double radial=radius*(1.+speed*travel);
        const double h=elevation+dz+(rise-accel/friction)*travel+accel*age/friction;
        const auto p=pad+Vec3{radial*std::cos(angle),radial*std::sin(angle),h};
        cloud[active++]={p,(p-eye).length2(),orientation+age*rate,
                         diameter*.5*at(sizeCurve,u),at(alphaCurve,u),at(frameCurve,u)};
    }
    std::sort(cloud.begin(),cloud.begin()+active,[](const Puff& a,const Puff& b){return a.distance>b.distance;});
    for(std::size_t i=0;i<active;++i){
        const auto& puff=cloud[i];
        const double c=std::cos(puff.spin),s=std::sin(puff.spin);
        const Vec3 a=(rot.right()*c+rot.up()*s)*puff.radius;
        const Vec3 b=(rot.up()*c-rot.right()*s)*puff.radius;
        const auto n=-rot.forward();
        const int frame=int(puff.frame);
        const double blend=puff.frame-frame;
        // Linear sub-image blending by superposing the adjacent frames.
        // The one-texel inset keeps filtering inside a 128-pixel cell.
        for(int j=0;j<2;++j){
            const auto alpha=puff.opacity*(j?blend:1.-blend);
            if(alpha<.5/255.)continue;
            const int cell=std::min(63,frame+j);
            struct Corner { Vec3 p; double tu,tv; };
            using Polygon=std::array<Corner,8>;
            Polygon panel{};
            int points=0;
            for(unsigned k:{0u,1u,3u,2u}){
                const auto point=puff.p+a*(k&1?1.:-1.)+b*(k&2?-1.:1.);
                const double tu=-3.+(cell%8+(k&1?127.:1.)/128.)*.125;
                const double tv=(cell/8+(k&2?127.:1.)/128.)*.125;
                panel[points++]={point,tu,tv};
            }
            // A flat sprite cutting into the runway makes a hard stripe. Fade
            // its first metre above the contact plane. Split at the ramp ends
            // to preserve the sampled opacity, UVs and spin above the ground.
            const auto split=[&](double height,Polygon& low){
                Polygon high{};
                int top=0,bottom=0;
                for(int k=0;k<points;++k){
                    const auto from=panel[k],to=panel[(k+1)%points];
                    const auto position=from.p.z-height,next=to.p.z-height;
                    if(position>=0.)high[top++]=from;
                    if(position<=0.)low[bottom++]=from;
                    if((position<0.&&next>0.)||(position>0.&&next<0.)){
                        const auto f=position/(position-next);
                        const Corner edge{mix(from.p,to.p,f),mix(from.tu,to.tu,f),mix(from.tv,to.tv,f)};
                        high[top++]=edge;low[bottom++]=edge;
                    }
                }
                panel=high;points=top;
                return bottom;
            };
            const auto send=[&](const Polygon& polygon,int count){
                if(count<3)return;
                const auto base=static_cast<std::uint32_t>(vapor.vertices.size());
                for(int k=0;k<count;++k){
                    const auto& v=polygon[k];const auto p=v.p;
                    const auto color=pack(tint,1.,alpha*sat(p.z-pad.z));
                    vapor.vertices.push_back({float(p.x),float(p.y),float(p.z),
                        float(n.x),float(n.y),float(n.z),float(v.tu),float(v.tv),color});
                    if(k>=2)vapor.indices.insert(vapor.indices.end(),{base,base+k-1u,base+k});
                }
            };
            Polygon lower{};
            split(pad.z,lower);
            const auto countLow=split(pad.z+1.,lower);
            send(lower,countLow);send(panel,points);
        }
    }
}
} // namespace air
