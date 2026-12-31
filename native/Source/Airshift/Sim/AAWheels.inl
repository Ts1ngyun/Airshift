// The supplied LAV-AA mesh has one painted part for all eight tyres and rims.
// Welding equal positions for inspection gives 16 disconnected shells. The
// two shells of each wheel lie entirely in one half-track / axle cell, so the
// render copy can split by cell without welding UV seams or changing normals.
namespace aa_wheels {
constexpr double axleX[]={3.12696,1.18226,-1.41139,-3.19203};
constexpr double axleY[]={-1.89157,1.87490};
constexpr double deck=-4.,radius=.8868; // nominal circle through the outer tread
constexpr double angle[]={driveFields::front,driveFields::middle,0.,0.};

Model split(const Model& source){
    const auto* set=source.find("body_6");
    if(!set||set->geo.texture!="Fleet_39")return {};
    const auto& g=set->geo;
    if(g.vertices.size()!=1571||g.indices.size()!=5130)return {};
    std::array<Part,8> wheels;
    for(size_t i=0;i<wheels.size();++i){
        auto& p=wheels[i];const size_t axle=i/2;
        p.geo.name="aa_tyre_"+std::to_string(axle+1)+(i%2?"_R":"_L");
        p.geo.texture=g.texture;
        p.pivot={axleX[axle],axleY[i%2],deck+radius};
        p.axis={0.,1.,0.};p.end=angle[axle]*rad;
    }
    struct Ref {size_t wheel;uint32_t index;};
    std::vector<Ref> map;map.reserve(g.vertices.size());
    for(const auto& v:g.vertices){
        size_t axle=0;
        for(size_t k=1;k<4;++k)
            if(std::abs(v.x-axleX[k])<std::abs(v.x-axleX[axle]))axle=k;
        const size_t i=axle*2+(v.y>0.);
        auto& p=wheels[i];
        if(std::abs(v.y-p.pivot.y)>.33||
           std::hypot(v.x-p.pivot.x,v.z-p.pivot.z)>radius+.002)return {};
        map.push_back({i,uint32_t(p.geo.vertices.size())});
        p.geo.vertices.push_back(v); // includes the original two visibility channels
    }
    for(size_t k=0;k<g.indices.size();k+=3){
        const auto a=map[g.indices[k]],b=map[g.indices[k+1]],c=map[g.indices[k+2]];
        if(a.wheel!=b.wheel||a.wheel!=c.wheel)return {};
        auto& tris=wheels[a.wheel].geo.indices;
        tris.push_back(a.index);tris.push_back(b.index);tris.push_back(c.index);
    }
    Model driver;driver.silhouette=source.silhouette;
    driver.parts.reserve(source.parts.size()+7);
    for(const auto& p:source.parts)if(&p!=set)driver.parts.push_back(p);
    for(auto& p:wheels){
        if(p.geo.indices.empty())return {};
        driver.parts.push_back(std::move(p));
    }
    return driver;
}

Transform local(const Part& wheel,const Motion& h){
    const double spin=std::remainder(h.rollMetres,2.*pi*radius)/radius;
    const auto roll=Quat::axis(wheel.axis,spin);
    const auto yaw=Quat::axis({0,0,1},wheel.end*clamp(h.roll,-1.,1.));
    const auto q=yaw*roll;
    // A coarse, faceted tyre can clear the contact plane by up to 38 mm.
    // Settle each rigid assembly on the chassis support plane. Steering about
    // local Z leaves that support height unchanged. No time-based bob.
    const auto up=roll.conj().up();
    double bottom=0.;
    for(const auto& v:wheel.geo.vertices)
        bottom=std::min(bottom,dot(Vec3{v.x,v.y,v.z}-wheel.pivot,up));
    Vec3 translation=wheel.pivot-q.rotate(wheel.pivot);
    translation.z+=deck-wheel.pivot.z-bottom;
    return {translation,q};
}
} // namespace aa_wheels
