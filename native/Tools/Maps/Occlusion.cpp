// Offline ambient visibility pass for Airshift static mesh cells.
// Usage: Occlusion input.hdmesh output.hdmesh [workers]. Never run in the player.
#include <iostream>
#include <fstream>
#include <algorithm>
#include <array>
#include <vector>
#include <cstdint>
#include <atomic>
#include <cmath>
#include <thread>
#include <stdexcept>
#include <string>
using namespace std;
struct V{
    float x,y,z;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(float t)const{return {x*t,y*t,z*t};}
    float operator[](int i)const{return i==0?x:i==1?y:z;}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V norm(V a){return a*(1.f/sqrtf(max(1.e-18f,dot(a,a))));}
struct Vertex{V p,n;float uv[2];unsigned char col[4];};
static_assert(sizeof(Vertex)==36);
struct Face{V a,e,f;};
struct Box{
    V lo{1e7f,1e7f,1e7f},hi{-1e7f,-1e7f,-1e7f};
    int l=0,r=0,start=0,end=0;
    void include(V v){
        lo={min(lo.x,v.x),min(lo.y,v.y),min(lo.z,v.z)};
        hi={max(hi.x,v.x),max(hi.y,v.y),max(hi.z,v.z)};
    }
    bool hit(V o,V inv,float d)const{
        float a=.012f,b=d;
        for(int i=0;i<3;++i){
            float near=(lo[i]-o[i])*inv[i],far=(hi[i]-o[i])*inv[i];
            a=max(a,min(near,far));b=min(b,max(near,far));
        }
        return b>=a;
    }
};
struct Zone{
    vector<Face> faces;vector<Box> nodes;
    int make(int start,int end){
        int idx=(int)nodes.size();nodes.emplace_back();
        Box b;b.start=start;b.end=end;
        for(int i=start;i<end;++i){
            const auto& f=faces[i];b.include(f.a);b.include(f.a+f.e);b.include(f.a+f.f);
        }
        if(end-start>8){
            V dims=b.hi-b.lo;
            int axis=dims.z>max(dims.x,dims.y)?2:int(dims.y>dims.x);
            int mid=(start+end)/2;
            const auto where=[&](const Face& f){return 3.f*f.a[axis]+f.f[axis]+f.e[axis];};
            nth_element(faces.begin()+start,faces.begin()+mid,faces.begin()+end,
                        [&](const Face& a,const Face& b){return where(a)<where(b);});
            b.l=make(start,mid);b.r=make(mid,end);
        }
        nodes[idx]=b;return idx;
    }
    float ray(V o,V d)const{
        constexpr float limit=4.6f;
        float best=limit;
        auto inv=[](float x){return abs(x)>1e-8f?1.f/x:copysignf(1e8f,x);};
        V r{inv(d.x),inv(d.y),inv(d.z)};
        int pending[48]={0};int n=1;
        while(n){
            const auto& b=nodes[pending[--n]];
            if(!b.hit(o,r,best))continue;
            if(b.l){pending[n++]=b.l;pending[n++]=b.r;continue;}
            for(int j=b.start;j<b.end;++j){
                const auto& f=faces[j];V p=cross(d,f.f);
                float den=dot(f.e,p);if(abs(den)<1e-10f)continue;
                const float id=1.f/den;V t=o-f.a;float u=dot(t,p)*id;
                if(u<0.f||u>1.f)continue;
                V q=cross(t,f.e);float v=dot(q,d)*id;
                if(v<0.f||u+v>1.f)continue;
                float x=dot(f.f,q)*id;
                if(x>.012f&&x<best){best=x;if(best<.036f)return .982f;}
            }
        }
        return (1.f-best/limit)/(1.f+.51f*best);
    }
    void bake(vector<Vertex>& verts,int workers){
        constexpr int samples=24;
        V hemi[samples];
        for(int j=0;j<samples;j++){
            const auto phi=2.39996323f*j;
            const auto r=sqrtf((j+.5f)/samples);
            hemi[j]={r*cosf(phi),r*sinf(phi),sqrtf(1-r*r)};
        }
        vector<thread> threads;atomic<size_t> station=0;
        for(int j=0;j<workers;j++)threads.emplace_back([&]{
            for(;;){
                const auto start=station.fetch_add(128);if(start>=verts.size())break;
                for(auto i=start;i<min(start+128,verts.size());++i){
                    auto& v=verts[i];
                    V n=norm(v.n),a=norm(cross(n,abs(n.z)>.93f?V{1,0,0}:V{0,0,1})),b=cross(n,a);
                    auto startPoint=v.p+n*.023f;
                    float occlusion=0.f;
                    for(auto delta:hemi)occlusion+=ray(startPoint,n*delta.z+a*delta.x+b*delta.y);
                    const float light=1.f-(v.col[3]==7?.13f:.43f)*(occlusion/samples);
                    for(int c=0;c<3;c++)v.col[c]=uint8_t(v.col[c]*light+.5f);
                }
            }
        });
        for(auto& t:threads)t.join();
    }
};
#ifndef AIRSHIFT_ZONE_ONLY
int main(int argc,char** argv){
    if(argc<3||string(argv[1])==argv[2])return 2;
    ifstream src(argv[1],ios::binary);src.exceptions(ios::failbit|ios::badbit);
    ofstream dst(argv[2],ios::binary);dst.exceptions(ios::failbit|ios::badbit);
    auto read=[&](void* ptr,size_t len){src.read((char*)ptr,len);};
    auto write=[&](const void* ptr,size_t len){dst.write((const char*)ptr,len);};
    auto copy=[&](size_t len){vector<char> p(len);read(p.data(),len);write(p.data(),len);};
    auto value=[&](){uint32_t n;read(&n,4);write(&n,4);return n;};
    char sig[8];read(sig,8);if(string(sig,8)!="ASMMESH1")return 3;
    write(sig,8);copy(64);uint32_t count=value();if(count>1024)return 3;
    size_t n=0;
    for(uint32_t cell=0;cell<count;cell++){
        copy(16);
        for(int t=0;t<2;t++){
            auto nv=value(),ni=value();
            if(!nv||nv>5000000||!ni||ni>15000000||ni%3)return 4;
            vector<Vertex> verts(nv);read(verts.data(),nv*sizeof(Vertex));
            vector<uint32_t> faces(ni);read(faces.data(),ni*4);
            Zone z;z.faces.reserve(ni/3);
            for(uint32_t k=0;k<ni;k+=3){
                V a=verts.at(faces[k]).p;
                z.faces.push_back({a,verts.at(faces[k+1]).p-a,verts.at(faces[k+2]).p-a});
            }
            z.make(0,z.faces.size());z.bake(verts,argc>3?clamp(atoi(argv[3]),1,12):6);
            write(verts.data(),nv*sizeof(Vertex));write(faces.data(),ni*4);
            n+=nv;
        }
        cout<<"cell "<<cell+1<<"/"<<count<<", "<<n<<" vertices, "<<24*n<<" ambient rays"<<endl;
    }
    return src.peek()==char_traits<char>::eof()?0:5;
}

#endif
