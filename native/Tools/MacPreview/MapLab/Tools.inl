// Small immediate-mode controls use the same coordinate space as the route map.
// The route data, not screen pixels or preview heights, is the source of truth.
namespace air_maplab::ui {
using R=NSRect;using P=NSPoint;
constexpr int ink=0x091317,panel=0x101e24,base=0x0b191f,cell=0x17292f,border=0x2a3e44,
              white=0xe8f1f1,muted=0x9db4ba,faint=0x6f8991,mint=0x50e5b7,gold=0xf9c16d,
              red=0xff8978,sky=0x82caff,olive=0x9bd98d;
R box(double x,double y,double w,double h){return NSMakeRect(x,y,std::max(0.,w),std::max(0.,h));}
P xy(double x,double y){return NSMakePoint(x,y);}
R around(P p,double r){return box(p.x-r,p.y-r,2*r,2*r);}
NSColor* color(int c,double alpha=1.){
    return [NSColor colorWithSRGBRed:((c>>16)&255)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:alpha];
}
void rect(R r,int c,double alpha=1.,double radius=0.){
    [color(c,alpha) setFill];
    if(!radius)NSRectFillUsingOperation(r,NSCompositingOperationSourceOver);
    else [[NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius] fill];
}
void borderRect(R r,int c,double alpha=1.,double radius=3.,double width=1.){
    auto path=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(r,width*.5,width*.5) xRadius:radius yRadius:radius];
    [color(c,alpha) setStroke];path.lineWidth=width;[path stroke];
}
void line(P from,P to,int c,double width=1.,double alpha=1.,bool dashed=false){
    NSBezierPath* p=[NSBezierPath bezierPath];[p moveToPoint:from];[p lineToPoint:to];
    p.lineWidth=width;p.lineCapStyle=NSLineCapStyleRound;
    if(dashed){const double pattern[]={5.,5.};[p setLineDash:pattern count:2 phase:0.];}
    [color(c,alpha) setStroke];[p stroke];
}
void disk(P p,double radius,int c,double alpha=1.,double stroke=0.){
    auto path=[NSBezierPath bezierPathWithOvalInRect:around(p,radius)];
    if(stroke){path.lineWidth=stroke;[color(c,alpha) setStroke];[path stroke];}
    else{[color(c,alpha) setFill];[path fill];}
}
void tri(P p,double heading,double len,int c,double alpha=1.){
    auto axis=xy(std::sin(heading),-std::cos(heading));
    const auto at=[&](double t,double w){return xy(p.x+len*(axis.x*t-axis.y*w),p.y+len*(axis.y*t+axis.x*w));};
    auto path=[NSBezierPath bezierPath];[path moveToPoint:at(1.,0.)];[path lineToPoint:at(-.7,.68)];
    [path lineToPoint:at(-.38,0.)];[path lineToPoint:at(-.7,-.68)];[path closePath];
    [color(c,alpha) setFill];[path fill];
}
void text(NSString* value,R r,double size,int c=white,bool strong=false,NSTextAlignment align=NSTextAlignmentLeft,bool mono=false){
    if(!value.length||r.size.width<=0||r.size.height<=0)return;
    value=air_copy::label(value);
    NSMutableParagraphStyle* style=[NSMutableParagraphStyle new];
    style.alignment=align;style.lineBreakMode=NSLineBreakByTruncatingTail;
    CGFloat weight=strong?NSFontWeightSemibold:NSFontWeightRegular;
    auto font=mono?[NSFont monospacedDigitSystemFontOfSize:size weight:weight]:[NSFont systemFontOfSize:size weight:weight];
    auto attrs=@{NSFontAttributeName:font,NSForegroundColorAttributeName:color(c),NSParagraphStyleAttributeName:style};
    const double h=std::ceil([value sizeWithAttributes:attrs].height);
    r.origin.y+=std::floor((r.size.height-h)*.5);
    r.size.height=h+2.;
    [value drawInRect:r withAttributes:attrs];
}
void title(NSString* value,R r,double size,int c=white,bool strong=true){
    text(value,r,size,c,strong,NSTextAlignmentCenter);
}
void right(NSString* value,R r,double size,int c=white,bool strong=false){
    text(value,r,size,c,strong,NSTextAlignmentRight,true);
}
NSString* num(double value,NSString* suffix=@""){
    return [NSString stringWithFormat:@"%.0f%@",std::abs(value)<.5?0.:value,suffix];
}
NSString* distance(double metres){
    return metres>=1000.?[NSString stringWithFormat:@"%.2f km",metres/1000.]:num(metres,@" m");
}
void symbol(NSString* name,P center,double size,int c){
    auto source=[NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
    if(!source)return;
    auto config=[NSImageSymbolConfiguration configurationWithPointSize:size weight:NSFontWeightMedium];
    config=[config configurationByApplyingConfiguration:[NSImageSymbolConfiguration configurationWithPaletteColors:@[color(c)]]];
    auto image=[source imageWithSymbolConfiguration:config];
    const auto sz=image.size;
    [image drawInRect:box(center.x-sz.width*.5,center.y-sz.height*.5,sz.width,sz.height)
             fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1. respectFlipped:YES hints:nil];
}
NSString* icon(int k){
    if(k<0)return @"airplane";
    return @[@"figure.walk",@"scope",@"shield.lefthalf.filled",@"bus.fill",@"shield",@"bolt.fill",@"car.fill",@"dot.radiowaves.left.and.right"][k];
}
int typeOf(Unit unit){
    for(int i=0;i<int(std::size(types));++i)if(types[i].kind==unit)return i;
    return 0;
}
int hue(int type){
    return type<0?sky:type==0?gold:type==1?mint:type==7?0xffa978:olive;
}
double legDistance(Vec3 a,Vec3 b){return std::hypot(a.x-b.x,a.y-b.y);}
double pathLength(const MapRoute& r){
    double d=0.;
    for(size_t k=1;k<r.points.size();++k)d+=legDistance(r.points[k],r.points[k-1]);
    if(r.loop&&r.points.size()>2)d+=legDistance(r.points.back(),r.points.front());
    return d;
}
double previewSeconds(const MapRoute& r){
    if(r.points.size()<2||!r.kph)return 0.;
    const bool closed=r.loop&&r.points.size()>2;
    double pauses=r.kind==Unit::AA?4.5*double(closed?r.points.size():2*(r.points.size()-1)):closed?0.:.9;
    return (closed?1.:2.)*pathLength(r)*3.6/r.kph+pauses;
}
Vec3 onRoute(const MapRoute& r,double seconds){
    if(r.points.empty())return {};
    auto duration=previewSeconds(r);
    if(duration<.01)return r.points.front();
    const bool loop=r.loop&&r.points.size()>2;
    const auto n=r.points.size();
    auto t=std::fmod(std::max(0.,seconds),duration);
    for(size_t i=1;i<=(loop?n:2*(n-1));++i){
        const auto point=[&](size_t k){return r.points[k<n?k:loop?0:2*(n-1)-k];};
        auto a=point(i-1),b=point(i);
        const auto travel=legDistance(a,b)*3.6/r.kph;
        if(travel>.0001&&t<=travel)return mix(a,b,t/travel);
        const double hold=r.kind==Unit::AA?4.5:!loop&&(i%(n-1)==0)?.45:0.;
        if(t<=travel+hold)return b;
        t-=travel+hold;
    }
    return r.points.front();
}
enum class Tool {Pick,Spawn,Path,Start};
enum class Key {
    None,Import,Open,Export,DefaultMap,Cancel,Apply,Restore,NewStock,Preset,Information,
    Pick,Add,Append,Play,Orbit,Fit,Zoom,Undo,Redo,Select,SelectNode,
    ChangeType,Speed,Heading,Height,Delay,Loop,EditPoint,Delete,RemovePoint,Duplicate,Focus
};
struct Hit {R bounds{};Key key=Key::None;int arg=0;};
struct Snapshot {Plan plan;int selected=-1,node=0;};
struct Editor {
    fs::path home,content;
    ApplyCallback apply;
    std::shared_ptr<const air::Terrain> stock;
    std::shared_ptr<Document> doc;
    bool busy=false,dirty=false,closing=false,active=false,canRestore=false;
    bool playing=false,orbit=false,hoverOn=false,warning=false;
    string note;
    double messageUntil=0.,startTime=0.;
    R map{},leftList{},rightList{},editName{};
    double leftOffset=0.,rightOffset=0.;
    vector<Hit> hits;
    vector<Snapshot> undo,redo;
    Tool tool=Tool::Pick;
    int selected=-1,node=0,palette=0;
    P mouse{-10.,-10.},down{};
    Vec3 anchor{},center{};
    double scale=0.;
    bool panning=false,drag=false,changed=false;
    Hit pressed;
    Snapshot prior;
    Editor(fs::path path,fs::path root,ApplyCallback callback):home(std::move(path)),content(std::move(root)),apply(std::move(callback)){}
    Plan& plan(){return doc->plan;}
    const Ground& ground()const{return *doc->ground;}
    void message(string s,bool isError=false,double seconds=5.){
        note=std::move(s);warning=isError;messageUntil=CFAbsoluteTimeGetCurrent()+seconds;
    }
    P screen(Vec3 p)const{return xy(NSMidX(map)+(p.y-center.y)*scale,NSMidY(map)-(p.x-center.x)*scale);}
    Vec3 world(P p)const{
        Vec3 w{center.x+(NSMidY(map)-p.y)/scale,center.y+(p.x-NSMidX(map))/scale,0.};
        w.z=ground().sample(w.x,w.y);return w;
    }
    bool canPath(){return selected>=0&&route()->kind!=Unit::Laser;}
    MapRoute* route(){return selected<0?nullptr:&plan().routes.at(size_t(selected));}
    Vec3& point(){return selected<0?plan().start:route()->points.at(size_t(node));}
    void clampCenter(){
        const auto hx=ground().custom()?MapLayout::radius:ground().halfX;
        const auto hy=ground().custom()?MapLayout::radius:ground().halfY;
        center.x=clamp(center.x,-hx,hx);center.y=clamp(center.y,-hy,hy);
    }
    void fill(double lowX,double highX,double lowY,double highY){
        center={(lowX+highX)*.5,(lowY+highY)*.5,0.};clampCenter();
        scale=clamp(.87*std::min(map.size.height/std::max(5.,highX-lowX),map.size.width/std::max(5.,highY-lowY)),.005,80.);
    }
    void fit(bool all=true){
        if(!doc||map.size.height<1.)return;
        const auto& g=ground();
        const double x=g.halfX,y=g.halfY;
        Extrema e;e.add({-x,-y,0.});e.add({x,y,0.});
        if(all){
            e.add(plan().start);for(auto& r:plan().routes)for(auto p:r.points)e.add(p);
        }
        fill(e.lo.x,e.hi.x,e.lo.y,e.hi.y);
    }
    void focus(int which,bool snap=false){
        if(which<0)which=-1;
        const auto& g=ground();
        if(snap){
            Extrema e;e.add(plan().start);
            for(auto& r:plan().routes)for(auto p:r.points)e.add(p);
            fill(e.lo.x-100.,e.hi.x+100.,e.lo.y-100.,e.hi.y+100.);
            return;
        }
        Vec3 p=which<0?plan().start:plan().routes.at(size_t(which)).points.front();
        center=p;scale=std::max(scale,std::min(map.size.width,map.size.height)/(g.custom()?400.:710.));
    }
    void zoom(double factor,P p){
        if(!NSPointInRect(p,map))p=xy(NSMidX(map),NSMidY(map));
        auto before=world(p);scale=clamp(scale*factor,.005,80.);
        center+=before-world(p);center.z=0.;clampCenter();
    }
    void ensureVisible(){
        const auto reveal=[](double& start,double h,int index,double row){
            const double top=index*row,bottom=top+row;
            if(top<start)start=top;
            if(bottom>start+h)start=bottom-h;
            start=std::max(0.,start);
        };
        reveal(leftOffset,leftList.size.height,selected+1,44.);
        reveal(rightOffset,rightList.size.height,node,32.);
    }
    void choose(int which,int index=0){
        selected=which;node=index;
        if(which>=0)palette=typeOf(route()->kind);
        tool=Tool::Pick;ensureVisible();
    }
    void clearGesture(){drag=panning=changed=false;pressed={};prior={};}
    void replace(std::shared_ptr<Document> d,bool modified){
        doc=std::move(d);selected=-1;node=0;palette=0;
        dirty=modified;tool=Tool::Pick;orbit=playing=false;
        undo.clear();redo.clear();scale=leftOffset=rightOffset=0.;clearGesture();hits.clear();
        if(doc->original)focus(-1,true);
        else if(!ground().custom())fit();
        else{
            const auto& g=ground();
            const auto span=std::max(g.halfX,g.halfY);
            // Include the flight start unless doing so would hide a small prop.
            fit(std::hypot(plan().start.x,plan().start.y)<3.5*span);
        }
        message(doc->note.empty()?"点左侧图标放置单位，按住空白处拖动地图。":doc->note,false,7.);
    }
    Snapshot snapshot(){return {plan(),selected,node};}
    void mark(Snapshot before){
        if(undo.size()>=48)undo.erase(undo.begin());
        undo.push_back(std::move(before));redo.clear();dirty=true;
    }
    void checkpoint(){mark(snapshot());}
    void travel(bool back){
        auto& source=back?undo:redo;auto& target=back?redo:undo;
        if(source.empty())return;
        target.push_back(snapshot());auto s=std::move(source.back());source.pop_back();
        plan()=std::move(s.plan);choose(s.selected,s.node);dirty=true;
        message(back?"已撤销上一步。":"已重做。");
    }
    bool tooClose(Vec3 p,int index) {
        if(selected<0)return false;
        auto& r=*route();const auto n=int(r.points.size());
        if(index>0&&(p-r.points[index-1]).length()<=.20)return true;
        if(index+1<n&&(p-r.points[index+1]).length()<=.20)return true;
        if(r.loop&&n>=2&&((!index&&(p-r.points.back()).length()<=.20)||(index>=n-1&&(p-r.points.front()).length()<=.20)))return true;
        return false;
    }
    bool validAt(Vec3 p,bool player){
        if(!ground().placeable(p,player)){
            message(!ground().allowed(p.x,p.y)?"请在地图范围内设置位置。":"请选择陆地，避开海面和建筑物。",true);return false;
        }
        return true;
    }
    bool moveTo(Vec3 p){
        if(!validAt(p,selected<0))return false;
        if(tooClose(p,node)){message("相邻路径点太近。",true);return false;}
        point()=p;return true;
    }
    void place(Vec3 p){
        if(tool==Tool::Pick||!validAt(p,tool==Tool::Start))return;
        if(tool==Tool::Start){
            checkpoint();plan().start=p;choose(-1);message("已移动飞行起点。");
        }else if(tool==Tool::Spawn){
            if(plan().routes.size()>=MapLayout::maxRoutes){message("刷新点已达 64 个。",true);return;}
            checkpoint();auto& r=plan().routes.emplace_back();
            r.kind=types[palette].kind;r.points.push_back(p);
            choose(int(plan().routes.size())-1);
            if(!canPath()){message("已放置镭射指示器。再放一组步兵即可配合。");return;}
            tool=Tool::Path;
            message("继续点地图追加路线，右键结束。只留起点时原地驻守。");
        }else if(tool==Tool::Path&&canPath()){
            auto& r=*route();
            if(r.points.size()>=MapLayout::maxWaypoints){message("单条路线最多 128 个点。",true);return;}
            if(tooClose(p,int(r.points.size()))){message("路径点太近，环线会自动回到起点。",true);return;}
            checkpoint();r.points.push_back(p);node=int(r.points.size())-1;
            if(node==1&&!r.kph)r.kph=info(r.kind).speed;
            ensureVisible();message("右键或回车结束走线。拖动节点可微调。");
        }
    }
    void changeType(int idx){
        if(!route()||idx<0||idx>=int(std::size(types))||route()->kind==types[idx].kind)return;
        if(types[idx].kind==Unit::Laser&&route()->points.size()>1){
            message("镭射指示器仅支持固定点。请另行放置或先删去多余路径点。",true);return;
        }
        checkpoint();auto& r=*route();palette=idx;tool=Tool::Pick;r.kind=types[idx].kind;
        r.kph=std::min(r.kph,speedLimit(r.kind));
    }
    void remove(bool whole){
        if(!route())return;
        if(!whole&&route()->points.size()>2){
            auto& r=*route();const auto n=int(r.points.size());
            if(((node>0&&node+1<n)||(r.loop&&n>3))&&
               (r.points[(node+n-1)%n]-r.points[(node+1)%n]).length()<=.20){
                message("移除后相邻路径点将重合，请先移动其中一点。",true);return;
            }
        }
        checkpoint();auto& v=plan().routes;
        if(whole||route()->points.size()==1){
            v.erase(v.begin()+selected);choose(std::min(selected,int(v.size())-1));message("已移除部署。可撤销。");
        }else{
            auto& r=*route();r.points.erase(r.points.begin()+node);
            if(r.points.size()<3)r.loop=false;
            if(r.points.size()==1)r.kph=0.;
            choose(selected,std::min(node,int(r.points.size())-1));
            message("已移除路径点。");
        }
    }
    void duplicate(){
        if(!route()||plan().routes.size()>=MapLayout::maxRoutes){message("无法新增部署。",true);return;}
        auto copy=*route();bool ok=false;
        for(Vec3 d:std::array<Vec3,4>{Vec3{0.,16.,0.},Vec3{0.,-16.,0.},Vec3{16.,0.,0.},Vec3{-16.,0.,0.}}){
            copy=*route();ok=true;
            for(auto& p:copy.points){
                p+=d;p.z=ground().sample(p.x,p.y);ok&=ground().placeable(p,false);
            }
            if(ok)break;
        }
        if(!ok){message("附近没有可放置复制点的陆地。",true);return;}
        checkpoint();plan().routes.push_back(copy);choose(int(plan().routes.size())-1);
    }
    Hit pick(P p)const{
        for(auto h=hits.rbegin();h!=hits.rend();++h)if(NSPointInRect(p,h->bounds))return *h;
        return {};
    }
    std::pair<int,int> at(P p){
        std::pair<int,int> found{-2,0};double best=16.;
        auto consider=[&](Vec3 v,int id,int k){
            auto q=screen(v);auto d=std::hypot(p.x-q.x,p.y-q.y);
            if(d<best){best=d;found={id,k};}
        };
        consider(plan().start,-1,0);
        for(int i=0;i<int(plan().routes.size());++i){
            const auto& r=plan().routes[i];consider(r.points.front(),i,0);
            if(i==selected)for(int k=1;k<int(r.points.size());++k)consider(r.points[k],i,k);
        }
        return found;
    }
    void slider(const Hit& h,P p){
        const double t=sat((p.x-h.bounds.origin.x)/h.bounds.size.width);
        if(h.key==Key::Height)plan().altitude=50.+5.*std::round(210.*t);
        if(h.key==Key::Heading)(route()?route()->yaw:plan().yaw)=rad*std::round(359.*t);
        if(route()){
            if(h.key==Key::Speed)route()->kph=std::round(t*speedLimit(route()->kind));
            if(h.key==Key::Delay)route()->respawn=std::round(t*300.);
        }
    }
};
bool slider(Key k){return k==Key::Speed||k==Key::Heading||k==Key::Height||k==Key::Delay;}
} // namespace air_maplab::ui
