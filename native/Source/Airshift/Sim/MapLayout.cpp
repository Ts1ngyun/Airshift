// Content identity for local practice replays. Always hash ordered positions
// and topology, never pointers, struct padding, paths, pixels or display names.
#include "MapLayout.h"
#include <bit>
namespace air {
std::uint32_t TacticalLayer::composite(double north,double east,std::uint32_t base)const{
    if(!tile||!std::isfinite(north)||!std::isfinite(east))return base;
    const double rim=half-std::max(std::abs(north),std::abs(east));
    if(rim<=0.)return base;
    const int side=int(tile->width);
    const double px=clamp((.5+.5*east/half)*side-.5,0.,side-1.);
    const double py=clamp((.5-.5*north/half)*side-.5,0.,side-1.);
    const int i=std::min(side-2,int(px)),j=std::min(side-2,int(py));
    auto at=[&](int c){
        const auto* a=tile->rgba.data()+(j*side+i)*4+c;
        return mix(mix(double(a[0]),double(a[4]),px-i),mix(double(a[4*side]),double(a[4*side+4]),px-i),py-j);
    };
    // Lift the dark zones for readability under the translucent compass.
    const double amount=smooth(0.,.06*half,rim)*(at(3)/255.);
    auto blend=[&](unsigned shift,double layer)->uint32_t{
        return uint32_t(clamp(.5+mix(double((base>>shift)&255u),layer,amount),0.,255.))<<shift;
    };
    return (base&0xff000000u)|blend(0,8.+at(0)*1.03)|blend(8,18.+at(1)*1.14)|blend(16,22.+at(2)*1.12);
}
std::uint64_t mapIdentity(const MapLayout& m){
    std::uint64_t stamp=14695981039346656037ull;
    const auto add=[&](std::uint64_t v){stamp=(stamp^v)*1099511628211ull;};
    const auto value=[&](double v){add(std::bit_cast<std::uint64_t>(v==0.?0.:v));};
    const auto point=[&](Vec3 p){value(p.x);value(p.y);value(p.z);};
    add(0x41534d01u);point(m.start);value(m.playerAGL);value(m.yaw);add(m.routes.size());
    for(const auto& r:m.routes){
        add(unsigned(r.kind));value(r.kph);value(r.respawn);value(r.yaw);add(r.loop);add(r.points.size());
        for(auto p:r.points)point(p);
    }
    add(m.meshes.size());
    for(const auto& s:m.meshes){
        // Preserve the original tag for maps without physical materials.
        if(auto type=mapSurface(s);type!=MapSurface::Default){
            add(0x41534d32u);add(unsigned(type));
        }
        add(s.vertices.size());add(s.indices.size());
        for(const auto& v:s.vertices)point({v.x,v.y,v.z});
        for(auto k:s.indices)add(k);
    }
    return stamp?stamp:1u;
}
std::string mapCaption(const MapLayout& m,size_t width){
    std::string result;
    size_t left=width;
    for(size_t i=0;i<m.name.size();){
        const auto c=static_cast<unsigned char>(m.name[i]);
        const size_t count=c>=240?4:c>=224?3:c>=192?2:1;
        if(i+count>m.name.size())break;
        if(!left)return result+"…";
        if(c>31&&c!=127){result.append(m.name,i,count);--left;}
        i+=count;
    }
    return result.empty()?"个人地图":result;
}
} // namespace air
