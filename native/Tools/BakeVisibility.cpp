// Offline diffuse visibility bake for Airshift. No changes to author meshes.
// clang++ -std=c++20 -O3 -ISource/Airshift/Sim Tools/BakeVisibility.cpp \
//         Source/Airshift/Sim/*.cpp -o BakeVisibility
// ./BakeVisibility Content/Flight   (little endian, as for the input mesh).
#include "FlightModels.h"
#include <array>
#include <bit>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace air;
namespace fs=std::filesystem;
namespace {
constexpr int side=768,directions=96;
struct Point {Vec3 p,n; double accumulated=0.,close=0.,weight=0.;};
struct Face {size_t a,b,c;};
void raster(const Vec3& a,const Vec3& b,const Vec3& c,std::vector<float>& depth) {
    const Vec3 u=b-a,v=c-a;
    const double det=u.x*v.y-u.y*v.x;
    if(std::abs(det)<1.e-9)return;
    const double area=1./det;
    const int left=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
    const int top=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
    const int right=std::min(side-1,int(std::floor(std::max({a.x,b.x,c.x}))));
    const int bottom=std::min(side-1,int(std::floor(std::max({a.y,b.y,c.y}))));
    for(int y=top;y<=bottom;++y)for(int x=left;x<=right;++x){
        const double p=((x-a.x)*v.y-(y-a.y)*v.x)*area;
        const double q=((y-a.y)*u.x-(x-a.x)*u.y)*area;
        if(p<0||q<0||p+q>1)continue;
        float& z=depth[y*side+x];
        z=std::max(z,float(a.z+p*u.z+q*v.z));
    }
}
void bake(const fs::path& source,const fs::path& destination) {
    Model m;
    const std::string base=source.stem().string();
    if(!m.load(source,base=="jet"))throw std::runtime_error("Cannot load "+base);
    Motion pose;pose.blend=base=="Viewer_transport"?1.:0.;
    std::vector<Point> vertices;
    std::vector<Face> faces;
    Vec3 lo{1.e6,1.e6,1.e6},hi=-lo;
    for(const auto& p:m.parts){
        const auto& g=p.geo;
        const auto frame=m.pose(p,pose);
        const auto start=vertices.size();
        for(auto& v:g.vertices){
            const Vec3 q=frame.point({v.x,v.y,v.z});
            vertices.push_back({q,frame.rot.rotate({v.nx,v.ny,v.nz}).unit()});
            lo={std::min(q.x,lo.x),std::min(q.y,lo.y),std::min(q.z,lo.z)};
            hi={std::max(q.x,hi.x),std::max(q.y,hi.y),std::max(q.z,hi.z)};
        }
        if(g.texture=="Glass"||g.name.starts_with("rotor")||g.name.starts_with("blade_"))continue;
        for(size_t i=0;i<g.indices.size();i+=3)
            faces.push_back({start+g.indices[i],start+g.indices[i+1],start+g.indices[i+2]});
    }
    const Vec3 centre=(hi+lo)*.5;
    const double span=(hi-lo).length(),unit=span/double(side-6);
    if(span<.01||span>100)throw std::runtime_error("Bad dimensions");
    std::vector<float> depth(size_t(side)*side);
    std::vector<Vec3> cloud(vertices.size());
    for(int i=0;i<directions;++i){
        // Low discrepancy sequence, deterministic over the sphere.
        const double t=2.*(i+.5)/directions-1.,a=i*2.399963229728653,r=std::sqrt(1.-t*t);
        const Vec3 z{r*std::cos(a),r*std::sin(a),t};
        const Vec3 x=cross(z,{0,0,1}).unit(),y=cross(z,x);
        std::fill(depth.begin(),depth.end(),-1.e6f);
        for(size_t k=0;k<vertices.size();++k){
            const Vec3 q=vertices[k].p-centre;
            cloud[k]={dot(q,x)/unit+side*.5,dot(q,y)/unit+side*.5,dot(q,z)};
        }
        for(auto& f:faces)raster(cloud[f.a],cloud[f.b],cloud[f.c],depth);
        for(size_t k=0;k<vertices.size();++k){
            auto& point=vertices[k];
            double w=dot(point.n,z);if(w<=.02)continue;
            const auto q=cloud[k];
            const int u=int(q.x+.5),v=int(q.y+.5);
            const double travel=depth[v*side+u]-q.z;
            const double occluded=smooth(.7,1.66,travel*std::max(.34,w)/unit);
            point.accumulated+=occluded*w;
            point.close+=occluded*w*(1.-smooth(.03,.22,travel/span));
            point.weight+=w;
        }
    }
    std::ofstream out(destination/(base+".dat"),std::ios::binary);
    auto word=[&](uint32_t v){out.write(reinterpret_cast<const char*>(&v),sizeof(v));};
    out.write("AOV1",4);word(uint32_t(m.parts.size()));
    size_t at=0;double sum=0.;
    for(auto& p:m.parts){
        const auto& g=p.geo;
        std::array<char,32> name{};
        std::memcpy(name.data(),g.name.data(),g.name.size());
        out.write(name.data(),32);word(uint32_t(g.vertices.size()));word(uint32_t(g.indices.size()));
        for(size_t j=0;j<g.vertices.size();++j){
            const auto& v=vertices[at++];
            const double ao=sat(1.-v.accumulated/std::max(.001,v.weight));
            const double cavity=sat(1.-v.close/std::max(.001,v.weight));
            out.put(char(int(255.*ao+.5)));out.put(char(int(255.*cavity+.5)));sum+=ao;
        }
    }
    out.close();if(!out)throw std::runtime_error("Write failed");
    std::cout<<base<<" vertices="<<at<<" mean open hemisphere="<<sum/double(at)<<std::endl;
}
}
int main(int argc,char** argv) try {
    static_assert(std::endian::native==std::endian::little);
    if(argc!=2)return 2;
    const fs::path root(argv[1]);
    fs::create_directories(root/"Lighting");
    for(const auto& f:fs::directory_iterator(root/"Models")) {
        const auto p=f.path();
        if(p.extension()!=".asmesh"||p.filename().string().starts_with(".")||p.filename().string().starts_with("Round_"))continue;
        bake(p,root/"Lighting");
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
