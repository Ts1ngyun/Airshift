// Frost Bay directional solar occlusion, original terrain geometry in metres.
// Store a pair of 16 bit height fields over the main area and airport.
// Output contains only numeric occluder samples, without any baked colour.
#include "Terrain.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
namespace fs=std::filesystem;
namespace {
constexpr int N=4096;
struct P{double u,v,h;};
struct Atlas {
    std::vector<float> height;
    double cx,cy,span;
    Atlas(double x,double y,double size):height(N*N,-10.f),cx(x),cy(y),span(size){}
    P transform(air::Vertex v) const{
        return {((v.x-v.z*.47/.67-cx)/span+.5)*N-.5,((v.y-v.z*.58/.67-cy)/span+.5)*N-.5,v.z};
    }
    void raster(P a,P b,P c){
        double bx=b.u-a.u,by=b.v-a.v,cx1=c.u-a.u,cy1=c.v-a.v;
        double det=bx*cy1-by*cx1;
        if(std::abs(det)<1.e-7)return;
        int left=std::max(0,int(std::ceil(std::min({a.u,b.u,c.u}))));
        int right=std::min(N-1,int(std::floor(std::max({a.u,b.u,c.u}))));
        int top=std::max(0,int(std::ceil(std::min({a.v,b.v,c.v}))));
        int bot=std::min(N-1,int(std::floor(std::max({a.v,b.v,c.v}))));
        if(left>right||top>bot)return;
        const double k=1./det;
        for(int y=top;y<=bot;++y){
            for(int x=left;x<=right;++x){
                const double w1=((x-a.u)*cy1-(y-a.v)*cx1)*k;
                const double w2=((y-a.v)*bx-(x-a.u)*by)*k;
                if(w1< -1.e-10||w2< -1.e-10||w1+w2>1.+1.e-10)continue;
                float z=float(a.h+w1*(b.h-a.h)+w2*(c.h-a.h));
                auto& m=height[y*N+x];
                m=std::max(m,z);
            }
        }
    }
    uint16_t word(int k)const{
        return uint16_t(std::clamp(std::lround((height[k]+16.)*32.),0L,65535L));
    }
};
}
int main(int argc,char** argv) {
    if(argc!=3||fs::exists(argv[2]))return 1;
    air::Terrain land;
    if(!land.load(fs::path(argv[1])))return 2;
    const auto data=land.build(0);
    Atlas wide(0.,0.,7680.),inner(180.,294.,1664.);
    unsigned faces=0;
    for(const auto& mesh:data){
        if(mesh.texture=="Water")continue;
        std::vector<P> v;
        for(auto* layer:{&wide,&inner}){
            v.clear();v.reserve(mesh.vertices.size());
            for(auto& point:mesh.vertices)v.push_back(layer->transform(point));
            for(size_t i=0;i<mesh.indices.size();i+=3){
                auto a=v[mesh.indices[i]],b=v[mesh.indices[i+1]],c=v[mesh.indices[i+2]];
                layer->raster(a,b,c);
            }
        }
        faces+=unsigned(mesh.indices.size()/3);
    }
    std::ofstream out(argv[2],std::ios::binary);
    std::array<uint8_t,18> header{};
    header[2]=2;header[13]=header[15]=uint8_t(N>>8);header[16]=32;header[17]=0x28;
    out.write(reinterpret_cast<const char*>(header.data()),header.size());
    std::array<uint8_t,N*4> row{};
    unsigned occupied=0;
    for(int y=0;y<N;y++){
        for(int x=0;x<N;x++){
            int i=y*N+x;
            auto a=wide.word(i),b=inner.word(i);
            row[4*x]=uint8_t(b>>8);row[4*x+1]=uint8_t(a);row[4*x+2]=uint8_t(a>>8);row[4*x+3]=uint8_t(b);
            occupied+=a>512;
        }
        out.write(reinterpret_cast<const char*>(row.data()),row.size());
    }
    std::cout<<"Occluder triangles "<<faces<<", above water "<<occupied<<" / "<<N*N<<std::endl;
    return out&&occupied>2000000u&&occupied<13000000u?0:3;
}
