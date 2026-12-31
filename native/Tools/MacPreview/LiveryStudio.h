// Airshift · Mac native hangar editor. This header is included after Preview.
#pragma once
#include "LiveryFiles.h"
#include "LiveryStage.h"
namespace air_studio {
using namespace air_livery;
constexpr double W=1168.,H=696.;
constexpr NSRect rect(double l,double t,double w,double h){return {{l,t},{w,h}};}
constexpr NSRect stageArea=rect(206,137,632,351),fileArea=rect(868,126,262,80);
constexpr unsigned base=0x091319,panel=0x101f29,rail=0x172b36,line=0x2b414b,
    pearl=0xe5f2f4,quiet=0x9fb5bf,muted=0x66808d,mint=0x69ffd2,teal=0x25ddb1,
    dim=0x153c3a,warm=0xffbf6b,danger=0xff977d;
inline NSColor* ink(unsigned c,double alpha=1.){
    return [NSColor colorWithSRGBRed:(c>>16)/255. green:(c>>8&255)/255. blue:(c&255)/255. alpha:alpha];
}
inline void fill(NSRect r,unsigned colour,double alpha=1.){
    [ink(colour,alpha) setFill];NSRectFill(r);
}
inline void stroke(NSRect r,unsigned colour,double alpha=1.,double width=1.){
    auto* p=[NSBezierPath bezierPathWithRect:NSInsetRect(r,.5,.5)];
    [ink(colour,alpha) setStroke];p.lineWidth=width;[p stroke];
}
inline void segment(double x,double y,double u,double v,unsigned colour,double width=1.,double alpha=1.){
    auto* path=[NSBezierPath bezierPath];
    [path moveToPoint:NSMakePoint(x,y)];[path lineToPoint:NSMakePoint(u,v)];
    path.lineWidth=width;[ink(colour,alpha) setStroke];[path stroke];
}
inline void ball(double x,double y,double radius,unsigned c,double a=1.){
    [ink(c,a) setFill];[[NSBezierPath bezierPathWithOvalInRect:rect(x-radius,y-radius,2*radius,2*radius)] fill];
}
inline void gradient(NSRect r,unsigned c1,unsigned c2,double angle=90.){
    auto* g=[[NSGradient alloc] initWithStartingColor:ink(c1) endingColor:ink(c2)];
    [g drawInRect:r angle:angle];
}
inline void label(NSString* t,double x,double y,double size,unsigned colour=pearl,double align=0.,bool bold=false,bool mono=false,double width=0.){
    t=air_copy::label(t);
    NSFontWeight weight=bold?NSFontWeightSemibold:NSFontWeightMedium;
    auto* face=mono?[NSFont monospacedSystemFontOfSize:size weight:weight]:[NSFont systemFontOfSize:size weight:weight];
    auto* style=[NSMutableParagraphStyle new];
    style.lineBreakMode=NSLineBreakByTruncatingTail;
    style.alignment=align==1.?NSTextAlignmentRight:align==.5?NSTextAlignmentCenter:NSTextAlignmentLeft;
    auto* a=@{NSFontAttributeName:face,NSForegroundColorAttributeName:ink(colour),NSParagraphStyleAttributeName:style};
    const auto w=width>0.?width:std::ceil([t sizeWithAttributes:a].width)+2.;
    [t drawInRect:rect(std::round(x-align*w),std::round(y),w,std::ceil(size*1.8+1.)) withAttributes:a];
}
inline void middle(NSString* t,NSRect r,double size,unsigned colour=pearl,bool bold=false){
    label(t,NSMidX(r),NSMidY(r)-size*.67,size,colour,.5,bold,false,r.size.width-5.);
}
inline void motif(double px,double py,double w,unsigned c){
    for(int i=0;i<3;++i){
        const auto s=(1.-i*.22)*w*.5;
        segment(px-s,py+4.*i+s*.65,px,py+4.*i,c,1.75);
        segment(px,py+4.*i,px+s,py+4.*i+s*.65,c,1.75);
    }
}
inline void brackets(NSRect r,double n,unsigned c){
    for(double dx:{-1.,1.})for(double dy:{-1.,1.}){
        const double px=NSMidX(r)+dx*r.size.width*.5,py=NSMidY(r)+dy*r.size.height*.5;
        segment(px,py,px-dx*n,py,c,1.25);segment(px,py,px,py-dy*n,c,1.25);
    }
}
inline void checkmark(double x,double y,unsigned c){
    segment(x-4.,y,x-1.,y+3.,c,1.85);segment(x-1.,y+3.,x+5.,y-4.,c,1.85);
}
enum ID {
    None=0,Close,Apply,Restore,Cancel,Discard,Accept,Undo,Redo,Import,Reuse,Mirror,FlipX,FlipY,Show,
    Centre,Fit,FaceDefault,Viewport,ResetCamera,ThreeD,Compare,ZoomOut,ZoomIn,Original,Resize,Spin,
    Slot=100,Face=200,Param=300
};
struct Hit{NSRect r;int id;};
struct Snapshot {int k,f;Design d;bool clear;};
struct History {
    std::vector<Snapshot> undo,redo;
    void trim(){
        // Bound retained GPU images in addition to bounding transform edits.
        size_t unique=0;std::set<const air_livery::Picture*> seen;
        for(auto i=undo.rbegin();i!=undo.rend();++i){
            if(i->d.art&&seen.insert(i->d.art.get()).second)++unique;
            if(unique>3||std::distance(undo.rbegin(),i)>=48){undo.erase(undo.begin(),i.base());break;}
        }
    }
};
inline constexpr double low[5]={.025,-1.25,-1.25,-180.,0.};
inline constexpr double high[5]={3.,1.25,1.25,180.,1.};
inline constexpr double Layer::*parameter[5]={&Layer::size,&Layer::dx,&Layer::dy,&Layer::angle,&Layer::opacity};
inline NSRect railRect(int i){return rect(868,317+i*44,262,16);}
inline NSRect tab(int i){return rect(218.+102.*i,554.,98.,45.);}
inline NSRect item(int i){return rect(29.,i<4?130.+42.*i:345.+42.*(i-4),156.,40.);}
inline NSString* format(int i,double n){
    if(i==3)return [NSString stringWithFormat:@"%+.0f°",std::abs(n)<.5?0.:n];
    if(i==1||i==2)return [NSString stringWithFormat:@"%+.1f%%",std::abs(n)<.0005?0.:n*100.];
    return [NSString stringWithFormat:@"%.1f%%",n*100.];
}
struct Session {
    Preview* video=nullptr;
    fs::path folder;
    std::array<Design,fleet> pending;
    std::array<bool,fleet> clear{};
    std::array<int,fleet> selected{};
    std::weak_ptr<air_livery::Picture> recent;
    Stage stage;
    History history;
    std::vector<Hit> buttons;
    NSString* message=nil;
    int k=0,f=0,hover=None,drag=None;
    bool changed=true,draggingFile=false,comparing=false,confirm=false,error=false,right=false;
    NSPoint down{},anchor{},mouse{-9999,-9999};
    double baseYaw=0.,baseTilt=0.,startAngle=0.,startRadius=0.;
    Snapshot captured{};
    int wheelModel=-1,wheelFace=-1;
    double wheelTime=0.;
    void begin(Preview& source,const fs::path& profile,int start){
        video=&source;folder=profile;
        selected[0]=2; // The broad upper wing is the most legible surface for a jet.
        for(int i=0;i<fleet;++i){
            pending[i]=video->livery.active[i].design;
            const auto& d=pending[i];
            if(d.art){
                recent=d.art;
                for(int side=0;side<sides;++side)if(d.layer[side].active){selected[i]=side;break;}
            }
        }
        select(start,selected[start]);stage.orbit=true;stage.yaw=131.;stage.tilt=-18.;
    }
    void select(int unit,int face){
        k=unit;f=face;selected[k]=f;changed=true;stage.face(f);stage.zoom=1.;
        message=nil;error=false;
    }
    Design& design(){return pending[k];}
    Layer& layer(){return design().layer[f];}
    Shape& shape(){return video->livery.shape[k];}
    bool dirty(int i)const{return clear[i]||!(pending[i]==video->livery.active[i].design);}
    int count()const{int n=0;for(int i=0;i<fleet;++i)n+=dirty(i);return n;}
    Snapshot snapshot()const{return {k,f,pending[k],clear[k]};}
    void record(const Snapshot& s){
        if(s.d==pending[s.k]&&s.clear==clear[s.k])return;
        history.redo.clear();history.undo.push_back(s);
        history.trim();
        message=nil;error=false;changed=true;wheelTime=0.;
    }
    void stepHistory(bool forward){
        auto& next=forward?history.redo:history.undo;
        auto& prev=forward?history.undo:history.redo;
        if(next.empty())return;
        const auto target=next.back();next.pop_back();
        select(target.k,target.f);prev.push_back(snapshot());
        pending[k]=target.d;clear[k]=target.clear;
        if(design().art)recent=design().art;
        wheelTime=0.;
    }
    Layer placement(int side,const air_livery::Picture& pic){
        // Inscription lanes measured in the workshop's exterior coordinates,
        // avoiding wheel wells, windscreens and the open end of a cargo ramp.
        // Bounds affect the initial suggestion only. All tools remain free.
        constexpr double along[fleet]={.11,-.155,-.12,-.066,.012,.06,.0,.03,-.06,.02};
        constexpr double down[fleet]={.065,.03,.112,.172,.112,.15,.11,.145,.09,.139};
        constexpr double span[fleet]={.256,.18,.21,.195,.246,.271,.245,.259,.238,.234};
        auto& sh=shape();
        Layer l;l.active=true;
        double width=sh.width(side)*.64,height=sh.height(side)*.58;
        if(side<=1){
            l.dx=along[k]*(side==0?1.:-1.);l.dy=down[k];
            width=sh.width(side)*span[k];height=sh.height(side)*(k>=4?.19:.29);
        }else if(side==2||side==3){
            l.dy=(k==0?.11:k>=4?-.19:0.);
            width=sh.width(side)*(k==0?.47:.7);height=sh.height(side)*.38;
        }else if(k>=4){
            l.dy=down[k]-.028;
            width=sh.width(side)*.48;height=sh.height(side)*.138;
        }
        l.size=clamp(std::min(width/std::min(1.,pic.aspect()),height*std::max(1.,pic.aspect()))/sh.span(side),.025,3.);
        return l;
    }
    void setPicture(std::shared_ptr<air_livery::Picture> pic){
        if(!pic)return;
        const auto before=snapshot();
        auto& d=design();
        if(!d.art){
            for(int i=0;i<sides;++i){d.layer[i]=placement(i,*pic);d.layer[i].active=false;}
        }
        d.art=pic;recent=pic;d.layer[f].active=true;d.sync(f);stage.face(f);stage.zoom=1.;
        record(before);
        message=@"图片已就位。拖动改变位置，滚轮调整大小。";
    }
    void restore(){
        if(!design().art&&!video->livery.issue[k])return;
        auto before=snapshot();design()={};clear[k]=video->livery.issue[k];
        record(before);
        message=@"本载具已预览原厂涂装。应用后生效，可撤销。";
    }
    bool commit(){
        try{
            for(int i=0;i<fleet;++i)if(dirty(i)){
                save(*video,folder,i,pending[i]);clear[i]=false;
            }
            changed=true;message=@"已应用并保存在本机，机库和训练会使用新涂装。";error=false;
            return true;
        }catch(const std::exception& e){
            message=@"未能保存全部涂装，请检查本机空间和目录权限。";error=true;
            return false;
        }
    }
    void update(){
        if(!changed)return;
        changed=false;
        try{stage.draw(*video,k,comparing?Design{}:design(),1264,702);}
        catch(const std::exception& e){
            stage.picture=nil;message=@"预览暂不可用，请重新打开涂装工坊。";error=true;
        }
    }
    void add(NSRect r,int id){buttons.push_back({r,id});}
    int hit(NSPoint p)const{
        for(auto i=buttons.rbegin();i!=buttons.rend();++i)if(NSPointInRect(p,i->r))return i->id;
        return None;
    }
    void button(NSRect r,NSString* title,int id,bool active=false,bool enabled=true,bool solid=false,double size=13.){
        bool hot=hover==id&&enabled;
        unsigned bg=solid&&enabled?hot?0x95ffdf:mint:active?dim:hot?0x284450:rail;
        unsigned text=enabled?solid?base:active?mint:pearl:muted;
        fill(r,bg,enabled?1.:.55);
        if(active||hot)stroke(r,solid?0xffffff:mint,hot?.8:.54);
        middle(title,r,size,text,solid||active);
        if(enabled)add(r,id);
    }
    void toggle(NSRect r,NSString* title,int id,bool active,bool enabled){
        const bool hot=enabled&&hover==id;
        auto bg=rect(r.origin.x,NSMidY(r)-7.,14,14);
        fill(bg,active&&enabled?mint:rail);
        stroke(bg,enabled?active||hot?mint:muted:line);
        if(active&&enabled)checkmark(NSMidX(bg),NSMidY(bg),base);
        label(title,r.origin.x+21.,NSMidY(r)-9.,13.,enabled?hot?mint:pearl:muted);
        if(enabled)add(r,id);
    }
    void top(){
        fill(rect(0,0,W,H),base);
        fill(rect(0,0,W,68),0x0e1c24);
        segment(0,67.5,W,67.5,line);
        motif(39,24,32,mint);
        label(@"AIRSHIFT",67,21,19,pearl,0,true);
        segment(184,19,175,48,teal,1.35);
        label(@"涂装工坊",204,19,22,pearl,0,true);
        const int edits=count();
        if(edits){
            ball(335.,34.,3.,warm);
            label([NSString stringWithFormat:@"%d 项未保存",edits],348.,24.,13.,warm);
        }else label(@"已同步至本机",330.,24.,13.,quiet);
        button(rect(886.,15.,92.,37.),@"↶  撤销",Undo,false,!history.undo.empty());
        button(rect(984.,15.,92.,37.),@"↷  重做",Redo,false,!history.redo.empty());
        auto r=rect(W-62.,15.,42.,37.);
        add(r,Close);
        if(hover==Close)fill(r,0x653332);
        for(int dy:{1,-1})segment(NSMidX(r)-6.,NSMidY(r)-6.*dy,NSMidX(r)+6.,NSMidY(r)+6.*dy,pearl,1.5);
    }
    void fleetList(){
        fill(rect(20,86,174,526),panel);stroke(rect(20,86,174,526),line);
        label(@"飞行载具",37.,100.,13.,quiet,0,true);label(@"04",172.,100.,12.,muted,1.,true,true);
        segment(36.,308.,178.,308.,line);
        label(@"地面载具",37.,318.,13.,quiet,0,true);label(@"06",172.,318.,12.,muted,1.,true,true);
        for(int i=0;i<fleet;++i){
            auto r=item(i);bool chosen=k==i,hot=hover==Slot+i;
            add(r,Slot+i);
            if(chosen||hot)fill(r,chosen?dim:rail);
            if(chosen)fill(rect(r.origin.x,r.origin.y,2.5,r.size.height),mint);
            label([NSString stringWithFormat:@"%02d",i+1],NSMinX(r)+10.,NSMinY(r)+12.,12.,chosen?mint:muted,0.,true,true);
            label(NS(names[i]),NSMinX(r)+36.,NSMinY(r)+10.,14.,chosen?mint:pearl,0.,true);
            if(video->livery.issue[i]&&!clear[i]&&!pending[i].art)ball(NSMaxX(r)-13.,NSMidY(r),3.3,danger);
            else if(dirty(i))ball(NSMaxX(r)-13.,NSMidY(r),3.,warm);
            else if(pending[i].painted())checkmark(NSMaxX(r)-13.,NSMidY(r),teal);
        }
    }
    void canvas();
    void inspector();
    void footer();
    void prompt();
    void ui(){buttons.clear();update();top();fleetList();canvas();inspector();footer();if(confirm)prompt();}
    NSPoint imageCentre(){
        auto& s=shape();auto a=axes[f];auto& l=layer();
        return stage.project(stageArea,s.center+a.across*(l.dx*s.width(f))-a.up*(l.dy*s.height(f)));
    }
    bool action(int id);
    void start(NSPoint p,bool alternate,bool twice);
    void move(NSPoint p);
    void end();
    void scroll(double amount,double time,bool camera);
};
} // namespace air_studio
namespace air_studio {
inline void Session::canvas(){
    const bool photo=design().art!=nullptr;
    auto board=rect(206,86,632,445);
    fill(board,panel);stroke(board,line);
    label(NS(names[k]),224.,97.,19.,pearl,0.,true);
    label(NS(titles[k]),344.,101.,13.,quiet);
    button(rect(559,97,72,29),@"三维",ThreeD,stage.orbit);
    button(rect(637,97,74,29),@"归位",ResetCamera);
    button(rect(717,97,103,29),@"按住看原厂",Compare,comparing,photo);
    auto r=stageArea;
    add(r,Viewport);
    gradient(r,0x142b36,0x1e3841);
    [NSGraphicsContext saveGraphicsState];
    NSRectClip(r);
    const double cx=NSMidX(r),cy=NSMidY(r);
    NSGradient* spot=[[NSGradient alloc] initWithStartingColor:ink(0x88b7c6,.45) endingColor:ink(0x233f48,.0)];
    [spot drawInRect:r relativeCenterPosition:NSMakePoint(-.1,-.12)];
    for(int i=-11;i<=11;++i){
        const double x=cx+32.*i,y=cy+32.*i;
        segment(x,NSMinY(r),x,NSMaxY(r),0xb0d5dc,.7,i?.074:.17);
        segment(NSMinX(r),y,NSMaxX(r),y,0xb0d5dc,.7,i?.074:.17);
    }
    for(int i=-10;i<=10;++i){
        segment(cx+i*27.,NSMinY(r),cx+i*27.,NSMinY(r)+(i%5?4.:8.),quiet,1.,.43);
        segment(cx+i*27.,NSMaxY(r),cx+i*27.,NSMaxY(r)-(i%5?4.:8.),quiet,1.,.43);
    }
    if(stage.picture)[stage.picture drawInRect:r fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
                                  fraction:1. respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationHigh)}];
    else middle(@"未能载入模型",r,17.,danger);
    brackets(NSInsetRect(r,13,13),13.,quiet);
    if(comparing){
        const auto tag=rect(cx-47.,NSMinY(r)+16.,94.,27.);
        fill(tag,base,.8);middle(@"原厂外观",tag,13.,pearl,true);
    }
    auto& l=layer();
    if(photo&&l.active&&!comparing&&!stage.orbit&&stage.picture){
        const auto center=imageCentre();
        const double px=stage.density*r.size.width/stage.width;
        const double w=shape().decalWidth(design(),f)*px,h=w/design().art->aspect();
        const double angle=l.angle*rad;
        auto at=[&](double x,double y){return NSMakePoint(center.x+x*std::cos(angle)-y*std::sin(angle),
                                                      center.y+x*std::sin(angle)+y*std::cos(angle));};
        const auto cool=(NSPointInRect(mouse,r)||drag>0)?mint:quiet;
        auto edge=[&](NSPoint a,NSPoint b){
            segment(a.x,a.y,b.x,b.y,base,2.6,.46);segment(a.x,a.y,b.x,b.y,cool,1.,.82);
        };
        for(int sign:{1,-1}){
            edge(at(-w*.5,h*.5*sign),at(w*.5,h*.5*sign));
            edge(at(w*.5*sign,-h*.5),at(w*.5*sign,h*.5));
        }
        const auto stem=at(0.,-h*.5),tip=at(0.,-h*.5-23.);
        edge(stem,tip);
        auto handle=[&](NSPoint p,int code){
            if(!NSPointInRect(p,NSInsetRect(r,6.,6.)))return;
            auto focus=hover==code||drag==code;
            if(code==Spin){
                ball(p.x,p.y,6.,base);ball(p.x,p.y,5.,focus?mint:pearl);ball(p.x,p.y,2.8,dim);
            }else{
                fill(rect(p.x-4.5,p.y-4.5,9,9),base);
                fill(rect(p.x-3.5,p.y-3.5,7,7),focus?mint:pearl);
            }
            add(rect(p.x-8,p.y-8,16,16),code);
        };
        for(double v:{-1.,1.})for(double u:{-1.,1.})handle(at(w*.5*u,h*.5*v),Resize);
        handle(tip,Spin);
        if(drag==Viewport||drag==Resize||drag==Spin){
            segment(center.x-7.,center.y,center.x+7.,center.y,mint,1.4);
            segment(center.x,center.y-7.,center.x,center.y+7.,mint,1.4);
        }
    }
    [NSGraphicsContext restoreGraphicsState];
    const bool direct=photo&&l.active&&!stage.orbit;
    NSString* hint=direct?@"左拖移动    右拖环视    滚轮缩放贴图":
                  !photo?@"拖入一张图片，或点右侧导入。拖动可环视。":
                  stage.orbit?@"拖动环视，点下方投影面继续编辑。":@"这一面尚未贴图，点击机身或开启投影。";
    label(hint,224.,500.,12.,quiet);
    button(rect(686.,495.,32.,28.),@"−",ZoomOut,false,stage.zoom>.62, false,16.);
    label([NSString stringWithFormat:@"%.0f%%",stage.zoom*100.],753.,501.,12.,pearl,.5,true,true);
    button(rect(788.,495.,32.,28.),@"+",ZoomIn,false,stage.zoom<2.65,false,16.);
    fill(rect(206,542,632,70),panel);stroke(rect(206,542,632,70),line);
    for(int i=0;i<sides;++i){
        auto area=tab(i);bool here=f==i;
        button(area,NS(faceNames[i]),Face+i,here,true,false,14.);
        if(here)fill(rect(NSMinX(area),NSMaxY(area)-2,area.size.width,2.),mint);
        if(design().art&&design().layer[i].active)ball(NSMaxX(area)-12.,NSMinY(area)+12.,2.5,mint);
    }
}
inline void Session::inspector(){
    const auto& d=design();
    const auto& l=layer();
    const bool exists=bool(d.art);
    const bool active=exists&&l.active;
    fill(rect(850,86,298,526),panel);stroke(rect(850,86,298,526),line);
    label(@"涂装图片",868.,99.,14.,pearl,0.,true);
    auto old=recent.lock();
    if(old&&old!=d.art){
        label(@"使用上张",1130.,99.,12.,hover==Reuse?pearl:mint,1.,true);add(rect(1048,91,84,33),Reuse);
    }else label(@"仅保存在本机",1130.,101.,11.,quiet,1.);
    const bool hot=draggingFile||hover==Import;
    const auto r=fileArea;
    add(r,Import);fill(r,hot?dim:0x0c1921);
    if(exists){
        stroke(r,hot?mint:line);
        auto box=rect(879,136,75,60);
        for(int i=0;i<10;++i)for(int j=0;j<8;++j)
            fill(rect(879+i*7.5,136+j*7.5,7.5,7.5),(i+j)%2?0x253946:0x304652);
        const auto factor=std::min(box.size.width/d.art->pixels.width,box.size.height/d.art->pixels.height);
        const auto w=d.art->pixels.width*factor,h=d.art->pixels.height*factor;
        [d.art->icon drawInRect:rect(NSMidX(box)-w*.5,NSMidY(box)-h*.5,w,h) fromRect:NSZeroRect
                        operation:NSCompositingOperationSourceOver fraction:1. respectFlipped:YES hints:nil];
        label(@"更换图片   ↗",971.,143.,14.,mint,0.,true);
        label([NSString stringWithFormat:@"%ld × %ld",long(d.art->pixels.width),long(d.art->pixels.height)],
               971.,170.,12.,quiet,0.,true,true);
    }else{
        stroke(r,hot?mint:0x37505c);
        brackets(NSInsetRect(r,1.,1.),6.,hot?mint:muted);
        segment(893.,165.,913.,165.,teal,1.85);segment(903.,155.,903.,175.,teal,1.85);
        label(@"导入或拖入图片",937.,142.,15.,mint,0.,true);
        label(@"PNG / JPEG  ·  48 MB 以内",937.,168.,12.,quiet);
    }
    label([NSString stringWithFormat:@"%@投影",NS(faceNames[f])],868.,218.,14.,pearl,0.,true);
    toggle(rect(1060,212,72,33),@"贴上",Show,l.active,exists);
    toggle(rect(868,248,96,34),@"同步左右",Mirror,d.link,exists&&f<=1);
    button(rect(974,248,75,32),@"水平翻转",FlipX,l.uFlip,active,false,12.);
    button(rect(1055,248,75,32),@"垂直翻转",FlipY,l.vFlip,active,false,12.);
    constexpr const char* labels[]={"大小","横向位置","纵向位置","旋转","不透明度"};
    for(int i=0;i<5;++i){
        auto rr=railRect(i);
        const double y=NSMidY(rr);
        double val=l.*parameter[i];
        const auto norm=[&](double v){return (v-low[i])/(high[i]-low[i]);};
        double thumb=NSMinX(rr)+norm(val)*rr.size.width;
        double zero=NSMinX(rr)+(i>=1&&i<=3?norm(0.):0.)*rr.size.width;
        label(NS(labels[i]),868.,y-28.,12.,active?quiet:muted);
        label(format(i,val),1130.,y-28.,12.,active?pearl:muted,1.,true,true);
        fill(rect(868.,y-1.5,262.,3.),line);
        if(i>=1&&i<=3)fill(rect(zero-.5,y-5,1,10),muted);
        fill(rect(std::min(zero,thumb),y-1.5,std::abs(thumb-zero),3.),active?teal:muted);
        bool over=hover==Param+i||drag==Param+i;
        ball(thumb,y,over?7.:5.5,active?mint:muted);
        if(active)add(NSInsetRect(rr,-4.,-4.),Param+i);
    }
    segment(868.,523.,1130.,523.,line);
    button(rect(868.,538.,66.,33.),@"居中",Centre,false,active);
    button(rect(940.,538.,66.,33.),@"铺满",Fit,false,active);
    button(rect(1012.,538.,118.,33.),@"重置这一面",FaceDefault,false,exists);
    label(exists?@"双击滑轨恢复该项默认值":@"建议使用透明背景的图案",868.,581.,12.,quiet);
}
inline void Session::footer(){
    fill(rect(0,630,W,66),0x0e1c24);segment(0,630,W,630,line);
    button(rect(20,642,148,42),@"还原本载具",Restore,false,design().art||video->livery.issue[k]);
    NSString* note=message;
    unsigned tone=error?danger:quiet;
    if(!note&&video->livery.issue[k]&&!clear[k]){
        note=@"旧涂装文件无法读取。可更换图片或还原本载具。";tone=danger;
    }
    if(!note)note=@"每辆载具可用一张图片，六个面独立设置。应用后可在机库与训练中查看。";
    label(note,192.,654.,13.,tone,0.,false,false,697.);
    button(rect(904.,642.,82.,42.),@"返回",Close);
    button(rect(994.,642.,154.,42.),@"应用涂装   ⌘S",Apply,false,count()>0,true,14.);
}
inline void Session::prompt(){
    buttons.clear();
    fill(rect(0,0,W,H),0x01090c,.76);
    auto box=rect(W*.5-242,H*.5-101,484,202);
    fill(box,panel);stroke(box,line);fill(rect(NSMinX(box),NSMinY(box),3,202),mint);
    label(@"还有未应用的涂装",W*.5,H*.5-74,21.,pearl,.5,true);
    label(error?@"未能保存全部涂装，请返回检查。":@"要保存这些修改并返回机库吗？",W*.5,H*.5-23.,14.,error?danger:quiet,.5);
    button(rect(W*.5-210.,H*.5+27.,130.,45.),@"继续编辑",Cancel);
    button(rect(W*.5-65.,H*.5+27.,130.,45.),@"放弃修改",Discard);
    button(rect(W*.5+80.,H*.5+27.,130.,45.),@"应用并返回",Accept,false,true,true);
}
} // namespace air_studio
namespace air_studio {
inline bool Session::action(int id){
    if(confirm){
        if(id==Cancel||id==Close){confirm=false;error=false;return false;}
        return id==Discard||(id==Accept&&commit());
    }
    if(id==Close){confirm=count()!=0;error=false;return !confirm;}
    if(id==Apply){if(count())commit();return false;}
    if(id==Undo||id==Redo){stepHistory(id==Redo);return false;}
    if(id==Reuse){setPicture(recent.lock());return false;}
    if(id==Restore){restore();return false;}
    if(id>=Slot&&id<Slot+fleet){select(id-Slot,selected[id-Slot]);return false;}
    if(id>=Face&&id<Face+sides){
        const int which=id-Face;select(k,which);
        if(design().art&&!layer().active){
            const auto before=snapshot();
            layer().active=true;design().sync(f);record(before);
        }
        return false;
    }
    if(id==ThreeD||id==ResetCamera){
        stage.zoom=1.;
        if(id==ThreeD){stage.orbit=true;stage.yaw=(f==1||f==4)?-132.:132.;stage.tilt=-18.;}
        else stage.face(f);
        changed=true;return false;
    }
    if(id==ZoomIn||id==ZoomOut){
        stage.zoom=clamp(stage.zoom*(id==ZoomIn?1.24:1./1.24),.62,2.65);
        changed=true;return false;
    }
    if(!design().art)return false;
    const auto before=snapshot();auto& d=design();auto& l=layer();
    switch(id){
        case Show:l.active=!l.active;if(l.active)stage.face(f);break;
        case Mirror:d.link=!d.link;break;
        case FlipX:l.uFlip=!l.uFlip;break;
        case FlipY:l.vFlip=!l.vFlip;break;
        case Centre:l.dx=l.dy=0.;stage.face(f);break;
        case Fit:{
            const auto ratio=d.art->aspect();
            const auto w=shape().width(f),h=shape().height(f);
            l.dx=l.dy=l.angle=0.;
            l.size=clamp(1.015*std::max(w/std::min(ratio,1.),h*std::max(ratio,1.))/shape().span(f),.025,3.);
            stage.face(f);break;
        }
        case FaceDefault:l=placement(f,*d.art);stage.face(f);break;
        default:return false;
    }
    d.sync(f);record(before);changed=true;return false;
}
inline void Session::start(NSPoint p,bool alternate,bool twice){
    mouse=p;
    const int id=hit(p);
    if(confirm)return;
    if(alternate){if(!NSPointInRect(p,stageArea))return;drag=Viewport;}
    else if(id==Viewport||id==Resize||id==Spin||id==Compare||(id>=Param&&id<Param+5))drag=id;
    else return;
    down=p;captured=snapshot();baseYaw=stage.yaw;baseTilt=stage.tilt;
    right=alternate||stage.orbit||!design().art;
    if(drag==Compare){comparing=true;changed=true;return;}
    if(drag>=Param){
        if(twice){
            const int i=drag-Param;layer().*parameter[i]=placement(f,*design().art).*parameter[i];design().sync(f);
            record(captured);drag=None;captured={};return;
        }
        move(p);return;
    }
    if(right)return;
    if(!layer().active){
        layer().active=true;design().sync(f);changed=true;
        const auto projected=stage.project(stageArea,shape().center);
        const double pixels=stage.density*stageArea.size.width/stage.width;
        layer().dx=clamp((p.x-projected.x)/(shape().width(f)*pixels),-1.25,1.25);
        layer().dy=clamp((p.y-projected.y)/(shape().height(f)*pixels),-1.25,1.25);
        design().sync(f);
    }
    anchor=imageCentre();
    startAngle=std::atan2(p.y-anchor.y,p.x-anchor.x);
    startRadius=std::max(std::hypot(p.y-anchor.y,p.x-anchor.x),1.);
}
inline void Session::move(NSPoint p){
    mouse=p;
    if(drag==None||drag==Compare||confirm)return;
    if(drag==Viewport&&right){
        stage.yaw=baseYaw;stage.tilt=baseTilt;
        stage.turn(p.x-down.x,p.y-down.y);
        changed=true;return;
    }
    if(!design().art)return;
    auto& l=layer();const auto& initial=captured.d.layer[f];
    if(drag>=Param){
        int i=drag-Param;
        auto area=railRect(i);
        const double t=sat((p.x-NSMinX(area))/area.size.width);
        double value=mix(low[i],high[i],t);
        if(i>=1&&i<=3&&std::abs(t-.5)<.013)value=0.;
        l.*parameter[i]=value;
    }else if(drag==Resize){
        const double scale=std::hypot(p.y-anchor.y,p.x-anchor.x)/startRadius;
        l.size=clamp(initial.size*scale,low[0],high[0]);
    }else if(drag==Spin){
        double theta=std::atan2(p.y-anchor.y,p.x-anchor.x)-startAngle;
        l.angle=std::remainder(initial.angle+theta/rad,360.);
        const double snap=std::round(l.angle/45.)*45.;
        if(std::abs(l.angle-snap)<2.)l.angle=snap;
    }else if(drag==Viewport){
        const auto projected=stage.project(stageArea,shape().center);
        const double pixels=stage.density*stageArea.size.width/stage.width;
        l.dx=clamp((anchor.x-projected.x+p.x-down.x)/(shape().width(f)*pixels),low[1],high[1]);
        l.dy=clamp((anchor.y-projected.y+p.y-down.y)/(shape().height(f)*pixels),low[2],high[2]);
        if(std::abs(l.dx)<.005)l.dx=0.;
        if(std::abs(l.dy)<.005)l.dy=0.;
    }
    design().sync(f);changed=true;
}
inline void Session::end(){
    if(drag==Compare){comparing=false;changed=true;}
    else if(drag!=None&&captured.k==k)record(captured);
    drag=None;captured={};right=false;
}
inline void Session::scroll(double amount,double time,bool camera){
    if(confirm||drag!=None||amount==0.)return;
    if(camera||stage.orbit||!design().art||!layer().active){
        stage.zoom=clamp(stage.zoom*std::exp(amount),.62,2.65);changed=true;return;
    }
    const auto before=snapshot();
    layer().size=clamp(layer().size*std::exp(amount),low[0],high[0]);
    design().sync(f);
    if(time-wheelTime>.38||k!=wheelModel||f!=wheelFace)record(before);
    wheelTime=time;wheelModel=k;wheelFace=f;changed=true;
}
} // namespace air_studio

