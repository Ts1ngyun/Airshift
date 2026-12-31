// Match HLOD triangles to both source geometry tiers. Read-only analysis.
#define AIRSHIFT_ZONE_ONLY
#include "Occlusion.cpp"
bool covers(const Zone& z,V a,V e,V f){
    V normal=norm(cross(e,f));
    if(dot(normal,normal)<.5f)return false;
    const auto longest=sqrtf(max({dot(e,e),dot(f,f),dot(e-f,e-f)}));
    const auto test=[&](float u,float v){
        V c=a+e*u+f*v;
        if(c.z<79.f || c.z>225.f || abs(c.x)>685.f || abs(c.y)>685.f)return false;
        const float safe=abs(normal.z)>.83f&&c.z<105.f?.43f:.96f;
        const float dist=min(safe,.26f+.17f*longest);
        const auto hit=z.ray(c+normal*(dist+.024f),normal*(-1.f));
        const float t=(1.f-hit)/(1.f/4.6f+.51f*hit);
        return t<dist*2.f+.024f;
    };
    if(!test(1.f/3.f,1.f/3.f))return false;
    if(longest<.45f)return true;
    int ok=int(test(.12f,.12f))+int(test(.76f,.12f))+int(test(.12f,.76f));
    if(ok<(longest<3.f?2:3))return false;
    if(longest>6.f && !(test(.04f,.48f)&&test(.48f,.04f)&&test(.48f,.48f)))return false;
    return true;
}
int main(int argc,char** argv){
    if(argc!=5)return 2;
    ifstream in(argv[1],ios::binary),bands(argv[2],ios::binary),data(argv[3],ios::binary|ios::ate);
    ofstream out(argv[4],ios::binary);
    in.exceptions(ios::failbit|ios::badbit);out.exceptions(ios::failbit|ios::badbit);
    data.exceptions(ios::failbit|ios::badbit);bands.exceptions(ios::failbit|ios::badbit);
    auto n=size_t(data.tellg())/sizeof(Face);data.seekg(0);vector<Face> tris(n);
    data.read((char*)tris.data(),n*sizeof(Face));
    vector<uint8_t> valid(n,0);in.seekg(72);uint32_t blocks;in.read((char*)&blocks,4);
    if(blocks>1024)return 3;
    for(uint32_t block=0;block<blocks;block++){
        uint8_t band;bands.read((char*)&band,1);
        float s[4];in.read((char*)s,sizeof s);
        for(unsigned l=0;l<2;l++){
            uint32_t nv,ni;in.read((char*)&nv,4);in.read((char*)&ni,4);
            if(!nv||nv>5000000||!ni||ni>15000000||ni%3)return 4;
            // Do not make coverage depend on distance-culled props.
            if(band==3){in.seekg(size_t(nv)*36+size_t(ni)*4,ios::cur);continue;}
            vector<Vertex> v(nv);in.read((char*)v.data(),nv*sizeof(Vertex));
            vector<uint32_t> idx(ni);in.read((char*)idx.data(),ni*4);
            Zone z;z.faces.reserve(ni/3);
            for(size_t i=0;i<ni;i+=3){
                V a=v.at(idx[i]).p;
                z.faces.push_back({a,v.at(idx[i+1]).p-a,v.at(idx[i+2]).p-a});
            }
            z.make(0,int(z.faces.size()));
            const auto& b=z.nodes[0];
            for(size_t i=0;i<n;i++){
                if(valid[i]&(1<<l))continue;
                auto& q=tris[i];
                V c=(q.a+q.e+q.f)*(1.f/3.f);
                if(c.x<b.lo.x-1||c.x>b.hi.x+1||c.y<b.lo.y-1||c.y>b.hi.y+1||c.z<b.lo.z-1||c.z>b.hi.z+1)continue;
                if(covers(z,q.a,q.e-q.a,q.f-q.a))valid[i]|=(1<<l);
            }
        }
    }
    out.write((char*)valid.data(),n);
    cout<<"Verified coverage at both tiers: "<<count(valid.begin(),valid.end(),3)<<" of "<<n<<" HLOD faces."<<endl;
}
