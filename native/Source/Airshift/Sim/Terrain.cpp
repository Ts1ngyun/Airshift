// Airshift | Frost Bay. Original island field, obstacle layout and draw geometry.
// North X, east Y, sea level Z=0. See Docs/FROST.md.
#include "Terrain.h"
#include "Training.h"

#include <array>
#include <atomic>
#include <bit>
#include <cstring>
#include <fstream>
#include <limits>
#include <locale>
#include <map>
#include <numeric>
#include <sstream>
#include <string_view>

namespace air {
namespace frost {

constexpr double inf=std::numeric_limits<double>::infinity();
constexpr Vec3 ex{1,0,0},ey{0,1,0},ez{0,0,1};
constexpr auto iMin=[](int a,int b) { return a<b?a:b; };
constexpr auto iMax=[](int a,int b) { return a>b?a:b; };
constexpr double low(double a,double b) { return a<b?a:b; }
constexpr double high(double a,double b) { return a>b?a:b; }
constexpr double square(double x) { return x*x; }
constexpr Vec3 rgb(std::uint32_t hex) {
    return {double((hex>>16)&255),double((hex>>8)&255),double(hex&255)};
}
std::uint32_t pixel(Vec3 c) {
    const auto pack=[](double q){return static_cast<std::uint32_t>(clamp(q+.5,0.,255.));};
    return 0xff000000u|(pack(c.z)<<16)|(pack(c.y)<<8)|pack(c.x);
}
std::uint32_t scatter(std::uint32_t v) {
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;
    return v;
}
double value(int x,int y) {
    const auto n=scatter(std::uint32_t(x)*0x1f1f1f1fu ^ std::uint32_t(y)*0x9e3779b9u);
    return double(n)/4294967296.;
}
double noise(double x,double y) {
    const auto a=static_cast<int>(std::floor(x)),b=static_cast<int>(std::floor(y));
    const double u=smooth(0,1,x-a),v=smooth(0,1,y-b);
    return mix(mix(value(a,b),value(a+1,b),u),mix(value(a,b+1),value(a+1,b+1),u),v);
}
struct Random {
    std::uint32_t state;
    double next() { state=state*1664525u+1013904223u;return scatter(state)/4294967296.; }
    double range(double a,double b) { return mix(a,b,next()); }
};

struct Bounds {
    Vec3 minP{inf,inf,inf},maxP{-inf,-inf,-inf};
    void add(Vec3 p) {
        minP={low(minP.x,p.x),low(minP.y,p.y),low(minP.z,p.z)};
        maxP={high(maxP.x,p.x),high(maxP.y,p.y),high(maxP.z,p.z)};
    }
    bool overlaps(Vec3 p,double radius) const {
        return p.x>=minP.x-radius&&p.x<=maxP.x+radius&&p.y>=minP.y-radius&&p.y<=maxP.y+radius
            && p.z>=minP.z-radius&&p.z<=maxP.z+radius;
    }
    static bool slab(double p,double v,double a,double b,double& entry,double& exit) {
        if(std::abs(v)<1.e-12) return p>=a&&p<=b;
        double first=(a-p)/v,last=(b-p)/v;
        if(first>last) std::swap(first,last);
        entry=high(entry,first); exit=low(exit,last);
        return entry<=exit;
    }
    double ray(Vec3 p,Vec3 v,double last) const {
        double start=0;
        if(!slab(p.x,v.x,minP.x,maxP.x,start,last)||!slab(p.y,v.y,minP.y,maxP.y,start,last)
           ||!slab(p.z,v.z,minP.z,maxP.z,start,last)) return inf;
        return start;
    }
};

// Oriented prisms use the very same placement, basis and extents for mesh,
// line of sight and collision. Cylinders use analytic sides and two endcaps.
struct Piece {
    Vec3 centre,half;
    Vec3 x=ex,y=ey,z=ez;
    Vec3 color{};
    bool round=false,solid=true;
    int detail=0;
    // In the rescue boat's local frame the hull section is a trapezoid.
    // The signed slope of its half-beam keeps mesh and solid sides aligned.
    double taper=0;
    bool metal=false,sphere=false;
    Bounds bounds() const {
        const double beam=half.y+std::abs(taper)*half.x;
        const Vec3 r{std::abs(x.x*half.x)+std::abs(y.x*beam)+std::abs(z.x*half.z),
                     std::abs(x.y*half.x)+std::abs(y.y*beam)+std::abs(z.y*half.z),
                     std::abs(x.z*half.x)+std::abs(y.z*beam)+std::abs(z.z*half.z)};
        return {centre-r,centre+r};
    }
    Vec3 local(Vec3 p) const { return {dot(p,x),dot(p,y),dot(p,z)}; }
    bool overlaps(Vec3 point,double r) const {
        const Vec3 p=local(point-centre);
        const double dz=high(0,std::abs(p.z)-half.z);
        if(sphere) return p.length2()<=square(half.x+r);
        if(round) return square(high(0,std::hypot(p.x,p.y)-half.x))+square(dz)<=square(r);
        if(taper!=0) {
            const double edge=clamp(p.x,-half.x,half.x),nearY=std::abs(p.y)-half.y;
            if(nearY<=taper*edge) return square(p.x-edge)+square(dz)<=square(r);
            const double side=clamp((p.x+taper*nearY)/(1+square(taper)),-half.x,half.x);
            return square(p.x-side)+square(nearY-taper*side)+square(dz)<=square(r);
        }
        return square(high(0,std::abs(p.x)-half.x))+square(high(0,std::abs(p.y)-half.y))+square(dz)<=square(r);
    }
    double ray(Vec3 p,Vec3 v,double last) const {
        p=local(p-centre);v=local(v);
        if(sphere) {
            const double r2=half.x*half.x;
            if(p.length2()<=r2) return 0;
            const double a=v.length2(),b=dot(p,v),c=p.length2()-r2;
            const double disc=b*b-a*c;
            if(a<1.e-20||b>0||disc<0) return inf;
            const double t=(-b-std::sqrt(disc))/a;
            return t<=last?t:inf;
        }
        if(!round&&taper==0) return Bounds{-half,half}.ray(p,v,last);
        double start=0;
        if(!Bounds::slab(p.z,v.z,-half.z,half.z,start,last)) return inf;
        if(taper!=0) {
            if(!Bounds::slab(p.x,v.x,-half.x,half.x,start,last)) return inf;
            for(int sign:{-1,1})
                if(!Bounds::slab(sign*p.y-p.x*taper,sign*v.y-v.x*taper,-inf,half.y,start,last)) return inf;
            return start;
        }
        const double a=v.x*v.x+v.y*v.y,b=p.x*v.x+p.y*v.y,c=p.x*p.x+p.y*p.y-half.x*half.x;
        if(a<1.e-20) return c<=0?start:inf;
        const double delta=b*b-a*c;
        if(delta<0) return inf;
        const double root=std::sqrt(delta);
        start=high(start,(-b-root)/a);
        return start<=low(last,(-b+root)/a)?start:inf;
    }
};

struct Gap { Vec3 n; double d; };
// Closest support plane, including rounded edges and the undersides of
// bridges. A padded bounding box alone would catch an otherwise clear wing.
Gap support(const Piece& p,Vec3 centre) {
    const Vec3 v=p.local(centre-p.centre),h=p.half;
    const auto world=[&](Vec3 n,double d){return Gap{p.x*n.x+p.y*n.y+p.z*n.z,d};};
    if(p.sphere) {
        const double r=v.length();
        return world(r>1.e-12?v/r:ez,r-h.x);
    }
    Vec3 nearest;
    const double sx=v.x>=0?1.:-1.,sy=v.y>=0?1.:-1.,sz=v.z>=0?1.:-1.;
    double sd=std::abs(v.z)-h.z;
    Vec3 axis=ez*sz;
    auto face=[&](double distance,Vec3 n){if(distance>sd){sd=distance;axis=n;}};
    if(p.round) {
        const double r=std::hypot(v.x,v.y);
        const Vec3 side=r>1.e-12?Vec3{v.x/r,v.y/r,0}:ex;
        face(r-h.x,side);
        nearest=side*low(r,h.x);
    } else {
        double u=clamp(v.x,-h.x,h.x);
        const double dy=std::abs(v.y)-h.y;
        if(dy>p.taper*u)u=clamp((v.x+p.taper*dy)/(1+square(p.taper)),-h.x,h.x);
        nearest={u,sy*low(std::abs(v.y),h.y+p.taper*u),0};
        face(std::abs(v.x)-h.x,ex*sx);
        const double inv=1./std::sqrt(1.+square(p.taper));
        face((dy-p.taper*v.x)*inv,Vec3{-p.taper,sy,0}*inv);
    }
    if(sd<=0)return world(axis,sd);
    nearest.z=clamp(v.z,-h.z,h.z);
    const Vec3 diff=v-nearest;
    const double length=diff.length();
    return length>1.e-12?world(diff/length,length):world(axis,sd);
}
template<class Distance>
void advanceSphere(Vec3 a,Vec3 v,double radius,ContactSkin skin,SurfaceContact& best,Distance distance) {
    double t=0;
    // Convex distance has a supporting plane at every iterate. Skip only
    // the portion in front of that plane, including on fast oblique passes.
    for(int n=0;n<20;++n) {
        const Vec3 c=a+v*t;
        const Gap g=distance(c);
        const double separation=g.d-radius;
        if(separation<1.e-6) {
            const double depth=high(0.,-separation);
            if(!best||t<best.fraction-1.e-8||(std::abs(t-best.fraction)<1.e-8&&
                (depth>best.depth+1.e-8||(std::abs(depth-best.depth)<1.e-8&&dot(v,g.n)<dot(v,best.normal)))))
                best={skin,c-g.n*g.d,g.n,t,depth};
            return;
        }
        const double speed=-dot(v,g.n);
        if(speed<=1.e-12)return;
        t+=separation/speed;
        if(t>best.fraction+1.e-10)return;
        t=low(t,best.fraction);
    }
}
struct Branch { Bounds box; int first=0,end=0,left=-1,right=-1; };
struct Structures {
    std::vector<Piece> pieces;
    std::vector<int> order;
    std::vector<Branch> nodes;
    int split(int first,int end) {
        const auto id=static_cast<int>(nodes.size());
        nodes.emplace_back();
        Branch branch;branch.first=first;branch.end=end;
        for(int i=first;i<end;++i) {
            const auto box=pieces[order[i]].bounds();
            branch.box.add(box.minP);branch.box.add(box.maxP);
        }
        if(end-first>6) {
            const Vec3 size=branch.box.maxP-branch.box.minP;
            const auto axis=size.z>high(size.x,size.y)?ez:size.x>size.y?ex:ey;
            const int middle=(first+end)/2;
            std::nth_element(order.begin()+first,order.begin()+middle,order.begin()+end,
                [&](int a,int b){return dot(pieces[a].centre,axis)<dot(pieces[b].centre,axis);});
            branch.left=split(first,middle);branch.right=split(middle,end);
        }
        nodes[id]=branch;
        return id;
    }
    void prepare() {
        for(int i=0;i<static_cast<int>(pieces.size());++i) if(pieces[i].solid) order.push_back(i);
        if(!order.empty()) split(0,static_cast<int>(order.size()));
    }
    bool overlaps(Vec3 p,double radius,int node=0) const {
        if(nodes.empty()) return false;
        const auto& part=nodes[node];
        if(!part.box.overlaps(p,radius)) return false;
        if(part.left>=0) return overlaps(p,radius,part.left)||overlaps(p,radius,part.right);
        for(int i=part.first;i<part.end;++i) if(pieces[order[i]].overlaps(p,radius)) return true;
        return false;
    }
    void sweep(Vec3 a,Vec3 v,double r,SurfaceContact& best,int node=0) const {
        if(nodes.empty())return;
        const auto& part=nodes[node];
        const Vec3 pad{r,r,r};
        if(!std::isfinite(Bounds{part.box.minP-pad,part.box.maxP+pad}.ray(a,v,best.fraction)))return;
        if(part.left>=0) {
            sweep(a,v,r,best,part.left);sweep(a,v,r,best,part.right);return;
        }
        for(int i=part.first;i<part.end;++i) {
            const Piece& p=pieces[order[i]];
            const Bounds b=p.bounds();
            if(!std::isfinite(Bounds{b.minP-pad,b.maxP+pad}.ray(a,v,best.fraction)))continue;
            advanceSphere(a,v,r,p.metal?ContactSkin::Metal:ContactSkin::Concrete,best,
                [&](Vec3 c){return support(p,c);});
        }
    }
    double hit(Vec3 start,Vec3 direction,double last,int node=0) const {
        if(nodes.empty()) return inf;
        const auto& part=nodes[node];
        if(!std::isfinite(part.box.ray(start,direction,last))) return inf;
        if(part.left>=0) {
            const double d=hit(start,direction,last,part.left);
            return low(d,hit(start,direction,low(d,last),part.right));
        }
        double best=inf;
        for(int i=part.first;i<part.end;++i)
            best=low(best,pieces[order[i]].ray(start,direction,low(best,last)));
        return best;
    }
};

struct Node {
    float height=0,road=80,reserved=0;
};
static_assert(sizeof(Node)==12 && std::endian::native==std::endian::little);

// Offshore islands occupy separate glacial basins and soundings. No radial
// rim or global ice plateau. World coordinates also drive the water channels
// so a straight view to sea remains possible between distant mountain arms.
double distant(double x,double y,double edgeHeight,double outside) {
    const double close=1.-smooth(1900,7800,outside);
    const double u=x+339*(noise(x/1920+15,y/1320+7)-.5)+128*close*(noise(x/512+22,y/436)-.5);
    const double v=y+481*(noise(x/1640+33,y/2170+41)-.5)+142*close*(noise(x/385,y/533+9)-.5);
    const double fold=noise(u/677+32,v/723+38);
    const double rib=noise((u+.56*v)/347.,(v-.61*u)/469.+21.);
    const double notch=noise((u-.49*v)/214.-12.,(v+.5*u)/245.);
    const double detail=noise(u/131+37.,v/96+59.);
    const double cleft=std::abs(2.*rib-1.);
    double h=-55;
    const auto massif=[&](double cx,double cy,double length,double width,double yaw,
                          double height,double phase) {
        if(std::abs(u-cx)>length+width||std::abs(v-cy)>length+width) return;
        const double c=std::cos(yaw),s=std::sin(yaw);
        const double a=((u-cx)*c+(v-cy)*s)/length;
        if(std::abs(a)>1.1) return;
        const double b=((v-cy)*c-(u-cx)*s)/width;
        const double r=b+.15*std::sin(4.6*a+phase)+.18*(fold-.5);
        const double run=std::abs(a);
        const double cut=std::abs(r);
        const double envelope=1.-.38*run-.62*a*a-.57*cut-.57*r*r;
        if(envelope<=0.) return;
        // Multiple teeth lie along the ridge, rather than a single cone. A
        // second, offset frequency leaves saddles between the high summits.
        const double tooth=std::abs(std::sin(a*8.4+.65*b+phase))+
                           .49*std::abs(std::sin(a*18.1-1.3*b-2.*phase));
        const double crest=1.18-.202*tooth+.18*(fold-.48)-.12*cleft;
        const double nose=.94+.10*std::sin(b*4.3+2.4*a+phase);
        h=high(h,height*envelope*crest*nose-52.);
    };
    // North. Tall serrated peaks far behind low, discontinuous headlands.
    massif(6310,-1670,3430,2390,1.06,1740,1.0);
    massif(7420,1070,2590,2250,.63,1600,2.3);
    massif(5560,930,1780,1740,1.33,1090,.28);
    massif(3540,-1260,1700,870,.72,464,.3);
    massif(3130,1140,1410,709,-.67,327,1.72);
    massif(3930,-4700,2520,1780,1.07,1340,2.69);
    massif(3960,3790,1310,1750,.82,849,.7);
    massif(5740,5120,1640,1980,-.4,1510,.34);
    massif(9120,3620,2420,1670,.85,951,.63);
    massif(4680,-4160,1860,734,-.04,486,1.04);
    massif(7630,-5210,2890,1170,.14,978,2.3);
    // East, south and west face different channels, depths and silhouettes.
    massif(280,5240,2540,1860,-.14,1380,.45);
    massif(-1310,6470,2200,1920,.29,1660,2.83);
    massif(-3140,3130,1740,1270,-.61,752,1.44);
    massif(-4210,4760,2040,1530,.81,1220,1.92);
    massif(-6700,511,3280,2350,1.08,1470,2.7);
    massif(-5170,-1457,2750,1930,1.36,1590,1.43);
    massif(-3360,-1710,1830,880,1.49,657,.29);
    massif(-3940,-5210,2190,1290,-.41,927,1.13);
    massif(-859,-6680,3530,2110,.25,1520,1.87);
    massif(790,-3370,1800,1030,-.18,634,2.23);

    const double reefs=noise(u/814.,v/639.+32)+.35*(fold-.5)+.1*close*(detail-.5);
    h=high(h,-47.+(162.+165.*fold)*smooth(.55,.98,reefs));
    const double sharpness=smooth(110.,670.,h);
    h+=smooth(26.,182.,h)*(61.*(fold-.5)+close*(48.*(rib-.5)+25.*(detail-.5)));
    h+=sharpness*(136.*(notch-.5)+close*(108.*(detail-.5)+78.*(rib-.5)));
    const auto sound=[&](double a,double b,double radius,double fan,double bend) {
        const double forward=x*a+y*b;
        if(forward<=1610) return;
        const double across=std::abs(y*a-x*b+bend*(noise(x/1290+9.,y/1620)-.53));
        const double width=radius+fan*forward;
        const double open=(1.-smooth(width,width+forward*.13,across))*smooth(1610.,2570.,forward);
        h=low(h,mix(h,-60.,open));
    };
    sound(.922,.387,90.,.039,326.);
    sound(.848,-.53,127.,.061,476.);
    sound(.446,.895,174.,.032,218.);
    sound(-.856,.516,148.,.103,402.);
    sound(-.639,-.769,232.,.068,631.);
    sound(.34,-.94,182.,.055,277.);
    // Slender secondary islets frame the channels but never close them.
    massif(3190,-2610,1006,254,-.5,204,1.6);
    massif(4450,1420,1211,280,-.29,183,2.53);
    massif(3460,2270,931,312,1.03,269,1.47);
    h=mix(h,-70.,smooth(10900.,14600.,outside));
    return mix(edgeHeight,h,smooth(3.,374.,outside));
}
struct Grid {
    int width=0,height=0;
    static constexpr int margin=100;
    double step=8,limitX=0,limitY=0,maxGround=0,maxInner=0;
    std::vector<double> xs,ys;
    std::vector<Node> samples;
    std::vector<float> approach;
    void prepareApproach(double ex,double ey) {
        // A broad ramp before each crest. Propagation uses actual grid
        // distances, including the enlarged, non-uniform outer islands.
        // The steep decorative mountains outside the range do not vote.
        approach.resize(samples.size());
        for(int j=0;j<height;++j)for(int i=0;i<width;++i)
            approach[index(i,j)]=(std::abs(xs[i])<=ex+60.&&std::abs(ys[j])<=ey+60.)?
                float(high(0.,z(i,j))):0.f;
        auto extend=[&](int i,int j,int u,int v,double distance){
            const int at=index(i,j);
            approach[at]=float(high(approach[at],approach[index(u,v)]-.165*distance));
        };
        for(int j=0;j<height;++j){
            for(int i=1;i<width;++i)extend(i,j,i-1,j,xs[i]-xs[i-1]);
            for(int i=width-2;i>=0;--i)extend(i,j,i+1,j,xs[i+1]-xs[i]);
        }
        for(int i=0;i<width;++i){
            for(int j=1;j<height;++j)extend(i,j,i,j-1,ys[j]-ys[j-1]);
            for(int j=height-2;j>=0;--j)extend(i,j,i,j+1,ys[j+1]-ys[j]);
        }
    }
    int index(int i,int j) const { return j*width+i; }
    const Node& at(int i,int j) const {return samples[index(i,j)];}
    double z(int i,int j) const {return at(i,j).height;}
    Vec3 point(int i,int j) const {return {xs[i],ys[j],z(i,j)};}
    bool load(const std::filesystem::path& path) {
        std::ifstream in(path,std::ios::binary);
        char tag[4];
        std::uint32_t w=0,h=0;float cell=0;
        if(!in.read(tag,4)||std::memcmp(tag,"ASG1",4)!=0||!in.read(reinterpret_cast<char*>(&w),4)||
           !in.read(reinterpret_cast<char*>(&h),4)||!in.read(reinterpret_cast<char*>(&cell),4)||
           w!=391||h!=315||cell!=8.f) return false;
        step=cell;
        const int nx=static_cast<int>(w),ny=static_cast<int>(h);
        width=nx+2*margin; height=ny+2*margin;
        limitX=step*(nx/2);limitY=step*(ny/2);
        const auto makeAxis=[&](int n) {
            std::vector<double> axis(n);
            double d=0,pitch=step;
            for(int k=1;k<=n/2;++k) {
                d+=pitch;
                axis[n/2+k]=d;axis[n/2-k]=-d;
                // Keep every 8 m core cell. Spend more of the same 100 rings
                // inside the new flight boundary (about 45 m at the outer
                // approaches, formerly 74 m) and retain the distant ridges.
                const int ring=k-(n/2-margin);
                if(ring>=0) pitch*=ring<25?1.061:ring<48?1.007:ring<86?1.049:1.126;
            }
            return axis;
        };
        xs=makeAxis(width);ys=makeAxis(height);
        samples.resize(width*height);
        for(int j=margin;j<height-margin;++j) {
            auto* row=samples.data()+index(margin,j);
            if(!in.read(reinterpret_cast<char*>(row),std::streamsize(w)*sizeof(Node))) return false;
            for(int i=0;i<nx;++i) {
                if(!(row[i].height>=-2000&&row[i].height<=9000&&row[i].road>=0&&row[i].road<1.e5
                    && (row[i].reserved==0||row[i].reserved==1))) return false;
                maxInner=high(maxInner,row[i].height);
            }
        }
        if(in.peek()!=std::char_traits<char>::eof()) return false;
        maxGround=maxInner;
        for(int j=0;j<height;++j) for(int i=0;i<width;++i) {
            const int ci=iMin(width-1-margin,iMax(margin,i)),cj=iMin(height-1-margin,iMax(margin,j));
            if(i==ci&&j==cj) continue;
            const double outside=std::hypot(xs[i]-xs[ci],ys[j]-ys[cj]);
            const double d=distant(xs[i],ys[j],z(ci,cj),outside);
            samples[index(i,j)].height=static_cast<float>(d);
            maxGround=high(maxGround,d);
        }
        return true;
    }
    int cell(double p,const std::vector<double>& axis,double extent) const {
        const int n=static_cast<int>(axis.size());
        if(std::abs(p)<=extent) return int(std::floor(p/step))+n/2;
        return iMin(n-2,iMax(0,int(std::upper_bound(axis.begin(),axis.end(),p)-axis.begin())-1));
    }
    int col(double x) const { return cell(x,xs,limitX); }
    int row(double y) const { return cell(y,ys,limitY); }
    // The height query and all draped roads follow the same winding. Render
    // (00,10,11) and (00,11,01); this is exact even on steep ridge crests.
    double sample(int i,int j,double u,double v) const {
        const double a=z(i,j),b=z(i+1,j+1);
        return v<=u ? (1-u)*a+(u-v)*z(i+1,j)+v*b : (1-v)*a+(v-u)*z(i,j+1)+u*b;
    }
    double ground(double x,double y) const {
        const int i=col(x),j=row(y);
        return sample(i,j,sat((x-xs[i])/(xs[i+1]-xs[i])),sat((y-ys[j])/(ys[j+1]-ys[j])));
    }
    bool reserved(double x,double y) const {
        const int i=col(x),j=row(y);
        for(int a=i;a<=i+1;++a) for(int b=j;b<=j+1;++b)
            if(at(a,b).reserved>0||at(a,b).road<12) return true;
        return false;
    }
    Vec3 normal(int i,int j) const {
        const int a=iMax(i-1,0),b=iMin(i+1,width-1),c=iMax(j-1,0),d=iMin(j+1,height-1);
        Vec3 n{(z(a,j)-z(b,j))/(xs[b]-xs[a]),(z(i,c)-z(i,d))/(ys[d]-ys[c]),1};
        // On a knife-edge ridge a central derivative can point away from
        // one adjacent face. Constrain the common normal against all six
        // incident facets before sharing it across sector boundaries.
        constexpr int dx[6]={1,1,0,-1,-1,0},dy[6]={0,1,1,0,-1,-1};
        const auto p=point(i,j);
        for(int k=0;k<6;++k) {
            const auto r=(k+1)%6;
            const int ia=i+dx[k],ja=j+dy[k],ib=i+dx[r],jb=j+dy[r];
            if(ia<0||ja<0||ib<0||jb<0||ia>=width||ib>=width||ja>=height||jb>=height) continue;
            const auto face=cross(point(ia,ja)-p,point(ib,jb)-p);
            n.z=high(n.z,.08-(n.x*face.x+n.y*face.y)/face.z);
        }
        return n.unit();
    }
    // Piecewise-linear, exact traversal. Test every cell boundary AND the
    // diagonal; a fixed distance march can skip thin ridges at grazing angles.
    double hit(Vec3 a,Vec3 b) const {
        const Vec3 d=b-a;
        if(a.z<=0.) return 0.;
        const double water=b.z<=0?a.z/-d.z:inf;
        const bool interior=high(std::abs(a.x),std::abs(b.x))<=limitX &&
                            high(std::abs(a.y),std::abs(b.y))<=limitY;
        if(low(a.z,b.z)>(interior?maxInner:maxGround)+.001) return water;
        int i=col(a.x),j=row(a.y);
        const int sx=(d.x>0)-(d.x<0), sy=(d.y>0)-(d.y<0);
        double t=0,prev=a.z-ground(a.x,a.y);
        if(prev<=0) return 0.;
        for(int k=0;k<width+height+4;++k) {
            const double invX=1./(xs[i+1]-xs[i]),invY=1./(ys[j+1]-ys[j]);
            const double tx=sx && (sx>0?i+2<width:i>0) ? (xs[i+(sx>0)]-a.x)/d.x : inf;
            const double ty=sy && (sy>0?j+2<height:j>0) ? (ys[j+(sy>0)]-a.y)/d.y : inf;
            const double stop=high(t,low(1,low(water,low(tx,ty))));
            const double u0=(a.x-xs[i])*invX,v0=(a.y-ys[j])*invY;
            const double dx=d.x*invX,dy=d.y*invY;
            const double diagonal=std::abs(dx-dy)>1.e-14?(v0-u0)/(dx-dy):inf;
            const auto crossAt=[&](double to) {
                const double next=a.z+to*d.z-sample(i,j,sat(u0+dx*to),sat(v0+dy*to));
                if(next<=0) return t+(to-t)*prev/(prev-next);
                t=to;prev=next;
                return inf;
            };
            if(diagonal>t&&diagonal<stop) {
                const auto delta=crossAt(diagonal);
                if(delta<inf) return delta;
            }
            const auto end=crossAt(stop);
            if(end<inf) return end;
            if(stop>=1 || stop>=water) return water;
            if(tx<=stop) i+=sx;
            if(ty<=stop) j+=sy;
        }
        return water;
    }
};

struct Site { double x=0,y=0,halfX=0,halfY=0,z=0; };
struct Runway { double x=0,y=0,length=0,z=0,heading=0; };
struct Frame {
    Vec3 p, x=ex,y=ey;
    Frame(Vec3 origin={},double yaw=0):p(origin),x{std::cos(yaw),std::sin(yaw),0},
        y{-std::sin(yaw),std::cos(yaw),0} {}
    Vec3 at(Vec3 a) const {return p+x*a.x+y*a.y+ez*a.z;}
    Vec3 at(double u,double v,double h=0) const {return at(Vec3{u,v,h});}
};
} // namespace frost

struct TerrainData {
    frost::Grid grid;
    frost::Structures site;
    std::map<std::string,frost::Site> bases;
    frost::Runway runway;
    frost::Frame field() const {return {{runway.x,runway.y,runway.z},runway.heading};}
};

namespace frost {
bool readRange(Terrain& t,TerrainData& d,const std::filesystem::path& file) {
    std::ifstream in(file);
    std::string line;
    bool hasExtent=false,frost=false,hasBand=false;
    int starts=0;
    const auto valid=[&](double x,double y){
        return std::abs(x)<=d.grid.limitX&&std::abs(y)<=d.grid.limitY;
    };
    const auto flyable=[&](double x,double y){
        // Air starts and service stations may sit over the real outer grid.
        // Keep roads, buildings and patrol slots on their surveyed core.
        return hasExtent&&std::abs(x)<=t.extentX&&std::abs(y)<=t.extentY;
    };
    while(std::getline(in,line)) {
        if(line.size()>131072) return false;
        std::istringstream row(line.substr(0,line.find('#')));
        row.imbue(std::locale::classic());
        std::string kind;
        if(!(row>>kind)) continue;
        if(kind=="layout") {
            std::string value;
            if(frost||!(row>>value)||value!="frost1") return false;
            frost=true;
        } else if(kind=="extent") {
            if(!(row>>t.extentX>>t.extentY)||t.extentX<=0||t.extentY<=0||
               !(t.extentX<=d.grid.xs.back()-1000.&&t.extentY<=d.grid.ys.back()-1000.)||hasExtent) return false;
            hasExtent=true;
        } else if(kind=="jet"||kind=="rotor"||kind=="duel"||kind=="opponent"||kind=="range") {
            const int bit=kind=="jet"?1:kind=="rotor"?2:kind=="duel"?4:kind=="opponent"?8:16;
            Vec3& pos=bit==1?t.jet:bit==2?t.rotor:bit==4?t.duel:bit==8?t.opponent:t.range;
            double& yaw=bit==1?t.jetYaw:bit==2?t.rotorYaw:bit==4?t.duelYaw:bit==8?t.opponentYaw:t.rangeYaw;
            if(starts&bit||!(row>>pos.x>>pos.y>>pos.z>>yaw)||!flyable(pos.x,pos.y)||
               !(pos.z>=0&&pos.z<20000&&std::abs(yaw)<=3600)) return false;
            pos.z+=t.floor(pos.x,pos.y);yaw*=rad;starts|=bit;
        } else if(kind=="runway") {
            auto& p=d.runway;
            if(p.length>0||!(row>>p.x>>p.y>>p.length>>p.z>>p.heading)||!valid(p.x,p.y)||p.length<100||p.length>5000||
               std::abs(p.z)>9000||std::abs(p.heading)>360) return false;
            p.heading*=rad;
        } else if(kind=="site") {
            Site p{};
            std::string key;
            if(!(row>>key>>p.x>>p.y>>p.halfX>>p.halfY>>p.z)||!valid(p.x,p.y)||
               p.halfX<=0||p.halfX>2000||p.halfY<=0||p.halfY>2000||std::abs(p.z)>9000||
               d.bases.size()>=256||!d.bases.emplace(key,p).second) return false;
        } else if(kind=="calibration"||kind=="board"||kind=="flyby") {
            Vec3 p{};
            if(!(row>>p.x>>p.y)||!valid(p.x,p.y)) return false;
            p.z=t.floor(p.x,p.y)+2.45;
            if(kind=="calibration") {
                if(hasBand) return false;
                t.calibration=p;
                hasBand=true;
            }
            else if(kind=="board") t.boards.push_back(p);
            else {
                Vec3 delta{};
                if(!(row>>delta.x>>delta.y)||!valid(p.x+delta.x,p.y+delta.y)||
                   !valid(p.x-delta.x,p.y-delta.y)) return false;
                t.flybys.push_back(p);t.swings.push_back(delta);
            }
        } else if(kind=="supply"||kind=="aa"||kind=="laser") {
            auto& set=kind=="supply"?t.supply:kind=="aa"?t.aa:t.lasers;
            for(int n=0;n<(kind=="laser"?3:1);++n) {
                Vec3 p{};
                if(!(row>>p.x>>p.y)||!(kind=="supply"?flyable(p.x,p.y):valid(p.x,p.y))||set.size()>1024) return false;
                p.z=kind=="aa"?4:1.55;
                if(kind=="supply" && (!(row>>p.z)||p.z<0||p.z>10000)) return false;
                p.z+=t.floor(p.x,p.y);set.push_back(p);
            }
        } else if(kind=="road") {
            double span=0;
            if(!(row>>span)||span<1||span>100||t.roads.size()>=256) return false;
            t.roadWidths.push_back(span);
            auto& road=t.roads.emplace_back();
            while(row>>std::ws && !row.eof()) {
                Vec3 p{};
                if(!(row>>p.x>>p.y)||!valid(p.x,p.y)||road.size()>=8192) return false;
                p.z=t.floor(p.x,p.y);
                if(road.empty()||(road.back()-p).length2()>.0001) road.push_back(p);
            }
            if(road.size()<2) return false;
        } else return false;
        std::string extra;
        if(row>>extra) return false;
    }
    // A partially deployed layout cannot provide an empty training field.
    for(const auto* key:{"observatory","beacon","westpier","seaplane","village","research",
                         "weather","northdock","bridge_a","bridge_b","lift"})
        if(!d.bases.contains(key)) return false;
    return in.eof()&&hasExtent&&hasBand&&frost&&starts==31&&t.roads.size()==13&&
           t.supply.size()==4&&t.lasers.size()==18&&t.aa.size()==14&&
           t.boards.size()==3&&t.flybys.size()==5&&d.runway.length>0;
}
} // namespace frost


namespace frost {
namespace paint {
constexpr Vec3 ice=rgb(0xe6e9e5),white=rgb(0xf7f7ef),cream=rgb(0xe3dac5),
    concrete=rgb(0xa8a9a2),apron=rgb(0x878a88),alloy=rgb(0x9daeb5),steel=rgb(0x52606b),
    iron=rgb(0x323d46),coal=rgb(0x20272e),rubber=rgb(0x171e20),glass=rgb(0x315770),
    tide=rgb(0x678998),jade=rgb(0x36726f),gold=rgb(0xf6ad35),
    signal=rgb(0xe33828),ember=rgb(0xff672f),ox=rgb(0xa93a2a),copper=rgb(0x8d482c),
    pine=rgb(0xa68054),timber=rgb(0x765339),honey=rgb(0xe4ab59),sun=rgb(0xffe5a4);
}
using namespace paint;

// Every structure lives in the coordinate system of its actual graded site.
// Major solids are inserted once. The same definitions build the draw batches
// and the BVH, including vaulted roofs, bridge clearances and radio domes.
struct Yard {
    TerrainData& data;
    Frame frame;
    Vec3 world(double x,double y,double z=0) const {return frame.at(x,y,z);}
    double deck(double x,double y) const {
        const auto p=world(x,y);
        return data.grid.ground(p.x,p.y)-frame.p.z;
    }
    void box(double x,double y,double z,double sx,double sy,double h,Vec3 color,bool solid=true,
             int detail=0,bool metal=false) {
        if(sx<=0||sy<=0||h<=0) return;
        data.site.pieces.push_back({world(x,y,z+h*.5),{sx*.5,sy*.5,h*.5},
                                    frame.x,frame.y,ez,color,false,solid,detail,0,metal});
    }
    void beam(Vec3 p,Vec3 q,double w,double h,Vec3 color,bool solid=false,int detail=0,bool metal=true) {
        const auto a=frame.at(p),b=frame.at(q);
        const Vec3 u=(b-a).unit();
        if(u.length2()<.5||w<=0||h<=0) return;
        const auto side=cross(std::abs(u.z)>.99999?frame.x:ez,u).unit();
        data.site.pieces.push_back({(a+b)*.5,{(b-a).length()*.5,w*.5,h*.5},u,side,cross(u,side),
                                    color,false,solid,detail,0,metal});
    }
    void tube(Vec3 p,Vec3 q,double r,Vec3 color,bool solid=false,int detail=0,bool metal=true) {
        const auto a=frame.at(p),b=frame.at(q);
        const Vec3 axis=(b-a).unit();
        if(axis.length2()<.5||r<=0) return;
        const auto u=cross(std::abs(axis.z)>.9999?frame.x:ez,axis).unit();
        data.site.pieces.push_back({(a+b)*.5,{r,r,(b-a).length()*.5},u,cross(axis,u),axis,
                                    color,true,solid,detail,0,metal});
    }
    void drum(double x,double y,double z,double radius,double h,Vec3 c,bool solid=true,int detail=0,bool metal=true) {
        tube({x,y,z},{x,y,z+h},radius,c,solid,detail,metal);
    }
    void orb(double x,double y,double z,double r,Vec3 c,bool solid=true) {
        data.site.pieces.push_back({world(x,y,z),{r,r,r},frame.x,frame.y,ez,c,true,solid,0,0,false,true});
    }
    void ring(double x,double y,double z,double radius,double height,Vec3 c) {
        constexpr int n=24;
        const auto edge=[&](int k) {
            return Vec3{x+radius*std::cos(k*2*pi/n),y+radius*std::sin(k*2*pi/n),z};
        };
        for(int i=0;i<n;++i) {
            const auto a=edge(i),b=edge(i+1);
            beam(a+ez*height,b+ez*height,.12,.128,c);
            beam(a+ez*(height*.5),b+ez*(height*.5),.07,.08,c,false,1);
            if(i%2==0) beam(a,a+ez*height,.14,.14,c);
        }
    }
    void mast(double x,double y,double base,double height,double w) {
        const int levels=static_cast<int>(std::ceil(height/6.));
        const auto corner=[&](int a,int b,int i) {
            const double stretch=double(i)/levels,k=w*(1.-.77*stretch);
            return Vec3{x+a*k,y+b*k,base+height*stretch};
        };
        for(int a:{-1,1}) for(int b:{-1,1}) {
            for(int n=0;n<levels;n++) {
                const auto paint=n%2?signal:ice;
                const auto p=corner(a,b,n),q=corner(a,b,n+1);
                beam(p,q,.34,.34,paint,true);
                beam(p,corner(-a,b,n+1),.14,.16,paint);
                beam(p,corner(a,-b,n+1),.13,.14,paint,false,1);
                if(a>0) beam(q,corner(-a,b,n+1),.21,.21,paint);
                if(b>0) beam(q,corner(a,-b,n+1),.19,.19,paint);
            }
            box(x+a*w,y+b*w,base-.45,1.62,1.62,1.2,concrete);
        }
        for(int i=0;i<3;++i) {
            const double h=base+height*(.54+.206*i);
            box(x,y,h,3,4.3,.38,iron);
            for(int sign:{-1,1}) {
                box(x+sign*1.12,y-2,h,.7,.4,3.6,ice,false);
                box(x+sign*1.12,y-2,h+2.5,.72,.45,.6,signal,false);
            }
        }
        drum(x,y,base+height,.18,5.8,alloy,false);
        drum(x,y,base+height+5.8,.38,.52,signal,false);
    }
    // Raised timber cottages with paired gables, roof cap, flue and porch.
    void cabin(double x,double y,double z,double w,double d,double h,Vec3 siding,Vec3 roof) {
        box(x,y,z-1.2,w+.5,d+.5,1.72,steel);
        box(x,y,z+.49,w,d,h,siding);
        const double cap=z+.5+h;
        for(int sign:{-1,1}) {
            const Vec3 eave{x,y+sign*(d*.5+.61),cap};
            const Vec3 ridge{x,y,cap+d*.225};
            beam(eave,ridge,w+1.61,.34,roof,true);
            beam(eave-ex*(w*.5+.79),eave+ex*(w*.5+.79),.17,.42,cream);
            for(int t:{-1,1}) {
                box(x+t*.49*w,y+sign*d*.5,z+.5,.23,.31,h,cream,false);
                beam(eave+ex*(t*(w*.5+.81)),ridge+ex*(t*(w*.5+.81)),.2,.44,ice);
            }
            for(int n=0;n<4;++n) {
                const double a=x+(n-1.5)*w*.232;
                box(a,y+sign*d*.505,z+.26*h,w*.139,.3,h*.49,cream,false);
                box(a,y+sign*(d*.505+.16),z+.29*h,w*.123,.09,h*.43,glass,false);
                box(a,y+sign*(d*.505+.22),z+.29*h,.12,.08,h*.43,white,false,1);
            }
            for(int i=0;i<5;++i)
                box(x+sign*w*.475,y,cap+i*.045*d,.05*w,d*(1-i*.2),.046*d,siding,false);
            box(x+sign*(w*.5+.05),y,z+.47,.31,d*.26,h*.67,iron,false);
            box(x+sign*(w*.5+1.1),y,z,2.5,d*.47,.52,concrete,false);
        }
        box(x-w*.27,y+1.3,cap,1.16,1.36,d*.25+1.5,ox);
        box(x-w*.27,y+1.3,cap+d*.25+1.5,1.3,1.52,.42,iron,false);
        beam({x-w*.55,y,cap+d*.225+.2},{x+w*.55,y,cap+d*.225+.2},.39,.23,alloy);
    }
    // Door openings face the apron at local -Y. The centre bay has a clear
    // entrance and a ribbed interior all the way to the back-wall bulkhead.
    void hangar(double x,double y,double z,double w,double d,bool open) {
        const double half=w*.5,wall=11.2,rise=.22*w;
        const double front=y-d*.5,back=y+d*.5;
        box(x,y,z-.34,w+1.2,d+1.6,.4,apron);
        if(open) {
            box(x,y,z+.056,w-.32,d-.16,.095,steel,false);
            for(int sign:{-1,1}) {
                const auto side=x+sign*(half-3.1);
                box(side,back-6.,z+.151,4.,9.,5.61,ox);
                box(side,back-6.,z+5.761,4.2,9.2,.43,alloy);
                for(int j=0;j<9;++j) box(side,back-18.-j*5.,z+.151,3.,4.,2.1,j%3?iron:honey,false);
                box(x+sign*15.,y,z+.163,.31,d-.96,.06,gold,false);
                box(x+sign*20.,back-1.,z+2.1,31.,.38,5.97,iron,false);
                box(x+sign*20.,back-1.2,z+6.83,31.,.18,1.,signal,false);
            }
            for(int k=-2;k<=2;++k)
                box(x+12.*k,y,z+wall+rise-8.,.56,d*.82,.56,sun,false);
        }
        for(int s:{-1,1}) {
            const double a=x+s*half;
            box(a,y,z,.95,d,wall+.3,ice);
            box(a+s*.45,y,z+1.1,.31,d+.1,1.22,signal,false);
            box(a+s*.46,y,z+7.2,.17,d-.83,2.2,tide,false);
            for(int k=0;k<10;++k)
                box(a+s*.59,front+1.6+(d-3.2)*k/9.,z,.24,.46,wall,alloy,false);
            box(a,front-.28,z,1.84,2.49,wall+.6,signal);
            box(a,front-1.42,z+9.6,2,1,1.46,white,false);
        }
        box(x,back,z,w,1.24,wall+.37,ice);
        constexpr int spans=18;
        const auto curve=[&](int k,double b,double h=0.) {
            const double t=pi*k/spans;
            return Vec3{x-(half+.78)*std::cos(t),b,z+wall+rise*std::sin(t)+h};
        };
        for(int k=0;k<spans;++k) {
            const auto a=curve(k,y),b=curve(k+1,y);
            const auto roof=(k==5||k==12)?tide:(k%2?white:ice);
            beam(a,b,d+3.24,.61,roof,true);
            const double top=low(a.z,b.z);
            for(int s:{-1,1}) {
                const double rim=y+s*(.5*d+1.69);
                beam(curve(k,rim),curve(k+1,rim),.64,.93,signal);
                const double lower=z+wall-.45;
                box((a.x+b.x)*.5,y+s*(d*.5+.14),lower,b.x-a.x+.05,.72,top-lower+.84,ice);
                beam(curve(k,rim-s*1.1,-.44),curve(k+1,rim-s*1.1,-.44),.44,1.8,ice);
            }
            for(int j=1;j<=5;++j) {
                const auto start=curve(k,front+d*j/6.,.32),end=curve(k+1,front+d*j/6.,.32);
                beam(start,end,.22,.17,alloy,false,1);
                if(open) beam(start-ez*1.13,end-ez*1.13,.66,.67,steel,false,1);
            }
            if(k%2==0) {
                const auto outer=curve(k,y,.35);
                beam(outer-ey*(d*.5+1.5),outer+ey*(d*.5+1.5),.16,.23,concrete);
            }
        }
        box(x,front-1.,z+wall-1.2,w+.9,.52,1.72,iron);
        box(x,front-1.4,z+wall+.15,w+1,.32,.37,cream,false);
        const double door=front-.08;
        for(int k=0;k<8;k++) {
            const double dx=x+(k-3.5)*w/8.;
            if(open&&k>0&&k<7) continue;
            box(dx,door,z+.13,w/8.-.07,.68,wall-1,steel);
            box(dx,door-.34,z+1,w/8.-.31,.21,wall-3,alloy,false);
            box(dx,door-.46,z+6.3,w/8.-.33,.2,1.4,glass,false);
            box(dx,door-.63,z+1.4,w/8.-.24,.16,.43,signal,false);
            for(int n=0;n<8;++n) box(dx,door-.53,z+2.2+.44*n,w/8.-.47,.2,.061,steel,false,1);
        }
        for(int sign:{-1,1}) {
            const auto p=x+sign*(half-5.5);
            box(p,front-3,z+.11,.6,.6,1.7,gold,false);
            box(p,front-3,z+1.22,.63,.63,.35,coal,false);
        }
    }


