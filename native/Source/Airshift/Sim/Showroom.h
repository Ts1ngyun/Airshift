// Presentation geometry only. The range, control input and replay are untouched.
#pragma once
#include "FlightModels.h"
#include "Jet.h"
#include <array>

namespace air::showroom {
// The deck has a fixed position above the bay. The shed is turned toward the
// valley but the airframe remains in its model basis, nose along +X.
constexpr Vec3 origin{0.,0.,256.};
constexpr Vec3 vector(Vec3 p){return {.72*p.x-.6939740629*p.y,.6939740629*p.x+.72*p.y,p.z};}
constexpr Vec3 world(Vec3 p){return origin+vector(p);}
constexpr Vec3 fromBody(Vec3 p){return {.72*p.x+.6939740629*p.y,.72*p.y-.6939740629*p.x,p.z};}
constexpr double deckHeight=.104;
// The tyre contact heights measured in each model's deployed static pose.
constexpr double contact[]={2.00258,1.94782,1.84560,3.88301,4.};
constexpr double plinth[]={8.65,7.65,10.45,17.8,6.35};
static_assert(int(Unit::AA)==4);
constexpr int index(Unit unit){return std::clamp(int(unit),0,int(Unit::AA));}

inline Camera view(Camera c,Unit unit,double aspect,Unit orbitFrame=Unit::Jet){
    const int k=index(unit);
    auto off=c.bodyRot.conj().rotate(c.pos-c.bodyPos);
    // A defence drill shows a vehicle without replacing the saved airframe.
    // Remove that airframe's stock hangar::preview radius on this page only.
    if(unit==Unit::AA){
        constexpr double distance[]={1.,.91,1.13,1.74,1.};
        off=off/distance[index(orbitFrame)];
    }
    const double range=std::hypot(off.x,off.y);
    constexpr double scale[]={1.113,.967,.993,1.054,1.026};
    // Keep the camera inside the rails and recover the rest of the zoom
    // optically. The largest airframe then retains the entire scroll range.
    const double desired=range*scale[k],reach=std::min(28.6,desired);
    off.x*=reach/std::max(.1,range);off.y*=reach/std::max(.1,range);
    off.z=clamp((off.z-(k==3?.081:.136)*range)*(reach/std::max(.1,desired)),.88-contact[k],12.2-contact[k]);
    c.bodyPos=origin+Vec3{0.,0.,contact[k]+deckHeight};
    c.bodyRot={};c.pos=c.bodyPos+off;
    Vec3 aim=c.bodyPos+Vec3{k==1?-.86:k==2?-1.04:k==3?-.8:.03,0.,k==3?.57:k==4?-1.36:.11};
    const auto look=aim-c.pos;
    c.rot=Quat::euler(std::atan2(look.y,look.x),std::atan2(look.z,std::hypot(look.x,look.y)),0.);
    const double narrow=clamp(1.+.80*(1.773-std::max(aspect,1.537)),1.,1.19);
    c.vfov=2.*std::atan(std::tan((k==3?49.:42.)*.5*rad)*std::max(1.,desired/28.6)*narrow)/rad;
    c.offsetX=.025*std::min(aspect,2.4);c.offsetY=k==3?.142:k==1?.171:k==4?.176:.156;
    c.blend=k==0||k==4?0.:1.;
    return c;
}
inline Motion pose(Unit unit){
    Motion h;h.blend=unit==Unit::Jet||unit==Unit::AA?0.:1.;h.gear=1.;h.bladePhase=0.;
    return h;
}

// Colour values are sRGB. The two UV channels carry a material ID and a
// parameter (lamp power, contact attenuation or platform radius).
enum Finish { Steel, Deck, Lamp, Glazing, Ribs, Panel, Rubber };
using RGB=std::uint32_t;
struct Paint{RGB rgb;Finish finish=Steel;double weight=1.;};
constexpr Paint wall{0x516475,Panel},slate{0x405261},metal{0x738594},zinc{0xaab8c0},
                graphite{0x263745},black{0x131e28},rubber{0x111a20,Rubber},glass{0x7ea0b5,Glazing},
                insert{0x475d71,Ribs},amber{0xffac3b},bone{0xdce4e3},cool{0xc3e6ff,Lamp,3.1},
                warm{0xffda91,Lamp,3.4};
constexpr Vec3 ex{1,0,0},ey{0,1,0},ez{0,0,1};

struct Builder {
    Surface s;
    explicit Builder(const char* title){s.name=title;s.texture="Showroom";}
    void vertex(Vec3 p,Vec3 n,Paint tint){
        const auto a=world(p),b=vector(n);
        RGB colour=0xff000000u|((tint.rgb&255u)<<16)|(tint.rgb&0xff00u)|((tint.rgb>>16)&255u);
        s.vertices.push_back({float(a.x),float(a.y),float(a.z),float(b.x),float(b.y),float(b.z),
                              float(tint.finish),float(tint.weight),colour});
    }
    void quad(Vec3 a,Vec3 b,Vec3 c,Vec3 d,Paint tint){
        const auto n=cross(b-a,c-a).unit();
        const auto i=std::uint32_t(s.vertices.size());
        vertex(a,n,tint);vertex(b,n,tint);vertex(c,n,tint);vertex(d,n,tint);
        s.indices.insert(s.indices.end(),{i,i+1,i+2,i,i+2,i+3});
    }
    void tile(Vec3 a,Vec3 u,Vec3 v,Paint p){quad(a,a+u,a+u+v,a+v,p);}
    void solid(Vec3 centre,Vec3 U,Vec3 V,Vec3 W,Paint p){
        const Vec3 q=centre-(U+V+W)*.5;
        tile(q,U,W,p);tile(q+V,W,U,p);
        tile(q,V,U,p);tile(q+W,U,V,p);
        tile(q,W,V,p);tile(q+U,V,W,p);
    }
    void box(Vec3 centre,Vec3 dimensions,Paint p){solid(centre,ex*dimensions.x,ey*dimensions.y,ez*dimensions.z,p);}
    void bar(Vec3 a,Vec3 b,double side,double width,Paint p){
        const Vec3 u=b-a,v=cross(u,std::abs(u.unit().z)>.95?ey:ez).unit(),w=cross(u,v).unit();
        solid((a+b)*.5,u,v*side,w*width,p);
    }
    void pipe(Vec3 a,Vec3 b,double r,Paint p,int sides=10){
        const Vec3 u=b-a,v=cross(u,std::abs(u.unit().z)>.95?ey:ez).unit(),w=cross(u,v).unit();
        const auto side=[&](double angle){return (v*std::cos(angle)+w*std::sin(angle))*r;};
        for(int k=0;k<sides;++k){
            const auto d=side(2.*pi*k/sides),e=side(2.*pi*(k+1)/sides);
            quad(a+d,a+e,b+e,b+d,p);
        }
    }
    void ring(double inner,double outer,double z1,double z2,Paint p,int sides=144){
        for(int k=0;k<sides;++k){
            const double a=k*(2.*pi/sides),b=(k+1)*(2.*pi/sides);
            const Vec3 u{std::cos(a),std::sin(a),0},v{std::cos(b),std::sin(b),0};
            if(inner>0.)quad(u*inner+ez*z1,u*outer+ez*z2,v*outer+ez*z2,v*inner+ez*z1,p);
            else{
                const auto j=std::uint32_t(s.vertices.size());
                vertex(ez*z1,ez,p);vertex(u*outer+ez*z2,ez,p);vertex(v*outer+ez*z2,ez,p);
                s.indices.insert(s.indices.end(),{j,j+1,j+2});
            }
        }
    }
    // Radial attenuation over the actual tyre and skid-rail positions.
    void shadow(Vec3 at,Vec3 u,Vec3 v,double opacity,double z,RGB tint){
        at+=ez*z;
        for(int i=0;i<24;i++){
            const auto p=[&](double a){return at+u*std::cos(a)+v*std::sin(a);};
            const auto j=std::uint32_t(s.vertices.size());
            vertex(at,ez,{tint,Deck,-opacity});
            vertex(p(i*pi/12.),ez,{tint,Deck,0.});
            vertex(p((i+1)*pi/12.),ez,{tint,Deck,0.});
            s.indices.insert(s.indices.end(),{j,j+1,j+2});
        }
    }
    void contactPatch(Vec3 at,double rx,double ry,double opacity,double z){
        shadow(fromBody(at),fromBody(ex*rx),fromBody(ey*ry),opacity,z,0x42505a);
    }
    void chocks(double x,double y,double radius,double width,int end=0){
        const Vec3 centre{x,y,0.};
        const double z=deckHeight;
        contactPatch(centre,radius*(end?1.04:2.5),width*(end?1.18:2.2),.9,z+.0015);
        const auto right=fromBody(ey),up=ez;
        for(int sign:{-1,1}){
            if(end!=0&&sign!=end)continue;
            const Vec3 direction=fromBody(ex*sign);
            const auto a=fromBody(centre)+direction*(radius*.49)-right*(width*.5)+up*(z+.002);
            const auto b=a+direction*(radius*.62);
            const auto c=b+up*(radius*.35);
            const auto d=a+direction*(radius*.23)+up*(radius*.35);
            const auto w=right*width;
            quad(a,b,c,d,amber);quad(b+w,a+w,d+w,c+w,amber);
            quad(a,d,d+w,a+w,rubber);quad(c,b,b+w,c+w,graphite);
            quad(d,c,c+w,d+w,amber);
            for(int k:{1,3})tile(d+w*(k*.23)+up*.002,c-d,w*.115,black);
        }
    }
    void display(int k){
        const double r=plinth[k],h=deckHeight;
        // Rubber ramp, steel edge, recessed isolation gap, then deck.
        ring(r+.07,r+.29,h*.69,.005,metal);
        ring(r+.04,r+.07,h*.85,h*.69,zinc);
        ring(r-.09,r+.04,h,h*.85,black);
        ring(r-.16,r-.09,h,h,metal);
        ring(r-.21,r-.16,h,h,black);
        ring(0.,r-.21,h,h,{0x42505a,Deck,r});
        for(int i=0;i<40;++i){
            const double a=i*pi/20.;
            const Vec3 u{std::cos(a),std::sin(a),0},v{-u.y,u.x,0};
            const double width=i%5?.19:.56;
            solid(u*(r-.024)+ez*(h+.001),u*.085,v*width,ez*.007,i%5?slate:bone);
        }
        if(k==0){
            chocks(3.864,-.012,.285,.35);chocks(-2.41,2.20,.374,.43);chocks(-2.41,-2.20,.374,.43);
        }else if(k==1){
            for(int sign:{-1,1}){
                const auto mid=Vec3{.665,sign*1.34,0.};
                contactPatch(mid,2.47,.32,.94,h+.0015);
            }
        }else if(k==2){
            chocks(1.32,1.02,.29,.37);chocks(1.32,-1.02,.29,.37);
            contactPatch({-8.88,0.,0.},.72,.48,.91,h+.0015);
        }else if(k==3){
            chocks(.18,2.54,.56,1.22);chocks(.18,-2.54,.56,1.22);chocks(9.26,0.,.51,1.02);
        }else{
            for(int sign:{-1,1}){
                const double y=sign*1.89;
                chocks(-3.24,y,.83,.76,-1);chocks(3.125,y,.83,.76,1);
                for(double x:{-1.53,1.04})contactPatch({x,y,0.},.74,.85,.99,h+.0015);
            }
        }
    }

