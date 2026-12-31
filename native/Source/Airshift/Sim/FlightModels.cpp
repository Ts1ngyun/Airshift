#include "FlightModels.h"
#include "AADriveFields.h"
#include <fstream>
#include <cstring>
#include <array>
#include <bit>
#include <stdexcept>
namespace air {
namespace {
static_assert(std::endian::native==std::endian::little);
struct Reader {
    std::ifstream f;
    explicit Reader(const std::filesystem::path& path):f(path,std::ios::binary){
        f.exceptions(std::ios::badbit|std::ios::failbit);
    }
    void bytes(void* storage,size_t size) {
        f.read(static_cast<char*>(storage),static_cast<std::streamsize>(size));
    }
    template<class T> T read(){T v{};bytes(&v,sizeof v);return v;}
    bool is(const char* magic){char b[4];bytes(b,4);return !std::memcmp(b,magic,4);}
    std::string name(){
        std::array<char,32> word{};bytes(word.data(),32);
        if(word.back())throw std::invalid_argument("part id");
        std::string value(word.data());
        if(value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)
            throw std::invalid_argument("material or part name");
        return value;
    }
    uint32_t count(uint32_t maximum){auto n=read<uint32_t>();if(n>maximum)throw std::invalid_argument("count");return n;}
    double number(){float n=read<float>();if(!std::isfinite(n))throw std::invalid_argument("float");return n;}
    Vec3 vec(){return {number(),number(),number()};}
    bool done(){return f.peek()==std::char_traits<char>::eof();}
};
Transform hinge(Vec3 p, Vec3 axis, double theta){
    const Quat q=Quat::axis(axis,theta);
    return {p-q.rotate(p),q};
}
#include "AAWheels.inl"
#include "LauncherTeam.inl"
// Double-sided range plates, adapted from Project/src/targets.js. The foot
// launchers use marked training props instead of an unprovided soldier mesh.
Model practice(Unit kind){
    Model m;
    auto& g=m.parts.emplace_back().geo;
    g.name="RangeProp";g.texture="Scenery";
    auto tri=[&](Vec3 a,Vec3 b,Vec3 c,uint32_t color){
        const auto n=cross(b-a,c-a).unit();
        for(auto v:{a,b,c}){
            g.indices.push_back(uint32_t(g.vertices.size()));
            g.vertices.push_back({float(v.x),float(v.y),float(v.z),float(n.x),float(n.y),float(n.z),0,0,color});
        }
    };
    auto rod=[&](Vec3 a,Vec3 b,double radius,uint32_t color){
        auto dir=(b-a).unit();
        auto u=cross(dir,std::abs(dir.z)>.95?Vec3{1,0,0}:Vec3{0,0,1}).unit()*radius;
        auto v=cross(dir,u);
        Vec3 last=u;
        for(int k=1;k<=24;++k){
            Vec3 d=u*std::cos(2*pi*k/24.)+v*std::sin(2*pi*k/24.);
            tri(a,a+d,a+last,color);tri(b,b+last,b+d,color);
            tri(a+last,a+d,b+d,color);tri(a+last,b+d,b+last,color);
            last=d;
        }
    };
    constexpr uint32_t yellow=0xff29dcff,rubber=0xff221c16,trim=0xff585c54,white=0xffe0ede8;
    if(kind==Unit::Dummy){
        constexpr double profile[][2]={{-1.18,.93},{-.62,1.21},{.67,1.42},{1.16,.96},{1.21,.48},{2.08,.48},{2.29,.31}};
        const auto tilt=Quat::euler(0,.51,0);
        auto p=[&](int k,int y,int side,bool inset){
            return tilt.rotate({side*(inset?.20:.18),y*(profile[k][1]-(inset?.095:0.)),profile[k][0]*(inset?.94:1.)});
        };
        for(int d:{-1,1}){
            for(bool inside:{false,true})for(int i=1;i<7;++i){
                auto a=p(i-1,-1,d,inside),b=p(i-1,1,d,inside),c=p(i,1,d,inside),e=p(i,-1,d,inside);
                tri(a,b,c,inside?yellow:rubber);tri(a,c,e,inside?yellow:rubber);
                if(!inside){
                    auto q=p(i-1,d,1,false),r=p(i-1,d,-1,false),s=p(i,d,-1,false),t=p(i,d,1,false);
                    tri(q,r,s,rubber);tri(q,s,t,rubber);
                }
            }
            auto disc=[&](double radius,double z,uint32_t rgb){
                rod(tilt.rotate({(z-.041)*d,0,.03}),tilt.rotate({z*d,0,.03}),radius,rgb);
            };
            disc(.85,.23,rubber);disc(.69,.26,white);disc(.5,.29,rubber);disc(.29,.32,yellow);
        }
        rod({0,0,-2.17},{.5,0,-.85},.24,trim);
        rod({0,0,-2.45},{0,0,-2.13},1.79,rubber);
        rod({0,0,-2.14},{0,0,-2.04},1.63,yellow);
        rod({0,0,-2.05},{0,0,-1.98},1.26,trim);
    }else{
        const bool laser=kind==Unit::Laser;
        const double foot=laser?-1.55:-4.;
        for(int i=0;i<3;++i)rod({.66*std::cos(i*2*pi/3),.66*std::sin(i*2*pi/3),foot},{0,0,-.26},.057,trim);
        rod({0,0,-.55},{0,0,.01},.16,rubber);
        rod({-.56,0,-.07},{.46,0,.08},.19,trim);
        rod({.45,0,.078},{.53,0,.09},.16,laser?yellow:rubber);
        rod({-.42,0,-.04},{-.3,0,-.02},.196,yellow);
    }
    return m;
}
}
const Part* Model::find(std::string_view name) const {
    for(auto& p:parts)if(p.geo.name==name)return &p;
    return nullptr;
}
bool Model::load(const std::filesystem::path& file,bool animated) {
    try {
        Reader m(file);
        if(!m.is("ASM1"))return false;
        std::vector<Part> fresh(m.count(1024));
        if(fresh.empty())return false;
        size_t bytes=0;
        for(auto& p:fresh){
            Surface& g=p.geo;
            g.name=m.name();g.texture=m.name();
            const size_t n=m.count(1000000),k=m.count(6000000);
            bytes+=n*sizeof(Vertex)+k*sizeof(uint32_t);
            if(!n||!k||k%3||bytes>160*1024*1024)return false;
            p.pivot=m.vec();p.axis=m.vec();p.start=m.number();p.end=m.number();
            g.vertices.resize(n); g.indices.resize(k);
            std::vector<std::array<float,8>> source(n);
            m.bytes(source.data(),n*32);
            for(size_t v=0;v<n;v++){
                for(float x:source[v])if(!std::isfinite(x))return false;
                std::memcpy(&g.vertices[v].x,source[v].data(),32);
            }
            m.bytes(g.indices.data(),k*4);
            for(auto index:g.indices)if(index>=n)return false;
        }
        if(!m.done())return false;
        if(animated){
            auto sidecar=file;sidecar.replace_extension(".aspose");Reader r(sidecar);
            if(!r.is("ASP1"))return false;
            const auto np=r.count(uint32_t(fresh.size()));
            if(r.count(61)!=61)return false;
            auto part=[&]()->Part&{
                auto id=r.name();
                for(auto& p:fresh)if(p.geo.name==id&&p.keys.empty()&&p.flex.empty())return p;
                throw std::invalid_argument("unmatched animation");
            };
            for(unsigned i=0;i<np;++i){
                Part& p=part();p.keys.resize(61);
                for(auto& pose:p.keys){
                    const Vec3 xyz=r.vec();Quat q{r.number(),xyz.x,xyz.y,xyz.z};
                    if(std::abs(q.length2()-1.)>.01)return false;
                    pose={r.vec(),q.unit()};
                }
            }
            if(!r.done()){
                if(!r.is("FLX1"))return false;
                const unsigned nf=r.count(64);
                for(unsigned i=0;i<nf;++i){
                    Part& p=part();const size_t n=r.count(30000);
                    if(n!=p.geo.vertices.size())return false;
                    p.flex.resize(61*n);r.bytes(p.flex.data(),p.flex.size()*sizeof(Part::Flex));
                    for(auto& v:p.flex)if(!std::isfinite(v.x+v.y+v.z+v.nx+v.ny+v.nz))return false;
                }
                if(!r.done())return false;
            }
        }
        parts.swap(fresh);return true;
    }catch(const std::exception&){return false;}
}
void Part::deform(std::vector<Vertex>& out,double blend) const {
    out=geo.vertices;
    if(flex.empty())return;
    const double time=sat(blend)*60.;
    const size_t i=std::min<size_t>(59,size_t(time)),n=out.size();
    const double t=time-double(i);
    for(size_t k=0;k<n;++k){
        auto& v=out[k];auto& a=flex[i*n+k];auto& b=flex[(i+1)*n+k];
        v.x=float(mix(a.x,b.x,t));v.y=float(mix(a.y,b.y,t));v.z=float(mix(a.z,b.z,t));
        const auto normal=Vec3{mix(a.nx,b.nx,t),mix(a.ny,b.ny,t),mix(a.nz,b.nz,t)}.unit();
        v.nx=float(normal.x);v.ny=float(normal.y);v.nz=float(normal.z);
    }
}
Transform Part::local(const Motion& h) const {
    const auto& id=geo.name;
    if(id.starts_with("aa_tyre_"))return aa_wheels::local(*this,h);
    if(id=="shoulder")return hinge({0,0,0},{0,-1,0},h.pitch);
    // airframes.js:344-349. Each hub's authored axis already carries the side sign.
    if(id.starts_with("blade_")&&h.bladePhase>=0)return hinge(pivot,axis,h.bladePhase);
    if(id.starts_with("rotor")||id.starts_with("tail")||id.starts_with("blade_"))
        return hinge(pivot,axis,end*h.seconds);
    if(keys.empty() && start==0 && end==0)return {};
    const bool wheel=id.starts_with("wheel_");
    double t=sat(wheel?h.gear:h.blend);
    if(id.starts_with("pitch_")) t=sat(.5+.5*(h.pitch+(id.ends_with("_L")?-.3:.3)*h.roll));
    if(id.starts_with("roll_")) t=sat(.5+.5*h.roll);
    if(id.starts_with("yaw_")) t=sat(.5+.5*h.yaw);
    if(keys.empty())return hinge(pivot,axis,mix(start,end,t));
    const double key=t*60;
    const size_t i=std::min<size_t>(59,size_t(key));
    const double progress=key-double(i);
    const Transform bracket{mix(keys[i].pos,keys[i+1].pos,progress),slerp(keys[i].rot,keys[i+1].rot,progress)};
    if(wheel)return bracket*hinge(pivot,axis,h.rollMetres/(id=="wheel_nose"?.2864:.374));
    return bracket;
}
Transform Model::pose(const Part& p,const Motion& h) const {
    if(p.geo.name.starts_with("blade_")){
        const Part* parent=find(p.geo.name.ends_with("_L")?"pod_L":"pod_R");
        if(parent)return parent->local(h)*p.local(h);
    }
    return p.local(h);
}
namespace {
// Normalized visual shells on the common range airframe. Nose and exhaust
// stay at 0 and -1. These contours are original training identifiers, never
// inputs to the trajectory, sweep radius or thermal signature.
Model trainingRound(const Model& source,Weapon kind) {
    Model m=source;
    auto& g=m.parts.emplace_back().geo;
    g.name="trim";g.texture="Metal";
    const auto silver=0xffc1bfbaU,graphite=0xff424341U,ochre=0xff2f8fbeU;
    const auto cloud=0xffd5d6d3U,oxide=0xff354781U,slate=0xff9a938cU;
    const bool rack=kind==Weapon::AAPair,armor=kind==Weapon::Ground;
    const bool radar=kind==Weapon::AARadar||kind==Weapon::JetRadar;
    const bool large=kind==Weapon::AARadar||armor;
    const double width=armor?.0365:large?.031:rack?.023:.025;
    const auto skin=armor?0xff686e60U:kind==Weapon::JetRadar?cloud:large?slate:rack?0xffacb7beU:silver;
    auto face=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 d,uint32_t tint) {
        const auto idx=static_cast<uint32_t>(g.vertices.size());
        const auto n=cross(b-a,d-a).unit();
        for(const auto v:{a,b,c,d})g.vertices.push_back({float(v.x),float(v.y),float(v.z),float(n.x),float(n.y),float(n.z),0,0,tint});
        g.indices.insert(g.indices.end(),{idx,idx+1,idx+2,idx,idx+2,idx+3});
    };
    constexpr int sides=16;
    auto ring=[&](double nose,double end,double r0,double r1,uint32_t tint) {
        const auto point=[](double k,double x,double r){return Vec3{-x,r*std::cos(k),r*std::sin(k)};};
        for(int i=0;i<sides;++i) {
            const double a=2.*pi*i/sides,b=2.*pi*(i+1)/sides;
            const auto first=uint32_t(g.vertices.size());
            face(point(a,nose,r0),point(a,end,r1),point(b,end,r1),point(b,nose,r0),tint);
            for(uint32_t idx=0;idx<4;++idx) {
                const auto q=idx<2?a:b;
                const auto n=Vec3{r1-r0,(end-nose)*std::cos(q),(end-nose)*std::sin(q)}.unit();
                auto& v=g.vertices[first+idx];v.nx=float(n.x);v.ny=float(n.y);v.nz=float(n.z);
            }
        }
    };
    ring(.016,.061,.0201,width*.91,radar?graphite:slate);
    ring(.061,.121,width*.91,width,radar?slate:skin);
    ring(.121,.135,width,width,radar?ochre:graphite);
    ring(.135,.293,width,width,skin);
    ring(.293,.303,width,width,graphite);
    ring(.303,.691,width,width,skin);
    ring(.691,.722,width,width,armor?ochre:oxide);
    ring(.722,.879,width,width,skin);
    ring(.879,.96,width,width*.88,graphite);
    ring(.96,.998,width*.88,.0194,slate);
    // Swept quadrilaterals with a narrow leading edge. The different
    // silhouettes remain recognisable even in monochrome and against cloud.
    auto fins=[&](double start,double end,double go,double stop,double tip,double clock,uint32_t color){
        for(int k=0;k<4;++k){
            const double a=clock+k*pi*.5;
            const Vec3 u{0.,std::cos(a),std::sin(a)},w{0.,-std::sin(a),std::cos(a)};
            const Vec3 edge=w*.0018;
            const Vec3 root=Vec3{-start,0.,0.}+u*(width*.77),base=Vec3{-end,0.,0.}+u*(width*.77);
            const Vec3 high=Vec3{-go,0.,0.}+u*tip,low=Vec3{-stop,0.,0.}+u*tip;
            face(root+edge,base+edge,low+edge,high+edge,color);
            face(base-edge,root-edge,high-edge,low-edge,color);
            face(root-edge,root+edge,high+edge,high-edge,slate);
            face(high-edge,high+edge,low+edge,low-edge,graphite);
            face(low-edge,low+edge,base+edge,base-edge,graphite);
        }
    };
    if(kind==Weapon::JetRadar){
        fins(.435,.63,.592,.654,.087,.25*pi,slate);
        fins(.797,.984,.916,.99,.108,.25*pi,graphite);
    }else if(kind==Weapon::AARadar){
        fins(.23,.65,.538,.643,.119,0.,slate);
        fins(.818,.994,.895,.985,.104,0.,silver);
    }else if(rack){
        fins(.292,.686,.605,.69,.076,.25*pi,skin);
        fins(.842,.972,.917,.984,.081,0.,graphite);
    }else if(armor){
        fins(.265,.718,.372,.706,.106,.25*pi,skin);
        fins(.801,.994,.85,.98,.12,.25*pi,slate);
    }else{
        fins(.132,.244,.193,.265,.086,0.,graphite);
        fins(.748,.968,.878,.973,.125,0.,skin);
    }
    return m;
}
}
bool FlightModels::load(const std::filesystem::path& dir,std::string& error){
    decltype(models) tmp;
    for(const std::string id:{"jet","cabin","Viewer_scout","Viewer_heavy","Viewer_transport",
             "Cabin_scout","Cabin_heavy","Cabin_transport","Viewer_standard","Viewer_runner",
             "Viewer_hauler","Viewer_aa","Viewer_tank","Viewer_lightTank","Round_stinger",
             "Round_at4","Round_howitzer","Round_javelin","Round_wire","Round_rocket","Round_shell"}){
        auto path=dir/"Models"/(id+".asmesh");
        if(!tmp[id].load(path,id=="jet")){error="Missing or damaged flight mesh: "+id; return false;}
        const auto visibility=dir/"Lighting"/(id+".dat");
        if(std::filesystem::is_regular_file(visibility))try {
            auto& parts=tmp[id].parts;
            Reader r(visibility);
            if(!r.is("AOV1")||r.count(10000)!=parts.size())throw std::invalid_argument("model");
            for(auto& p:parts) {
                if(r.name()!=p.geo.name||r.count(1000000)!=p.geo.vertices.size()||
                   r.count(6000000)!=p.geo.indices.size())throw std::invalid_argument("part");
                std::vector<uint8_t> data(p.geo.vertices.size()*2);
                r.bytes(data.data(),data.size());
                size_t k=0;
                for(auto& v:p.geo.vertices){
                    v.color=0xffff0000u|uint32_t(data[k])|(uint32_t(data[k+1])<<8);k+=2;
                }
            }
            if(!r.done())throw std::invalid_argument("tail");
        } catch(const std::exception&) {
            error="Mismatched visibility bake: "+id;return false;
        }
    }
    // The stock MH-33D includes a small clock and its bracket on the
    // right post. They are two disconnected islands in the cockpit mesh.
    // Strip only those faces after validating the original AO/mesh pair.
    // The complete three-vertex test leaves the post and glass untouched.
    for(auto& part:tmp.at("Cabin_scout").parts){
        auto& mesh=part.geo;
        if(mesh.name!="cockpit"||mesh.vertices.size()!=13274||mesh.indices.size()!=39360)continue;
        const auto clock=[&](uint32_t i){
            const auto& v=mesh.vertices[i];
            return v.x>=.4288f&&v.x<=.4940f&&v.y>=.3092f&&v.y<=.4091f&&v.z>=-.0909f&&v.z<=.0666f;
        };
        std::vector<uint32_t> keep;
        keep.reserve(mesh.indices.size());
        for(size_t i=0;i<mesh.indices.size();i+=3){
            auto tri=mesh.indices.begin()+i;
            if(!std::all_of(tri,tri+3,clock))keep.insert(keep.end(),tri,tri+3);
        }
        if(keep.size()+3*489==mesh.indices.size())mesh.indices.swap(keep);
    }
    // Extremal vertices of each body, once at load. Both hosts project
    // these same points onto the road without reading a GPU depth buffer.
    for(const char* id:{"Viewer_standard","Viewer_runner","Viewer_hauler","Viewer_aa","Viewer_tank","Viewer_lightTank"}){
        Model& model=tmp[id];
        constexpr int rays=16;
        std::array<Vec3,rays*3> dirs{},support{};
        std::array<double,rays*3> limit{};
        limit.fill(-1.e8);
        for(int a=0;a<rays;++a){
            const auto angle=2.*pi*a/rays;
            for(int layer=0;layer<3;++layer)
                dirs[a*3+layer]={std::cos(angle),std::sin(angle),1.24*(layer-1)};
        }
        for(const auto& part:model.parts){
            if(!part.geo.name.starts_with("body_")||part.geo.texture=="Glass")continue;
            for(const auto& v:part.geo.vertices){
                const Vec3 p{v.x,v.y,v.z};
                for(size_t k=0;k<dirs.size();++k) {
                    const double d=dot(p,dirs[k]);
                    if(d>limit[k]){limit[k]=d;support[k]=p;}
                }
            }
        }
        for(auto p:support)if(std::none_of(model.silhouette.begin(),model.silhouette.end(),
            [p](Vec3 q){return (p-q).length2()<.0064;}))model.silhouette.push_back(p);
    }
    tmp["Board"]=practice(Unit::Dummy);
    tmp["Designator"]=practice(Unit::Laser);
    tmp["Foot"]=practice(Unit::Infantry);
    tmp["Operator"]=rangeOperator();
    decltype(dressed) variants;
    for(const Weapon kind:{Weapon::JetRadar,Weapon::AARadar,Weapon::AAPair,Weapon::Ground,Weapon::JetAir})
        variants.emplace(kind,trainingRound(tmp.at("Round_stinger"),kind));
    aaDriver=aa_wheels::split(tmp.at("Viewer_aa"));
    dressed.swap(variants);
    models.swap(tmp);return true;
}
const Model* FlightModels::get(std::string_view id) const{
    auto a=models.find(id);return a==models.end()?nullptr:&a->second;
}
const Model* FlightModels::airframe(Unit type,bool inside) const{
    switch(type){
        case Unit::Jet:return get(inside?"cabin":"jet");
        case Unit::Scout:return get(inside?"Cabin_scout":"Viewer_scout");
        case Unit::Heavy:return get(inside?"Cabin_heavy":"Viewer_heavy");
        case Unit::Transport:return get(inside?"Cabin_transport":"Viewer_transport");
        case Unit::AA:return aaDriver.parts.empty()?get("Viewer_aa"):&aaDriver;
        case Unit::Tank:case Unit::Armor:return get("Viewer_tank");
        case Unit::LightTank:return get("Viewer_lightTank");
        case Unit::Runner:return get("Viewer_runner");
        case Unit::Hauler:return get("Viewer_hauler");
        case Unit::Light:return get("Viewer_standard");
        case Unit::Dummy:return get("Board");
        case Unit::Laser:return get("Designator");
        case Unit::Infantry:return get("Foot");
        default:return nullptr;
    }
}
const Model* FlightModels::munition(Weapon w) const{
    if(auto it=dressed.find(w==Weapon::AirMissile?Weapon::JetAir:w);it!=dressed.end())return &it->second;
    switch(w){
        case Weapon::AT4:case Weapon::LaserAT4:return get("Round_at4");
        case Weapon::Javelin:return get("Round_javelin");
        case Weapon::Wire:case Weapon::FootWire:return get("Round_wire");
        case Weapon::Rocket70:case Weapon::Vehicle:case Weapon::Infantry:return get("Round_rocket");
        case Weapon::Hauler:return get("Round_howitzer");
        case Weapon::Tank:case Weapon::LightTank:return get("Round_shell");
        default:return trailFor(w)==Trail::Tracer?nullptr:get("Round_stinger");
    }
}
} // namespace air
