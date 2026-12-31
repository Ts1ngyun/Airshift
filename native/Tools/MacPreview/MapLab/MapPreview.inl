// Project the highest face for display. Point placement itself uses exact
// triangle barycentrics, independent of zoom and preview resolution.
struct Tile {
    uint32_t section=0,index=0;
};
struct TopFace {
    Vec3 p,u,v;double det=0.;
    TopFace(const Surface& g,size_t at){
        p=posOf(g.vertices[g.indices[at]]);
        u=posOf(g.vertices[g.indices[at+1]])-p;
        v=posOf(g.vertices[g.indices[at+2]])-p;
        det=u.x*v.y-u.y*v.x;
    }
    bool visible()const{return std::abs(det)>1.e-10;}
    double minX()const{return p.x+std::min({u.x,v.x,0.});}
    double minY()const{return p.y+std::min({u.y,v.y,0.});}
    double maxX()const{return p.x+std::max({u.x,v.x,0.});}
    double maxY()const{return p.y+std::max({u.y,v.y,0.});}
    double at(double x,double y,double& a,double& b)const{
        const auto X=x-p.x,Y=y-p.y;
        a=(X*v.y-Y*v.x)/det;b=(u.x*Y-u.y*X)/det;
        return a< -1.e-7||b< -1.e-7||a+b>1.0000001?-1.:p.z+u.z*a+v.z*b;
    }
};
Vec3 srgb(uint32_t p){return {double(p&255u),double((p>>8)&255u),double((p>>16)&255u)};}
uint32_t rgb(Vec3 p){
    const auto b=[](double n){return uint32_t(clamp(n+.5,0.,255.));};
    return b(p.x)|(b(p.y)<<8)|(b(p.z)<<16)|0xff000000u;
}
Vec3 sampleBase(const Vertex& a,const Vertex& b,const Vertex& c,double u,double v,const Image* image){
    const double t=1.-u-v;
    auto color=srgb(a.color)*t+srgb(b.color)*u+srgb(c.color)*v;
    if(image){
        const auto pixel=[](unsigned size,double f){return std::min(size-1,unsigned((f-std::floor(f))*size));};
        const auto x=pixel(image->width,a.u*t+b.u*u+c.u*v);
        const auto y=pixel(image->height,a.v*t+b.v*u+c.v*v);
        auto texel=image->rgba.data()+size_t(y*image->width+x)*4;
        color={color.x*texel[0]/255.,color.y*texel[1]/255.,color.z*texel[2]/255.};
    }
    return color;
}
struct Canvas {
    int w=0,h=0;double step=1.;
    vector<uint32_t> color;
    void resize(double halfX,double halfY){
        step=std::max(halfX,halfY)*2./1400.;
        w=std::clamp(int(std::ceil(2.*halfY/step)),1,1400);h=std::clamp(int(std::ceil(2.*halfX/step)),1,1400);
        color.resize(size_t(w)*h);
    }
    Vec3 point(int x,int y)const{return {(h*.5-y-.5)*step,(x+.5-w*.5)*step,0.};}
};
NSImage* makeImage(const void* source,size_t width,size_t height){
    NSBitmapImageRep* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:NSInteger(width) pixelsHigh:NSInteger(height)
        bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
        bytesPerRow:NSInteger(width*4) bitsPerPixel:32];
    ensure(rep&&rep.bitmapData,"无法创建地图预览。");
    std::memcpy(rep.bitmapData,source,width*height*4);
    NSImage* im=[[NSImage alloc] initWithSize:NSMakeSize(width,height)];[im addRepresentation:rep];
    return im;
}
struct Ground {
    MapLayoutPtr mesh;
    std::shared_ptr<const air::Terrain> land;
    string modelId;
    Canvas atlas;
    double halfX=3000.,halfY=2400.,height=0.;
    size_t triangleCount=0;
    bool fastPreview=false;
    static constexpr int cells=96;
    vector<vector<Tile>> grid;
    vector<Tile> large;
    explicit Ground(MapLayoutPtr m,std::shared_ptr<const air::Terrain> l):mesh(std::move(m)),land(std::move(l)){
        if(mesh&&mesh->meshes.empty())mesh.reset();
        modelId=fingerprint(mesh.get());
        if(mesh)buildImported();
        else buildStock();
    }
    int bin(double v,double half)const{
        return std::clamp(int((v+half)*.5*cells/half),0,cells-1);
    }
    bool custom()const{return bool(mesh);}
    bool allowed(double x,double y)const{
        const double border=MapLayout::radius-8.;
        return std::abs(x)<=(mesh?border:land->extentX-8.)&&std::abs(y)<=(mesh?border:land->extentY-8.);
    }
    double sample(double x,double y)const{
        if(!mesh)return land->wheelSurface(x,y);
        if(x< -halfX||x>halfX||y< -halfY||y>halfY)return 0.;
        const auto idx=bin(x,halfX)*cells+bin(y,halfY);
        double result=0.;
        for(const auto* ts:{&grid[size_t(idx)],&large})for(const auto& t:*ts){
            const auto& g=mesh->meshes[t.section];
            const auto face=TopFace(g,t.index);double u,v;
            result=std::max(result,face.at(x,y,u,v));
        }
        return result;
    }
    bool placeable(Vec3 p,bool aircraft)const{
        if(!allowed(p.x,p.y))return false;
        if(mesh||aircraft)return true;
        return p.z>.15&&!land->insideBuilding(p+Vec3{0.,0.,1.2},.85);
    }
    void groundPlan(Plan& p)const{
        p.start.z=sample(p.start.x,p.start.y);
        ensure(placeable(p.start,true),"请把玩家起点放回地图范围内。");
        for(auto& r:p.routes)for(auto& v:r.points){
            v.z=sample(v.x,v.y);
            ensure(placeable(v,false),"有地面单位的路径点位于海上或建筑内，请调整路线。");
        }
        validate(p,custom());
    }
    void buildStock(){
        ensure(land&&land->loaded(),"训练地形加载失败，请检查安装目录。");
        halfX=land->extentX;halfY=land->extentY;
        atlas.resize(halfX,halfY);
        const int w=atlas.w,h=atlas.h;
        vector<float> z(size_t(w)*h);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            const auto p=atlas.point(x,y);
            z[y*w+x]=float(land->ground(p.x,p.y));height=std::max(height,double(z[y*w+x]));
        }
        const auto get=[&](int x,int y){return double(z[std::clamp(y,0,h-1)*w+std::clamp(x,0,w-1)]);};
        const Vec3 sun=Vec3{-.56,-.67,.63}.unit();
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            auto a=get(x,y);
            const auto dx=get(x+1,y)-get(x-1,y),dy=get(x,y+1)-get(x,y-1);
            const auto n=Vec3{-dx,-dy,2.*atlas.step}.unit();
            double light=air::dot(n,sun);
            const double noise=std::fmod(std::sin(129.17*x+y*17.21)*16232.42,1.);
            Vec3 c;
            if(a<0.){
                c=mix(Vec3{14,35,46},Vec3{28,76,83},std::exp(a*.047));
                c+=Vec3{2.,2.,3.}*noise;
                if(a> -1.75)c+=Vec3{21.,25.,19.};
            }else{
                auto sea=air::smooth(1.,11.,a);
                c=mix(Vec3{134,136,110},Vec3{68,99,91},sea);
                c=mix(c,Vec3{95,112,104},air::smooth(40.,207.,a));
                c=mix(c,Vec3{159,166,160},air::smooth(200.,470.,a));
                c=c*(.56+.63*light)+Vec3{2.5,2.5,2.5}*noise;
                if(a>10.&&std::floor(a/50.)!=std::floor(get(x+1,y+1)/50.))c*=.78;
                if(a>10.&&std::floor(a/200.)!=std::floor(get(x+1,y+1)/200.))c+=Vec3{20.,22.,21.};
                // The airfield and buildings use the same surfaces that govern
                // wheels and placement. This also works with updated coast grids.
                const auto point=atlas.point(x,y);
                const auto slab=land->wheelSurface(point.x,point.y);
                if(slab-a>.03){
                    const Vec3 runway=slab-a>.16?Vec3{54.,68.,75.}:Vec3{100.,115.,116.};
                    c=mix(c,runway,.92);
                }
                if(land->insideBuilding({point.x,point.y,slab+1.5},1.38)){
                    c=Vec3{148.,137.,117.};
                    if(!land->insideBuilding({point.x+atlas.step,point.y-atlas.step,slab+1.5},.95))
                        c=Vec3{184.,172.,151.};
                }
            }
            atlas.color[y*w+x]=rgb(c);
        }
    }
    void buildImported(){
        halfX=halfY=.5;
        for(const auto& g:mesh->meshes)for(const auto& v:g.vertices){
            halfX=std::max(halfX,std::abs(double(v.x)));halfY=std::max(halfY,std::abs(double(v.y)));
            height=std::max(height,double(v.z));
        }
        atlas.resize(halfX,halfY);const int w=atlas.w,h=atlas.h;
        grid.resize(cells*cells);
        std::fill(atlas.color.begin(),atlas.color.end(),0u);
        vector<float> depth(size_t(w)*h,-1.);
        const Vec3 sun=Vec3{.42,-.52,.72}.unit();
        const auto xPixel=[&](double east){return std::clamp(int(std::floor(east/atlas.step+.5*w)),0,w-1);};
        const auto yPixel=[&](double north){return std::clamp(int(std::floor(.5*h-north/atlas.step)),0,h-1);};
        size_t binEntries=0,area=0;
        for(size_t gi=0;gi<mesh->meshes.size();++gi){
            const auto& g=mesh->meshes[gi];triangleCount+=g.indices.size()/3;
            const auto img=std::find_if(mesh->textures.begin(),mesh->textures.end(),[&](const Image& im){return g.texture==im.name;});
            const Image* tex=img==mesh->textures.end()?nullptr:&*img;
            for(size_t j=0;j<g.indices.size();j+=3){
                const TopFace f(g,j);if(!f.visible())continue;
                const int lowX=bin(f.minX(),halfX),highX=bin(f.maxX(),halfX);
                const int lowY=bin(f.minY(),halfY),highY=bin(f.maxY(),halfY);
                const size_t spans=size_t(highX-lowX+1)*(highY-lowY+1);
                const Tile ref{uint32_t(gi),uint32_t(j)};
                if(spans>384){
                    large.push_back(ref);
                    ensure(large.size()<=24000,"重叠的大型平面过多，请优化模型后导入。");
                }else{
                    binEntries+=spans;ensure(binEntries<12*MiB,"地形过于密集，请先减少重叠网格。");
                    for(int x=lowX;x<=highX;++x)for(int y=lowY;y<=highY;++y)grid[size_t(x*cells+y)].push_back(ref);
                }
                const int l=xPixel(f.minY()),r=xPixel(f.maxY()),t=yPixel(f.maxX()),b=yPixel(f.minX());
                area+=size_t(r-l+1)*(b-t+1);
                if(area>160*MiB){fastPreview=true;continue;}
                const auto& a=g.vertices[g.indices[j]];const auto& v1=g.vertices[g.indices[j+1]];const auto& v2=g.vertices[g.indices[j+2]];
                auto normal=crossOf(f.u,f.v).unit();if(normal.z<0.)normal=-normal;
                double light=.63+.43*air::dot(normal,sun);
                for(int y=t;y<=b;++y)for(int x=l;x<=r;++x){
                    double u,v;const auto p=atlas.point(x,y);auto z=f.at(p.x,p.y,u,v);
                    auto& old=depth[y*w+x];if(z<0.||z<old-.001)continue;
                    old=float(z);
                    const auto base=sampleBase(a,v1,v2,u,v,tex);
                    const auto elevation=z/std::max(5.,height);
                    const auto tone=mix(Vec3{24,51,56},Vec3{128,162,158},sat(elevation));
                    atlas.color[y*w+x]=rgb(mix(base*.87,tone,.32)*light);
                }
            }
        }
        for(int y=1;y<h-1;++y)for(int x=1;x<w-1;++x){
            const int i=y*w+x;if(depth[i]<0.)continue;
            const auto e=std::max(std::abs(depth[i]-depth[i-1]),std::abs(depth[i]-depth[i-w]));
            if(e>std::max(1.,atlas.step*1.2))atlas.color[i]=rgb(srgb(atlas.color[i])*.65);
        }
    }
};
struct Document {
    std::shared_ptr<const Ground> ground;
    Plan plan;
    string note;
    bool original=false;
    explicit Document(std::shared_ptr<const Ground> g):ground(std::move(g)){}
    MapLayoutPtr publish()const{
        auto p=plan;ground->groundPlan(p);
        auto m=ground->mesh?std::make_shared<MapLayout>(*ground->mesh):std::make_shared<MapLayout>();
        p.set(*m);return m;
    }
};
std::shared_ptr<Document> edited(MapLayoutPtr layout,std::shared_ptr<const air::Terrain> land){
    auto d=std::make_shared<Document>(std::make_shared<Ground>(layout,land));
    if(layout)d->plan=Plan(*layout);
    d->ground->groundPlan(d->plan);
    return d;
}
std::shared_ptr<Document> fresh(std::shared_ptr<const air::Terrain> land){
    auto doc=edited({},land);
    auto& p=doc->plan;
    p.name="霜湾 · 靶场";
    p.start={-560.,208.,0.};p.altitude=320.;
    // Three markers illustrate a loop, a stationary defender and a patrol.
    for(auto [kind,speed,points]:std::vector<std::tuple<Unit,double,vector<Vec3>>>{
        {Unit::AA,0.,{{340.,212.,0.}}},
        {Unit::Light,35.,{{140.,225.,0.},{-80.,196.,0.},{-85.,183.,0.},{135.,214.,0.}}},
        {Unit::Infantry,6.,{{246.,248.,0.},{200.,240.,0.}}}}){
        MapRoute r;r.kind=kind;r.kph=speed;r.respawn=8.;r.loop=points.size()>2;
        for(auto pt:points){pt.z=doc->ground->sample(pt.x,pt.y);if(doc->ground->placeable(pt,false))r.points.push_back(pt);}
        if(!r.points.empty())p.routes.push_back(std::move(r));
    }
    doc->ground->groundPlan(p);doc->original=true;return doc;
}