    void column(double x,double y){
        const int fx=x<0.?1:-1;
        box({x,y,8.8},{.82,.68,17.6},graphite);
        box({x+fx*.44,y,8.8},{.11,.98,17.6},metal);
        box({x+fx*.55,y,8.8},{.11,.76,17.6},slate);
        box({x+fx*.47,y,.72},{1.24,1.36,1.44},slate);
        box({x+fx*.48,y,.12},{1.42,1.5,.24},graphite);
        for(int j=0;j<5;j++)box({x+fx*1.099,y,.36+j*.205},{.022,1.13,.098},j%2?black:amber);
        for(double z:{2.1,5.2,9.5,14.8}){
            box({x+fx*.618,y,z},{.05,.76,.55},metal);
            for(int sign:{-1,1})box({x+fx*.65,y+sign*.27,z},{.03,.09,.11},zinc);
        }
    }
    void light(double x,double y,double z,double length,Paint lamp){
        box({x,y,z},{.46,length+.18,.39},black);
        box({x+.087,y,z-.015},{.36,length+.07,.26},metal);
        box({x+.28,y,z-.02},{.028,length,.124},lamp);
        for(int sign:{-1,1})box({x-.28,y+sign*length*.42,z+.12},{.52,.11,.14},graphite);
    }
    void rack(double x,double y,double z,double width){
        const int count=int(std::ceil(width/2.2));
        box({x,y,z},{1.62,width,.13},slate);
        box({x+.74,y,z-.135},{.15,width,.23},metal);
        box({x+.78,y,z-.11},{.13,width,.07},amber);
        for(int i=0;i<=count;++i){
            const double py=y+width*(double(i)/count-.5);
            box({x+.71,py,z+.56},{.055,.055,1.12},zinc);
            if(i%2==0)bar({x-.7,py,z-1.21},{x+.64,py,z-.19},.12,.16,graphite);
        }
        for(double h:{.6,1.1})box({x+.71,y,z+h},{.06,width,.06},h>1.?amber:metal);
    }
    void roller(double x,double y,double width){
        box({x,y,3.9},{.11,width,7.8},black);
        box({x+.08,y,3.64},{.085,width-.55,7.28},insert);
        box({x+.24,y,7.51},{.63,width+.24,.47},slate);
        for(int sign:{-1,1}){
            box({x+.12,y+sign*(width*.5-.17),3.66},{.39,.21,7.32},graphite);
            box({x+.28,y+sign*(width*.5-.17),3.66},{.12,.11,7.32},zinc);
        }
        box({x+.17,y,.17},{.09,width-.5,.25},black);
        for(int j=-2;j<=2;++j){
            box({x+.131,y+j*(width-.7)*.193,3.76},{.055,(width-.9)*.18,.88},black);
            box({x+.169,y+j*(width-.7)*.193,3.76},{.035,(width-.9)*.168,.68},glass);
        }
        light(x+.58,y,7.74,width*.7,cool);
    }
    void crates(Vec3 centre,double size){
        Vec3 u=ex*size,v=ey*size,w=ez*size;
        solid(centre+w*.42,u*.8,v*1.13,w*.84,slate);
        for(double h:{.05,.76,.835})solid(centre+w*h,u*.84,v*1.17,w*.065,h>.8?metal:graphite);
        for(double offset:{-.4,.4}){
            solid(centre+w*.419+v*offset,u*.835,v*.063,w*.84,graphite);
            solid(centre+w*.79+v*offset+u*.43,u*.05,v*.095,w*.139,zinc);
        }
        solid(centre+w*.44+u*.405,u*.03,v*.266,w*.11,amber);
    }
    // The bay number and high-visibility chevrons are cut steel panels.
    void stationSign(Vec3 origin,double h){
        const Vec3 u=-ey*h,v=ez*h;
        const Paint stencil{0xa8c0cf};
        for(int index=0;index<2;index++){
            auto p=origin+u*(index*.73);
            auto segment=[&](double sx,double sy,double tx,double ty){
                auto dir=(u*(tx-sx)+v*(ty-sy)).unit();
                auto side=cross(dir,ex)*(.061*h);
                auto a=p+u*sx+v*sy,b=p+u*tx+v*ty;
                quad(a-side,a+side,b+side,b-side,stencil);
            };
            if(index==0){
                segment(.12,.09,.52,.09);segment(.12,.91,.52,.91);
                segment(.064,.15,.064,.85);segment(.57,.15,.57,.85);
                segment(.076,.136,.11,.109);segment(.076,.864,.11,.891);
                segment(.55,.136,.516,.109);segment(.55,.864,.516,.891);
            }else{
                segment(.07,.91,.52,.91);segment(.564,.84,.564,.53);
                segment(.55,.86,.51,.898);segment(.53,.50,.073,.399);
                segment(.064,.36,.064,.072);segment(.115,.09,.582,.09);
            }
        }
        for(int i=0;i<3;i++){
            const auto top=origin+u*1.67+v*(.89-.2*i);
            for(int sign:{-1,1})tile(top,v*-.096,u*(.23*sign)-v*.15,{0x7699a8});
        }
    }
    void hoist(double x,double y,double height){
        const Paint safety{0xbc6c22};
        // Gantry rail, cross braces, stowed trolley and pulley yoke.
        box({x,y,height},{1.25,24.,.19},graphite);
        box({x,y,height+.46},{.88,24.,.72},safety);
        box({x,y,height+.94},{1.26,24.,.18},metal);
        for(int i=-5;i<=5;++i){
            box({x+.46,y+i*2.,height+.46},{.17,.089,.82},amber);
            if(i%3==0)box({x,y+i*2.,height+(14.7-height)*.5+.55},{.51,.51,14.7-height-1.},slate);
        }
        auto p=Vec3{x,y-3.1,height-.37};
        box(p,{1.48,2.84,.54},slate);
        box(p+ex*.74,{.12,1.94,.49},amber);
        box(p-ez*.41,{.96,1.56,.33},black);
        for(int sign:{-1,1}){
            Vec3 at=p+ey*(.53*sign)-ez*.46;
            pipe(at,at-ey*(.23*sign)-ez*2.71,.032,black,6);
            pipe(at-ex*.32,at-ex*.32-ey*(.23*sign)-ez*2.71,.032,metal,6);
        }
        Vec3 base=p-ez*3.1;
        box(base,{.51,.99,.66},safety);
        for(int i=0;i<3;++i)tile(base+Vec3{.258,.125-i*.248,-.306},-ey*.12,ey*.23+ez*.61,black);
        box(base-ez*.46,{.21,.21,.36},metal);
        for(int j=0;j<10;j++){
            auto point=[&](int k){
                const double a=k*2.*pi/13.;
                return base+Vec3{0.,.21*std::sin(a),.21*std::cos(a)-.81};
            };
            bar(point(j),point(j+1),.083,.083,metal);
        }
    }
    void serviceStairs(Vec3 base,int dir){
        const auto u=ey*dir;
        const int steps=14;
        box(base+ez*.23+u*2.,{1.52,6.58,.19},graphite);
        for(int j=0;j<steps;++j){
            const auto p=base+ez*(.48+.21*j)+u*(.32*j);
            box(p,{1.5,.31,.1},metal);
            tile(p+ex*.75+ez*.055-u*.153,-ex*1.5,u*.04,amber);
            if(j%3==0)for(int sign:{-1,1})bar(p+ex*(sign*.71),p+ex*(sign*.71)+ez*1.16,.049,.049,metal);
        }
        for(int sign:{-1,1}){
            auto p=base+ex*(sign*.7);
            bar(p+ez*.42,p+u*4.5+ez*3.36,.11,.13,graphite);
            for(double h:{.61,1.16})bar(p+ez*(.49+h),p+u*4.5+ez*(3.43+h),.053,.053,amber);
            bar(p+u*4.47+ez*.32,p+u*4.47+ez*4.64,.133,.133,slate);
            bar(p+u*4.47+ez*.32,p+u*.1+ez*.38,.086,.086,metal);
            for(double d:{.12,3.84}){
                const Vec3 axle=p+u*d+ez*.18;
                pipe(axle-ex*.071,axle+ex*.071,.18,rubber,14);
                pipe(axle-ex*.086,axle+ex*.086,.09,zinc,14);
            }
        }
        box(base+u*4.9+ez*3.38,{1.58,.89,.16},graphite);
    }
    void toolStation(Vec3 p,int orientation){
        const auto u=ex*orientation,v=ey*orientation;
        box(p+ez*.66,{1.14,2.14,1.08},graphite);
        box(p+ez*1.26,{1.26,2.27,.14},metal);
        box(p+ez*1.36,{1.16,2.19,.073},black);
        for(int side:{-1,1}){
            for(int end:{-1,1}){
                auto tyre=p+ez*.145+v*(end*.87)+u*(side*.48);
                pipe(tyre-ex*.075,tyre+ex*.075,.145,rubber,12);
                pipe(tyre-ex*.09,tyre+ex*.09,.078,zinc,12);
            }
            for(int j=0;j<4;++j){
                const auto slot=p+u*.586+v*(side*.49)+ez*(.3+j*.243);
                box(slot,{.072,.92,.21},j==3?amber:slate);
                box(slot+u*.041+ez*.055,{.014,.62,.044},metal);
            }
        }
        box(p-u*.48+ez*1.89,{.09,2.06,1.06},{0x395062,Ribs});
        box(p-u*.31+ez*2.45,{.44,2.11,.087},slate);
        box(p-u*.18+ez*2.4,{.13,1.93,.036},cool);
    }
    // Recessed service rooms below the second-storey observation windows.
    void gallery(Vec3 origin,Vec3 face,int panels){
        const auto along=cross(ez,face);
        const auto at=[&](double depth,double x,double z){return origin+face*depth+along*x+ez*z;};
        const auto block=[&](double d,double x,double z,double l,double w,double h,Paint colour){
            solid(at(d,x,z),face*l,along*w,ez*h,colour);
        };
        const double span=panels*2.12;
        block(1.42,0.,4.49,2.84,span+.4,8.98,graphite);
        for(int i=0;i<panels;++i){
            const double x=(i+.5)*2.12-span*.5;
            block(2.87,x,6.78,.11,2.06,2.59,i%4==0?Paint{0x9fbcce,Glazing}:glass);
            block(2.94,x,7.61,.09,2.16,.066,slate);
            block(2.89,x,2.12,.17,2.054,4.13,i%3==0?insert:slate);
            if(i%3==1){
                block(2.99,x,1.48,.19,1.77,2.97,graphite);
                block(3.10,x,1.47,.07,1.56,2.91,metal);
                block(3.16,x,1.88,.05,1.21,.64,glass);
                block(3.16,x,1.02,.05,1.25,.074,black);
                block(3.11,x,3.29,.17,.45,.16,Paint{0x93dfbe,Lamp,1.56});
            }else if(i%3==2){
                block(3.04,x,1.42,.28,1.67,1.38,slate);
                block(3.19,x,1.48,.05,1.5,1.15,insert);
                block(3.24,x-.45,1.83,.10,.36,.075,amber);
            }
        }
        for(int i=0;i<=panels;++i){
            const double x=i*2.12-span*.5;
            block(2.97,x,6.76,.18,.087,2.80,graphite);
            block(4.24,x,5.04,.06,.07,1.15,metal);
            if(i%2==0)bar(at(2.88,x,3.21),at(4.18,x,4.31),.105,.15,metal);
            if(i%3==0)block(3.02,x,2.05,.28,.18,4.1,black);
        }
        for(double z:{4.31,8.39}){
            block(3.23,0.,z,2.44,span+.78,.17,graphite);
            block(4.35,0.,z+.061,.12,span+.78,.19,metal);
        }
        for(int i=-1;i<=1;++i)block(3.62,i*span*.325,4.17,.105,span*.25,.093,i==0?warm:cool);
        for(double z:{4.97,5.61})block(4.24,0.,z,.06,span,.072,z>5.5?amber:metal);
        block(4.29,0.,4.44,.08,span+.51,.055,amber);
        for(int sign:{-1,1})block(2.85,sign*(span*.5+.11),4.3,.6,.39,8.6,metal);
    }
    // A low electric apron tractor with a sloped cab and a recessed hitch.
    void tractor(Vec3 origin,double yaw){
        const Vec3 u{std::cos(yaw),std::sin(yaw),0},v{-u.y,u.x,0};
        const auto at=[&](double x,double y,double z){return origin+u*x+v*y+ez*z;};
        const auto block=[&](double x,double y,double z,double l,double w,double h,Paint colour){
            solid(at(x,y,z),u*l,v*w,ez*h,colour);
        };
        const Paint enamel{0xe18e34},cream{0xbac7ca},window{0x60788c,Glazing};
        shadow(origin,u*3.46,v*1.81,.72,.003,0x394954);
        block(0.,0.,.49,4.31,1.85,.38,graphite);
        block(0.,0.,.83,4.63,2.27,.56,enamel);
        block(.18,0.,1.133,4.31,2.19,.106,cream);
        block(-1.21,0.,1.3,1.37,2.01,.31,metal);
        block(-2.27,0.,.36,.74,.43,.099,black);
        block(-2.46,0.,.49,.074,.127,.34,zinc);
        block(.49,0.,1.275,1.92,2.025,.26,cream);
        block(.34,0.,2.48,1.81,2.12,.168,cream);
        block(.41,0.,2.35,1.69,1.97,.10,black);
        block(-.51,0.,1.88,.06,1.90,1.04,window);
        tile(at(1.39,-.93,1.36),v*1.86,-u*.26+ez*1.04,window);
        block(1.31,0.,1.45,.21,2.06,.09,graphite);
        block(-.23,.42,2.61,.27,.27,.116,black);
        pipe(at(-.23,.42,2.66),at(-.23,.42,2.87),.093,warm,10);
        for(int sign:{-1,1}){
            block(sign*2.27,0.,.52,.18,2.32,.24,graphite);
            const auto a=at(-.48,sign*.96,1.36),b=at(1.39,sign*.96,1.36);
            const auto c=at(1.13,sign*.96,2.38),d=at(-.48,sign*.96,2.38);
            quad(a,b,c,d,window);
            for(auto ab:{std::pair(a,d),std::pair(b,c),std::pair(a,b)})bar(ab.first,ab.second,.073,.097,graphite);
            block(.377,sign*.961,1.85,.063,.072,1.043,black);
            block(2.32,sign*.87,.89,.072,.35,.17,warm);
            block(-2.32,sign*.91,.89,.072,.29,.13,{0xd56235,Lamp,1.32});
            block(.0,sign*1.144,.69,.82,.17,.141,metal);
            for(double x:{-1.39,1.42}){
                const auto centre=at(x,sign*1.09,.44),half=v*(.19*sign);
                pipe(centre-half,centre+half,.44,rubber,16);
                pipe(centre+half,centre+half*1.07,.244,metal,16);
                const auto end=centre+half*1.07;
                // The small hubcap fills the centre on the visible side.
                for(int j=0;j<16;++j){
                    const auto angle=[&](int k){return (u*std::cos(k*pi/8.)+ez*std::sin(k*pi/8.));};
                    quad(end+angle(j)*.24,end+angle(j+1)*.24,end+angle(j+1)*.44,end+angle(j)*.44,rubber);
                    quad(end+angle(j)*.013,end+angle(j+1)*.013,end+angle(j+1)*.24,end+angle(j)*.24,metal);
                }
                block(x,sign*1.294,.44,.134,.042,.134,zinc);
            }
        }
        for(int j=0;j<4;j++)block(2.332,0.,.739+j*.082,.05,1.,.037,graphite);
    }