    void tower(double x,double y) {
        box(x,y,-.12,21,22,4.3,concrete);
        box(x,y,4.18,21.72,22.7,.67,steel);
        box(x,y,4.7,11.4,12.7,34.3,ice);
        for(int side:{-1,1}) {
            box(x+side*5.52,y,5,.59,3.15,33.55,tide,false);
            box(x+side*5.62,y-5.1,5,.38,.44,33.81,alloy,false);
            box(x-3.83,y+side*6.32,5,2.33,.45,33.81,signal,false);
            for(int i=0;i<9;++i)
                box(x+2.05,y+side*6.36,6+i*3.62,3.63,.34,1.75,glass,false);
        }
        for(int i=0;i<5;++i) drum(x,y,38.+i*1.07,8.23+i*.84,1.12,i==3?signal:ice);
        drum(x,y,43.35,13.75,.93,iron);
        drum(x,y,44.28,13.5,.5,concrete);
        ring(x,y,44.78,13.16,1.22,steel);
        drum(x,y,44.78,10.79,1.61,ice);
        for(int i=0;i<6;++i)
            drum(x,y,46.39+i*.66,10.93+.22*i,.69,i>2?glass:tide);
        for(int k=0;k<20;++k) {
            const auto r=ex*std::cos(k*pi/10)+ey*std::sin(k*pi/10);
            beam(Vec3{x,y,46.36}+r*10.88,Vec3{x,y,50.33}+r*12.19,.37,.61,coal);
        }
        drum(x,y,50.32,13.46,.81,iron);
        drum(x,y,51.13,13.72,.76,white);
        drum(x,y,51.89,12.9,.59,signal);
        drum(x,y,52.48,8.5,.45,steel);
        drum(x,y,52.9,4.3,2.24,alloy);
        drum(x,y,55.1,1.44,3.53,iron);
        box(x,y,58.64,2.4,12,1.47,signal);
        box(x,y,60.11,2.51,12.1,.43,ice,false);
        for(int s:{-1,1}) {
            const auto a=x+s*7.;
            drum(a,y,52.4,.21,10.,steel,false);
            drum(a,y,62.4,.44,.72,signal,false);
            for(int i=0;i<3;++i) box(a,y,58+i*1.5,2.1,.21,.23,ice,false);
        }
    }
    void terminal(double x,double y) {
        box(x,y,-.5,132,43,6.9,concrete);
        box(x,y,6.4,136,44.5,1.12,iron);
        box(x,y,7.52,127,41.8,7.21,glass);
        box(x,y,14.73,131,43,1.47,ice);
        for(int s:{-1,1}) {
            const auto v=y+s*21.5;
            box(x,v,.7,125,1,4.9,tide,false);
            box(x,v,9.1,127,.3,.15,alloy,false);
            for(int i=-16;i<=16;++i) {
                box(x+i*3.89,v+s*.32,.31,.37,.68,14.4,i%3?alloy:ice,false);
                if(i%4==0) {
                    const Vec3 foot{x+i*3.89,v+s*2.6,.12};
                    beam(foot,foot+Vec3{2.8,1.3*s,6.21},.55,.52,white);
                    beam(foot,foot+Vec3{-2.8,1.3*s,6.21},.55,.52,white);
                }
            }
            box(x,v+s*3.,6.62,137,6.5,.51,ice);
            box(x,v+s*6.23,6.82,137.1,.42,.43,signal,false);
            for(int side:{-1,1}) {
                const double u=x+side*58;
                box(u,v+s*2,.15,8.6,8,5.8,cream);
                box(u,v+s*6.04,.18,6.2,.31,4.1,steel,false);
            }
        }
        // Floating split roof with continuous skylight, vents and raised fins.
        for(int i=-3;i<=3;++i) {
            const double a=x+i*19.54;
            beam({a,y-25,17.48},{a,y+25,15.81},19.03,.67,white,true);
            beam({a+9.58,y-25,17.48},{a+9.58,y+25,15.81},.41,.64,tide);
            if(i%2) {
                box(a,y+4.,17.,8.,7.41,1.5,alloy);
                for(int k=-1;k<=1;++k) box(a+k*2.27,y+4,18.51,1.6,5.3,.31,iron,false);
            }
        }
        for(int i=0;i<2;++i) {
            const double a=x-41+i*79;
            box(a,y-38.,3.6,6.8,29,3.13,ice);
            box(a,y-38.,6.73,6.96,29,.45,steel,false);
            box(a,y-52.,2.83,8.,6.52,5.11,signal);
            box(a,y-56.14,3.27,5.74,2.3,3.83,rubber);
            for(int s:{-1,1}) {
                box(a+s*3.39,y-38,4.54,.22,26.6,1.4,glass,false);
                box(a+s*2.66,y-52,.33,.82,1.73,3.39,iron);
            }
        }
    }
    void service(double x,double y,double z,Vec3 body,bool tanker) {
        box(x,y,z+1.12,9.3,2.83,.89,iron,false);
        box(x+3.12,y,z+1.73,3.42,3.1,2.64,body,false);
        box(x+3.33,y,z+2.89,3.27,3.13,1.06,glass,false);
        box(x+3.29,y,z+4.32,2.68,2.34,.33,ice,false);
        box(x+3.16,y,z+4.63,.72,1.89,.36,gold,false);
        box(x+4.87,y,z+1.73,.29,1.84,.94,coal,false);
        if(tanker) {
            tube({x-4.59,y,z+3.13},{x+1.18,y,z+3.13},1.44,ice);
            for(int side:{-1,1}) box(x-1.69,y+side*1.42,z+2.95,5.77,.14,.36,body,false);
        } else {
            box(x-1.61,y,z+1.69,5.77,3.,2.68,body,false);
            box(x-1.61,y,z+4.37,5.8,3.02,.33,white,false);
            for(int side:{-1,1}) box(x-1.46,y+side*1.48,z+2.07,4.98,.2,1.72,concrete,false);
        }
        for(int s:{-1,1}) for(double d:{-3.53,-1.58,3.47}) {
            const Vec3 hub{x+d,y+1.57*s,z+.86};
            tube(hub-ey*(s*.61),hub,.78,rubber);
            tube(hub,hub+ey*(s*.13),.46,alloy);
        }
    }
    void windsock(double x,double y) {
        drum(x,y,.07,.23,10.67,ice,false);
        for(int n=1;n<=4;++n) drum(x,y,2.*n,.245,.92,signal,false);
        const Vec3 start{x,y,10.62};
        const Vec3 step{.68,-.51,-.19};
        for(int n=0;n<7;++n) tube(start+step*n,start+step*(n+1),.68-.066*n,n%2?white:ember);
        box(x,y,.03,2.3,2.3,.57,concrete,false);
    }
    void airport(const Runway& strip) {
        hangar(95,208,0,79,82,false);
        hangar(210,208,0,86,82,true);
        hangar(331,208,0,80,82,false);
        terminal(-47,207);
        tower(-208,223);
        // Rescue service, fuel station and navigation radars.
        cabin(-341,214,.11,51,23,9.2,signal,steel);
        for(int i=0;i<3;++i) {
            const double x=-391+i*21.;
            drum(x,253,-.7,8.5,14.,ice);
            drum(x,253,8.3,8.74,1.8,signal,false);
            drum(x,253,13.26,8.74,.61,alloy,false);
            drum(x,253,13.87,2.72,.81,iron,false);
            ring(x,253,13.92,8.1,1.22,alloy);
        }
        for(int i=0;i<4;++i) {
            service(-324+i*15.,179,.08,i<2?signal:gold,i>=2);
            service(56+i*13.,147,.08,i%2?jade:gold,true);
        }
        for(int n:{-1,1}) {
            const double a=n*(strip.length*.5-91);
            windsock(a,-66);
            for(int k=0;k<4;++k) {
                const auto y=-44.-k*4.18;
                box(a,y,.08,1.29,2.58,1.25,iron,false);
                box(a+n*.61,y,.38,.27,2.04,.72,k>=2?signal:white,false);
            }
            for(int i=-23;i<=23;++i) {
                box(i*30.,n*30.42,.06,.61,.54,.38,steel,false);
                box(i*30.,n*30.42,.44,.57,.52,.32,sun,false);
            }
        }
        for(double x:{-408.,-253.,-142.,39.,152.,271.,409.}) {
            drum(x,164,-.35,.39,22.2,alloy);
            box(x,164,21.82,8.2,1.21,1.54,iron,false);
            for(int k=-2;k<=2;++k)
                box(x+1.59*k,163.38,21.94,1.33,.38,1.12,cream,false);
        }
        mast(616,-59,.12,17,1.85);
        mast(-593,122,.12,22,1.73);
        // Landside gatehouse, barriers and parking rows.
        box(-182.,280.,-.35,9.,12.,4.34,ice);
        box(-182.,280.,1.6,9.32,12.32,1.7,glass,false);
        box(-182.,280.,3.99,10.91,13.12,.63,signal);
        for(int side:{-1,1}) {
            box(-196.+side*7.2,280.,.02,1.07,1.21,1.44,signal,false);
            for(int k=0;k<5;++k)
                box(-196.+side*7.2,280.,1.46+k*.93,.33,.28,.93,k%2?signal:white,false);
        }
        for(int n=0;n<12;++n) {
            const double x=-119.+n*8.;
            box(x,242.,.14,.23,8.97,.08,white,false);
            if(n%3!=2) continue;
            box(x-4.,242.,.62,3.,5.61,1.31,n%2?signal:cream,false);
            box(x-4.,242.,1.86,2.91,3.81,1.21,glass,false);
            box(x-4.,242.,3.07,2.9,3.16,.18,ice,false);
            box(x-4.,242.,.13,2.96,4.53,.51,rubber,false);
        }
        // Antenna and a curved weather shelter by the outer taxiway.
        drum(410,236,-.13,11.1,9.,concrete);
        drum(410,236,8.86,11.6,1.3,signal);
        orb(410,236,12.55,10.53,white);
        ring(410,236,10.18,11.3,1.22,steel);
    }


