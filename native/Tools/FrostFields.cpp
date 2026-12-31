// Original offline material fields for the FROST archipelago.
// Airshift, MIT. No external photos, game installations or texture libraries.
// Inputs are analytic functions in metres. Outputs are linear mask channels.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <stdexcept>
namespace {
namespace fs=std::filesystem;
constexpr float Pi=3.14159265359f,Tau=2*Pi;
constexpr int lanes=4;
float mix(float a,float b,float f){return a+(b-a)*f;}
float sat(float a){return std::clamp(a,0.f,1.f);}
float sqr(float x){return x*x;}
float ss(float a,float b,float x){const float t=sat((x-a)/(b-a));return t*t*(3-2*t);}
float sm(float t){return t*t*t*(t*(t*6.f-15.f)+10.f);}
float fract(float x){return x-std::floor(x);}
struct V {
    float x,y,z;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator*(float s)const{return {x*s,y*s,z*s};}
};
struct P {
    float x,y;
    P operator+(P b)const{return {x+b.x,y+b.y};}
    P operator*(float s)const{return {x*s,y*s};}
};
struct Mask {float r,g,b,a;};
struct Texel {uint8_t b,g,r,a;};
uint8_t byte(float a){return static_cast<uint8_t>(sat(a)*255.f+.5f);}
Texel encode(Mask x){return {byte(x.b),byte(x.g),byte(x.r),byte(x.a)};}
uint32_t hash(uint32_t x,uint32_t y,uint32_t seed) {
    uint32_t h=seed+x*0x9E3779B9u+y*0x85ebca6bu;
    h=(h^(h>>16))*0x7feb352du;
    h=(h^(h>>15))*0x846ca68bu;
    return h^(h>>16);
}
float value(int i,int j,int seed) {return float(hash(i,j,seed)>>8)*0x1p-24f;}
int wrap(int i,int n){int z=i%n;return z<0?z+n:z;}
float tile(P p,int nx,int ny,int seed) {
    float x=p.x*float(nx),y=p.y*float(ny);
    const auto u=int(std::floor(x)),v=int(std::floor(y));
    const int i=wrap(u,nx),j=wrap(v,ny);
    const int k=i+1==nx?0:i+1,l=j+1==ny?0:j+1;
    const float s=sm(x-float(u)),t=sm(y-float(v));
    return mix(mix(value(i,j,seed),value(k,j,seed),s),
               mix(value(i,l,seed),value(k,l,seed),s),t);
}
float fb(P p,int f,int seed,int n=5,float fall=.54f,int aspect=1) {
    float s=0,w=1,t=0;
    for(int j=0;j<n;++j){
        s+=w*tile(p,f,f*aspect,seed+j*157);
        t+=w; w*=fall; f*=2;
        p=p+P{.30197f,.24397f};
    }
    return s/t;
}
float ridge(P p,int f,int seed,int n) {
    float s=0,w=1,t=0;
    for(int j=0;j<n;++j) {
        float v=1.f-std::abs(2*tile(p,f,f,seed+j*121)-1.f);
        s+=w*v*v; t+=w; w*=.56f; f*=2;
        p=p+P{.2112f,.7184f};
    }
    return s/t;
}
struct Cell {float nearest,edge,id;};
Cell cells(P p,int f,int seed) {
    P q=p*float(f);
    int U=int(std::floor(q.x)),Vv=int(std::floor(q.y));
    float a=7,b=7,c=0;
    for(int j=Vv-1;j<=Vv+1;++j) for(int i=U-1;i<=U+1;++i){
        int k=wrap(i,f),l=wrap(j,f);
        float x=float(i)+.1f+.8f*value(k,l,seed)-q.x;
        float y=float(j)+.1f+.8f*value(k,l,seed+37)-q.y;
        float d=x*x+y*y;
        if(d<a){b=a;a=d;c=value(k,l,seed+73);}
        else if(d<b)b=d;
    }
    return {std::sqrt(a),std::sqrt(b)-std::sqrt(a),c};
}
template<class Func>
void parallel(int rows,Func body) {
    std::atomic_int y{0};
    std::array<std::thread,lanes> threads;
    for(auto& t:threads)t=std::thread([&]{
        for(;;){int i=y.fetch_add(1);if(i>=rows)return;body(i);}
    });
    for(auto& t:threads)t.join();
}
void targa(const fs::path& f,const std::vector<Texel>& image,int w,int h) {
    if(fs::exists(f))throw std::runtime_error("Output exists");
    uint8_t head[18]={0,0,2};
    head[12]=uint8_t(w&255);head[13]=uint8_t(w>>8);
    head[14]=uint8_t(h&255);head[15]=uint8_t(h>>8); head[16]=32;head[17]=0x28;
    std::ofstream out(f,std::ios::binary);
    out.write(reinterpret_cast<const char*>(head),sizeof(head));
    out.write(reinterpret_cast<const char*>(image.data()),std::streamsize(image.size()*4));
    if(!out)throw std::runtime_error("Asset write failed");
    std::cout<<f.filename().string()<<"  "<<w<<" x "<<h<<std::endl;
}
template<class F>
void field(const fs::path& f,int n,float strength,F sample) {
    // R/G: horizontal and vertical tangent perturbation
    // B: multiscale reflectance/detail, A: material-specific classification
    std::vector<Mask> raw(n*n);
    std::vector<Texel> packed(n*n);
    parallel(n,[&](int j){
        for(int i=0;i<n;++i){
            P p={(float(i)+.5f)/float(n),(float(j)+.5f)/float(n)};
            raw[n*j+i]=sample(p,value(i,j,272));
        }
    });
    parallel(n,[&](int j){
        for(int i=0;i<n;++i){
            Mask m=raw[n*j+i];
            if(strength>0){
                auto h=[&](int x,int y){return raw[(y&(n-1))*n+(x&(n-1))].r;};
                auto norm=[&](float x){x*=strength;return .5f+.5f*x/std::sqrt(x*x+1);};
                float dx=h(i-1,j)-h(i+1,j)+.46f*(h(i-3,j)-h(i+3,j));
                float dy=h(i,j-1)-h(i,j+1)+.46f*(h(i,j-3)-h(i,j+3));
                float cavity=m.r-.25f*(h(i-3,j)+h(i+3,j)+h(i,j-3)+h(i,j+3));
                m={norm(dx),norm(dy),m.b+.51f*cavity,m.a};
            }
            packed[n*j+i]=encode(m);
        }
    });
    targa(f,packed,n,n);
}
// Several scales in the same patch. Terrain is also sampled in rotated,
// overlapping macro patches in the material to suppress visible tile repeats.
Mask granite(P p,float dust) {
    const float dx=fb(p,5,32,6),dy=fb(p,4,177,6);
    const P u=p+P{(dx-.5f)*.14f,(dy-.5f)*.19f};
    const P bedding={u.x,u.y+u.x};
    const Cell c=cells({u.x+u.y,u.x-2*u.y},5,97);
    const float eros=fb(u,28,29,6,.66f,3);
    const float vein=ridge(bedding,8,17,6);
    float level=tile(bedding,9,82,56)+.52f*tile(bedding,19,263,44);
    const float split=ss(.0f,.093f,c.edge);
    const float grain=fb(p,260,101,4,.65f);
    const float shatter=ss(.18f,.77f,ridge(u,23,38,6));
    const float h=.15f*c.id+.29f*split+.12f*vein+.17f*eros+.081f*level+.08f*grain+.03f*dust+.12f*shatter;
    const float rock=.09f+.17f*dx+.21f*split+.099f*c.id+.426f*(eros-.5f)+.24f*(vein-.38f)+.17f*(grain-.50f)+.1f*level+.066f*(dust-.5f);
    const float mineral=ss(.32f,.77f,.67f*dy+.33f*eros+.13f*vein);
    return {h,0,rock,mineral};
}
Mask meadow(P p,float dust) {
    const float haze=fb(p,5,1,7,.61f);
    const float roots=fb(p,18,191,6,.57f);
    const P clumps=p+P{tile(p,9,9,76)*.013f,tile(p,23,23,94)*.009f};
    const Cell c=cells(clumps,156,584);
    const float tuft=ss(.73f,.02f,c.nearest);
    const float blades=tile({clumps.x+clumps.y,clumps.y},828,212,728);
    const float litter=fb(p,165,94,4,.62f);
    float low=sat((.5f-roots)*2.9f);
    float height=roots*.17f+.30f*tuft+blades*.24f+.04f*dust+.09f*litter+.19f*haze;
    float tone=.46f+.49f*(haze-.5f)+.71f*(roots-.5f)+.12f*(blades-.5f)+.15f*(tuft-.33f)+.23f*(litter-.5f)+.099f*(dust-.5f);
    return {height,0,tone,sat(.26f+.37f*low+.41f*(c.id-.5f)+.84f*(haze-.43f))};
}
Mask drift(P p,float dust) {
    const float domain=fb(p,6,158,6,.54f);
    P flow={p.x+p.y*.0f,p.y-.054f*domain};
    const float winds=fb(flow,18,43,5,.48f,5),glaze=fb(p,122,127,5);
    const Cell c=cells(p,219,486);
    float stone=ss(.0f,.12f,c.edge)*ss(.8f,.03f,c.nearest);
    float h=.2f*stone+.30f*winds+.22f*domain+.23f*glaze+.051f*dust;
    return {h,0,.52f+.48f*(winds-.5f)+.31f*(domain-.5f)+.17f*(glaze-.5f)+.21f*(stone-.42f)+.11f*(dust-.5f),c.id};
}
Mask aggregate(P p,float dust) {
    const float wear=fb(p,6,112,8,.49f);
    const float oil=fb(p,11,421,6,.62f,3);
    const float chips=tile(p,732,738,288);
    const Cell c=cells(p+P{fb(p,33,97)*.039f,fb(p,38,174)*.038f},6,297);
    const float crack=(1-ss(.0f,.018f,c.edge))*ss(.38f,.65f,wear);
    const float h=.07f*wear+.27f*oil-.39f*crack+.06f*dust+.22f*chips;
    return {h,0,.51f+.13f*(dust-.5f)+.12f*(chips-.5f)+.23f*(wear-.5f)+.31f*(oil-.5f)-.235f*crack,ss(.2f,.82f,oil)};
}
Mask ocean(P p,float) {
    const float swell=fb(p,9,82,5,.51f,3);
    const float curl=fb({p.x+p.y,p.y},11,216,5,.48f,2);
    const float cross=fb({2*p.x-p.y,p.y},20,69,6,.54f,2);
    const float chop=fb(p,81,149,4,.46f,3);
    float z=.46f*swell+.29f*curl+.23f*cross+.14f*chop;
    const float spray=ridge(p+P{curl*.05f,swell*.035f},91,318,4);
    return {z,0,z,ss(.22f,.75f,spray+.37f*(chop-.5f))};
}
Mask tectonic(P p,float) {
    const float heat=fb(p,6,48,8,.56f);
    const float moss=fb(p,17,343,7,.63f);
    const float vein=ridge(p+P{heat*.22f,moss*.072f},7,107,9);
    const float ice=fb({p.y-p.x,p.y},18,44,8,.65f,3);
    return {sat(.5f+1.53f*(heat-.5f)),sat(.5f+1.5f*(moss-.5f)),sat(1.15f*vein),sat(.5f+1.49f*(ice-.5f))};
}
// Column integral of a sunlit, three-dimensional broken cloud layer.
// The exported hemisphere uses uniform longitude and elevation. Alpha is an
// independent thin cirrus deck. RGB is opacity and two premultiplied terms.
struct Cloud {
    static constexpr int W=512,H=96;
    static constexpr float Base=2.0f,Depth=2.58f,Span=16.f;
    struct Density {float d,sun;};
    std::vector<Density> cells_;
    Cloud():cells_(W*W*H){}
    Density& cell(int i,int j,int k){return cells_[(k*W+(j&(W-1)))*W+(i&(W-1))];}
    Density sample(float x,float y,float z) {
        if(z<0 || z>H-1.01f)return {0,0};
        const int i=int(std::floor(x)),j=int(std::floor(y)),k=int(z);
        const float a=x-float(i),b=y-float(j),c=z-float(k);
        auto blend=[](Density u,Density v,float t){return Density{mix(u.d,v.d,t),mix(u.sun,v.sun,t)};};
        auto plane=[&](int h){
            return blend(blend(cell(i,j,h),cell(i+1,j,h),a),blend(cell(i,j+1,h),cell(i+1,j+1,h),a),b);
        };
        return blend(plane(k),plane(k+1),c);
    }
    static float n3(V v,int n,int seed){
        const float z=v.z*float(n);
        const int k=int(std::floor(z));
        return mix(tile({v.x,v.y},n,n,seed+173*k),tile({v.x,v.y},n,n,seed+173*(k+1)),sm(z-float(k)));
    }
    void bake() {
        parallel(W,[&](int j){
            for(int i=0;i<W;++i){
                const P xy={float(i)/W,float(j)/W};
                const float cover=fb(xy,4,72,4,.67f);
                const float band=.29f*fb(xy,2,6,4,.54f)+.71f*cover;
                const float level=fb(xy,9,347,3);
                const float bed=.033f+.079f*level;
                const float top=.22f+.72f*ss(.37f,.79f,band);
                for(int k=1;k<H-1;++k){
                    const float e=float(k)/(H-1);
                    if(e<bed||e>top||band<.235f)continue;
                    V t={xy.x-.022f*e,xy.y-.008f*e,e*.166f};
                    V offset={n3(t,8,55),n3(t,9,791),n3(t,11,237)};
                    t=t+offset*.059f;
                    float bulb=.41f*n3(t,12,455)+.23f*n3(t,24,882)+.17f*n3(t,48,534)
                              +.12f*n3(t,96,751)+.07f*n3(t,190,523);
                    float shape=ss(bed,bed+.084f,e)*(1-ss(.18f*top,top,e));
                    float density=sat(4.6f*(band*.72f+bulb*.69f+.193f*shape-.820f));
                    cell(i,j,k).d=density*ss(bed,bed+.054f,e)*(1-ss(.81f*top,top,e));
                }
            }
        });
        constexpr float lx=(.47f/.67f)*(Depth/(H-1))*(W/Span);
        constexpr float ly=(.58f/.67f)*(Depth/(H-1))*(W/Span);
        // Optical thickness to the sun, integrated top-down.
        for(int k=H-2;k>=0;--k){
            for(int j=0;j<W;++j)for(int i=0;i<W;++i){
                const Density ahead=sample(float(i)+lx,float(j)+ly,float(k+1));
                cell(i,j,k).sun=ahead.sun+ahead.d*.44f;
            }
        }
    }
    Mask ray(float u,float v,int x,int y) {
        float lat=v*(Pi*.5f),lon=u*Tau;
        V d={std::cos(lat)*std::cos(lon),std::cos(lat)*std::sin(lon),std::sin(lat)};
        float coverage=0,key=0,ambient=0;
        if(d.z>.026f){
            auto end=[&](float h){return 2*h/(d.z+std::sqrt(d.z*d.z+.0031f*h));};
            const float first=end(Base);
            const float last=std::min(end(Base+Depth),37.f);
            const float step=std::max(.023f,(last-first)/196.f);
            float distance=first+step*value(x,y,1836);
            for(;distance<last && coverage<.998f;distance+=step){
                float z=(distance*(d.z+.000775f*distance)-Base)/Depth;
                float ax=(d.x*distance+4.74f)/Span,ay=(d.y*distance+7.1f)/Span;
                const Density cloud=sample(ax*W,ay*W,z*(H-1));
                if(cloud.d<.003f)continue;
                float erosion=n3({ax,ay,z*.164f},411,587)-.43f;
                float density=sat(cloud.d+.158f*erosion);
                float ds=(1-coverage)*(1-std::exp(-density*step*11.3f));
                float silver=.74f*std::exp(-cloud.sun*.92f)+.26f*std::exp(-cloud.sun*.136f);
                float bright=sat(.19f+.97f*z+.15f*silver);
                coverage+=ds; key+=ds*silver;ambient+=ds*bright;
            }
            float f=ss(.037f,.13f,d.z);
            coverage*=f; key*=f;ambient*=f;
        }
        const float angle=1.1f/(.42f+d.z);
        P t={angle*d.x,angle*d.y};
        float curls=fb(t,4,14,5);
        float fine=fb({t.x+.09f*curls,t.y+.17f*curls},7,56,6,.63f,4);
        return {coverage,key,ambient,ss(.32f,.76f,.55f*fine+.45f*curls)*ss(.01f,.25f,d.z)};
    }
    void output(const fs::path& file,int w){
        bake();
        const int h=w/4;
        std::vector<Texel> data(w*h);
        parallel(h,[&](int j){
            for(int i=0;i<w;++i) data[j*w+i]=encode(ray((float(i)+.5f)/float(w),(float(j)+.5f)/float(h),i,j));
        });
        targa(file,data,w,h);
    }
};
}
int main(int argc,char** argv){
    if(argc<2||argc>3)return 1;
    const fs::path home=argv[1];
    const std::string name=argc==3?argv[2]:"all";
    if(!fs::exists(home))fs::create_directories(home);
    if(name=="clouds"||name=="all"){Cloud bank;bank.output(home/"Cumulus.tga",4096);}
    if(name=="ground"||name=="all"){
        field(home/"Granite.tga",4096,4.7f,granite);
        field(home/"Slope.tga",2048,0,tectonic);
        field(home/"Meadow.tga",2048,4.2f,meadow);
        field(home/"Drift.tga",2048,4.f,drift);
        field(home/"Asphalt.tga",2048,3.2f,aggregate);
        field(home/"Tide.tga",2048,8.0f,ocean);
    }
    return 0;
}