    void apron(){
        gallery({-36.,42.8,0.},ex,6);
        gallery({42.,4.55,0.},-ex,10);
        for(int sign:{-1,1})gallery({sign*14.98,sign*52.,0.},-ey*sign,10);
        tractor({-28.,-29.,0.},1.19);
        tractor({32.5,-7.6,0.},-2.26);
        tractor({8.,-38.,0.},-.37);
        for(int sign:{-1,1})for(int row=0;row<5;row++){
            const auto point=Vec3{-39.-row*6.6,20.5+sign*8.9,0.};
            box(point+ez*.21,{.13,.13,.41},graphite);
            box(point+ez*.47,{.18,.18,.12},warm);
        }
        for(int i=-6;i<7;++i){
            const auto p=Vec3{-66.,20.5+i*2.1,.0};
            box(p+ez*.49,{.095,.087,.98},slate);
            for(double h:{.39,.94})box(p+ez*h-ey*1.049,{.043,2.1,.043},graphite);
        }
        for(double h:{1.76,2.14,2.4}){
            pipe({-34.,-49.,h},{-34.,6.5,h},.082,slate);
            pipe({-34.,36.,h},{-34.,49.,h},.082,slate);
        }
        serviceStairs({-26.8,-19.4,0.},-1);
        serviceStairs({34.,12.,0.},1);
        for(double y:{-42.,-38.7,4.8})toolStation({-30.,y,0.},1);
        for(double y:{-23.,-20.5,8.7})toolStation({34.,y,0.},-1);
        for(int i=0;i<5;++i)for(int sign:{-1,1}){
            crates({37.,-11.+sign*9.+i*1.53,0.},1.43);
            if(i>1)crates({37.,-11.+sign*9.+i*1.53,1.253},1.43);
        }
        for(int i=0;i<5;++i)for(int sign:{-1,1}){
            const auto p=Vec3{-9.+i*3.46,sign*47.,0.};
            crates(p,1.65);
            if(i==1||i==3)crates(p+ey*1.89,1.65);
            if(i==4)crates(p+ez*1.442,1.65);
        }
    }