    void light() {
        drum(0,0,-1.,7.48,3.1,concrete);
        for(int i=0;i<6;++i) {
            const auto r=6.84-i*.39;
            drum(0,0,2+i*5,r,5.03,i%2?signal:white);
            for(int sign:{-1,1}) box(sign*(r-.04),0,3.5+i*5,.29,1.25,2.47,glass,false);
        }
        drum(0,0,32,6.58,1.46,iron);
        drum(0,0,33.42,6.69,.57,white);
        ring(0,0,34.,6.4,1.27,coal);
        drum(0,0,34.,4.09,1.25,signal);
        drum(0,0,35.25,3.63,4.21,tide);
        drum(0,0,36.67,3.74,1.42,sun,false);
        for(int i=0;i<8;++i) {
            const Vec3 foot=Vec3{0,0,35.25}+Vec3{std::cos(pi*i/4),std::sin(pi*i/4),0}*3.69;
            beam(foot,foot+ez*4.3,.27,.28,iron);
        }
        for(int i=0;i<6;++i) drum(0,0,39.47+i*.63,4.69-.65*i,.65,i?signal:coal);
        drum(0,0,42.65,.21,3.21,coal,false);
        // Keeper's cottage, generator shed and a stepped entry. Stonework
        // changes height at every break in the cliff edge.
        cabin(12.,8.5,.05,10.,7.,5.,ice,signal);
        cabin(-8.6,11.6,.07,8.9,5.1,3.31,ox,iron);
        drum(12.,-8.,-.5,.19,10.,steel,false);
        for(int n=0;n<3;++n) {
            box(12.,-8.,7.61+n*.65,2.5,.26,.17,white,false);
            drum(12.,-8.,7.67+n*.65,.29,.2,signal,false);
        }
        box(-6.87,0,2.03,.47,2.85,4.41,cream,false);
        box(-7.14,0,2.09,.26,2.24,4.07,ox,false);
        box(-7.29,0,4.1,.21,1.64,1.46,glass,false);
        box(-7.98,0,2.,2.11,4.41,.23,concrete);
        for(int i=0;i<10;++i) {
            const double a=-13.57+i*.46;
            box(a,0,.01,.469,3.72,.209*(i+1),i%2?concrete:alloy);
            if(i%3==0) for(int side:{-1,1}) box(a,side*1.79,.19*(i+1),.11,.11,1.28,white,false);
        }
        for(int sign:{-1,1})
            beam({-13.76,sign*1.79,1.31},{-9.24,sign*1.79,3.24},.13,.12,white);
        constexpr Vec3 outline[]{{-18,4},{-16.,-9},{-10.,-17.2},{1.,-19},{11.,-16.},
                                  {17.,-10.},{19.,3.},{17.,14.},{5.,17.},{-7.,17.},
                                  {-15.,14.},{-18.,6.}};
        for(int i=0;i<11;++i) {
            const auto a=outline[i],b=outline[i+1];
            for(int k=0;k<4;++k) {
                const auto m=mix(a,b,k*.25),n=mix(a,b,(k+1)*.25);
                const auto u=Vec3{m.x,m.y,deck(m.x,m.y)+.26};
                const auto v=Vec3{n.x,n.y,deck(n.x,n.y)+.26};
                const auto finish=mix(steel,concrete,.19+.67*value(i,k));
                if(i!=2||k!=1) beam(u-ez*.41,v-ez*.41,1.04,1.28,finish,true,0,false);
                if(k%2==0) beam(u-ez*.05,u+ez*1.25,.19,.19,ice);
                beam(u+ez*1.19,v+ez*1.19,.16,.13,white);
                beam(u+ez*.71,v+ez*.71,.1,.1,alloy);
            }
        }
    }
    void science() {
        // Two weather radomes and the long glazing strip of a staffed station.
        for(int i=0;i<2;++i) {
            const double x=i?25.:-21.,y=19.,r=i?13.:17.;
            drum(x,y,-1.4,r+1.5,9,ice);
            drum(x,y,5.2,r+1.78,1.43,signal,false);
            drum(x,y,7.55,r+2,1.13,steel);
            orb(x,y,11.,r,white);
            ring(x,y,8.68,r+1.66,1.24,alloy);
        }
        box(0,-19.,-.8,75,22,9.44,cream);
        box(0,-19.,5.7,75.36,22.61,2.8,glass,false);
        box(0,-19.,8.6,78,25,1.31,iron);
        box(0,-19.,9.91,78,25,.43,ice,false);
        for(int k=-9;k<=9;++k)
            box(k*3.95,-30.36,.32,.35,.48,8.38,k%4?alloy:signal,false);
        mast(34,-39,0,38.,2.11);
        service(11,-37,.08,signal,false);
    }
    void ship(double x,double y,double z,double size,Vec3 hull) {
        // Short coastal rescue craft. Tapered hull sections are also used for
        // contact queries, so a near miss can clear the curved bow.
        constexpr double at[]{-12.,-10.,-6.,5.,9.,12.,14.},r[]{2.,3.2,3.6,3.6,3.,1.7,.22};
        for(int i=1;i<7;++i) {
            const double length=at[i]-at[i-1];
            for(int n=0;n<3;++n) {
                const double h=n==0?-1.73:n==1?.83:2.71,top=n==0?.83:n==1?2.71:3.1;
                box(x+(at[i]+at[i-1])*.5*size,y,z+h*size,length*size,
                    (r[i]+r[i-1]+(n==2?.16:0))*size,(top-h)*size,n==0?iron:n==1?hull:cream);
                data.site.pieces.back().taper=(r[i]-r[i-1])/length;
            }
        }
        box(x,y,z+3.1*size,11*size,5.54*size,2.79*size,white);
        box(x+1.11*size,y,z+5.89*size,8.4*size,5.69*size,1.8*size,glass);
        box(x+1.11*size,y,z+7.69*size,9.5*size,6.37*size,.53*size,ice,false);
        for(int k=-2;k<=2;++k) box(x+(1.1+k*1.94)*size,y,z+5.89*size,.19*size,5.74*size,1.82*size,ice,false);
        drum(x,y,z+8.21*size,.18*size,5.73*size,alloy,false);
        box(x,y,z+13*size,.33*size,4.2*size,.26*size,alloy,false);
        for(int side:{-1,1}) box(x-3*size,y+side*2.54*size,z+5.78*size,3.6*size,.93*size,.83*size,ember,false);
    }
    void harbor(int sign) {
        for(int i=-1;i<=1;++i)
            cabin(34*i,-4*sign,0,27,18,7.7,i==0?gold:i<0?ox:ice,i==0?iron:steel);
        const double sea=-frame.p.z;
        const double head=sign*(sign==1?91.:78.);
        const double start=sign*(sign==1?51.:37.);
        const double h=sea+4.2;
        // A short level wharf continues beyond the embankment. The floating
        // gangway begins over the beach and never dips through the terrace.
        beam({0.,sign*9.,.14},{0.,start,.14},8.,1.35,timber,true);
        beam({0.,start,.14},{0.,head,h},8.,1.35,timber,true);
        for(int side:{-1,1}) {
            beam({3.63*side,sign*9.,1.84},{3.63*side,start,1.84},.19,.19,white);
            beam({3.63*side,start,1.84},{3.63*side,head,h+1.74},.19,.19,white);
            for(int i=0;i<5;++i)
                box(3.63*side,mix(sign*9.,start,i*.2),-.82,.19,.19,2.67,white,false);
            for(int i=0;i<7;++i) {
                const double f=i/6.;
                const auto p=Vec3{3.61*side,mix(start,head,f),mix(.14,h,f)};
                beam(p,p+ez*1.86,.16,.17,alloy);
                box(p.x,p.y,sea-2.,.93,.93,p.z-sea+2.,timber);
            }
        }
        box(0,head,h-.29,103.,10.,1.24,timber);
        for(int i=-6;i<=6;++i) {
            const auto x=8.*i;
            for(int side:{-1,1}) {
                drum(x,head+side*4.23,sea-2.,.69,8.84,iron);
                drum(x,head+side*4.23,sea+6.8,.72,.43,white,false);
            }
            box(x,head,h+.96,7.82,9.8,.17,pine,false);
        }
        for(int side:{-1,1}) {
            for(int i=0;i<4;++i) {
                const auto x=side*(9.+i*11.);
                drum(x,head-sign*3.77,h+.97,.32,4.28,steel,false);
                box(x,head-sign*3.77,h+5.25,1.32,1.32,1.07,sun,false);
            }
            for(int i=0;i<4;++i)
                box(side*(42.-i*4.3),sign*14.,.045,4.17,3.71,2.44,i%2?gold:ox);
        }
        ship(23,head+sign*12.,sea,1.24,signal);
        ship(-21,head+sign*9.,sea,.8,jade);
        for(int n=0;n<4;++n) box(-31+n*3.27,head,h+.98,2.97,3.1,2.34,n%2?copper:gold,false);
    }
    void bridge(double length) {
        const double pier=length*.245;
        box(0,0,-2.17,length,16.,2.27,steel);
        box(0,0,.12,length,14.8,.14,apron,false);
        for(int s:{-1,1}) {
            box(0,s*7.71,-1.72,length,1.36,2.19,ice);
            box(0,s*7.2,.26,length,.24,.094,cream,false);
        }
        for(int i=-17;i<=17;++i) box(i*7.43,0,.27,3.81,.21,.07,honey,false);
        for(int side:{-1,1}) {
            const double x=side*pier;
            const double base=low(-36.,deck(x,0)-3.);
            box(x,0,base,11.8,22.,-base-1.8,concrete);
            box(x,0,-4.94,14.8,28.,3.,ice);
            for(int s:{-1,1}) {
                const Vec3 a{x,s*10.4,-3.8},b{x,s*2.4,59.};
                beam(a,b,3.34,4.2,white,true);
                const Vec3 r=b-a;
                beam(a+r*.74,a+r*.81,3.4,4.26,signal);
                beam(a+r*.89,a+r*.94,3.4,4.26,signal);
                for(int n=1;n<=7;++n) for(int k:{-1,1}) {
                    const auto top=mix(a,b,.58+n*.055);
                    const auto anchor=Vec3{x+k*(n*8.91),s*7.69,.32};
                    tube(top,anchor,.23,n%3?alloy:signal);
                    box(anchor.x,anchor.y,-.15,1.2,1.1,1.77,iron,false);
                }
            }
            box(x,0,57.,3.33,7.51,3.21,signal);
            box(x,0,60.21,.94,.94,1.18,ember,false);
        }
        for(int i=-14;i<=14;++i) for(int sign:{-1,1}) {
            const double x=9.1*i,y=7.13*sign;
            box(x,y,.24,.18,.19,1.14,iron,false);
            box(x,y,1.28,9.16,.26,.27,steel,false);
            if(i%3==0) {
                box(x,y,.28,.21,.24,5.64,steel,false);
                box(x,y-sign*1.,5.77,.48,2.23,.47,alloy,false);
            }
        }
    }
};
void layout(TerrainData& d,const Terrain& terrain) {
    Yard{d,d.field()}.airport(d.runway);
    for(const auto& [name,site]:d.bases) {
        Yard p{d,Frame({site.x,site.y,site.z})};
        if(name=="observatory") p.science();
        if(name=="beacon") p.light();
        if(name=="westpier") p.harbor(-1);
        if(name=="northdock") p.harbor(1);
        if(name=="village") {
            constexpr Vec3 paints[]{ox,cream,jade,signal,honey,ice,timber,ox};
            for(int i=0;i<4;++i) for(int side:{-1,1}) {
                const double x=(i-1.5)*37.,y=side*(17.+(i%2)*2.);
                p.cabin(x,y,0.,24.+(i%2)*4.,13.5+(i%3),6.4+((side+i+2)%3),paints[2*i+(side>0)],i%2?steel:iron);
            }
            p.service(-21,2,.12,ice,false);
        }
        if(name=="seaplane") {
            p.hangar(-21.,-3.,0.,54.,48.,false);
            p.cabin(37.,-10.,0.,24.,14.,6.7,signal,steel);
            p.mast(47.,25.,.27,17.,1.63);
            p.service(9.,-29.,.16,signal,false);
        }
        if(name=="research") {
            p.cabin(-22,0,0,71,26,12,ox,steel);
            p.cabin(41,-4,0,29,39,9.5,ice,steel);
            p.mast(-43.,-32.,0.,47.,2.68);
            p.drum(15,32,-.1,9.,7.,alloy);
            p.orb(15,32,9.5,8.32,ice);
            for(int j=0;j<3;++j) for(int k=0;k<4;++k) {
                const double u=-53.+k*11.,v=22.+j*9.;
                p.beam({u,v,1.3},{u,v+6.15,3.8},9.6,.41,glass,true);
                for(int side:{-1,1}) p.box(u+side*3.74,v+3.1,0,.47,.49,2.48,alloy,false);
            }
        }
        if(name=="weather") {
            p.mast(-14.,-22.,0.,58.,3.34);
            p.cabin(6.,13.,0.,34.,23.,8.,signal,steel);
            p.orb(-20.,24.,7.1,7.72,ice);
        }
        if(name=="lift") {
            p.cabin(-1.,-3.,0,29.,19.,8.,jade,iron);
            p.mast(12.,10.,0.,23.,1.74);
        }
    }
    if(d.bases.contains("bridge_a")&&d.bases.contains("bridge_b")) {
        const auto a=d.bases.at("bridge_a"),b=d.bases.at("bridge_b");
        const double angle=std::atan2(b.y-a.y,b.x-a.x);
        Yard{d,Frame({(a.x+b.x)*.5,(a.y+b.y)*.5,a.z},angle)}.bridge(std::hypot(b.x-a.x,b.y-a.y));
    }
    if(d.bases.contains("observatory")&&d.bases.contains("lift")) {
        const auto a=d.bases.at("lift"),b=d.bases.at("observatory");
        Yard p{d,Frame{}};
        const Vec3 bottom{a.x+12.,a.y+10.,a.z+20.},top{b.x-42.,b.y-43.,b.z+19.};
        std::array<Vec3,6> spans{bottom};
        for(int k=1;k<=5;++k) {
            Vec3 q=mix(bottom,top,k/5.);
            const double z=terrain.floor(q.x,q.y);
            q.z=high(q.z,z+(k==5?19:27));
            p.box(q.x,q.y,z-1.2,2.5,2.5,q.z-z+1.2,alloy);
            p.box(q.x,q.y,q.z-1.2,1.7,9.5,1.21,iron);
            spans[k]=q;
        }
        for(int k=1;k<=5;++k) for(int side:{-1,1}) {
            const auto off=ey*(side*3.62);
            p.tube(spans[k-1]+off,spans[k]+off,.14,iron);
            if(k%2) continue;
            const Vec3 q=mix(spans[k-1],spans[k],side>0?.26:.68)+off;
            p.box(q.x,q.y,q.z-3.,.26,.25,3.,iron,false);
            p.box(q.x,q.y,q.z-6.,3.43,3.2,3.27,signal);
            p.box(q.x,q.y,q.z-4.66,3.49,3.29,1.44,glass,false);
        }
    }
    d.site.prepare();
}
} // namespace frost
bool Terrain::load(const std::filesystem::path& flightDir) {
    Terrain candidate;
    auto next=std::make_shared<TerrainData>();
    if(!next->grid.load(flightDir/"coast.grid")) return false;
    candidate.data=candidate.base=next;
    if(!frost::readRange(candidate,*next,flightDir/"range.txt")) return false;
    next->grid.prepareApproach(candidate.extentX,candidate.extentY);
    frost::layout(*next,candidate);
    *this=std::move(candidate);
    return true;
}
namespace frost {
double maxCell(const Grid& g,int i,int j) {
    return high(high(g.z(i,j),g.z(i+1,j)),high(g.z(i,j+1),g.z(i+1,j+1)));
}
Gap triangleGap(Vec3 p,Vec3 a,Vec3 b,Vec3 c,Vec3 normal) {
    const Vec3 ab=b-a,bc=c-b,ca=a-c;
    const double d=dot(p-a,normal);
    if(dot(cross(ab,p-a),normal)>=0&&dot(cross(bc,p-b),normal)>=0&&dot(cross(ca,p-c),normal)>=0)
        return {d< -1.e-7?-normal:normal,std::abs(d)};
    const auto edge=[&](Vec3 start,Vec3 dir){return p-(start+dir*sat(dot(p-start,dir)/dir.length2()));};
    Vec3 delta=edge(a,ab);
    for(const Vec3 q:{edge(b,bc),edge(c,ca)})if(q.length2()<delta.length2())delta=q;
    const double l=delta.length();
    return {l>1.e-7?delta/l:normal,l};
}
}

#include "PracticeWorld.inl"

MapLayoutPtr Terrain::personal()const{return local?local->layout:nullptr;}
std::uint64_t Terrain::identity()const{return local?local->key:0;}
std::vector<uint32_t> Terrain::practiceAtlas(int size)const{
    return imported()?local->atlas(std::clamp(size,64,2048)):std::vector<uint32_t>{};
}
double Terrain::below(double x,double y,double ceiling)const{
    return imported()?local->below(x,y,ceiling):floor(x,y);
}
void Terrain::setExercise(int landscape,MapLayoutPtr custom){
    if(custom&&local&&custom==local->layout)return;
    if(original){
        // Hold the owner while overwriting this Terrain's last reference.
        const auto old=original;*this=*old;
    }
    local.reset();
    if(custom){
        setExercise(0);
        if(!custom->meshes.empty())original=std::make_shared<Terrain>(*this);
        local=std::make_shared<PracticeWorld>(std::move(custom));
        if(original){
            extentX=local->x;extentY=local->y;exercise=local->revision;
            roads.clear();roadWidths.clear();supply.clear();aa.clear();lasers.clear();
            boards.clear();swings.clear();flybys.clear();
        }
        return;
    }
    const int choice=std::clamp(landscape,0,3);
    if(exercise==choice||!base)return;
    exercise=choice;
    if(!exercise){data=base;return;}
    auto variant=std::make_shared<TerrainData>(*base);
    auto& g=variant->grid;
    const auto centre=Training::island;
    // A coastal exercise is confined to a separate basin. Original maps,
    // tapes, service areas and clearance on all six race courses stay intact.
    const auto hill=[](double p){
        const auto f=std::abs(p);
        return (1.-smooth(0.,1.,f))*(f<1.?1.:0.);
    };
    for(int j=0;j<g.height;++j){
        const double y=g.ys[j]-centre.y;
        if(std::abs(y)>395.)continue;
        for(int i=0;i<g.width;++i){
            const double x=g.xs[i]-centre.x;
            if(std::abs(x)>395.)continue;
            const double r=std::hypot(x,y),a=std::atan2(y,x);
            const double jag=.49*std::sin(3.*a+.42)+.26*std::cos(8.*a-.7)+.18*std::sin(13.*a+1.6);
            const double stone=std::sin(.037*x-.063*y)+.71*std::sin(.094*y+.059*x)
                +.48*std::cos(.119*x-.157*y)+.34*std::cos(.214*x+.273*y);
            double elevation=-100.;
            bool reserved=false;
            if(exercise==1){
                // The tall rim is actual geometry, not an angle test. A narrow
                // open chimney gives an attack from above a clean line of sight.
                const double throat=r+3.6*jag+stone;
                const double face=smooth(19.,45.,throat);
                const double shoulder=1.-smooth(67.,308.+50.*jag,r);
                elevation=14.+face*(354.+20.*jag+7.*stone)*shoulder
                    -smooth(222.,339.,r)*(74.+23.*jag);
                elevation+=8.*stone*smooth(64.,104.,r)*(1.-smooth(258.,315.,r));
                reserved=r<69.;
            }else if(exercise==2){
                // A shelf that projects out over open water. Approach from
                // the west (negative X) to fire from below the landing plane.
                const double edge=x+7.+(jag*10.+stone*4.)*smooth(21.,120.,std::abs(y));
                const double distance=std::hypot(x-56.,y*1.07);
                const double bluff=smooth(-16.,3.,edge)*(1.-smooth(102.,272.+46.*jag,distance));
                elevation=-36.+bluff*(232.+smooth(28.,90.,r)*(21.*jag+6.*stone)
                           +52.*hill((x-120.)/85.)*hill((y-28.)/155.));
                reserved=r<40.;
            }else{
                // Contiguous dirt ramps. The chassis is pitched by the eight
                // wheel contact heights, so a tilted hull really raises the gun.
                const double pad=std::hypot(x,y*.96);
                elevation=24.-smooth(171.,283.+34.*jag,pad)*73.;
                elevation+=smooth(108.,205.,pad)*(12.*stone+22.*jag);
                const auto rise=[](double u,double v,double dz){
                    return dz*smooth(10.,48.,u)*(1.-smooth(49.,93.,u))*(1.-smooth(12.,29.,std::abs(v)));
                };
                elevation+=rise(x,y,9.4)+rise(-x,y,6.9)+rise(y,-x,8.4)+rise(-y,x,7.7);
                elevation+=hill((x-108.)/52.)*hill((y-80.)/62.)*18.;
                elevation+=hill((x+89.)/67.)*hill((y+99.)/57.)*24.;
                reserved=r<135.;
            }
            if(r>300.)elevation=mix(elevation,-140.,smooth(300.,362.,r));
            auto& node=g.samples[g.index(i,j)];
            if(elevation<=node.height)continue;
            node.height=float(elevation);node.road=80;
            if(reserved)node.reserved=1;
            g.maxGround=std::max(g.maxGround,double(node.height));
            g.maxInner=std::max(g.maxInner,double(node.height));
        }
    }
    g.prepareApproach(extentX,extentY);
    data=std::move(variant);
}

double Terrain::ground(double x,double y) const {
    if(imported())return local->below(x,y,frost::inf);
    return data&&std::isfinite(x)&&std::isfinite(y)?data->grid.ground(x,y):0.;
}
double Terrain::floor(double x,double y) const {
    return frost::high(0.,ground(x,y));
}
double Terrain::approachHeight(double x,double y) const {
    if(imported())return ground(x,y);
    if(!data||!std::isfinite(x)||!std::isfinite(y))return 0.;
    const auto& g=data->grid;
    const int i=g.col(x),j=g.row(y);
    const double u=sat((x-g.xs[i])/(g.xs[i+1]-g.xs[i])),v=sat((y-g.ys[j])/(g.ys[j+1]-g.ys[j]));
    auto at=[&](int a,int b){return double(g.approach[g.index(a,b)]);};
    return mix(mix(at(i,j),at(i+1,j),u),mix(at(i,j+1),at(i+1,j+1),u),v);
}
double Terrain::overlay(double x,double y) const {
    if(imported())return 0.;
    const double slab=wheelSurface(x,y)-floor(x,y);
    // The field has thin geometry for numbers, paint and service stripes.
    if(slab>.03)return .26;
    double raise=0.;
    for(size_t road=0;road<roads.size();++road){
        const auto& path=roads[road];
        const double half=roadWidths[road]*.5;
        for(size_t k=1;k<path.size();++k) {
            const Vec3 a=path[k-1],b=path[k];
            if(x<std::min(a.x,b.x)-half||x>std::max(a.x,b.x)+half||
               y<std::min(a.y,b.y)-half||y>std::max(a.y,b.y)+half)continue;
            const Vec3 e{b.x-a.x,b.y-a.y,0.},q{x-a.x,y-a.y,0.};
            if((q-e*sat(dot(e,q)/std::max(1.e-12,e.length2()))).length2()<=half*half){
                raise=.18+.004*double(road);
                break;
            }
        }
    }
    return raise;
}
double Terrain::wheelSurface(double x,double y) const {
    const double h=floor(x,y);
    if(!data||imported())return h;
    const auto site=data->field();
    const Vec3 v=Vec3{x,y,0}-site.p;
    const double along=std::abs(dot(v,site.x)),across=dot(v,site.y);
    const double half=.5*data->runway.length;
    // Match Paving::layout. Painted lines do not create steps for tyres.
    double slab=0;
    if(along<half&&std::abs(across)<29.)slab=.185;
    else if(along<half+9&&std::abs(across)<34.5)slab=.167;
    else if(along<half-39.5&&std::abs(across-86.)<12.)slab=.123;
    else if(along<442.&&std::abs(across-183.)<88.5)slab=.104;
    return slab?frost::high(h,site.p.z+slab):h;
}
bool Terrain::nearSolid(Vec3 p,double r,bool landscape) const {
    if(!data||!p.valid()||!(r>=0.))return false;
    if(imported())return (landscape&&p.z<=r)||local->near(p,r);
    if(!landscape)return data->site.overlaps(p,r);
    const auto& g=data->grid;
    if(p.z<=r)return true;
    if(p.z>g.maxGround+r)return false;
    const int right=g.col(p.x+r),top=g.row(p.y+r);
    for(int j=g.row(p.y-r);j<=top;++j)for(int i=g.col(p.x-r);i<=right;++i)
        if(frost::maxCell(g,i,j)+r>=p.z)return true;
    return false;
}
SurfaceContact Terrain::sweep(Vec3 a,Vec3 b,double r,bool buildings,bool landscape) const {
    using namespace frost;
    SurfaceContact best;
    if(!data||!a.valid()||!b.valid()||!std::isfinite(r)||r<0)return best;
    const Vec3 v=b-a;
    if(imported())return local->sweep(a,b,r,buildings,landscape);
    if(buildings)data->site.sweep(a,v,r,best);
    if(!landscape)return best;
    const auto& g=data->grid;
    const double bottom=low(a.z,b.z)-r;
    if(bottom>g.maxGround)return best;
    if(bottom<=0.)advanceSphere(a,v,r,ContactSkin::Water,best,[](Vec3 p){return Gap{ez,p.z};});
    const int right=g.col(high(a.x,b.x)+r),top=g.row(high(a.y,b.y)+r);
    const int left=g.col(low(a.x,b.x)-r),base=g.row(low(a.y,b.y)-r);
    const double buried=g.ground(a.x,a.y)-a.z;
    if(buried>0&&g.ground(a.x,a.y)>0&&(!best||buried+r>best.depth)) {
        const auto n=g.normal(g.col(a.x),g.row(a.y));
        best={ContactSkin::Earth,a+ez*buried,n,0.,r+buried*n.z};
    }
    for(int j=base;j<=top;++j)for(int i=left;i<=right;++i) {
        if(maxCell(g,i,j)<high(0.,bottom))continue;
        auto facet=[&](Vec3 u,Vec3 m,Vec3 w) {
            const Vec3 n=cross(m-u,w-u).unit();
            if(low(dot(a-u,n),dot(b-u,n))>r+1.e-7)return;
            advanceSphere(a,v,r,ContactSkin::Earth,best,[&](Vec3 p){return triangleGap(p,u,m,w,n);});
        };
        facet(g.point(i,j),g.point(i+1,j),g.point(i+1,j+1));
        facet(g.point(i,j),g.point(i+1,j+1),g.point(i,j+1));
    }
    if(best.skin==ContactSkin::Earth) {
        const auto q=best.point;
        if(wheelSurface(q.x,q.y)>floor(q.x,q.y)+.03)best.skin=ContactSkin::Pavement;
        else if(best.normal.z<.79||q.z>125.)best.skin=ContactSkin::Stone;
    }
    return best;
}
bool Terrain::insideBuilding(Vec3 p,double radius) const {
    if(imported()&&p.valid())return bool(local->sweep(p,p,std::max(0.,radius),true,false));
    return data&&p.valid()&&data->site.overlaps(p,frost::high(0.,radius));
}
double Terrain::trace(Vec3 a,Vec3 b) const {
    if(!data||!a.valid()||!b.valid()) return frost::inf;
    const auto d=b-a;
    const double size=d.length();
    if(imported())return local->trace(a,b);
    const double landscape=data->grid.hit(a,b);
    const double distance=frost::low(landscape,data->site.hit(a,d,frost::low(1,landscape)));
    return distance<frost::inf?size*distance:frost::inf;
}

namespace frost {
// The renderer consumes batches with a single material each. Grouping by
// world sector permits frustum rejection without a draw call per object.
enum class Material { Ground, Water, Scenery, Trees, Road, Runway, Cliff, Metal };
static constexpr const char* names[]{"Ground","Water","Scenery","Trees","Road","Runway","Cliff","Metal"};
struct Batches {
    std::vector<Surface> meshes;
    std::map<int,std::size_t> byTile;
    Surface& get(Material kind,int x,int y) {
        const int key=(static_cast<int>(kind)*512+x+256)*512+y+256;
        auto [it,fresh]=byTile.try_emplace(key,meshes.size());
        if(fresh) {
            auto& s=meshes.emplace_back();
            s.texture=names[static_cast<int>(kind)];
            s.name=s.texture+"_"+std::to_string(x)+"_"+std::to_string(y);
        }
        return meshes[it->second];
    }
    Surface& tile(Material kind,Vec3 p) {
        return get(kind,static_cast<int>(std::floor(p.x/560)),static_cast<int>(std::floor(p.y/560)));
    }
};
Vertex vertex(Vec3 p,Vec3 n,Vec3 tint,double u,double v) {
    return {float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z),
            float(u),float(v),pixel(tint)};
}
Vertex vertex(Vec3 p,Vec3 n,Vec3 tint) {
    if(std::abs(n.z)>.65) return vertex(p,n,tint,p.x,p.y);
    return std::abs(n.x)>.66?vertex(p,n,tint,p.y,p.z):vertex(p,n,tint,p.x,p.z);
}
std::uint32_t sizeOf(const Surface& s) { return static_cast<std::uint32_t>(s.vertices.size()); }
void triangle(Surface& s,Vec3 a,Vec3 b,Vec3 c,Vec3 ca,Vec3 cb,Vec3 cc) {
    const Vec3 n=cross(b-a,c-a).unit();
    if(n.length2()<.5) return;
    const auto id=sizeOf(s);
    s.vertices.insert(s.vertices.end(),{vertex(a,n,ca),vertex(b,n,cb),vertex(c,n,cc)});
    s.indices.insert(s.indices.end(),{id,id+1,id+2});
}
void quad(Surface& s,Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 ca,Vec3 cb,Vec3 cc,Vec3 cd) {
    const auto n=cross(b-a,c-a).unit();
    if(n.length2()<.5) return;
    const auto id=sizeOf(s);
    s.vertices.insert(s.vertices.end(),{vertex(a,n,ca),vertex(b,n,cb),vertex(c,n,cc),vertex(d,n,cd)});
    s.indices.insert(s.indices.end(),{id,id+1,id+2,id,id+2,id+3});
}
void structureMesh(Surface& s,const Piece& p,int quality) {
    const Vec3 x=p.x*p.half.x,y=p.y*p.half.y,z=p.z*p.half.z;
    if(p.sphere) {
        // Staggered triangular panels, with a gentle material difference between
        // neighbouring tiles. Collapse each pole to avoid zero-area triangles.
        const int rows=10+quality*3,columns=rows*2;
        const auto panel=[&](int i,int j) {
            if(i==0) return p.centre-z;
            if(i==rows) return p.centre+z;
            const double phi=(j+.5*(i%2))*2*pi/columns,theta=pi*(i/double(rows)-.5);
            return p.centre+z*std::sin(theta)+(x*std::cos(phi)+y*std::sin(phi))*std::cos(theta);
        };
        for(int i=0;i<rows;++i) for(int j=0;j<columns;++j) {
            const auto a=panel(i,j),b=panel(i,j+1),c=panel(i+1,j+1),e=panel(i+1,j);
            const auto tint=p.color*(.78+.19*smooth(0.,rows*.68,i)+.05*value(i,j));
            const auto cool=mix(tint,alloy,.17);
            if(i%2==0) {
                if(i>0) triangle(s,a,b,e,tint,tint,tint);
                if(i+1<rows) triangle(s,b,c,e,cool,cool,cool);
            } else {
                if(i>0) triangle(s,a,b,c,tint,tint,tint);
                if(i+1<rows) triangle(s,a,c,e,cool,cool,cool);
            }
        }
        return;
    }

    if(!p.round) {
        const auto face=[&](Vec3 axis,Vec3 u,Vec3 v) {
            const Vec3 c=p.centre+axis;
            const auto corner=[&](Vec3 q) {
                if(p.taper==0) return q;
                const Vec3 t=p.local(q-p.centre);
                return q+p.y*((t.y<0?-1:1)*p.taper*t.x);
            };
            const Vec3 a=corner(c-u-v),b=corner(c+u-v),e=corner(c+u+v),d=corner(c-u+v);
            // Soft ground contact darkens plinths without baking sun highlights.
            const double height=high(.25,std::abs(x.z)+std::abs(y.z)+std::abs(z.z));
            const auto ao=[&](Vec3 q) {
                const double f=sat(.5+(q.z-p.centre.z)/height*.5);
                return p.color*(.72+.28*f);
            };
            quad(s,a,b,e,d,ao(a),ao(b),ao(e),ao(d));
        };
        face(x,y,z);face(-x,-y,z);face(y,z,x);face(-y,z,-x);face(z,x,y);face(-z,x,-y);
        return;
    }
    const int n=(p.half.x<.35?5:p.half.x<1.4?8:p.half.x<3?12:20)+quality*3;
    const auto bottom=p.centre-z,top=p.centre+z;
    const auto idx=sizeOf(s);
    s.vertices.push_back(vertex(bottom,-p.z,p.color*.67));
    s.vertices.push_back(vertex(top,p.z,p.color*1.04));
    for(int i=0;i<n;++i) {
        const double phi=2*pi*i/n;
        const Vec3 radial=x*std::cos(phi)+y*std::sin(phi);
        const auto a=bottom+radial,b=top+radial,normal=radial.unit();
        s.vertices.insert(s.vertices.end(),{vertex(a,normal,p.color*.67),vertex(b,normal,p.color),
                                            vertex(a,-p.z,p.color*.72),vertex(b,p.z,p.color*.96)});
    }
    for(int i=0;i<n;++i) {
        const auto a=idx+2+4*i,b=idx+2+4*((i+1)%n);
        s.indices.insert(s.indices.end(),{a,b,b+1,a,b+1,a+1,idx,b+2,a+2,idx+1,a+3,b+3});
    }
}


// Linear vertex channels are blend weights on natural surfaces, never opacity.
// Cumulative rounding preserves an exact 255 sum, including 100% snow and sand.
std::uint32_t blendBytes(double grass,double stone,double snow,double sand) {
    const double scale=255./high(1.e-8,grass+stone+snow+sand);
    const auto a=static_cast<unsigned>(grass*scale+.5);
    const auto b=static_cast<unsigned>((grass+stone)*scale+.5);
    const auto c=static_cast<unsigned>((grass+stone+snow)*scale+.5);
    return a|((b-a)<<8)|((c-b)<<16)|((255-c)<<24);
}
Vertex natural(Vec3 p,Vec3 n,std::uint32_t weight,double visibility,double variation) {
    return {float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z),
            float(sat(visibility)),float(sat(variation)),weight};
}

