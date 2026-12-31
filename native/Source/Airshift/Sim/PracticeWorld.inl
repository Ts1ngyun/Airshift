// Imported static, two-sided geometry. Included once in Terrain.cpp after
// frost::triangleGap. No loader, file handles or platform types in the sim.
// Keep indices into the immutable editor snapshot instead of duplicating
// a triangle soup. A median split bounds recursion even on a flat mesh.
struct PracticeWorld {
    using Bounds=frost::Bounds;
    struct Face {std::uint32_t batch,start;};
    struct Tri {Vec3 a,b,c;};
    MapLayoutPtr layout;
    std::vector<Face> order;
    std::vector<frost::Branch> nodes;
    double x=1200.,y=1200.;
    std::uint64_t key=0;
    int revision=0;
    Tri face(Face f)const{
        const auto& s=layout->meshes[f.batch];
        auto at=[&](int n){const auto& v=s.vertices[s.indices[f.start+n]];return Vec3{v.x,v.y,v.z};};
        return {at(0),at(1),at(2)};
    }
    int split(int first,int end){
        frost::Branch n;n.first=first;n.end=end;
        const int id=int(nodes.size());nodes.emplace_back();
        Bounds centres;
        for(int i=first;i<end;++i){
            const auto t=face(order[i]);
            n.box.add(t.a);n.box.add(t.b);n.box.add(t.c);centres.add(t.a+t.b+t.c);
        }
        if(end-first>10){
            const Vec3 dims=centres.maxP-centres.minP;
            const Vec3 axis=dims.z>std::max(dims.x,dims.y)?frost::ez:dims.x>dims.y?frost::ex:frost::ey;
            const int mid=(first+end)/2;
            const auto where=[&](Face index){const auto t=face(index);return dot(t.a+t.b+t.c,axis);};
            std::nth_element(order.begin()+first,order.begin()+mid,order.begin()+end,
                [&](Face a,Face b){return where(a)<where(b);});
            n.left=split(first,mid);n.right=split(mid,end);
        }
        nodes[id]=n;
        return id;
    }
    explicit PracticeWorld(MapLayoutPtr source):layout(std::move(source)){
        key=mapIdentity(*layout);
        if(layout->meshes.empty())return;
        static std::atomic<unsigned> counter{0};
        revision=4+int(counter.fetch_add(1,std::memory_order_relaxed)%100000000u);
        auto include=[&](Vec3 p){
            x=std::max(x,std::abs(p.x)+380.);
            y=std::max(y,std::abs(p.y)+380.);
        };
        include(layout->start);
        for(const auto& r:layout->routes)for(Vec3 p:r.points)include(p);
        size_t total=0;
        for(const auto& s:layout->meshes)total+=s.indices.size()/3;
        order.reserve(std::min(total,MapLayout::maxTriangles));
        for(std::uint32_t j=0;j<layout->meshes.size();++j){
            const auto& s=layout->meshes[j];
            for(const auto& p:s.vertices)include({p.x,p.y,p.z});
            for(std::uint32_t i=0;i+2<s.indices.size();i+=3){
                if(s.indices[i]>=s.vertices.size()||s.indices[i+1]>=s.vertices.size()||s.indices[i+2]>=s.vertices.size())continue;
                Face f{j,i};const auto t=face(f);
                if(cross(t.b-t.a,t.c-t.a).length2()>1.e-18)order.push_back(f);
            }
        }
        x=std::ceil(x/100.)*100.;y=std::ceil(y/100.)*100.;
        if(order.empty())return;
        nodes.reserve(order.size()/3+4);
        split(0,int(order.size()));
    }
    // Highest floor below a given station. A bridge or hangar roof must
    // not reject a projectile, vehicle or airframe passing through the void.
    double below(double a,double b,double ceiling)const{
        if(nodes.empty()||!std::isfinite(a)||!std::isfinite(b))return 0.;
        double z=0.;
        auto visit=[&](auto&& self,int id)->void{
            const auto& n=nodes[id];
            const auto l=n.box.minP,h=n.box.maxP;
            if(a<l.x-1.e-7||a>h.x+1.e-7||b<l.y-1.e-7||b>h.y+1.e-7||h.z<=z||l.z>ceiling)return;
            if(n.left>=0){self(self,n.left);self(self,n.right);return;}
            for(int i=n.first;i<n.end;++i){
                const auto t=face(order[i]);const Vec3 e=t.b-t.a,f=t.c-t.a;
                const double det=e.x*f.y-e.y*f.x;if(std::abs(det)<1.e-11)continue;
                const double u=((a-t.a.x)*f.y-(b-t.a.y)*f.x)/det;
                const double v=(e.x*(b-t.a.y)-e.y*(a-t.a.x))/det;
                if(u< -1.e-8||v< -1.e-8||u+v>1.+1.e-8)continue;
                const double height=t.a.z+e.z*u+f.z*v;
                if(height>z&&height<=ceiling)z=height;
            }
        };
        visit(visit,0);return z;
    }
    // Nearest visible face for the map. Rasterising the height atlas once
    // keeps its cost proportional to covered pixels instead of millions of rays.
    std::vector<uint32_t> atlas(int side)const{
        const double step=std::max(x,y)*2./side;
        const size_t size=size_t(side)*side;
        std::vector<float> depth(size,-.1f);
        std::vector<uint32_t> rgb(size,0xff474438u);
        // Resolve material slots once per batch, never per face. Image data is
        // top-down RGBA8, with the same repeat mode as the flight renderer.
        std::vector<const MapLayout::Image*> textures(layout->meshes.size());
        for(size_t i=0;i<textures.size();++i){
            const auto& keyName=layout->meshes[i].texture;
            for(const auto& img:layout->textures)if(img.name==keyName&&img.width&&img.width<=4096&&
                img.height&&img.height<=4096&&img.rgba.size()==size_t(img.width)*img.height*4){
                textures[i]=&img;break;
            }
        }
        const auto sample=[](const MapLayout::Image& img,double s,double t){
            if(!std::isfinite(s)||!std::isfinite(t))return Vec3{255.,255.,255.};
            const double dx=(s-std::floor(s))*img.width-.5,dy=(t-std::floor(t))*img.height-.5;
            const int ix=int(std::floor(dx)),iy=int(std::floor(dy));
            const double sx=dx-ix,sy=dy-iy;
            const auto at=[&](int i,int j){
                const size_t col=(i+int(img.width))%int(img.width),row=(j+int(img.height))%int(img.height);
                const auto* c=&img.rgba[(row*img.width+col)*4];
                return Vec3{double(c[0]),double(c[1]),double(c[2])};
            };
            return (at(ix,iy)*(1.-sx)+at(ix+1,iy)*sx)*(1.-sy)+
                (at(ix,iy+1)*(1.-sx)+at(ix+1,iy+1)*sx)*sy;
        };
        const auto color=[](uint32_t col){
            return Vec3{double(col&255),double((col>>8)&255),double((col>>16)&255)};
        };
        const auto point=[&](Vec3 p){return Vec3{(side-1)*.5+p.y/step,(side-1)*.5-p.x/step,p.z};};
        // Cap work on imported scenes with stacks of full-size coincident
        // faces. This applies to the navigation texture only. World geometry
        // and collision retain all surfaces. Normal maps stay far below it.
        size_t remaining=160u*1024u*1024u;
        for(Face f:order){
            const auto t=face(f);const auto a=point(t.a),b=point(t.b),c=point(t.c);
            const auto e=b-a,g=c-a;
            const double det=e.x*g.y-e.y*g.x;
            if(std::abs(det)<1.e-12)continue;
            const int x0=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
            const int y0=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
            const int x1=std::min(side-1,int(std::floor(std::max({a.x,b.x,c.x}))));
            const int y1=std::min(side-1,int(std::floor(std::max({a.y,b.y,c.y}))));
            const auto& m=layout->meshes[f.batch];
            if(x0>x1||y0>y1)continue;
            const auto cost=size_t(x1-x0+1)*size_t(y1-y0+1);
            if(cost>remaining)continue;
            remaining-=cost;
            const auto* paint=textures[f.batch];
            const Vertex& va=m.vertices[m.indices[f.start]],&vb=m.vertices[m.indices[f.start+1]],&vc=m.vertices[m.indices[f.start+2]];
            const auto ca=color(va.color),cb=color(vb.color),cc=color(vc.color);
            auto norm=cross(t.b-t.a,t.c-t.a).unit();if(norm.z<0.)norm=-norm;
            const double light=.66+.42*sat(dot(norm,{.43,-.41,.8}));
            for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i){
                const double u=((i-a.x)*g.y-(j-a.y)*g.x)/det;
                const double v=(e.x*(j-a.y)-e.y*(i-a.x))/det;
                if(u< -1.e-8||v< -1.e-8||u+v>1.+1.e-8)continue;
                const auto k=size_t(j)*side+i;
                const double z=a.z+e.z*u+g.z*v;if(z<depth[k])continue;
                depth[k]=float(z);
                const double w=1.-u-v;
                Vec3 tint=ca*w+cb*u+cc*v;
                if(paint){
                    const Vec3 tex=sample(*paint,va.u*w+vb.u*u+vc.u*v,va.v*w+vb.v*u+vc.v*v);
                    tint={tint.x*tex.x/255.,tint.y*tex.y/255.,tint.z*tex.z/255.};
                }
                // Keep painted runway lines and paved areas visible even on
                // level fields, reserving brighter colours for HUD symbols.
                const double luma=dot(tint,{.24,.66,.10});
                const double top=sat(z/175.);
                rgb[k]=frost::pixel((Vec3{9.,25.,35.}+tint*.29+Vec3{.245,.26,.23}*luma+
                    Vec3{41.,34.,22.}*top)*light);
            }
        }
        for(int j=0;j<side;++j)for(int i=0;i<side;++i){
            const auto k=size_t(j)*side+i;
            if(std::abs((side-1)*.5-j)*step>x||std::abs((side-1)*.5-i)*step>y)rgb[k]=0xff2a1f0du;
            else if(i&&j&&(std::abs(depth[k]-depth[k-1])>2.5f||std::abs(depth[k]-depth[k-side])>2.5f)){
                // Narrow crowns read as speckled false contact dots if given
                // the same edge highlight as a building or a bridge deck.
                const Vec3 tint=color(rgb[k]);
                const size_t neighbor=std::abs(depth[k]-depth[k-1])>2.5f?k-1:k-side;
                const Vec3 raised=color(rgb[depth[k]>depth[neighbor]?k:neighbor]);
                const double contrast=smooth(63.,105.,dot(raised,{.25,.55,.20}));
                rgb[k]=frost::pixel(mix(tint,Vec3{144.,166.,157.},.065+.43*contrast));
            }
        }
        const TacticalLayer overlay(layout.get());
        if(overlay.tile)for(int j=0;j<side;++j)for(int i=0;i<side;++i){
            const size_t k=size_t(j)*side+i;
            rgb[k]=overlay.composite(((side-1)*.5-j)*step,(i-(side-1)*.5)*step,rgb[k]);
        }
        return rgb;
    }
    double trace(Vec3 a,Vec3 b)const{
        const Vec3 v=b-a;
        double t=a.z<=0.?0.:b.z<=0.?a.z/(a.z-b.z):frost::inf;
        auto visit=[&](auto&& self,int id)->void{
            const auto& n=nodes[id];
            if(!std::isfinite(n.box.ray(a,v,std::min(1.,t))))return;
            if(n.left>=0){self(self,n.left);self(self,n.right);return;}
            for(int i=n.first;i<n.end;++i){
                const auto hit=face(order[i]);
                const Vec3 e=hit.b-hit.a,f=hit.c-hit.a,q=cross(v,f);
                const double det=dot(q,e);if(std::abs(det)<1.e-12)continue;
                const Vec3 d=a-hit.a;
                const double u=dot(d,q)/det;if(u< -1.e-8||u>1.+1.e-8)continue;
                const Vec3 p=cross(d,e);
                const double w=dot(v,p)/det;if(w< -1.e-8||u+w>1.+1.e-8)continue;
                const double h=dot(f,p)/det;if(h>=-1.e-10&&h<=1.&&h<t)t=std::max(0.,h);
            }
        };
        if(!nodes.empty())visit(visit,0);
        return std::isfinite(t)?v.length()*t:frost::inf;
    }
    bool near(Vec3 p,double r)const{
        const auto test=[&](auto&& self,int i)->bool{
            const auto& n=nodes[i];
            return n.box.overlaps(p,r)&&(n.left<0||self(self,n.left)||self(self,n.right));
        };
        return !nodes.empty()&&test(test,0);
    }
    SurfaceContact sweep(Vec3 a,Vec3 b,double r,bool walls,bool land)const{
        SurfaceContact best{};
        const Vec3 v=b-a,spread{r+1.e-6,r+1.e-6,r+1.e-6};
        if(land&&std::min(a.z,b.z)<=r+1.e-6)
            frost::advanceSphere(a,v,r,ContactSkin::Pavement,best,[](Vec3 p){return frost::Gap{frost::ez,p.z};});
        auto visit=[&](auto&& self,int id)->void{
            const auto& n=nodes[id];Bounds box{n.box.minP-spread,n.box.maxP+spread};
            if(!std::isfinite(box.ray(a,v,best.fraction)))return;
            if(n.left>=0){self(self,n.left);self(self,n.right);return;}
            for(int i=n.first;i<n.end;++i){
                const auto t=face(order[i]);
                const auto normal=cross(t.b-t.a,t.c-t.a).unit();
                const bool walk=std::abs(normal.z)>.63;
                if(walk?!land:!walls)continue;
                const double h0=dot(a-t.a,normal),h1=dot(b-t.a,normal);
                if(std::min(h0,h1)>r+1.e-6||std::max(h0,h1)<-r-1.e-6)continue;
                const auto type=mapSurface(layout->meshes[order[i].batch]);
                auto skin=walk?ContactSkin::Pavement:ContactSkin::Concrete;
                if(type==MapSurface::Sea)skin=ContactSkin::Water;
                if(type==MapSurface::Landscape)skin=walk?ContactSkin::Earth:ContactSkin::Stone;
                if(type==MapSurface::Rock)skin=ContactSkin::Stone;
                frost::advanceSphere(a,v,r,skin,best,[&](Vec3 p){
                    auto g=frost::triangleGap(p,t.a,t.b,t.c,normal);
                    if(g.d<1.e-7&&dot(g.n,v)>0)g.n=-g.n;
                    return g;
                });
            }
        };
        if(!nodes.empty()&&(walls||land))visit(visit,0);
        if(best.skin==ContactSkin::Pavement&&best.normal.z<-.2)best.skin=ContactSkin::Concrete;
        return best;
    }
    std::vector<Surface> build()const{
        auto geometry=layout->meshes;
        for(auto& m:geometry) {
            if(mapSurface(m)==MapSurface::Sea)m.texture="Water";
            else if(m.texture=="Scenery")m.texture="MapLab_Color";
        }
        Surface base;base.name="Workshop_Apron";base.texture="MapLab_Base";
        // The entire playable apron remains planar, just below Z=0. A
        // separate visual rim rises beyond the hard flight limit, outside
        // all imported triangles, launch locations and path endpoints.
        const auto axis=[](double range){
            std::vector<double> v;
            const double flat=range+120.;
            const int half=int(std::ceil(flat/43.));
            for(int i=-half;i<=half;++i)v.push_back(flat*i/half);
            for(int i=1;i<=150;++i){
                const double d=flat+i*(18.+.324*i);
                v.push_back(d);v.insert(v.begin(),-d);
            }
            return v;
        };
        const auto north=axis(x),east=axis(y);
        const auto rise=[&](double a,double b){
            const double d=std::max(std::abs(a)-x,std::abs(b)-y);
            if(d<=130.)return -.035;
            const double u=.00065*a+.00023*b+37.,v=.00061*b-.00029*a+19.;
            const double land=frost::noise(u,v),stone=frost::noise(u*3.1,v*3.1);
            const double spine=2.*frost::noise(u*1.5,v*1.5)-1.;
            // Smooth the ridge crests just enough to avoid spikes in the
            // silhouette and co-sample the smaller cross-slope undulations.
            const double ridge=1.-std::sqrt(.0025+spine*spine);
            const double seams=frost::noise(u*5.4+stone*.48,v*5.6+land*.48);
            const double fold=(seams-.5)*(.28+.39*ridge);
            const double amount=.29+.66*land+.42*stone+.57*ridge+.079*frost::noise(u*12.,v*12.)+fold;
            return -.035+smooth(130.,1410.,d)*(54.+124.*land)*amount+
                smooth(890.,3280.,d)*(84.+346.*ridge)*amount+smooth(2560.,6540.,d)*385.*amount;
        };
        const auto byte=[](double c){return uint32_t(sat(c)*255.+.5);};
        const uint32_t cols=uint32_t(east.size());
        base.vertices.reserve(north.size()*cols);base.indices.reserve((north.size()-1)*(cols-1)*6);
        for(double a:north)for(double b:east){
            const auto z=rise(a,b);
            const auto n=Vec3{rise(a-22.,b)-rise(a+22.,b),rise(a,b-22.)-rise(a,b+22.),44.}.unit();
            const double rock=smooth(62.,305.,z+(1.-n.z)*690.);
            const double snow=smooth(608.,946.,z+frost::noise(a*.004,b*.004)*126.);
            const auto mask=byte(1.-rock)|(byte(rock*(1.-snow))<<8)|(byte(snow)<<16);
            base.vertices.push_back({float(a),float(b),float(z),float(n.x),float(n.y),float(n.z),
                                     1.f,float(frost::noise(a*.003,b*.003)),mask});
        }
        for(uint32_t j=1;j<north.size();++j)for(uint32_t i=1;i<cols;++i){
            const auto k=j*cols+i;
            base.indices.insert(base.indices.end(),{k-cols-1,k-1,k,k-cols-1,k,k-cols});
        }
        geometry.push_back(std::move(base));return geometry;
    }
};