@interface ASLiveryCanvas : NSView<NSDraggingDestination>{
@public
    air_studio::Session studio;
    NSTrackingArea* tracking;
    BOOL choosing;
}
- (void)useFile:(NSURL*)url;
- (void)selectAction:(int)action;
@end

@implementation ASLiveryCanvas
- (BOOL)isFlipped{return YES;}
- (BOOL)acceptsFirstResponder{return YES;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
- (BOOL)isOpaque{return YES;}
- (instancetype)initWithFrame:(NSRect)frame {
    self=[super initWithFrame:frame];
    if(self){
        self.bounds=NSMakeRect(0,0,air_studio::W,air_studio::H);
        [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
    }
    return self;
}
- (void)updateTrackingAreas{
    if(tracking)[self removeTrackingArea:tracking];
    tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
                    options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
                    owner:self userInfo:nil];
    [self addTrackingArea:tracking];[super updateTrackingAreas];
}
- (void)drawRect:(NSRect)dirty{
    @autoreleasepool {studio.ui();}
}
- (void)useFile:(NSURL*)url{
    if(studio.confirm||!url)return;
    try{
        auto img=air_livery::decode(*studio.video,air_livery::localFile(url,air_livery::maxImageFile));
        studio.setPicture(std::move(img));
    }catch(const std::exception& e){
        studio.message=NS(e.what());studio.error=true;
    }
    [self setNeedsDisplay:YES];
}
- (void)chooseImage{
    if(choosing||studio.confirm)return;
    choosing=YES;
    NSOpenPanel* open=[NSOpenPanel openPanel];
    open.allowsMultipleSelection=NO;open.canChooseDirectories=NO;open.canChooseFiles=YES;
    open.resolvesAliases=NO;open.allowedContentTypes=@[UTTypePNG,UTTypeJPEG];
    open.prompt=@"导入图片";open.message=air_copy::label(@"只会将图片副本和涂装参数保存在本机。");
    [open beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result){
        self->choosing=NO;
        if(result==NSModalResponseOK)[self useFile:open.URL];
        [self.window makeFirstResponder:self];
    }];
}
- (void)selectAction:(int)action{
    if(choosing)return;
    if(action==air_studio::Import){[self chooseImage];return;}
    if(studio.drag!=air_studio::None)studio.end();
    if(studio.action(action)){
        [NSCursor.arrowCursor set];
        NSWindow* sheet=self.window;
        if(sheet.sheetParent)[sheet.sheetParent endSheet:sheet];else [sheet orderOut:nil];
        return;
    }
    [self setNeedsDisplay:YES];
}
- (NSPoint)point:(NSEvent*)e{return [self convertPoint:e.locationInWindow fromView:nil];}
- (void)mouseMoved:(NSEvent*)e{
    using namespace air_studio;
    auto p=[self point:e];studio.mouse=p;
    const int id=studio.hit(p);
    if(id!=studio.hover){studio.hover=id;[self setNeedsDisplay:YES];}
    if(id==Viewport)[NSCursor.openHandCursor set];
    else if(id>=Param||id==Resize)[NSCursor.resizeLeftRightCursor set];
    else if(id==Spin)[NSCursor.crosshairCursor set];
    else if(id)[NSCursor.pointingHandCursor set];
    else [NSCursor.arrowCursor set];
}
- (void)mouseExited:(NSEvent*)e{
    studio.hover=0;studio.mouse={-9999,-9999};[NSCursor.arrowCursor set];[self setNeedsDisplay:YES];
}
- (void)mouseDown:(NSEvent*)e{
    if(choosing)return;
    [self.window makeFirstResponder:self];
    auto p=[self point:e];
    studio.start(p,false,e.clickCount==2);
    if(!studio.drag)[self selectAction:studio.hit(p)];
    else if(studio.drag==air_studio::Viewport)[NSCursor.closedHandCursor set];
    [self setNeedsDisplay:YES];
}
- (void)rightMouseDown:(NSEvent*)e{
    if(choosing)return;
    studio.start([self point:e],true,false);
    if(studio.drag)[NSCursor.closedHandCursor set];
}
- (void)mouseDragged:(NSEvent*)e{studio.move([self point:e]);[self setNeedsDisplay:YES];}
- (void)rightMouseDragged:(NSEvent*)e{[self mouseDragged:e];}
- (void)mouseUp:(NSEvent*)e{studio.end();[self mouseMoved:e];[self setNeedsDisplay:YES];}
- (void)rightMouseUp:(NSEvent*)e{[self mouseUp:e];}
- (void)scrollWheel:(NSEvent*)e{
    if(!NSPointInRect([self point:e],air_studio::stageArea))return;
    const double amount=e.hasPreciseScrollingDeltas?e.scrollingDeltaY*.005:e.scrollingDeltaY*.052;
    studio.scroll(air::clamp(amount,-.3,.3),e.timestamp,(e.modifierFlags&NSEventModifierFlagOption)!=0);
    [self setNeedsDisplay:YES];
}
- (void)magnifyWithEvent:(NSEvent*)e{
    if(!NSPointInRect([self point:e],air_studio::stageArea))return;
    studio.scroll(e.magnification,e.timestamp,true);[self setNeedsDisplay:YES];
}
- (BOOL)performKeyEquivalent:(NSEvent*)e{
    using namespace air_studio;
    if(e.modifierFlags&NSEventModifierFlagCommand){
        if(e.keyCode==1){[self selectAction:studio.confirm?Accept:Apply];return YES;}
        if(e.keyCode==13){[self selectAction:Close];return YES;}
        if(e.keyCode==31){[self selectAction:Import];return YES;}
        if(e.keyCode==6){[self selectAction:(e.modifierFlags&NSEventModifierFlagShift)?Redo:Undo];return YES;}
    }
    return [super performKeyEquivalent:e];
}
- (void)keyDown:(NSEvent*)e{
    using namespace air_studio;
    if([self performKeyEquivalent:e])return;
    if(e.keyCode==53){[self selectAction:Close];return;}
    if(e.keyCode==36){[self selectAction:studio.confirm?Accept:Apply];return;}
    if(studio.confirm||studio.drag!=None)return;
    if(studio.design().art&&studio.layer().active&&e.keyCode>=123&&e.keyCode<=126){
        const auto old=studio.snapshot();
        double steps=e.modifierFlags&NSEventModifierFlagShift?10.:1.;
        auto& layer=studio.layer();
        const auto px=studio.stage.density*air_studio::stageArea.size.width/studio.stage.width;
        if(e.keyCode<125)layer.dx=air::clamp(layer.dx+(e.keyCode==123?-steps:steps)/(studio.shape().width(studio.f)*px),-1.25,1.25);
        else layer.dy=air::clamp(layer.dy+(e.keyCode==126?-steps:steps)/(studio.shape().height(studio.f)*px),-1.25,1.25);
        studio.design().sync(studio.f);studio.record(old);[self setNeedsDisplay:YES];return;
    }
    [super keyDown:e];
}
- (NSURL*)draggedURL:(id<NSDraggingInfo>)info{
    NSDictionary* options=@{NSPasteboardURLReadingFileURLsOnlyKey:@YES};
    NSArray* urls=[[info draggingPasteboard] readObjectsForClasses:@[NSURL.class] options:options];
    return urls.count==1?urls.firstObject:nil;
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)info{
    if(choosing||studio.confirm||![self draggedURL:info])return NSDragOperationNone;
    studio.draggingFile=true;[self setNeedsDisplay:YES];return NSDragOperationCopy;
}
- (void)draggingExited:(id<NSDraggingInfo>)info{studio.draggingFile=false;[self setNeedsDisplay:YES];}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)info{
    studio.draggingFile=false;
    NSURL* url=[self draggedURL:info];if(!url||choosing||studio.confirm)return NO;
    [self useFile:url];return !studio.error;
}
@end