struct Shadows {
    const Grid& g;
    const Structures& structures;
    std::vector<float> shade;
    constexpr static Vec3 sunRay{.47,.58,.67};
    explicit Shadows(const TerrainData& d):g(d.grid),structures(d.site),shade(g.samples.size(),1.f) {}
    // Project several soft ellipses along a pine's shadow. Terrain receives
    // ambient occlusion only, so the branch geometry can keep its own lighting.
    void stamp(Vec3 p,double r,double density) {
        const int left=g.col(p.x-r),right=g.col(p.x+r)+1;
        const int bottom=g.row(p.y-r),top=g.row(p.y+r)+1;
        for(int j=bottom;j<=top;++j) for(int i=left;i<=right;++i) {
            const double w=1-(square(g.xs[i]-p.x)+square(g.ys[j]-p.y))/square(r);
            if(w<=0) continue;
            auto& v=shade[g.index(i,j)];
            v=static_cast<float>(high(.47,v*(1.-density*w*w)));
        }
    }
    double sunlit(Vec3 p) const {
        if(std::abs(p.x)>1500||std::abs(p.y)>1300||p.z<-.3) return 1.;
        // Small offsets soften aliased shade from distant railings.
        const Vec3 d=sunRay*174.;
        const auto ray=[&](Vec3 q) {
            return std::isfinite(structures.hit(q,d,1.))?1.:0.;
        };
        p.z+=.23;
        return 1.-.20*ray(p)-.079*(ray(p+ex*1.92+ey*.54)+ray(p-ex*.91-ey*1.71));
    }
    double ao(int i,int j) const {
        const auto p=g.point(i,j);
        double shadeRay=0,occlusion=0;
        // Terrain horizon sample over four octaves. Negative rises do not
        // occlude the sky. A valley floor therefore reads darker than its rim.
        for(int radius:{1,3,8,23}) {
            const int a=iMax(i-radius,0),b=iMin(i+radius,g.width-1);
            const int c=iMax(j-radius,0),d=iMin(j+radius,g.height-1);
            const auto slope=[&](int k,int l) {
                const auto v=g.point(k,l)-p;
                return high(0.,v.z/high(1.,v.length()));
            };
            occlusion+=slope(a,j)+slope(b,j)+slope(i,c)+slope(i,d);
            shadeRay=high(shadeRay,slope(b,d));
        }
        const double sky=1-.031*occlusion-.18*smooth(.56,.88,shadeRay);
        return clamp(shade[g.index(i,j)]*sunlit(p)*sky,.36,1.);
    }
};
Vertex terrainVertex(const Shadows& shadows,int i,int j) {
    const auto& g=shadows.g;
    const auto p=g.point(i,j),n=g.normal(i,j);
    const double broad=noise(p.x*.0061,p.y*.0058+21.);
    const double fine=noise(p.y*.033+14.,p.x*.046);
    const double fleck=.59*broad+.31*fine+.1*value(i-Grid::margin+80,j-Grid::margin+80);
    const double rough=1-n.z;
    const double highland=smooth(122.,451.,p.z+65.*(fleck-.5));
    const double cliff=smooth(.024,.27,rough+.094*(fleck-.48));
    const double bedrock=sat(cliff+highland*(.22+.89*fine)+.32*smooth(.59,.9,broad));
    const double shoreline=1-smooth(2.,11.+13.*fleck,p.z);
    const double tidal=shoreline*(1-smooth(.028,.32,rough))*(.55+.45*fine);
    const double snowline=418.+(broad-.5)*230.+134.*(fine-.5)+91.*n.x+66.*n.y;
    const double glacial=smooth(.285,.772,n.z+.288*(fine-.5)+.135*(broad-.5));
    const double icecap=smooth(snowline-60.,snowline+193.,p.z)*glacial;
    const double grass=(1-bedrock)*(1-shoreline)*(1-icecap);
    const double sand=tidal*(1-icecap);
    const double rock=high(0.,1.-grass-sand-icecap);
    const double damp=.94+.06*smooth(1.,6.,p.z);
    return natural(p,n,blendBytes(grass,rock,icecap,sand),shadows.ao(i,j)*damp,fleck);
}

