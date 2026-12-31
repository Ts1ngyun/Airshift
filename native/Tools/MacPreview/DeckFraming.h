// The hangar UI reserves an aperture between its controls in CSS pixels.
// Project support points of the deployed model into it. No non-uniform
// scaling of the mesh or of the Metal frame. Never used by the cockpit.
#pragma once
struct DeckFraming {
    bool shown=false,inspect=false;
    double left=.20,right=.76,top=.20,bottom=.75,scale=1.;
    std::array<std::vector<Vec3>,5> support;
    static void cache(const Model& model,const Motion& motion,std::vector<Vec3>& out){
        std::vector<Vec3> dir;
        for(int z=-1;z<=1;++z)for(int n=0;n<20;++n)
            dir.push_back({std::cos(n*air::pi/10),std::sin(n*air::pi/10),double(z)});
        dir.push_back({0,0,1});dir.push_back({0,0,-1});
        std::vector<double> dist(dir.size(),-1.e12);
        out.resize(dir.size());
        for(const auto& part:model.parts){
            const auto transform=model.pose(part,motion);
            std::vector<Vertex> temp;
            if(!part.flex.empty()){temp=part.geo.vertices;part.deform(temp,part.track(motion));}
            for(auto& v:temp.empty()?part.geo.vertices:temp){
                Vec3 point=transform.point({v.x,v.y,v.z});
                for(size_t i=0;i<dir.size();++i){
                    auto d=dot(point,dir[i]);
                    if(d>dist[i]){dist[i]=d;out[i]=point;}
                }
            }
        }
    }
    void place(Camera& eye,const FlightModels& models,Unit unit,double aspect){
        if(!shown)return;
        auto& shape=support.at(air::showroom::index(unit));
        if(shape.empty())cache(*models.airframe(unit),air::showroom::pose(unit),shape);
        double l=1.e9,r=-l,t=l,b=-l;
        auto fwd=eye.rot.forward(),side=eye.rot.right(),up=eye.rot.up();
        for(auto& point:shape){
            auto rel=eye.bodyPos+eye.bodyRot.rotate(point)-eye.pos;
            auto z=std::max(.25,dot(rel,fwd));
            double x=dot(rel,side)/z,y=-dot(rel,up)/z;
            l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);
        }
        double u=1./std::tan(.5*eye.vfov*rad);
        if(inspect)u*=1.18;
        const double zoom=std::clamp(std::pow(1./scale,.86),.8,1.17);
        const double target=std::min((right-left)*aspect*2*.89/std::max(.001,r-l),
                                     (bottom-top)*2*.86/std::max(.001,b-t));
        u=std::min(u,target*zoom);
        eye.vfov=2*std::atan(1./u)/rad;
        eye.offsetX=aspect*((left+right)*.5-.5)-(l+r)*u*.25;
        eye.offsetY=.5-(top+bottom)*.5+(t+b)*u*.25;
    }
};