@interface ASLiveryWindow : NSWindow
+ (ASLiveryCanvas*)openFor:(Preview*)preview home:(const fs::path&)profile parent:(NSWindow*)parent;
@end

@implementation ASLiveryWindow
- (BOOL)canBecomeKeyWindow{return YES;}
- (void)performClose:(id)sender{[(ASLiveryCanvas*)self.contentView selectAction:air_studio::Close];}
+ (ASLiveryCanvas*)openFor:(Preview*)preview home:(const fs::path&)profile parent:(NSWindow*)parent{
    if(!parent||parent.attachedSheet)return nil;
    auto screen=(parent.screen?:NSScreen.mainScreen).visibleFrame;
    double scale=std::min({1.17,(screen.size.width-46.)/air_studio::W,(screen.size.height-93.)/air_studio::H});
    auto frame=NSMakeRect(0,0,std::floor(air_studio::W*scale),std::floor(air_studio::H*scale));
    ASLiveryWindow* w=[[ASLiveryWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskBorderless
                               backing:NSBackingStoreBuffered defer:NO];
    w.releasedWhenClosed=NO;w.opaque=YES;w.hasShadow=YES;w.title=@"Airshift 涂装工坊";
    w.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    auto* view=[[ASLiveryCanvas alloc] initWithFrame:frame];
    int selected=preview->pilot.opt.course==Training::defence?4:std::clamp(preview->pilot.opt.aircraft,0,3);
    view->studio.begin(*preview,profile,selected);
    w.contentView=view;
    // NSWindow sets the content frame again during attachment. Keep the
    // same logical layout and hit testing on both Retina and smaller screens.
    view.bounds=NSMakeRect(0,0,air_studio::W,air_studio::H);
    [parent beginSheet:w completionHandler:^(NSModalResponse result){
        [parent makeFirstResponder:parent.contentView];
    }];
    [w makeFirstResponder:view];return view;
}
@end
