// Original range character in metres. Origin is the shoulder tube axis.
// Share one mesh across all teams. Pivot the launcher about the shoulder.
Model rangeOperator(){
    Model m;
    m.parts.resize(2);
    auto& body=m.parts[0].geo;auto& tube=m.parts[1].geo;
    body.name="Crew";tube.name="shoulder";body.texture=tube.texture="Scenery";
    auto tint=[](uint32_t c){
        return 0xff000000U|((c&255u)<<16)|(c&0xff00u)|((c>>16)&255u);
    };
    const auto fabric=tint(0x676a54),rig=tint(0x4d5646),khaki=tint(0x9b926c),rubber=tint(0x272d2c);
    const auto glass=tint(0x304551),seam=tint(0x373d38),tape=tint(0xf0b849),boot=tint(0x474133);
    const auto drab=tint(0x757858),visor=tint(0x698389),strap=tint(0x373931);
    Surface* dest=&body;
    auto face=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 d,uint32_t colour){
        const auto first=std::uint32_t(dest->vertices.size());
        const auto n=cross(b-a,d-a).unit();
        for(const auto& v:{a,b,c,d})dest->vertices.push_back({float(v.x),float(v.y),float(v.z),float(n.x),float(n.y),float(n.z),0.f,0.f,colour});
        dest->indices.insert(dest->indices.end(),{first,first+1,first+2,first,first+2,first+3});
    };
    auto sleeve=[&](Vec3 a,Vec3 b,double r,double s,uint32_t col,double stretch=1.,int sides=8){
        const auto k=(b-a).unit(),u=cross(k,std::abs(k.z)>.8?Vec3{0.,1.,0.}:Vec3{0.,0.,1.}).unit(),v=cross(k,u);
        auto edge=[&](double angle){return u*std::cos(angle)+v*(std::sin(angle)*stretch);};
        for(int i=0;i<sides;++i){
            const auto x=edge(2.*pi*i/sides),y=edge(2.*pi*(i+1)/sides);
            face(a+x*r,a+y*r,b+y*s,b+x*s,col);
            if(i%2==0){
                const auto z=edge(2.*pi*(i+2)/sides);
                face(a,a+z*r,a+y*r,a+x*r,col);
                face(b,b+x*s,b+y*s,b+z*s,col);
            }
        }
    };
    auto panel=[&](Vec3 p,Vec3 r,uint32_t col) {
        const Vec3 x{r.x,0,0},y{0,r.y,0},z{0,0,r.z};
        for(int d:{-1,1}){
            const auto a=d*x,b=d*y,c=d*z;
            face(p+a-b-c,p+a+b-c,p+a+b+c,p+a-b+c,col);
            face(p-a+b-c,p-a+b+c,p+a+b+c,p+a+b-c,col);
            face(p-a-b+c,p+a-b+c,p+a+b+c,p-a+b+c,col);
        }
    };
    // Rounded padded panels and compression straps remain legible on the
    // range camera. All detail shares the same two static buffers.
    const auto webbing=tint(0x777455),liner=tint(0x403f31),edge=tint(0x8e8c73);
    auto bag=[&](Vec3 p,Vec3 r,uint32_t col){
        auto corner=[&](int i,double a,double b){
            const double theta=pi*(i+.5)/4.;
            return p+Vec3{r.x*a*clamp(std::cos(theta)*1.33,-1.,1.),
                         r.y*a*clamp(std::sin(theta)*1.33,-1.,1.),r.z*b};
        };
        for(int i=0;i<8;++i){
            auto pt=[&](int n,double z){return corner(i+n,std::abs(z)>.84?.82:1.,z);};
            face(pt(0,-.78),pt(1,-.78),pt(1,.74),pt(0,.74),col);
            face(pt(0,.74),pt(1,.74),pt(1,1.),pt(0,1.),col);
            face(pt(0,-1.),pt(1,-1.),pt(1,-.78),pt(0,-.78),col);
            if(i%2==0){
                face(p+Vec3{0,0,r.z},pt(0,1.),pt(1,1.),pt(2,1.),col);
                face(p-Vec3{0,0,r.z},pt(2,-1.),pt(1,-1.),pt(0,-1.),col);
            }
        }
    };
    // Staggered boots, bent knees, trousers with cargo pockets.
    const Vec3 hip{-.11,-.205,-.55},chest{-.016,-.20,-.09};
    for(double side:{-1.,1.}){
        const Vec3 foot{-.11-.195*side,-.204+.228*side,-1.49};
        const Vec3 knee{.012-.112*side,-.205+side*.207,-.966};
        panel(foot+Vec3{.056,0,.043},{.143,.069,.043},rubber);
        panel(foot+Vec3{.061,0,.093},{.134,.067,.053},boot);
        sleeve(foot+Vec3{0,0,.09},foot+Vec3{0,0,.239},.082,.079,boot);
        sleeve(foot+Vec3{0,0,.197},knee,.085,.103,fabric);
        sleeve(knee,hip+Vec3{0,.101*side,0},.103,.137,rig);
        bag(knee+Vec3{.069,0.,0.},{.05,.076,.091},seam);
        bag(knee+Vec3{.104,0.,.006},{.024,.062,.071},liner);
        const auto pocket=knee+Vec3{-.057,side*.069,.226};
        bag(pocket,{.085,.047,.094},fabric);
        bag(pocket+Vec3{0.,side*.008,.054},{.092,.049,.034},rig);
        panel(pocket+Vec3{.008,side*.055,.027},{.017,.006,.031},strap);
        sleeve(foot+Vec3{0,0,.204},foot+Vec3{0,0,.238},.092,.089,seam);
    }
    sleeve(hip-Vec3{0,0,.087},chest,.154,.171,rig,1.45);
    sleeve(hip,hip+Vec3{.017,0,.083},.168,.169,strap,1.5);
    sleeve(hip+Vec3{.03,0,.135},chest+Vec3{0,0,.056},.174,.167,drab,1.56);
    bag({-.232,-.209,-.245},{.108,.173,.216},rig);
    bag({-.336,-.209,-.23},{.051,.147,.147},fabric);
    bag({-.331,-.209,-.112},{.058,.148,.042},webbing);
    for(double k:{-1.,1.}){
        const double y=-.209+k*.095;
        panel({-.391,y,-.223},{.006,.016,.141},strap);
        panel({-.399,y,-.183},{.006,.02,.019},rubber);
        panel({-.407,y,-.183},{.003,.014,.005},webbing);
        const double side=-.209+k*.174;
        bag({-.247,side,-.275},{.063,.039,.112},fabric);
        for(double z:{-.335,-.231})panel({-.247,side+k*.039,z},{.052,.005,.012},strap);
    }
    for(int i=0;i<3;++i)panel({-.389,-.207,-.318+i*.039},{.005,.078,.009},webbing);
    bag({-.142,-.393,-.15},{.054,.037,.086},rubber);
    sleeve({-.157,-.402,-.081},{-.218,-.414,.134},.006,.004,seam);
    for(int i=0;i<5;i++)panel({-.125,-.425,-.18+i*.012},{.024,.006,.002},edge);
    for(int k:{-1,1}){
        panel({-.105,-.20+k*.226,-.274},{.048,.007,.017},strap);
        panel({-.078,-.20+k*.228,-.342},{.069,.007,.016},strap);
        panel({-.042,-.20+k*.238,-.495},{.094,.014,.037},rubber);
    }
    for(int i=-1;i<=1;++i){
        panel({.128,-.206+i*.11,-.334},{.062,.05,.098},rig);
        panel({.191,-.206+i*.11,-.287},{.009,.048,.028},khaki);
    }
    for(int i:{-1,1})sleeve({.142,-.195+i*.114,-.245},{.028,-.19+i*.14,-.018},.034,.034,seam);
    // Hood, neck, wraparound goggles and a raised shell with a band.
    sleeve({.027,-.202,-.07},{.10,-.17,.131},.098,.126,rubber);
    sleeve({.127,-.172,.024},{.133,-.172,.224},.11,.146,seam,1.);
    panel({.237,-.169,.141},{.035,.112,.047},rubber);
    panel({.269,-.169,.153},{.008,.097,.027},glass);
    panel({.278,-.171,.168},{.002,.078,.004},visor);
    sleeve({.087,-.176,.195},{.075,-.176,.248},.176,.171,rig,.95,12);
    sleeve({.075,-.176,.247},{.065,-.176,.30},.171,.125,drab,.95,12);
    sleeve({.065,-.176,.30},{.065,-.176,.318},.125,.056,drab,.95,12);
    sleeve({.093,-.176,.19},{.09,-.176,.205},.18,.18,seam,.95,12);
    bag({.024,-.318,.109},{.063,.033,.075},seam);
    bag({.024,-.346,.109},{.041,.016,.052},rig);
    panel({.045,-.337,.215},{.067,.008,.021},strap);
    panel({.061,-.347,.215},{.043,.004,.008},edge);
    for(double k:{-.23,-.125}){
        bag({-.062,k,.195},{.04,.036,.036},seam);
        panel({-.10,k,.194},{.005,.024,.011},edge);
    }
    panel({.253,-.176,.23},{.034,.039,.033},seam);
    panel({.284,-.176,.238},{.013,.031,.021},rubber);
    sleeve({.053,-.361,.081},{.246,-.276,.043},.008,.007,rubber);
    sleeve({.246,-.276,.043},{.259,-.242,.049},.016,.014,seam);
    // Elbow and gloved hand tucked in to the shoulder grip.
    dest=&tube;
    sleeve({-.018,-.006,-.06},{.065,.112,-.38},.103,.08,fabric);
    sleeve({.065,.112,-.38},{.192,.004,-.202},.082,.06,rig);
    sleeve({-.016,-.417,-.071},{.207,-.414,-.318},.103,.078,fabric);
    sleeve({.207,-.414,-.318},{.424,-.086,-.129},.079,.058,drab);
    sleeve({.186,-.412,-.307},{.22,-.393,-.297},.089,.088,seam);
    sleeve({.335,-.222,-.197},{.366,-.177,-.172},.075,.071,strap);
    sleeve({.053,.096,-.342},{.068,.115,-.39},.091,.092,seam);
    bag({.099,-.485,-.187},{.043,.011,.059},strap);
    panel({.1,-.496,-.179},{.029,.003,.01},webbing);
    panel({.1,-.496,-.202},{.027,.003,.004},edge);
    sleeve({.17,.018,-.219},{.206,0,-.132},.067,.055,rubber);
    sleeve({.399,-.094,-.142},{.432,-.021,-.071},.065,.05,rubber);

    auto tubePiece=[&](double a,double b,double radius,uint32_t c) {
        sleeve({a,0,0},{b,0,0},radius,radius,c,1.,12);
    };
    tubePiece(-.73,.858,.076,rig);
    tubePiece(-.738,-.658,.094,seam);tubePiece(-.742,-.738,.07,rubber);
    tubePiece(-.59,-.554,.078,tape);
    for(double x:{-.646,-.619,-.496,-.225,-.188,.455,.69,.728})
        tubePiece(x,x+.012,.083,rubber);
    tubePiece(-.47,-.259,.078,drab);
    panel({-.369,-.081,.003},{.075,.005,.026},strap);
    for(int k=0;k<4;k++)panel({-.413+.027*k,-.088,.003},{.008,.002,.012},edge);
    for(double y:{-.056,.056})panel({.032,y,-.057},{.155,.021,.019},rubber);
    panel({.141,-.049,-.123},{.035,.026,.042},liner);
    tubePiece(.493,.53,.083,seam);tubePiece(.554,.732,.078,drab);
    tubePiece(.642,.667,.08,tape);tubePiece(.768,.864,.096,rubber);
    tubePiece(.865,.866,.077,glass);
    panel({.221,0,-.12},{.046,.041,.105},rubber);
    panel({.338,0,-.081},{.17,.063,.041},seam);
    panel({.369,-.086,.071},{.102,.047,.046},seam);
    panel({.471,-.086,.069},{.009,.035,.034},visor);
    panel({.351,.002,.091},{.027,.023,.067},rubber);
    m.silhouette={{-.28,-.32,-1.45},{.21,-.41,-1.47},{.11,.083,-1.47},
                  {-.25,-.45,-.05},{-.155,.038,-.06},{.31,-.17,.27},{.70,.012,.15},{-.67,.01,-.155}};
    return m;
}