    void doors(){
        constexpr double x=-36.;
        box({x,-22.5,9.},{.4,61.,18.},wall);
        box({x,43.,9.},{.4,20.,18.},wall);
        box({x,20.5,15.75},{.4,25.,4.5},graphite);
        // Deep open sill and folded door stack.
        for(double y:{8.,33.}){
            const int dir=y==8.?-1:1;
            for(int i=0;i<4;++i){
                box({x+.51+i*.31,y+dir*i*.45,6.7},{.25,.82,13.4},i%2?graphite:metal);
                box({x+.645+i*.31,y+dir*i*.45,6.7},{.027,.36,13.4},slate);
            }
            box({x+.7,y,6.8},{2.9,.13,13.6},slate);
            box({x+1.65,y+dir*1.94,6.7},{.035,.126,12.7},cool);
        }
        for(int i=0;i<4;++i)box({x+.7,20.5,13.55+.26*i},{2.9,25.,.11},slate);
        for(int i=0;i<6;++i){
            const double y=2.4-i*10.;
            column(x+.57,y+5.);
            if(i==1){
                box({x+.33,y,4.1},{.20,8.85,8.18},graphite);
                stationSign({x+.438,y+2.95,2.98},3.10);
                box({x+.49,y,2.38},{.08,8.85,.089},amber);
                light(x+.81,y,7.55,6.04,cool);
            }else if(i==2||i==4)roller(x+.22,y,8.7);
            else{
                box({x+.306,y,4.1},{.19,8.83,7.85},i==0?graphite:insert);
                for(int k=0;k<3;++k){
                    const double at=y-2.7+2.7*k;
                    box({x+.51,at,2.1},{.19,2.34,4.2},slate);
                    box({x+.61,at,2.12},{.11,2.1,3.82},graphite);
                    box({x+.684,at,2.45},{.04,1.65,.44},glass);
                    box({x+.693,at,1.13},{.063,1.64,.076},metal);
                }
                light(x+.81,y,4.54,5.7,cool);
            }
            // Clear clerestory over each bay and steel crosses.
            box({x+.25,y,11.07},{.21,9.34,4.28},black);
            for(int w=0;w<5;++w){
                const double at=y+(w-2)*1.83;
                box({x+.412,at,11.14},{.152,1.748,3.76},glass);
                for(int sign:{-1,1})box({x+.51,at,11.14+sign*.78},{.08,1.79,.085},metal);
            }
            bar({x+.62,y-4.51,8.95},{x+.62,y+.42,13.26},.15,.23,slate);
            bar({x+.62,y+.42,13.26},{x+.62,y+4.51,8.95},.15,.23,slate);
            box({x+.74,y,13.52},{.35,10.,.21},slate);
            light(x+.89,y,14.2,6.4,warm);
        }
        rack(x+1.84,-23.,8.28,59.);
        for(int i=0;i<3;++i){
            const double y=-8.65-1.49*i;
            crates({-32.3,y,0.},1.22);
            if(i)crates({-32.3,y,1.07},1.22);
        }
        for(double y:{5.5,-22.7,-38.})for(double h:{0.,1.25})crates({-32.2,y,h},1.42);
        for(int i=0;i<4;++i){
            const double y=-2.64-i*.26;
            pipe({-34.,y,0.},{-34.,y,7.92},.098,i==0?amber:metal);
            for(double h:{1.,3.56,6.1})box({-34.,y,h},{.256,.28,.085},graphite);
        }
    }
    void shell(){
        tile({-70.,-53.,0.},ex*120.,ey*106.,{0x394954,Deck,0.});
        box({.0,0.,17.9},{84.,106.,.4},wall);
        box({42.,0.,9.},{.5,106.,18.},wall);
        for(int sign:{-1,1}){
            const double y=sign*52.;
            box({3.,y,9.},{78.,.4,18.},wall);
            for(int i=-3;i<=3;++i){
                const double x=i*10.;
                box({x,y-sign*.43,8.45},{.79,.62,16.9},slate);
                box({x,y-sign*.8,8.45},{1.17,.12,16.9},metal);
                box({x+5.,y-sign*.32,5.2},{8.97,.16,8.63},insert);
                box({x+5.,y-sign*.32,12.93},{8.97,.16,5.86},glass);
                for(int j=-2;j<=2;++j)box({x+5.+j*1.54,y-sign*.43,12.93},{.13,.18,5.86},graphite);
                if(std::abs(x+5.-sign*14.98)>10.)box({x+5.,y-sign*.51,5.62},{6.95,.15,.141},cool);
                for(int side:{-1,1})bar({x+5.,y-sign*.47,9.72},{x+5.+side*4.,y-sign*.47,1.04},.18,.24,graphite);
            }
            for(int i=0;i<4;++i)pipe({-34.,y-sign*1.1,8.4+i*.27},{41.,y-sign*1.1,8.4+i*.27},.11,i==1?amber:slate);
        }
        for(int i=-5;i<=5;++i){
            const double y=i*9.;
            column(40.7,y);
            if(i==-4||i==2){
                box({39.98,y+4.5,5.31},{.29,7.86,8.62},slate);
                for(int j=0;j<7;++j)box({39.74,y+4.5,1.17+j*1.27},{.16,7.75,.075},metal);
                for(int sign:{-1,1})box({39.68,y+4.5+sign*3.74,5.35},{.17,.12,8.94},amber);
                box({39.67,y+4.5,9.65},{.31,6.44,.145},warm);
            }
            if(i<5){
                box({41.62,y+4.5,5.9},{.22,8.3,11.3},insert);
                box({41.42,y+4.5,13.65},{.22,8.3,3.8},glass);
                box({41.18,y+4.5,9.1},{.15,6.95,.141},cool);
                for(int side:{-1,1})bar({41.4,y+4.5,9.72},{41.4,y+4.5+side*3.84,.64},.17,.22,metal);
            }
        }
        for(int i=0;i<8;++i){
            const double x=-34.+i*10.;
            for(double z:{14.6,17.4}){
                box({x,0.,z},{.68,104.,.17},slate);
                box({x,0.,z+.05},{.21,104.,.35},metal);
            }
            for(int j=-8;j<8;++j){
                const double y=6.5*j;
                bar({x,y,14.61},{x,y+3.25,17.35},.22,.29,metal);
                bar({x,y+3.25,17.35},{x,y+6.5,14.61},.22,.29,metal);
                box({x,y,16.1},{.34,.19,2.83},graphite);
                if(j%2==0){
                    box({x+.47,y,14.3},{.72,5.8,.22},metal);
                    box({x+.47,y,14.17},{.62,5.58,.061},cool);
                }
            }
        }
    }
};

struct Scene {
    Surface room;
    std::array<Surface,5> stands;
    void build(){
        Builder hall("Frost service hall");hall.shell();hall.doors();hall.apron();hall.hoist(-28.3,-19.3,10.85);
        room=std::move(hall.s);
        for(int i=0;i<int(stands.size());++i){
            Builder stand("Airframe deck");stand.display(i);stands[i]=std::move(stand.s);
        }
    }
};
} // namespace air::showroom