// Multi-scale crowns. Each branch tier has its own bearing, irregular edge and
// value gradient. The wide lower tiers shade the thin stem and forest floor.
void conifer(Surface& s,Vec3 p,double h,double girth,Vec3 hue,Random rng,int quality,bool deciduous) {
    const double phi=rng.next()*2*pi;
    const Vec3 lean=Vec3{rng.range(-.045,.067),rng.range(-.077,.04),1};
    const auto stem=deciduous?rgb(0xbcb8a4):rgb(0x684e36);
    const int bark=3+quality;
    const auto begin=sizeOf(s);
    for(int k=0;k<bark;++k) {
        const double spin=phi+k*2*pi/bark;
        const Vec3 ray{std::cos(spin),std::sin(spin),0};
        const auto b=p+ray*(h*.017)-ez*.43,top=p+ray*(h*.009)+lean*(h*.59);
        s.vertices.push_back(vertex(b,ray,stem*.62,-1,0));
        s.vertices.push_back(vertex(top,ray,stem*.89,-1,h*.59));
    }
    for(int k=0;k<bark;++k) {
        const auto a=begin+2*k,b=begin+2*((k+1)%bark);
        s.indices.insert(s.indices.end(),{a,b,b+1,a,b+1,a+1});
    }
    const int sides=8+quality*2;
    if(deciduous) {
        // A compact birch crown beside the evergreen stands. Longitudinal
        // colour and normal gradients keep the canopy round at fly-by range.
        const auto start=sizeOf(s);
        for(int k=0;k<3;++k) {
            const double radius=(k==0?.72:k==1?1.:.79)*girth;
            const auto centre=p+lean*(h*(.37+k*.221))+ex*(h*.024*(k-1));
            const double ridge=phi+k*.024;
            for(int j=0;j<sides;++j) {
                const double angle=ridge+j*2*pi/sides;
                const Vec3 r{std::cos(angle),std::sin(angle),0};
                const auto q=centre+r*(radius*rng.range(.75,1.24))+lean*(h*rng.range(-.036,.042));
                const auto n=(r+lean*((k-1)*.07)).unit();
                const auto tint=hue*((.67+k*.19)*rng.range(.84,1.11));
                s.vertices.push_back(vertex(q,n,tint,j/double(sides),k*.5));
            }
        }
        const auto tip=sizeOf(s);
        s.vertices.push_back(vertex(p+lean*h,ez,hue*1.24,0,1));
        s.vertices.push_back(vertex(p+lean*(h*.225),-ez,hue*.39,0,0));
        for(int j=0;j<sides;++j) {
            const auto a=start+j,b=start+((j+1)%sides);
            for(int k=0;k<2;++k) {
                const auto u=a+k*sides,v=b+k*sides;
                s.indices.insert(s.indices.end(),{u,v,v+sides,u,v+sides,u+sides});
            }
            s.indices.insert(s.indices.end(),{a+2*sides,b+2*sides,tip,b,a,tip+1});
        }
        return;
    }
    const int tiers=4+quality;
    const double bottom=rng.range(.115,.27);
    for(int k=0;k<tiers;++k) {
        const double t=k/double(tiers-1);
        const auto base=bottom+(.755-bottom)*t;
        const double reach=girth*(1.-.523*t+.18*std::sin(pi*t));
        const double rise=.405-.16*t;
        const auto anchor=p+lean*(base*h);
        const auto cap=anchor+lean*(h*rise);
        const double hueFactor=.79+.31*t;
        const double bearing=phi+k*.711+rng.range(-.38,.38);
        const auto id=sizeOf(s);
        s.vertices.push_back(vertex(cap,lean.unit(),hue*(hueFactor*1.2),0,1.));
        const bool capBottom=k==0||(quality==2&&k==3);
        if(capBottom) s.vertices.push_back(vertex(anchor-lean*(h*.088),-lean.unit(),hue*.44,0,0));
        const auto ring=sizeOf(s);
        for(int j=0;j<sides;++j) {
            const double angle=bearing+(j+rng.range(-.17,.17))*2*pi/sides;
            const Vec3 direction{std::cos(angle),std::sin(angle),0};
            const double len=reach*(j%2?rng.range(.31,.65):rng.range(.87,1.46));
            const double drop=j%2?rng.range(.008,.085):rng.range(-.075,.002);
            const auto q=anchor+direction*len+lean*(h*drop);
            // A subtle upward tilt gives the top-facing needles warm highlights.
            const auto n=(direction+lean*(capBottom?0:j%2?.13:.36)).unit();
            s.vertices.push_back(vertex(q,n,hue*(hueFactor*(j%2?rng.range(.51,.83):rng.range(.8,1.14))),j/double(sides),0));
        }
        // Fallen needles expose two smaller whorls in the gaps. Distinct
        // windward tips break up the silhouette without texture billboards.
        if(k%2==0) {
            const int shoots=quality==2?5:3;
            for(int l=0;l<shoots;++l) {
                const double a=bearing+.52+2*pi*l/shoots;
                const Vec3 r{std::cos(a),std::sin(a),0};
                const auto w=cross(ez,r)*(reach*.24);
                const auto root=anchor+lean*(h*.134)+r*(.29*reach);
                const auto overhang=anchor+lean*(h*rng.range(-.023,.096))+r*(rng.range(.95,1.41)*reach);
                const auto tips=hue*(hueFactor*rng.range(.81,1.18));
                triangle(s,root-w,overhang,root+w,hue*.71,tips,hue*.84);
            }
        }
        for(int j=0;j<sides;++j) {
            const auto a=ring+j,b=ring+((j+1)%sides);
            s.indices.insert(s.indices.end(),{a,b,id});
            if(capBottom) s.indices.insert(s.indices.end(),{b,a,id+1});
        }
    }
}

