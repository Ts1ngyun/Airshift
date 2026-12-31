// Airshift Mac · local exterior markings. All projections live in the model's
// authored pose, so animated doors and turret parts carry their own artwork.
// Native image import and UI live in LiveryStudio.h, after Preview is declared.
#pragma once
#include <array>
#include <memory>
namespace air_livery {
constexpr int fleet=10,sides=6,depthSide=448;
constexpr Unit units[fleet]={Unit::Jet,Unit::Scout,Unit::Heavy,Unit::Transport,Unit::AA,
    Unit::Tank,Unit::Hauler,Unit::LightTank,Unit::Runner,Unit::Light};
constexpr const char* keys[fleet]={"jet","scout","heavy","transport","aa","tank","hauler","light-tank","runner","light"};
constexpr const char* names[fleet]={"F-45A","MH-33D","AH-1035D","CSV-35","LAV-AA","M1A4","LAV-G1","GTQ-35","突击车","轻型战术车"};
constexpr const char* titles[fleet]={"固定翼","侦察直升机","突击直升机","运输直升机","防空车","主战坦克","步战车","轻型坦克","防空机炮","战术运输"};
constexpr const char* faceNames[sides]={"左侧","右侧","顶部","底部","前部","尾部"};
constexpr Vec3 x{1,0,0},y{0,1,0},z{0,0,1};
struct Side {Vec3 across,up,facing;double az,el;};
constexpr Side axes[sides]={
    {-x,z,-y,90,0},{x,z,y,-90,0},{y,x,z,0,-90},
    {-y,x,-z,180,90},{-y,z,x,180,0},{y,z,-x,0,0}
};
inline int index(Unit kind){
    if(kind==Unit::Armor)kind=Unit::Tank;
    for(int i=0;i<fleet;++i)if(units[i]==kind)return i;
    return -1;
}
inline bool paintable(Unit type,const Surface& g){
    const auto& n=g.name;
    if(g.texture=="Glass"||n=="interior"||n=="rotor"||n=="tail"||n=="barrel"||
       n.starts_with("blade_")||n.starts_with("aa_tyre_")||n.starts_with("wheel_")||
       n.starts_with("vtol_duct")||n=="vtol_nozzle"||n=="folded_gear")return false;
    switch(type){
        case Unit::Jet:return g.texture=="F35N_0";
        case Unit::Scout:return n=="body_0"||n=="fittings";
        case Unit::Heavy:return n=="body_0";
        case Unit::Transport:return n=="body_0"||n.starts_with("pod_");
        case Unit::AA:case Unit::Hauler:return n!="body_6";
        case Unit::Tank:return n!="body_4";
        case Unit::LightTank:return n!="body_4"&&n!="body_6";
        case Unit::Runner:return n!="body_3";
        case Unit::Light:return n!="body_1";
        default:return false;
    }
}
struct Layer {
    double dx=0.,dy=0.,size=.49,angle=0.,opacity=1.;
    bool uFlip=false,vFlip=false,active=false;
    bool operator==(const Layer&)const=default;
    bool valid() const {
        return std::abs(dx)<=1.25&&std::abs(dy)<=1.25&&size>=.025&&size<=3.&&
            std::abs(angle)<=180.&&opacity>=0.&&opacity<=1.;
    }
    Layer opposite()const{
        Layer p=*this;p.dx=-dx;p.angle=-angle;
        return p; // parallel lettering stays readable on the other side
    }
};
struct Picture {
    Tex pixels=nil;
    NSData* png=nil;
    NSImage* icon=nil;
    double aspect()const{return pixels?double(pixels.width)/pixels.height:1.;}
};
struct Design {
    std::shared_ptr<Picture> art;
    std::array<Layer,sides> layer{};
    bool link=true;
    bool operator==(const Design&)const=default;
    bool painted()const{
        return art&&std::any_of(layer.begin(),layer.end(),[](const auto& p){return p.active&&p.opacity>0.;});
    }
    void sync(int face){
        if(face<=1&&link)layer[1-face]=layer[face].opposite();
    }
};
struct Projection {
    F4 u{},v{},plane{},maskU{},maskV{},info{};
};
struct Uniform {
    F4 state{};
    Projection decals[sides]{};
};
static_assert(sizeof(Uniform)==16*(1+sides*6));
struct Shape {
    Vec3 center{},extent{};
    Tex depth=nil;
    double width(int f)const{return std::abs(dot(extent,axes[f].across));}
    double height(int f)const{return std::abs(dot(extent,axes[f].up));}
    double span(int f)const{return std::max(width(f),height(f));}
    double thickness(int f)const{return std::abs(dot(extent,axes[f].facing));}
    void measure(Unit type,const Model& model){
        Vec3 lo{1.e6,1.e6,1.e6},hi=-lo;
        for(auto& part:model.parts){
            if(!paintable(type,part.geo))continue;
            for(auto v:part.geo.vertices){
                lo.x=std::min(lo.x,double(v.x));lo.y=std::min(lo.y,double(v.y));lo.z=std::min(lo.z,double(v.z));
                hi.x=std::max(hi.x,double(v.x));hi.y=std::max(hi.y,double(v.y));hi.z=std::max(hi.z,double(v.z));
            }
        }
        center=(hi+lo)*.5;extent=hi-lo;
        check(extent.x>1.&&extent.y>1.&&extent.z>.5,"invalid exterior dimensions");
    }
    // Orthographic depth atlas. Use the nearest surface along each decal's
    // axis. This keeps a port/roof motif off the opposite flank and belly,
    // even when a mesh stores inward normals. Glass masks the interior.
    void buildDepth(id<MTLDevice> gpu,Unit type,const Model& model){
        if(depth)return;
        const int n=depthSide;
        auto* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Unorm width:n height:n mipmapped:NO];
        d.textureType=MTLTextureType2DArray;d.arrayLength=sides;d.storageMode=MTLStorageModeShared;
        d.usage=MTLTextureUsageShaderRead;
        Tex next=[gpu newTextureWithDescriptor:d];check(next!=nil,"body mask allocation failed");
        std::vector<std::uint16_t> grid(n*n);
        std::vector<Vec3> cloud;
        for(int f=0;f<sides;++f){
            std::fill(grid.begin(),grid.end(),0);
            const auto unit=axes[f];
            const double w=1./width(f),h=1./height(f),a=1./thickness(f);
            for(const auto& p:model.parts){
                const auto& g=p.geo;
                if(!paintable(type,g)&&g.texture!="Glass")continue;
                cloud.clear();cloud.reserve(g.vertices.size());
                for(const auto& vert:g.vertices){
                    const Vec3 pos=Vec3{vert.x,vert.y,vert.z}-center;
                    cloud.push_back({(.5+dot(pos,unit.across)*w)*n-.5,
                                     (.5-dot(pos,unit.up)*h)*n-.5,.5+dot(pos,unit.facing)*a});
                }
                for(size_t k=0;k+2<g.indices.size();k+=3){
                    const auto o=cloud[g.indices[k]],b=cloud[g.indices[k+1]],c=cloud[g.indices[k+2]];
                    const auto e=b-o,j=c-o;
                    double area=e.x*j.y-e.y*j.x;
                    if(std::abs(area)<1.e-9)continue;
                    const int i0=std::max(0,int(std::ceil(std::min({o.x,b.x,c.x}))));
                    const int i1=std::min(n-1,int(std::floor(std::max({o.x,b.x,c.x}))));
                    const int j0=std::max(0,int(std::ceil(std::min({o.y,b.y,c.y}))));
                    const int j1=std::min(n-1,int(std::floor(std::max({o.y,b.y,c.y}))));
                    for(int v=j0;v<=j1;++v)for(int u=i0;u<=i1;++u){
                        const double sx=u-o.x,sy=v-o.y;
                        const double bu=(sx*j.y-sy*j.x)/area,cv=(sy*e.x-sx*e.y)/area;
                        if(bu<-.00001||cv<-.00001||bu+cv>1.00001)continue;
                        auto& prev=grid[v*n+u];
                        prev=std::max(prev,std::uint16_t(1+sat(o.z+bu*e.z+cv*j.z)*65534.));
                    }
                }
            }
            [next replaceRegion:MTLRegionMake2D(0,0,n,n) mipmapLevel:0 slice:f withBytes:grid.data()
                    bytesPerRow:2*n bytesPerImage:2*n*n];
        }
        depth=next;
    }
    double decalWidth(const Design& design,int f)const{
        const auto& l=design.layer[f];
        return span(f)*l.size*std::min(1.,design.art?design.art->aspect():1.);
    }
    Uniform parameters(const Design& design)const{
        Uniform result;
        if(!design.art)return result;
        int count=0;
        for(int f=0;f<sides;++f){
            const auto& l=design.layer[f];
            if(!l.active||l.opacity<=0.)continue;
            const auto axis=axes[f];
            const double angle=l.angle*rad,w=decalWidth(design,f),h=w/design.art->aspect();
            const Vec3 origin=center+axis.across*(l.dx*width(f))-axis.up*(l.dy*height(f));
            const auto u=(axis.across*std::cos(angle)-axis.up*std::sin(angle))*((l.uFlip?-1.:1.)/w);
            const auto v=(-axis.across*std::sin(angle)-axis.up*std::cos(angle))*((l.vFlip?-1.:1.)/h);
            const auto m=axis.across/width(f),q=-axis.up/height(f),p=axis.facing/thickness(f);
            // One strictly packed float4 array, shared with the Metal fragment.
            auto& out=result.decals[count++];
            out.u=vec(u,.5-dot(origin,u));out.v=vec(v,.5-dot(origin,v));
            out.maskU=vec(m,.5-dot(center,m));out.maskV=vec(q,.5-dot(center,q));
            out.plane=vec(p,.5-dot(center,p));
            out.info=F4{float(f),float(l.opacity),float(std::min(.035,.0022*span(f)/thickness(f)+.004)),0.f};
        }
        result.state.x=float(count);
        return result;
    }
};
struct Applied {
    Design design;
    Uniform uniform{};
};
struct Bank {
    std::array<Shape,fleet> shape;
    std::array<Applied,fleet> active;
    std::array<bool,fleet> issue{};
    Tex fallback=nil,blankDepth=nil;
    void setup(id<MTLDevice> gpu,const FlightModels& models){
        auto* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:1 height:1 mipmapped:NO];
        d.usage=MTLTextureUsageShaderRead;
        fallback=[gpu newTextureWithDescriptor:d];
        d.textureType=MTLTextureType2DArray;d.arrayLength=1;
        blankDepth=[gpu newTextureWithDescriptor:d];
        check(fallback&&blankDepth,"could not prepare livery materials");
        for(int k=0;k<fleet;++k)shape[k].measure(units[k],*models.airframe(units[k]));
    }
    int vehicle(const FlightModels& models,const Model* model)const{
        if(model==models.get("Viewer_aa"))return 4;
        for(int k=0;k<fleet;++k)if(models.airframe(units[k])==model)return k;
        return -1;
    }
    void apply(id<MTLDevice> gpu,const FlightModels& models,int k,Design design){
        if(design.painted())shape[k].buildDepth(gpu,units[k],*models.airframe(units[k]));
        auto& item=active[k];
        item.uniform=shape[k].parameters(design);item.design=std::move(design);
    }
    void bind(id<MTLRenderCommandEncoder> pass,int k)const{
        static const Uniform empty{};
        bool show=k>=0&&active[k].uniform.state.x>0.f&&shape[k].depth;
        const auto& config=show?active[k].uniform:empty;
        [pass setFragmentBytes:&config length:sizeof(Uniform) atIndex:1];
        [pass setFragmentTexture:show?active[k].design.art->pixels:fallback atIndex:12];
        [pass setFragmentTexture:show?shape[k].depth:blankDepth atIndex:13];
    }
};
} // namespace air_livery
