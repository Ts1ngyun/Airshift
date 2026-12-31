// An original test range with a textured runway, crossing ramp, sheds and tower.
namespace air_maplab::ui {
Draft sampleDocument(const fs::path& src){
    auto data=importDocument(src,nullptr,{});
    auto& p=data->plan;
    p.name="霁岚机场";p.start={-780.,-18.,0.};p.altitude=330.;
    auto add=[&](Unit type,double kph,double angle,bool loop,vector<Vec3> path){
        MapRoute r;r.kind=type;r.kph=kph;r.yaw=angle*rad;r.loop=loop;r.respawn=10.;r.points=std::move(path);
        p.routes.push_back(std::move(r));
    };
    add(Unit::AA,24.,270.,false,{{64.,-96.,0.},{64.,-272.,0.},{64.,-371.,0.}});
    add(Unit::Infantry,8.,0.,true,{{-226.,63.,0.},{-66.,63.,0.},{-66.,117.,0.},{-83.,133.,0.},{-226.,133.,0.}});
    add(Unit::Runner,58.,0.,true,{{-500.,155.,0.},{500.,155.,0.},{500.,16.,0.},{-500.,16.,0.}});
    add(Unit::Tank,0.,180.,false,{{330.,-116.,0.}});
    data->ground->groundPlan(p);return data;
}
}
