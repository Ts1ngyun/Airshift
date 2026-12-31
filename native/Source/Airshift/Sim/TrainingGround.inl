// Included inside namespace air, after the Frost Bay geometry helpers.
// Terrain and wheel contact keep their original shared height field.
namespace training_ground_detail {
using frost::rgb;
using frost::noise;
using frost::ex;
using frost::ey;
using frost::ez;
constexpr Vec3 chalk=rgb(0xefe1bd),amber=rgb(0xefab3d),coal=rgb(0x383a34),
               flag=rgb(0xf07029),grass=rgb(0x404738),rut=rgb(0x4a3e32);
struct Field {
    const frost::Grid& grid;
    Surface& road;
    int quality;
    Vec3 origin,forward=ex,right=ey;
    Vec3 at(double station,double lateral) const {
        return origin+forward*station+right*lateral;
    }
    // Clip every strip against the same two facets that carry the wheels.
    // Keep the cut UVs for interpolating colour across a muddy shoulder.
    void patch(Vec3 a,Vec3 b,Vec3 c,Vec3 d,double height,Vec3 ca,Vec3 cb,Vec3 cc,Vec3 cd) const {
        frost::Polygon polygon;
        polygon.add({a,0.,0.});polygon.add({b,1.,0.});
        polygon.add({c,1.,1.});polygon.add({d,0.,1.});
        const auto first=road.vertices.size();
        polygon.drape(road,grid,height,ca);
        for(auto k=first;k<road.vertices.size();++k){
            auto& v=road.vertices[k];
            const auto colour=mix(mix(ca,cb,v.u),mix(cd,cc,v.u),v.v);
            v.color=frost::pixel(colour);
        }
    }
    void strip(Vec3 a,Vec3 b,Vec3 c,Vec3 d,double height,Vec3 color) const {
        patch(a,b,c,d,height,color,color,color,color);
    }
    void block(double x,double y,double l,double w,double height,Vec3 color) const {
        strip(at(x-l,y-w),at(x+l,y-w),at(x+l,y+w),at(x-l,y+w),height,color);
    }
    void arc(double inner,double outer,double start,double end,int steps,double height,Vec3 color) const {
        Vec3 before=forward*std::cos(start)+right*std::sin(start);
        for(int i=1;i<=steps;++i){
            const double angle=mix(start,end,double(i)/steps);
            const Vec3 after=forward*std::cos(angle)+right*std::sin(angle);
            strip(origin+before*inner,origin+before*outer,
                  origin+after*outer,origin+after*inner,height,color);
            before=after;
        }
    }
    void arrow(double x,double y,double length,double width,double height,Vec3 color) const {
        for(int sign:{-1,1}){
            const double edge=sign*width;
            strip(at(x-length,y+edge),at(x,y),at(x+length*.46,y),at(x-length*.54,y+edge),height,color);
        }
    }
    // Short, flexible reflectors sit beyond the graded shoulder. No rigid
    // barriers or buildings are added to the drivable part of the course.
    void marker(Vec3 p,bool crest,int side) const {
        const auto ray=Vec3{-.45,-.53,0.};
        strip(p+right*.146,p-right*.146,p+ray-right*.15,p+ray+right*.15,.043,coal*.71);
        p.z=grid.ground(p.x,p.y);
        auto leg=[&](double lo,double hi,double width,Vec3 tint){
            const auto x=forward*(.062*width),y=right*(.106*width);
            const auto a=p+ez*lo,b=p+ez*hi;
            for(int sign:{-1,1}){
                const auto u=x*sign,v=y*sign;
                frost::quad(road,a+u-v,a+u+v,b+u+v,b+u-v,tint*.8,tint*.8,tint,tint);
                frost::quad(road,a+v+u,a+v-u,b+v-u,b+v+u,tint*.8,tint*.8,tint,tint);
            }
            frost::quad(road,b-x-y,b+x-y,b+x+y,b-x+y,tint,tint,tint,tint);
        };
        const auto bright=crest?flag:side<0?chalk:amber;
        leg(-.12,.11,1.63,coal);leg(.11,.36,1.,chalk*.87);
        leg(.36,.52,1.,coal);leg(.52,.68,1.,bright);leg(.68,.73,1.,coal);
    }
    // Low folding rubber boards on the verges. The face inclination keeps
    // the message legible from both the gunner's seat and a chase camera.
    void board(int side) const {
        const Vec3 foot=at(17.3,side*6.72);
        const Vec3 centre=foot+ez*(grid.ground(foot.x,foot.y)+.46);
        const Vec3 along=(right-forward*(side*.28)).unit();
        const Vec3 back=cross(along,ez);
        const Vec3 up=(ez+back*.47).unit(),normal=cross(up,along);
        const auto panel=[&](double u,double v,double lift=0.){
            return centre+along*u+up*v+normal*lift;
        };
        strip(foot-right*1.12-forward*.32,foot+right*1.12-forward*.32,foot+right*1.15+forward*.56,
              foot-right*1.15+forward*.56,.041,coal*.81);
        const auto paint=[&](double u,double v,double w,double h,double lift,Vec3 tint){
            frost::quad(road,panel(u-w,v-h,lift),panel(u-w,v+h,lift),
                        panel(u+w,v+h,lift),panel(u+w,v-h,lift),tint,tint,tint,tint);
        };
        const auto left=panel(-1.13,.47),rightEdge=panel(1.13,.47);
        const auto rearA=panel(-1.13,-.72)+back*.88,rearB=panel(1.13,-.72)+back*.88;
        frost::quad(road,left,rearA,rearB,rightEdge,coal,coal*.8,coal*.8,coal);
        for(int sign:{-1,1}){
            const double u=sign*1.13;
            const auto top=panel(u,.47),bottom=panel(u,-.73),heel=panel(u,-.72)+back*.88;
            frost::triangle(road,sign>0?bottom:top,sign>0?top:bottom,heel,coal,coal,coal);
        }
        paint(0.,-.13,1.13,.60,0.,coal);
        paint(0.,.014,1.054,.39,.009,amber);
        if(side<0){
            for(double u:{-.51,.51})for(int sign:{-1,1}){
                const double edge=u+.43*sign;
                auto a=panel(u,.31,.021),b=panel(edge,-.124,.021);
                auto c=panel(edge,-.297,.021),d=panel(u,.11,.021);
                if(sign<0)std::swap(b,d);
                frost::quad(road,a,b,c,d,coal,coal,coal,coal);
            }
            return;
        }
        const auto elevation=[&](double x){auto p=at(x,0.);return grid.ground(p.x,p.y);};
        const auto grade=std::clamp(int(std::lround(100.*(elevation(32.)-elevation(24.))/8.)),0,99);
        // Stencilled percent grade over the steepest eight metres.
        auto digit=[&](double centreX,int value){
            constexpr unsigned masks[]={0x3f,6,0x5b,0x4f,0x66,0x6d,0x7d,7,0x7f,0x6f};
            constexpr double bars[][4]={{0.,.276,.17,.035},{.142,.139,.035,.103},
                {.142,-.114,.035,.103},{0.,-.25,.17,.035},{-.142,-.114,.035,.103},
                {-.142,.139,.035,.103},{0.,.013,.17,.035}};
            for(unsigned j=0;j<7;++j)if(masks[value]&(1u<<j)){
                const auto* b=bars[j];
                paint(centreX+b[0],b[1],b[2],b[3],.022,coal);
            }
        };
        digit(-.25,grade/10);digit(.22,grade%10);
        paint(.597,.158,.06,.065,.022,coal);paint(.86,-.123,.06,.065,.022,coal);
        frost::quad(road,panel(.532,-.25,.022),panel(.85,.282,.022),
                    panel(.932,.282,.022),panel(.614,-.25,.022),coal,coal,coal,coal);
        frost::triangle(road,panel(-.977,-.23,.022),panel(-.535,.197,.022),
                        panel(-.535,-.23,.022),coal,coal,coal);
    }
    Vec3 apron(Vec3 p) const {
        const double scuff=.54*noise(p.x*.52,p.y*.48)+.46*noise(p.x*.14,p.y*.19);
        const auto offset=p-origin;
        const double a=std::abs(offset.x),b=std::abs(offset.y);
        const double corner=smooth(2.55,5.07,std::min(a,b))*smooth(10.,15.25,a+b);
        const double turn=smooth(6.28,9.4,std::max(a,b))*(1.-smooth(.31,.70,std::abs(std::min(a,b)-1.86)));
        const auto pigment=mix(rgb(0x524941),rgb(0x968264),scuff);
        return mix(mix(pigment,rut,turn*.78),grass,corner);
    }
    void start() const {
        // Compacted turning apron, tyre scrub and a worn registration ring.
        constexpr int sectors=96;
        const auto point=[&](double angle,double range){
            const double a=std::cos(angle),b=std::sin(angle);
            const double reach=std::min(10./std::max(std::abs(a),std::abs(b)),15.8/(std::abs(a)+std::abs(b)));
            return at(a*range*reach,b*range*reach);
        };
        for(int i=0;i<sectors;++i){
            const double a=2.*pi*i/sectors,b=2.*pi*(i+1)/sectors;
            for(int k=0;k<7;++k){
                const Vec3 p=point(a,k/7.),q=point(a,(k+1)/7.),r=point(b,(k+1)/7.),s=point(b,k/7.);
                patch(p,q,r,s,.018,apron(p),apron(q),apron(r),apron(s));
            }
        }
        for(int i=0;i<4;++i){
            const double a=i*pi*.5;
            arc(6.45,6.88,a+.16,a+1.26,15,.029,rut*1.21);
            arc(7.58,7.81,a+.27,a+1.29,16,.044,chalk*.93);
            arc(8.19,8.52,a+.66,a+.91,4,.045,amber);
        }
        for(int side:{-1,1}){
            const double y=side*1.86;
            for(int sign:{-1,1}){
                const double x=sign*9.94;
                const auto a=at(0.,y-.40),b=at(x,y-.40),c=at(x,y+.40),d=at(0.,y+.40);
                patch(a,b,c,d,.036,rut*1.15,apron(b),apron(c),rut*1.15);
                block(sign*5.65,side*2.39,.89,.112,.054,chalk);
                block(sign*6.42,side*1.83,.12,.45,.054,chalk);
            }
        }
    }
    void lane(int index) const {
        frost::Random random{0xc1a5u+unsigned(index)*307u};
        const double phase=index*1.904;
        const auto bend=[&](double x){
            return smooth(10.,34.,x)*(.54*std::sin(x*.088+phase)+.31*std::sin(x*.166-phase))
                +smooth(69.,113.,x)*((index&1)?4.6:-5.8);
        };
        struct Edge {double span;Vec3 colour;};
        constexpr Edge profile[]={{0.,rgb(0x5c5542)},{.69,rgb(0x796853)},{1.25,rgb(0x907d63)},
            {1.44,rgb(0x72644c)},{1.67,rut},{2.08,rgb(0x5a4c39)},{2.37,rgb(0x746548)},
            {2.65,rgb(0x89775a)},{3.38,rgb(0x6f6047)},{4.17,rgb(0x535643)},{5.33,grass}};
        constexpr double end=116.;
        const auto station=[&](double x,int side,const Edge& edge){
            const double s=edge.span;
            const auto w=noise(x*.24+phase,side*3.27+11.);
            const double gutter=(w-.5)*(.35+.59*std::max(0.,s-2.8));
            const double width=(s+gutter*smooth(.2,1.7,s))*(1.-.22*smooth(102.,end,x));
            const auto p=at(x,bend(x)+width*side);
            const double scatter=noise(p.x*.87,p.y*.74);
            const double wash=noise(p.x*.10,p.y*.13);
            const double wear=smooth(.45,.82,noise(p.x*.52-14.,p.y*.56+.7));
            const auto tint=mix(edge.colour,rgb(0x4b4738),wear*.48)*(.665+.37*scatter+.31*wash);
            const auto rutted=mix(tint,grass,smooth(94.+7.*scatter,end,x));
            const auto pigment=x<14.?mix(apron(p),rutted,smooth(10.,14.,x)):rutted;
            return std::pair{p,pigment};
        };
        const int samples=66+quality*10;
        for(int side:{-1,1}){
            for(int k=0;k<samples;++k){
                const double a=mix(10.,end,double(k)/samples),b=mix(10.,end,double(k+1)/samples);
                auto [p,cp]=station(a,side,profile[0]);
                auto [q,cq]=station(b,side,profile[0]);
                for(std::size_t l=1;l<std::size(profile);++l){
                    const auto [r,cr]=station(b,side,profile[l]);
                    const auto [s,cs]=station(a,side,profile[l]);
                    patch(p,q,r,s,.018,cp,cq,cr,cs);
                    p=s;cp=cs;q=r;cq=cr;
                }
            }
            // Alternating lug marks fade in and out of damp track sections.
            const double spacing=quality==0?.59:.46;
            for(double x=10.34;x<104.;x+=spacing){
                const double damp=noise(x*.115+phase,side*5.09);
                if(damp<.24||random.next()<.12)continue;
                const double y=bend(x)+side*1.86;
                for(int l:{-1,1}){
                    const double w=l*random.range(.22,.36);
                    const double dx=l<0?.096:0.;
                    const auto tint=rut*random.range(.73,.96);
                    strip(at(x+dx,y),at(x+dx+.097,y),at(x+dx-.056,y+w),at(x+dx-.153,y+w),.032,tint);
                }
            }
            for(int i=0;i<70+quality*44;++i){
                const double x=random.range(10.3,105.),y=bend(x)+side*random.range(2.54,5.17);
                const double w=random.range(.025,.137),l=w*random.range(.48,1.7);
                const Vec3 p=at(x,y);
                const auto color=mix(rgb(0x403d37),rgb(0x897f6c),random.next());
                const auto offset=forward*random.range(-.58*l,.55*l);
                strip(p-forward*l,p-right*w+offset,p+forward*l,p+right*(w*.71)+offset,.034,color);
            }
            board(side);
            for(double x:{14.,30.,46.,49.,65.,82.,99.})
                marker(at(x,bend(x)+side*5.79),x==46.||x==49.,side);
        }
        // Distinct chevrons at the foot of each climb and a faded apex bar.
        for(double x:{11.4,12.8})arrow(x,0.,.81,1.18,.048,amber);
        for(int sign:{-1,1}){
            for(double x:{45.4,48.5})block(x,bend(x)+sign*3.5,.14,.71,.047,chalk*.84);
            for(double x:{19.,25.,31.,37.})
                block(x,bend(x)+sign*3.91,.62,.12,.049,amber*.84);
        }
    }
    void landing(bool cliff) const {
        // Split orange signal panels and a four-point white cross are still
        // legible when only the margin is visible around the dropped vehicle.
        const double scale=cliff?.702:.88;
        arc(0.,8.98*scale,0.,2.*pi,72,.022,coal);
        arc(0.,8.13*scale,0.,2.*pi,72,.041,rgb(0x706a54));
        for(int i=0;i<4;++i){
            const double a=i*pi*.5;
            arc(7.43*scale,8.51*scale,a+.065,a+1.505,20,.067,flag);
            arc(5.97*scale,6.34*scale,a+.14,a+1.43,16,.062,chalk);
            arc(3.48*scale,3.9*scale,a+.20,a+1.37,12,.062,chalk);
        }
        for(int side:{-1,1}){
            block(side*3.14*scale,0.,1.98*scale,.49*scale,.079,chalk);
            block(0.,side*3.14*scale,.49*scale,1.98*scale,.079,chalk);
            block(side*7.91*scale,0.,.93*scale,.37*scale,.091,chalk);
            block(0.,side*7.91*scale,.37*scale,.93*scale,.091,chalk);
            if(cliff){
                // Two tied signal strips draped over the lip face the
                // low-altitude arrival route from the west.
                block(-8.67,side*9.6,2.36,1.42,.065,flag);
                for(double x:{-9.55,-7.65})block(x,side*9.6,.29,1.42,.12,chalk);
            }
        }
        block(0.,0.,.86*scale,.86*scale,.075,flag);
    }
};
} // namespace training_ground_detail

inline void trainingGround(const Terrain& terrain,frost::Batches& batches,const frost::Grid& grid,int quality){
    const int variant=terrain.variant();
    if(variant<1||variant>3)return;
    Vec3 origin=Training::island;
    if(variant==2)origin.x+=6.5;
    auto& road=batches.tile(frost::Material::Road,origin);
    training_ground_detail::Field field{grid,road,quality,origin};
    if(variant!=3){field.landing(variant==2);return;}
    field.start();
    constexpr Vec3 direction[]={frost::ex,frost::ey,-frost::ex,-frost::ey};
    for(int i=0;i<4;++i){
        field.forward=direction[i];field.right=cross(frost::ez,field.forward);
        field.lane(i);
    }
}