// Exposed granite in the tidal zone. Use the rock shader on hand-cut facets
// instead of scaling a fixed boulder. The high water rim stays visibly damp.
void outcrop(Surface& s,Vec3 p,double scale,Random rng,int quality) {
    const int n=5+quality;
    const double phi=rng.range(0,2*pi);
    const Vec3 x=Vec3{std::cos(phi),std::sin(phi),0}*scale;
    const Vec3 y=Vec3{-std::sin(phi),std::cos(phi),0}*(scale*rng.range(.38,.88));
    const Vec3 z=ez*(scale*rng.range(.38,.97));
    const auto top=p+z+rng.range(-.26,.26)*x+rng.range(-.2,.2)*y;
    std::array<Vec3,8> lo{},hi{};
    for(int k=0;k<n;++k) {
        const double angle=k*2*pi/n;
        const Vec3 wing=x*std::cos(angle)+y*std::sin(angle);
        lo[k]=p+wing*rng.range(.8,1.13)-z*.91;
        hi[k]=p+wing*rng.range(.48,.91)+z*rng.range(.32,.77);
    }
    const double fleck=rng.next();
    const auto facet=[&](Vec3 a,Vec3 b,Vec3 c) {
        const auto normal=cross(b-a,c-a).unit();
        const double moss=normal.z>.56?.17*fleck*smooth(1.,13.,p.z):0.;
        const auto weight=blendBytes(moss,1.-moss,0,0);
        const auto id=sizeOf(s);
        for(const auto q:{a,b,c}) {
            const double wet=smooth(.75,3.6,q.z);
            const double ao=sat(.73+.15*wet+.12*normal.z+.05*(q.z-p.z)/scale);
            s.vertices.push_back(natural(q,normal,weight,ao,fleck));
        }
        s.indices.insert(s.indices.end(),{id,id+1,id+2});
    };
    for(int k=0;k<n;++k) {
        const int j=(k+1)%n;
        facet(lo[k],lo[j],hi[j]);facet(lo[k],hi[j],hi[k]);facet(hi[k],hi[j],top);
    }
}
void foliage(Batches& output,Shadows& shadows,int quality) {
    const auto& g=shadows.g;
    // Stable seed per cell and candidate. Additional coverage on high does
    // not move or recolour the principal trees already on screen at low.
    for(int j=0;j<g.height-1;++j) for(int i=0;i<g.width-1;++i) {
        const double x=g.xs[i],y=g.ys[j];
        if(std::abs(x)>1960||std::abs(y)>1620||g.z(i,j)<-14) continue;
        if(g.reserved(x,y)) continue;
        const auto normal=g.normal(i,j);
        const double cover=noise(x*.0077+12.,y*.01+14.);
        const double relief=noise(x*.0173-11.,y*.016);
        const double density=.035+.81*smooth(.34,.74,.7*cover+.3*relief);
        const double size=8.+10.*cover;
        // Decouple plant seeds from the vertex spacing of the outer islands.
        const auto seed=scatter(std::uint32_t((j-Grid::margin+80)*551+i-Grid::margin+80)+0x26b50du);
        const double sx=g.xs[i+1]-x,sy=g.ys[j+1]-y;
        const int count=2+quality;
        for(int a=0;a<count;++a) {
            Random rng{scatter(seed+a*0x31fa57u)};
            Vec3 p{x+sx*rng.range(.035,.965),y+sy*rng.range(.035,.965),0};
            p.z=g.ground(p.x,p.y);
            const auto chance=rng.next();
            const bool tidal=p.z>-2.5&&p.z<8.;
            const bool slope=p.z>=8.&&normal.z<.83;
            if(tidal||slope) {
                const double scree=.12+.88*smooth(.25,.73,relief);
                if(chance>(tidal?.42:.195*scree)*(a==0?1:.32)) continue;
                const double scale=rng.range(.92,4.31)*(a==0?1.:.55);
                if(p.z< -scale*.54) continue;
                if(p.z>1.) shadows.stamp(p,scale*1.7,.22);
                outcrop(output.tile(Material::Cliff,p),p,scale,rng,quality);
                continue;
            }
            if(p.z<8.||p.z>253.||normal.z<.83||chance>density*(a==0?.87:a==1?.47:.33)) continue;
            // Grid normals are smoothed for rendering. Check the actual
            // triangle under the stem as well, especially along cliff lips.
            const Vec3 origin=g.point(i,j);
            const Vec3 diagonal=g.point(i+1,j+1)-origin;
            const auto face=(p.x-x)*sy>=(p.y-y)*sx?
                cross(g.point(i+1,j)-origin,diagonal):cross(diagonal,g.point(i,j+1)-origin);
            if(face.unit().z<.878) continue;
            const bool deciduous=relief>.755&&rng.next()<.64;
            const double h=size*rng.range(.58,1.23)*(1.-.45*smooth(135,245,p.z))*(a==0?1.:.69);
            const auto girth=h*rng.range(.129,.222)*(deciduous?1.41:1.);
            const auto tint=deciduous?mix(rgb(0x597e43),rgb(0x909245),rng.next()):
                mix(rgb(0x25443b),rgb(0x4d724b),.32*rng.next()+.68*relief);
            const auto hue=mix(tint,rgb(0x568278),.41*smooth(91.,224.,p.z))*rng.range(.85,1.16);
            shadows.stamp(p,high(5.2,girth*2.45),.23);
            shadows.stamp(p-Shadows::sunRay*(h*.79),high(6.3,girth*2.43),.36);
            conifer(output.tile(Material::Trees,p),p,h,girth,hue,rng,quality,deciduous);
        }
    }
}

// Salt-weathered gneiss fractures into ledges just below the lighthouse.
// Each cluster hugs the sampled face. Leave the stair landing and wall clear.
void beaconStone(Batches& output,Shadows& shadows,const Site& site,int quality) {
    Random rng{0xaffed61u};
    const int clusters=119+quality*44;
    for(int k=0;k<clusters;++k) {
        const double phi=rng.range(-pi,pi),radius=rng.range(21.2,76.);
        const double cx=site.x+std::cos(phi)*radius,cy=site.y+std::sin(phi)*radius;
        const double scale=rng.range(1.12,4.21);
        for(int j=0;j<4;++j) {
            Vec3 point{cx+rng.range(-3.,3.),cy+rng.range(-3.,3.),0.};
            if(square(point.x-site.x)+square(point.y-site.y)<square(21.)) continue;
            point.z=shadows.g.ground(point.x,point.y)-.18;
            if(point.z<-1.7) continue;
            const double size=scale*(j==0?1.:rng.range(.22,.83));
            outcrop(output.tile(Material::Cliff,point),point,size,Random{scatter(rng.state)},quality);
            if(j==0) shadows.stamp(point,size*1.56,.22);
        }
    }
}

// Submerged cells are cheap in deep water. Retain all shoreline samples and
// the exact diagonal of the collision grid. The water plane itself stays at
// Z=0; the alpha channel is physical shallowness over the first twelve metres.
void islands(Batches& output,const Shadows& shadows) {
    const Grid& g=shadows.g;
    constexpr int span=60;
    for(int y=0;y<g.height-1;y+=span) for(int x=0;x<g.width-1;x+=span) {
        const int endX=iMin(x+span,g.width-1),endY=iMin(y+span,g.height-1);
        const auto append=[&](bool sea) {
            auto& s=output.get(sea?Material::Water:Material::Ground,x/span,y/span);
            std::array<std::uint32_t,(span+1)*(span+1)> cache{};
            const auto at=[&](int i,int j) {
                auto& id=cache[(j-y)*(span+1)+(i-x)];
                if(id) return id-1;
                if(sea) {
                    auto p=g.point(i,j);
                    const double shallow=sat(1+p.z/12.);
                    const auto blue=mix(rgb(0x144258),rgb(0x54a6a8),shallow);
                    p.z=0;
                    auto v=vertex(p,ez,blue,p.x,p.y);
                    v.color=(v.color&0xffffffu)|(static_cast<unsigned>(shallow*255+.5)<<24);
                    s.vertices.push_back(v);
                } else s.vertices.push_back(terrainVertex(shadows,i,j));
                id=sizeOf(s);
                return id-1;
            };
            const auto cell=[&](int i,int j,int right,int top) {
                const auto a=at(i,j),b=at(right,j),c=at(right,top),d=at(i,top);
                s.indices.insert(s.indices.end(),{a,b,c,a,c,d});
            };
            for(int j=y;j<endY;j+=4) for(int i=x;i<endX;i+=4) {
                const int right=iMin(i+4,endX),top=iMin(j+4,endY);
                if(sea) {
                    bool deep=true;
                    for(int a=i;a<=right&&deep;++a) for(int b=j;b<=top;++b)
                        if(g.z(a,b)>-12.) {deep=false;break;}
                    if(deep) {cell(i,j,right,top); continue;}
                }
                for(int a=i;a<right;++a) for(int b=j;b<top;++b) {
                    const double z1=g.z(a,b),z2=g.z(a+1,b),z3=g.z(a+1,b+1),z4=g.z(a,b+1);
                    if(sea?low(low(z1,z2),low(z3,z4))<=0:high(high(z1,z2),high(z3,z4))>=-4.)
                        cell(a,b,a+1,b+1);
                }
            }
        };
        append(false);append(true);
    }
}

// Road strips are intersected with exactly the two ground facets per cell.
// A straight chord between centre-line samples could otherwise float above
// a cutting, or vanish inside a crest. UVs stay continuous through each cut.
struct Paint {
    Vec3 p;
    double u,v;
};
struct Polygon {
    std::array<Paint,16> point{};
    int count=0;
    void add(Paint p) {
        if(count<static_cast<int>(point.size())) point[count++]=p;
    }
    void cut(double a,double b,double c) {
        if(count<3) {count=0;return;}
        Polygon next;
        Paint previous=point[count-1];
        double from=a*previous.p.x+b*previous.p.y+c;
        for(int k=0;k<count;++k) {
            const auto current=point[k];
            const double to=a*current.p.x+b*current.p.y+c;
            if((from<0)!=(to<0)) {
                const double t=from/(from-to);
                next.add({mix(previous.p,current.p,t),mix(previous.u,current.u,t),mix(previous.v,current.v,t)});
            }
            if(to>=0) next.add(current);
            previous=current;from=to;
        }
        *this=next;
    }
    void emit(Surface& surface,const Grid& grid,int i,int j,double raise,Vec3 tint) const {
        if(count<3) return;
        const auto begin=sizeOf(surface);
        const double invX=1./(grid.xs[i+1]-grid.xs[i]),invY=1./(grid.ys[j+1]-grid.ys[j]);
        auto lift=[&](Paint p) {
            const double x=(p.p.x-grid.xs[i])*invX,y=(p.p.y-grid.ys[j])*invY;
            p.p.z=grid.sample(i,j,x,y)+raise;
            return p;
        };
        std::array<Paint,16> raised{};
        for(int k=0;k<count;++k) raised[k]=lift(point[k]);
        bool any=false;
        for(int k=2;k<count;++k) {
            const auto n=cross(raised[k-1].p-raised[0].p,raised[k].p-raised[0].p);
            if(std::abs(n.z)<.0002) continue;
            if(!any) {
                const Vec3 normal=n.unit()*(n.z<0?-1.:1.);
                for(int l=0;l<count;++l) {
                    const auto& p=raised[l];
                    surface.vertices.push_back(vertex(p.p,normal,tint,p.u,p.v));
                }
                any=true;
            }
            const std::uint32_t q=begin+k;
            if(n.z>0) surface.indices.insert(surface.indices.end(),{begin,q-1,q});
            else surface.indices.insert(surface.indices.end(),{begin,q,q-1});
        }
    }
    void drape(Surface& surface,const Grid& grid,double raise,Vec3 tint) const {
        Bounds extents;
        for(int i=0;i<count;++i) extents.add(point[i].p);
        const int i0=grid.col(extents.minP.x),i1=grid.col(extents.maxP.x);
        const int j0=grid.row(extents.minP.y),j1=grid.row(extents.maxP.y);
        for(int j=j0;j<=j1;++j) for(int i=i0;i<=i1;++i) {
            Polygon lower=*this;
            lower.cut(1,0,-grid.xs[i]);lower.cut(-1,0,grid.xs[i+1]);
            lower.cut(0,1,-grid.ys[j]);lower.cut(0,-1,grid.ys[j+1]);
            if(lower.count<3) continue;
            auto upper=lower;
            const double dx=grid.xs[i+1]-grid.xs[i],dy=grid.ys[j+1]-grid.ys[j];
            const double shift=grid.ys[j]*dx-grid.xs[i]*dy;
            lower.cut(dy,-dx,shift);upper.cut(-dy,dx,-shift);
            lower.emit(surface,grid,i,j,raise,tint);upper.emit(surface,grid,i,j,raise,tint);
        }
    }
};

void streets(Batches& output,const Terrain& t,const Grid& g,int quality) {
    for(std::size_t route=0;route<t.roads.size();++route) {
        const auto& path=t.roads[route];
        const double w=t.roadWidths[route];
        const auto left=[&](std::size_t k) {
            const auto before=k>0?k-1:0,after=k+1<path.size()?k+1:k;
            return cross(ez,path[after]-path[before]).unit();
        };
        const double raise=.117+.004*route;
        double distance=0;
        for(std::size_t k=1;k<path.size();++k) {
            const auto a=path[k-1],b=path[k],r=left(k-1),s=left(k);
            const double length=(b-a).length();
            auto& road=output.tile(Material::Road,(a+b)*.5);
            const auto lay=[&](double u0,double u1,double from,double to,double height,Vec3 color) {
                Polygon poly;
                const auto put=[&](double f,double u) {
                    poly.add({mix(a,b,f)+mix(r,s,f)*((u-.5)*w),u,distance+length*f});
                };
                put(from,u0);put(to,u0);put(to,u1);put(from,u1);
                poly.drape(road,g,raise+height,color);
            };
            const double texture=.91+.1*noise(a.x*.026,a.y*.026);
            lay(0,1,0,1,0,rgb(0x575c5f)*texture);
            if(k>1&&k+1<path.size()) {
                for(int sign:{-1,1}) {
                    const double u=.5+.426*sign;
                    lay(u-.009,u+.009,0,1,.057,cream*.8);
                }
                if(k%2&&w>=11) lay(.489,.511,.08,.84,.062,rgb(0xe1bd77));
            }
            if(quality>0&&k%3==1) for(int side:{-1,1}) {
                auto p=(a+b)*.5+(r+s).unit()*((w*.5+.86)*side);
                p.z=g.ground(p.x,p.y);
                if(p.z<1.8) continue;
                auto& posts=output.tile(Material::Scenery,p);
                const auto f=cross(r,ez),d=f*.14,e=r*.075;
                const auto rail=[&](double base,double end,Vec3 color) {
                    for(int sign:{-1,1}) {
                        const auto q=p+f*(sign*.13),v=e*sign;
                        quad(posts,q-v+ez*base,q+v+ez*base,q+v+ez*end,q-v+ez*end,color,color,color,color);
                        const auto m=p+r*(sign*.07),u=d*sign;
                        quad(posts,m+u+ez*base,m-u+ez*base,m-u+ez*end,m+u+ez*end,color,color,color,color);
                    }
                };
                rail(-.33,.72,ice);rail(.72,.99,iron);rail(.99,1.18,side<0?ice:ember);
            }
            distance+=length;
        }
    }
}

// Runway geometry lives in runway-local metres. Thin lines are geometry too,
// so the number, touchdown bars and threshold stay crisp at very low altitude.
struct Tarmac {
    Batches& batches;
    Frame frame;
    const Shadows& shadows;
    void rect(double x,double y,double w,double d,double h,Vec3 tint,bool solid=false) {
        const auto a=frame.at(x-w*.5,y-d*.5,h),b=frame.at(x+w*.5,y-d*.5,h);
        const auto c=frame.at(x+w*.5,y+d*.5,h),e=frame.at(x-w*.5,y+d*.5,h);
        auto& s=batches.tile(solid?Material::Runway:Material::Scenery,frame.at(x,y));
        if(solid) {
            const auto id=sizeOf(s);
            for(const auto& p:{a,b,c,e}) {
                const auto shade=shadows.sunlit(p);
                const double u=.5+dot(p-frame.at(x,y),frame.y)/d;
                s.vertices.push_back(vertex(p,ez,tint*shade,u,dot(p-frame.p,frame.x)+1024.));
            }
            s.indices.insert(s.indices.end(),{id,id+1,id+2,id,id+2,id+3});
        } else quad(s,a,b,c,e,tint,tint,tint,tint);
    }
    void stripe(double x0,double y0,double x1,double y1,double w,double h,Vec3 tint) {
        const Vec3 a=frame.at(x0,y0,h),b=frame.at(x1,y1,h);
        const auto side=cross(ez,b-a).unit()*(w*.5);
        auto& s=batches.tile(Material::Scenery,(a+b)*.5);
        quad(s,a-side,b-side,b+side,a+side,tint,tint,tint,tint);
    }
    void pave(double x,double y,double w,double d,double h,Vec3 tint,double pitch) {
        const int nx=static_cast<int>(std::ceil(w/pitch)),ny=static_cast<int>(std::ceil(d/pitch));
        for(int i=0;i<nx;++i) for(int j=0;j<ny;++j) {
            const double shift=.986+.028*value(i,j);
            rect(x+((i+.5)/nx-.5)*w,y+((j+.5)/ny-.5)*d,w/nx,d/ny,h,tint*shift,true);
        }
    }
    void number(int digit,int travel,double x,double y) {
        const auto ink=[&](double u,double v,double w,double d) {
            rect(x+travel*u,y+travel*v,w,d,.255,white);
        };
        if(digit==1) {
            ink(0,.51,30.,2.52);
            stripe(x+travel*9.18,y-travel*4.24,x+travel*13.8,y+travel*.53,2.4,.255,white);
            return;
        }
        ink(13.74,0,2.52,10.5);
        ink(-13.74,0,2.52,10.5);
        ink(0,4.,25.,2.5);
        if(digit==0) ink(0,-4.,25.,2.5);
        if(digit==9) {
            ink(7.,-4.,11.,2.5);
            ink(0,-.9,2.72,7.3);
        }
    }
    void apronDetails(double x,double span,bool stand) {
        const auto yellow=rgb(0xffc34f);
        rect(x,127.,.56,57.,.228,yellow);
        rect(x,155.,14.,.58,.228,yellow);
        if(stand) {
            for(double y:{141.,149.}) rect(x,y,7.2,.49,.228,yellow);
            for(int side:{-1,1}) {
                stripe(x+side*span,114,x+side*span,163,.43,.232,white);
                stripe(x+side*span,163,x+side*(span-9),172,.42,.232,white);
            }
        } else {
            rect(x,160.,.81,12.,.23,yellow);
            for(int side:{-1,1}) {
                rect(x+side*span,141,.67,44,.23,white);
                rect(x+side*(span-5.6),120,11.1,.6,.23,white);
            }
        }
    }
    void layout(double half) {
        const auto asphalt=rgb(0x454b4e),shoulder=rgb(0x5a6264),taxiway=rgb(0x677070);
        // Slab joints, a service road and a pair of cross-hatched hold areas.
        pave(0,183,884,177,.104,concrete,4.98);
        for(int i=-20;i<=20;++i) rect(i*21.,183,.105,175,.149,apron);
        for(int i=-4;i<=4;++i) rect(0,183.+i*19.,882,.1,.149,apron);
        pave(0,258,882,10.,.165,shoulder,7.);
        for(int k=-43;k<=43;++k) rect(k*10.,258,5.93,.29,.198,ice);
        pave(0,86.,2*half-79.,24.,.123,taxiway,10.);
        rect(0,86.,2*half-104.,.66,.221,gold);
        for(double v:{75.,97.}) rect(0,v,2*half-80.,.51,.205,gold);
        for(double x:{-664.,-394.,-205.,205.,394.,664.}) {
            pave(x,58.,26.,69.,.14,taxiway,8.);
            rect(x,57.,.67,57.,.229,gold);
            for(int side:{-1,1}) {
                if(x*side>600) continue;
                // Taxiway lead-in curves and paired hold-short bars.
                for(int j=0;j<12;++j) {
                    const double a=j*pi/24,b=(j+1)*pi/24;
                    stripe(x+side*13.*(1.-std::cos(a)),73.+13.*std::sin(a),
                           x+side*13.*(1.-std::cos(b)),73.+13.*std::sin(b),.67,.227,gold);
                }
            }
            for(int j=0;j<2;++j) {
                rect(x+j*1.19+2.17,54.,.48,6.,.23,gold);
                rect(x,54.+j*1.12,22.,.38,.23,gold);
                for(int k=-4;k<=4;++k) rect(x+k*2.45,56.+j*1.1,1.24,.41,.23,gold);
            }
        }
        for(double x:{-349.,-263.,-143.,-65.,13.}) apronDetails(x,28.,true);
        for(double x:{95.,210.,331.}) apronDetails(x,31.,false);
        for(int sign:{-1,1}) {
            const double x=sign*405.;
            rect(x,127.,31.,31.,.21,steel);
            for(int k=0;k<32;++k) {
                const double a=k*pi/16,b=(k+1)*pi/16;
                stripe(x+13.*std::cos(a),127.+13.*std::sin(a),x+13.*std::cos(b),127.+13.*std::sin(b),.82,.243,gold);
            }
            rect(x,127.,1.91,10.,.24,white);
            for(double v:{-4.,4.}) rect(x,127.+v,14.,1.82,.24,white);
        }
        pave(0,0,2*half+18,69.,.167,shoulder,11.);
        pave(0,0,2*half,58.,.185,asphalt,16.);
        // Dark rubber marks in the landing zone. Markings always remain above
        // the wear, even when viewing the runway edge-on during a flare.
        for(int dir:{-1,1}) {
            for(int i=0;i<48;++i) {
                const double x=dir*(half-155-216*value(i,3)),v=(i%2?1:-1)*(2.1+5.91*value(4,i));
                rect(x,v,36.+129.*value(13,i),.24+.38*value(i,44),.2+value(i,223)*.009,
                     asphalt*(.68+.19*value(i+34,7)));
            }
            for(int k=-23;k<=23;++k)
                rect(k*30.,dir*28.11,30.,.74,.238,ice);
            const double start=dir*half;
            const auto x=[&](double u) {return start-dir*u;};
            rect(x(3.),0,1.38,56.,.254,white);
            for(int k=0;k<6;++k) for(int side:{-1,1}) {
                rect(x(25.),side*(3.4+k*4.1),33.,1.91,.254,white);
                rect(x(half-475.-k*38.),side*21.9,17.,.47,.241,ice*.71);
            }
            number(dir<0?0:1,-dir,x(72.),dir*8.);
            number(dir<0?1:9,-dir,x(72.),-dir*8.);
            for(int side:{-1,1}) {
                for(int k=0;k<3;++k) rect(x(140.),side*(10.+k*3.11),27.,1.67,.25,white);
                rect(x(261.),side*13.,46.,7.51,.25,white);
                for(int k=0;k<2;++k) rect(x(409.),side*(10.+k*3.11),27.,1.67,.25,white);
                rect(x(551.),side*10.,28.,1.67,.25,white);
            }
        }
        for(int k=-10;k<=10;++k) rect(k*57.,0,32.,1.08,.255,white);
    }
};


// These short entrance roads are not patrol routes. Snap each end of the
// pavement to the nearest sampled through road, including on sloping cuts.
void serviceLanes(Batches& batches,const Terrain& terrain,const TerrainData& data,const Shadows& shadows) {
    const auto& grid=data.grid;
    const auto strip=[&](Vec3 a,Vec3 b,double width,double lift,Vec3 tint,Material mat) {
        const auto right=cross(ez,b-a).unit()*(width*.5);
        if(right.length2()<.001) return;
        Polygon p;
        const double length=(b-a).length();
        p.add({a-right,0.,0.});p.add({b-right,0.,length});
        p.add({b+right,1.,length});p.add({a+right,1.,0.});
        auto& sector=batches.tile(mat,(a+b)*.5);
        const auto start=sizeOf(sector);
        p.drape(sector,grid,lift,tint);
        for(auto k=start;k<sizeOf(sector);++k) {
            auto& v=sector.vertices[k];
            v.color=pixel(tint*shadows.sunlit({v.x,v.y,v.z}));
        }
    };
    const auto driveway=[&](Vec3 a,double width) {
        Vec3 end=a;
        double closest=inf;
        for(const auto& line:terrain.roads) for(const auto& q:line) {
            const auto d=square(q.x-a.x)+square(q.y-a.y);
            if(d<closest) {end=q;closest=d;}
        }
        if(closest>155.*155.||closest<4.) return;
        strip(a,end,width,.183,rgb(0x686a69),Material::Road);
        const auto offset=cross(ez,end-a).unit()*(width*.415);
        for(int side:{-1,1}) {
            const auto u=a+offset*side,v=mix(a,end,.90)+offset*side;
            strip(u,v,.2,.244,cream,Material::Scenery);
        }
    };
    driveway(data.field().at(-196.,258.),14.);
    for(const auto& [name,p]:data.bases) {
        const Frame local({p.x,p.y,p.z});
        const auto pad=[&](double xmin,double xmax,double y,double w,Vec3 shade) {
            strip(local.at(xmin,y),local.at(xmax,y),w,shade.x==concrete.x?.15:.132,shade,Material::Scenery);
        };
        if(name=="beacon") {
            pad(-15.,12.,0.,5.,concrete);
            pad(-11.,-7.,6.2,9.,apron);
            pad(8.,13.,4.4,7.,apron);
        } else if(name=="westpier"||name=="northdock") {
            const int sign=name=="northdock"?1:-1;
            pad(-49.,49.,0.,39.,apron);
            pad(-48.,48.,12.*sign,9.,concrete);
            driveway(local.at(0.,-16.*sign),10.);
        } else if(name=="observatory") {
            pad(-44.,45.,-6.,78.,apron);
            pad(-41.,42.,-35.,9.,concrete);
        } else if(name=="research") {
            pad(-62.,57.,-8.,42.,apron);
            driveway(local.at(51.,12.),7.4);
        } else if(name=="seaplane") {
            pad(-56.,56.,-11.,60.,apron);
            driveway(local.at(12.,17.),11.);
        } else if(name=="village") {
            pad(-76.,76.,0.,13.,apron);
            driveway(local.at(-76.,0.),9.);
        } else if(name=="lift") {
            pad(-19.,20.,0.,29.,apron);
            driveway(local.at(-14.,-12.),6.);
        }
    }
}

} // namespace frost

#include "TrainingGround.inl"

std::vector<Surface> Terrain::build(int quality) const {
    using namespace frost;
    if(!data) return {};
    if(imported())return local->build();
    quality=iMax(0,iMin(quality,2));
    Batches batches;
    Shadows shadows(*data);
    foliage(batches,shadows,quality);
    beaconStone(batches,shadows,data->bases.at("beacon"),quality);
    islands(batches,shadows);
    streets(batches,*this,data->grid,quality);
    serviceLanes(batches,*this,*data,shadows);
    Tarmac{batches,data->field(),shadows}.layout(data->runway.length*.5);
    for(const auto& piece:data->site.pieces) {
        if(piece.detail>quality) continue;
        auto& s=batches.tile(piece.metal?Material::Metal:Material::Scenery,piece.centre);
        structureMesh(s,piece,quality);
    }
    if(variant()!=0)air::trainingGround(*this,batches,data->grid,quality);
    std::erase_if(batches.meshes,[](const Surface& s){return s.indices.empty();});
    return std::move(batches.meshes);
}

} // namespace air
