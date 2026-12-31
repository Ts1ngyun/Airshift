#include "HUDPaint.h"
#include "Sim/Courses.h"

namespace air_ui {
void Paint::PlaneIcon(double A,double B,double D,int Kind,Color C){
    const auto Stroke=[&](double X0,double Y0,double X1,double Y1,double Thickness){
        Line(A+D*X0,B+D*Y0,A+D*X1,B+D*Y1,C,std::max(1.2,D*Thickness));
    };
    if(Kind==0){
        Stroke(0,-.91,0,.78,.29);
        for(int Side:{-1,1}){
            const double P=Side;
            Stroke(.08*P,-.38,.77*P,.27,.17);
            Stroke(.12*P,.17,.75*P,.28,.21);
            Stroke(.14*P,-.13,.43*P,.19,.24);
            Stroke(.08*P,.47,.47*P,.77,.16);
            Stroke(.15*P,.75,.45*P,.77,.12);
        }
    }else if(Kind==3){
        Stroke(0,-.72,0,.78,.25);
        Stroke(-.85,-.08,.85,-.08,.16);Stroke(-.48,.62,.48,.62,.115);
        for(int Side:{-1,1}){
            Stroke(.78*Side,-.44,.78*Side,.17,.15);
            Arc(A+.78*Side*D,B-.33*D,D*.38,0.,2.*air::pi,C,1.25,20);
        }
    }else{
        Stroke(0,-.77,0,.23,Kind==1?.34:.26);Stroke(0,.12,0,.95,.1);
        Stroke(-.21,.81,.21,.81,.1);
        if(Kind==2)Stroke(-.58,0,.58,0,.13);
        for(int Sign:{-1,1})Stroke(-.61,-.17+Sign*.53,.61,-.17-Sign*.53,.071);
        Arc(A,B-D*.17,D*.79,0.,2.*air::pi,Dim(C,.6),1.,32);
    }
}
void Paint::WeaponIcon(double A,double B,double D,air::Weapon Id,Color C){
    using Wp=air::Weapon;
    if(Id==Wp::None)return;
    const bool Gun=Id==Wp::Cannon20||Id==Wp::Cannon25||Id==Wp::Cannon30||Id==Wp::MG762||Id==Wp::AA20||Id==Wp::AA30;
    auto Stroke=[&](double X1,double Y1,double X2,double Y2,double Weight){
        Line(A+X1*D,B+Y1*D,A+X2*D,B+Y2*D,C,Weight*D);
    };
    if(Gun){
        Box(A-.25*D,B-.121*D,.87*D,.242*D,C);
        Box(A+.66*D,B-.158*D,.072*D,.316*D,C);
        Stroke(-.82,0,-.32,0,.13);Stroke(-.65,0,-.32,0,.21);
        Stroke(-.87,0,-.53,.075,.058);Stroke(-.87,0,-.53,-.075,.058);
    }else{
        Stroke(-.81,0,.81,0,.132);Stroke(-.95,0,-.60,0,.072);
        for(double Sign:{-1.,1.}){
            Stroke(.5,.01*Sign,.78,.22*Sign,.072);Stroke(.74,0,.79,.23*Sign,.061);
            Stroke(-.22,0,.04,.167*Sign,.051);Stroke(.04,0,.04,.167*Sign,.067);
        }
    }
}
void Paint::MissionIcon(double A,double B,int Mode,Color C,double D){
    auto Stroke=[&](double x,double y,double x1,double y1,double width=2.){
        Line(A+x*D,B+y*D,A+x1*D,B+y1*D,C,width);
    };
    if(Mode==8){
        Arc(A,B,D*.67,0.,air::pi*2.,C,1.8,24);
        Arc(A,B,D*.31,0.,air::pi*2.,C,1.9,20);
        Stroke(.07,-.08,.83,-.83,2.3);Stroke(.51,-.54,.54,-.81);Stroke(.52,-.54,.8,-.55);
    }else if(Mode==9){
        Arc(A,B,D*.74,air::pi,2.*air::pi,C,2.,18);
        for(int Sign:{-1,1}){
            Stroke(Sign*.74,0.,.17*Sign,.5);
            Stroke(Sign*.32,0.,.12*Sign,.5);
        }
        Stroke(-.74,0.,.74,0.);Box(A-D*.21,B+D*.49,D*.42,D*.32,C);
    }else if(Mode==10){
        Arc(A,B,D*.77,0.,air::pi*2.,C,2.,22);
        Stroke(0.,0.,.47,-.52,2.5);Arc(A,B,D*.43,-1.9,-.27,C,2.,9);
        Stroke(-.42,.37,.45,.37);Stroke(-.27,.2,.27,.2);
    }else if(Mode==5){
        for(int I=-1;I<=1;++I){
            const double u=.46*I;
            Stroke(u*.42,.54,u*1.37,-.68+.22*std::abs(I),2.6);
            Stroke(u*1.37-.16,-.42+.22*std::abs(I),u*1.37,-.68+.22*std::abs(I));
            Stroke(u*1.37+.08,-.42+.22*std::abs(I),u*1.37,-.68+.22*std::abs(I));
        }
        Stroke(-.56,.74,.56,.74);
    }else if(Mode==6){
        Arc(A,B,D*.74,-2.8,1.72,C,2.2,24);
        Arc(A,B,D*.51,-2.55,1.27,C,1.6,20);
        Stroke(-.76,.65,.25,-.19,2.6);Stroke(-.19,-.14,.25,-.19);Stroke(.12,.22,.25,-.19);
    }else if(Mode==7){
        Stroke(0,-.69,.71,-.46);Stroke(0,-.69,-.71,-.46);
        for(int Sign:{-1,1}){
            Stroke(Sign*.71,-.46,Sign*.55,.29);Stroke(Sign*.55,.29,0,.78);
            Stroke(Sign*.35,.16,0,-.17);
        }
    }else if(Mode==3){
        Stroke(-.78,.62,.55,-.62,2.5);Stroke(-.58,-.62,.75,.62,2.5);
        for(int Sign:{-1,1}){Stroke(Sign*.59,-.62,Sign*.58,-.24);Stroke(Sign*.59,-.62,Sign*.20,-.59);}
    }else if(Mode==4){
        for(int Sign:{-1,1}){
            Stroke(0,-.58,Sign*.88,-.12);Stroke(Sign*.88,-.12,0,.26);
            Stroke(Sign*.53,.08,Sign*.53,.41);Stroke(Sign*.53,.41,0,.62);
        }
        Stroke(.88,-.12,.88,.37);
    }else{
        Arc(A,B,.58*D,0,2*air::pi,C,1.9,24);
        for(int Sign:{-1,1}){Stroke(0,.4*Sign,0,.86*Sign);Stroke(.4*Sign,0,.86*Sign,0);}
        Box(A-1.7,B-1.7,3.4,3.4,C);
    }
}

// A small, interactive chart built from the exact active course. Plotted with
// north on the right, so the long stretches of the strait use the full width.
// The profile axis is cumulative 3D distance between hoop centres.
void Paint::Briefing(double A,double B,double D,double Height){
    const auto& O=R.Pilot.opt;
    using Trial=air::Arcade;
    const int Mode=O.course,Tier=O.challengeTier;
    const auto Plan=Trial::rulesFor(Mode,Tier,O.aircraft,O.wavePace);
    const bool Site=Mode==Trial::swarm;
    const double L=A+19.,E=A+D-19.,Span=E-L,Top=B+56.,Base=B+Height-113.;
    const auto Grid=Ink(0x77b4ce,.13f);
    const auto Surface=Ink(0x0b1925);
    const auto Title=Ink(0xe7f4fa);
    Shade=false;
    Box(A+3.,B+6.,D,Height,Dim(Dark,.2));
    Fade(A,B,D,Height,Ink(0x162b39,.969f),Ink(0x091620,.983f));
    Outline(A,B,D,Height,Dim(White,.17),1.);
    Fade(A,B,D,2.,Aqua,Dim(Aqua,0.),true);
    Text(Z(Trial::routeName(Mode,Tier,O.spaceSwarm)),L,B+14.,22.,Title,0,true);
    Box(A+1.,Top-2.,D-2.,Base-Top+4.,Surface);
    for(int n=1;n<10;++n)Box(A+n*D/10.,Top-2.,1.,Base-Top+4.,Grid);
    for(int n=1;n<6;++n)Box(A+1.,Top-2.+(Base-Top+4.)*n/6.,D-2.,1.,Grid);
    // Tiny orientation mark, independent of the player's map rotation.
    Text(TEXT("N"),E-22.,Top+4.,13.,Muted,0,true);
    Line(E-10.,Top+12.,E+3.,Top+12.,Muted,1.3);
    Chevron(E+4.,Top+12.,1,4.,Muted,1.25);
    if(Site){
        Right(Num(Plan.personnel)+TEXT(" 名射手"),E,B+18.,17.,Amber,true);
        const double cx=(L+E)*.5,cy=(Top+Base)*.5;
        const auto posts=O.spaceSwarm?Trial::spaceFormation():Trial::formation(Plan.personnel,O.seed);
        const double scale=O.spaceSwarm?std::min(Span-14.,Base-Top-21.)/1000.:std::min((Span-74.)/110.,(Base-Top-37.)/70.);
        const double cap=54.*scale;
        if(!O.spaceSwarm)for(int side:{-1,1}){
            const double x=cx+side*(cap+15.);
            Line(x,cy-37.*scale,x,cy+37.*scale,Dim(White,.4),1.);
            for(int dir:{-1,1})
                Line(x,cy+37.*scale*dir,x-side*9.,cy+37.*scale*dir,Dim(White,.4),1.);
        }
        for(int n=0;n<Plan.personnel;n++){
            const auto& point=posts[n];
            const double x=cx+point.x*scale,y=cy+point.y*scale;
            Box(x-3.,y-3.,6.,6.,Amber);
            Box(x-1.,y-1.,2.,2.,Lime);
        }
        const double y=Base+15.;
        Text(TEXT("入场离地"),L,y,16.,Muted);
        Text(TEXT("轮射间隔"),L+Span*.52,y,16.,Muted);
        Text(TEXT("300 m"),L,y+23.,24.,White,0,true);
        Text(FString::Printf(TEXT("%.2f s"),Plan.spacing*100./O.wavePace),L+Span*.52,y+23.,24.,White,0,true);
        Text(TEXT("每个亮点代表一名射手"),L,y+64.,15.,Quiet);
        return;
    }
    const auto line=air::courses::get(Mode,Tier).path;
    double xmin=line.front().x,xmax=xmin,ymin=line.front().y,ymax=ymin;
    double low=line.front().z,high=low;
    std::array<double,Trial::maxGates> distances{};
    for(int n=0;n<Plan.rings;++n){
        const auto& v=line[n];
        if(n)distances[n]=distances[n-1]+(v-line[n-1]).length();
        xmin=std::min(xmin,v.x);xmax=std::max(xmax,v.x);
        ymin=std::min(ymin,v.y);ymax=std::max(ymax,v.y);
        low=std::min(low,v.z);high=std::max(high,v.z);
    }
    const auto length=distances[Plan.rings-1];
    const double scale=std::min((Span-22.)/std::max(1.,xmax-xmin),(Base-Top-38.)/std::max(1.,ymax-ymin));
    const auto Project=[&](air::Vec3 v){
        return FVector2D{(E+L)*.5+(v.x-(xmin+xmax)*.5)*scale,(Base+Top)*.5+(v.y-(ymin+ymax)*.5)*scale};
    };
    const auto Profile=[&](int n){
        return FVector2D{L+Span*distances[n]/std::max(1.,length),Base+91.-42.*(line[n].z-low)/std::max(1.,high-low)};
    };
    int pick=-1;
    const bool scrolling=Hover(A,Base+4.,D,105.);
    const double px=R.Input.pointerX/S,py=R.Input.pointerY/S;
    if(scrolling||Hover(A,Top,D,Base-Top)){
        double closest=scrolling?1.e9:25.;
        for(int n=0;n<Plan.rings;++n){
            const auto coord=scrolling?Profile(n):Project(line[n]);
            const double d=scrolling?std::abs(coord.X-px):std::hypot(coord.X-px,coord.Y-py);
            if(d<closest){closest=d;pick=n;}
        }
    }
    Right(FString::Printf(TEXT("%.2f km"),length*.001),E,B+16.,19.,Aqua,true);
    for(int pass=0;pass<2;++pass)for(int n=1;n<Plan.rings;++n){
        const auto p=Project(line[n-1]),q=Project(line[n]);
        const auto next=Profile(n-1),step=Profile(n);
        const bool active=pick==n||pick==n-1;
        const auto lineInk=active?Lime:pick<0?Aqua:Ink(0x439785);
        Line(p.X,p.Y,q.X,q.Y,pass?lineInk:Dim(Dark,.82),pass?(active?3.:2.2):6.);
        if(pass){
            Line(next.X,next.Y,step.X,step.Y,lineInk,1.8);
            Box(step.X-1.,step.Y+3.,2.,Base+96.-step.Y,Dim(Aqua,active?.6:.17));
        }
    }
    for(int n=0;n<Plan.rings;n++){
        const auto p=Project(line[n]);
        if(!n){
            Arc(p.X,p.Y,6.2,0.,2.*air::pi,Dark,4.,16);
            Arc(p.X,p.Y,5.3,0.,2.*air::pi,Lime,2.3,16);
        }else if(n==Plan.rings-1){
            Box(p.X-5.,p.Y-5.,10.,10.,White);
            Box(p.X-2.,p.Y-2.,4.,4.,Dark);
        }else{
            Box(p.X-2.,p.Y-2.,4.,4.,White);
        }
    }
    if(Mode==Trial::blockade){
        for(const auto& gun:air::courses::guns){
            const auto p=Project(gun);
            Diamond(p.X,p.Y,7.,Dark,4.5);
            Diamond(p.X,p.Y,7.,Orange,2.2);
            Box(p.X-2.,p.Y-2.,4.,4.,Orange);
        }
        Diamond(L+4.,Top+13.,4.2,Orange,1.8);
        Text(TEXT("AA"),L+14.,Top+4.,14.,Orange,0,true);
    }
    if(pick<0){
        Text(TEXT("高度差  ")+Num(high-low)+TEXT(" m"),L,Base+13.,16.,Title,0,true);
        Right(Num(low)+TEXT(" – ")+Num(high)+TEXT(" m"),E,Base+13.,16.,Muted);
    }else{
        const auto p=Project(line[pick]),q=Profile(pick);
        Arc(p.X,p.Y,8.6,0.,2.*air::pi,White,2.,20);
        Box(q.X-1.,Base+43.,2.,55.,Dim(White,.54));
        Box(q.X-3.,q.Y-3.,6.,6.,White);
        Text(TEXT("第 ")+Num(pick+1)+TEXT(" 环   ")+Num(line[pick].z)+TEXT(" m"),L,Base+13.,17.,Lime,0,true);
        Right(FString::Printf(TEXT("%.2f km"),distances[pick]*.001),E,Base+13.,16.,Muted);
    }
}

void Paint::Hangar(){
    using namespace air::hangar;
    using Trial=air::Arcade;
    Shade=false;
    const auto& O=R.Pilot.opt;
    const int Craft=O.aircraft,Mode=O.course;
    const bool Event=Trial::supported(Mode);
    const bool Practice=air::Training::active(Mode);
    const bool Drop=Mode==air::Training::delivery,AA=Mode==air::Training::defence;
    const auto& Setup=O.training;
    const int Target=Setup.type(Mode);
    const bool IsAA=air::Drills::type(Target)==air::Unit::AA;
    const double L=std::max(54.,X-1040.),E=W-L,Span=E-L,Side=369.;
    const double Anchor=H-411.,Foot=H-108.,Extra=H-1080.;
    const auto Hair=Dim(White,.155);
    const auto TitleInk=Ink(0xc9dae3);
    constexpr const TCHAR* AirName[]={TEXT("F-45A"),TEXT("MH-33D"),TEXT("AH-1035D"),TEXT("CSV-35")};
    constexpr const TCHAR* Role[]={TEXT("固定翼"),TEXT("侦察直升机"),TEXT("突击直升机"),TEXT("运输直升机")};
    constexpr const TCHAR* Levels[]={TEXT("轻松"),TEXT("标准"),TEXT("困难")};
    const auto Label=[&](double A,double B,const FString& Name,double Size=21.) {
        Box(A,B+3.,4.,Size-2.,Aqua);
        Box(A+6.,B+3.,1.,Size-2.,Dim(Aqua,.37));
        Text(Name,A+16.,B,Size,White,0,true);
    };
    const auto Chip=[&](double A,double B,double D,double Height,const FString& LabelText,bool On,Pick Which,int Value,double Size=18.){
        const bool Over=Hover(A,B,D,Height);
        Box(A,B,D,Height,On?Ink(0x17453f):Over?Ink(0x294151):Dim(White,.073));
        if(Over||On)Outline(A,B,D,Height,On?Aqua:Dim(Aqua,.44),1.35);
        if(On){Box(A,B+Height-2.,D,2.,Aqua);Fade(A,B,D,Height,Dim(Aqua,.04),Dim(Aqua,.11));}
        Center(LabelText,A+D*.5,B+(Height-Size)*.5-1.,Size,On?Aqua:Over?White:Muted,On);
        Hotspot(A,B,D,Height,EHot::Choose,int(Which),Value);
    };

    // The viewport is a live scene. Reserve clear space for drag/zoom,
    // and keep the two side panels separate from the aircraft silhouette.
    Fade(0,0,W,270.,Dim(Ink(0x041018),.92),Dim(BaseInk,0.));
    Fade(0,0,L+Side+205.,Anchor,Dim(Ink(0x06111e),.91),Dim(BaseInk,0.),true);
    Fade(0,Anchor-195.,W,196.,Dim(BaseInk,0.),Dim(Ink(0x081320),.99));
    Box(0,Anchor,W,H-Anchor,Ink(0x0b1620,.996f));
    Fade(0,Anchor,W,266.,Dim(Ink(0x233a4d),.45),Dim(BaseInk,0.));
    Box(0,Anchor,W,1.,Dim(White,.21));
    Fade(L,Anchor,420.,2.,Dim(Aqua,.76),Dim(Aqua,0.),true);

    Box(0,0,W,97.,Dim(Ink(0x07131d),.72));
    Box(0,96.,W,1.,Hair);
    Badge(L+24.,48.);
    Text(TEXT("AIRSHIFT"),L+67.,28.,30,White,0,true);
    Line(L+229.,32.,L+222.,65.,Dim(Aqua,.61),1.5);
    Text(TEXT("掠空"),L+241.,34.,19.,Muted,0,true);
    const double TabsW=std::min(1165.,Span-640.),TabW=TabsW*.2;
    const double Tabs=X-TabsW*.5-5.;
    constexpr const TCHAR* Names[]={TEXT("自定义训练"),TEXT("狗斗对练"),TEXT("飞行教学"),TEXT("趣味挑战"),TEXT("专项训练")};
    for(int I=0;I<5;++I){
        const double A=Tabs+I*TabW;
        const bool On=I==3?Event:I==4?Practice:Mode==I+2,Over=Hover(A,5.,TabW,90.);
        const auto Tint=On?Aqua:Over?White:Muted;
        if(On||Over){
            Fade(A+1.,0.,TabW-2.,96.,Dim(Aqua,.005),Dim(Aqua,On?.204:.11));
            Line(A+8.,94.,A+TabW-8.,94.,On?Aqua:Dim(Aqua,.69),On?3.:1.5);
            if(On)Box(A+TabW*.5-20.,92.,40.,3.,Lime);
        }
        const double CenterX=A+TabW*.5;
        const bool Short=TabW<198.;
        const double Size=Short?19.:21.,Title=(I==0?5.:4.)*Size;
        const double Start=CenterX-(Title+(Short?34.:76.))*.5;
        if(!Short)MissionIcon(Start+15.,48.,I==3?7:I==4?8:I+2,Tint,16.);
        const double Left=Start+(Short?0.:40.);
        Text(Names[I],Left,47.-Size*.58,Size,Tint,0,true);
        const double keyA=Left+Title+11.;
        Box(keyA,37.,23.,22.,On?Aqua:Dim(White,.07));
        if(!On)Outline(keyA,37.,23.,22.,Dim(White,.26),1.);
        Center(Num(I+1),keyA+11.5,38.5,15.,On?Navy:Muted,true);
        Hotspot(A,5.,TabW,90.,EHot::Choose,int(Pick::Course),I==3?R.ChallengePage:I==4?(Practice?Mode:8):I+2);
    }
    const bool HelpOver=Hover(E-306.,24.,147.,49.);
    const bool GearOver=Hover(E-145.,24.,145.,49.);
    if(HelpOver)Box(E-306.,24.,147.,49.,Dim(White,.1));
    if(GearOver)Box(E-145.,24.,145.,49.,Dim(White,.1));
    Cap(E-293.,35.,36.,TEXT("F1"));
    Text(TEXT("操作指南"),E-246.,36.,18.,HelpOver?Aqua:White,0,true);
    Line(E-151.,33.,E-151.,64.,Hair);
    for(int J=0;J<3;++J){
        const double B=40.+J*8.5,Knob=E-123.+(J==1?12.:6.);
        Line(E-123.,B,E-102.,B,GearOver?Aqua:White,1.5);
        Box(Knob-2.,B-3.,4.,6.,GearOver?Aqua:White);
    }
    Text(TEXT("训练设置"),E-86.,36.,18.,GearOver?Aqua:White,0,true);
    Hotspot(E-306.,24.,147.,49.,EHot::Help);
    Hotspot(E-145.,24.,145.,49.,EHot::Tab,0);

    // Each airframe plate is rendered from the actual geometry.
    const double At=139.+.34*Extra;
    Label(L,At,AA?TEXT("来袭机型"):TEXT("选择机型"));
    Right(AA?TEXT("武直攻顶"):TEXT("↑   ↓    切换"),L+Side,At+3.,16.,TitleInk);
    for(int I=0;I<4;++I){
        if(AA&&I!=2)continue;
        const double B=At+49.+(AA?0:I)*107.;
        const bool Enabled=AA||air::Training::wing(Mode,I);
        const bool On=AA||I==Craft,Over=Enabled&&Hover(L,B,Side,96.);
        const auto BG=On?Ink(0x12403e):Over?Ink(0x1c3c48):Ink(0x07121e);
        Fade(L,B,Side,96.,Dim(BG,.97),Dim(BG,On?.91:.7),true);
        if(On||Over){
            Fade(L,B,225.,96.,Dim(Aqua,On?.22:.108),Dim(Aqua,0.),true);
            Box(L,B,4.,96.,On?Aqua:White);
            Outline(L,B,Side,96.,On?Aqua:Dim(White,.44),1.);
            if(On){Box(L+Side-29.,B,29.,26.,Aqua); Tick(L+Side-14.5,B+13.,Navy,.9);}
        }else Box(L,B+95.,Side,1.,Hair);
        const auto Tint=On?Lime:White;
        const double W0=I==3?159.:171.;
        Texture(R.World.Deck(I),L+97.-W0*.5,B+48.-W0*.2,W0,W0*.4,On?1.:Over?.98:.89);
        Box(L+184.,B+28.,1.,41.,Dim(White,On?.24:.095));
        Text(AirName[I],L+205.,B+18.,23,Tint,0,true);
        Text(Enabled?Role[I]:TEXT("本项不可用"),L+205.,B+53.,16.,On?Aqua:Muted);
        if(!Enabled)Box(L,B,Side,96.,Dim(BaseInk,.44));
        else if(!AA)Hotspot(L,B,Side,96.,EHot::Choose,int(Pick::Aircraft),I);
    }
    if(AA){
        for(int Row=0;Row<2;++Row){
            const double B=At+159.+Row*160.;
            Box(L,B,Side,148.,Ink(0x07151f,.94f));
            Outline(L,B,Side,148.,Hair);
            Text(Row?TEXT("武直血量"):TEXT("防空车血量"),L+14.,B+10.,19.,White,0,true);
            Right(Row?TEXT("来袭   /   AH-1035D"):TEXT("驾驶   /   LAV-AA"),L+Side-14.,B+12.,16.,Row?Amber:Aqua,true);
            const int Current=Row?Setup.heavyHealth:Setup.aaHealth;
            for(int I=0;I<8;++I){
                const int HP=air::Training::healthSteps[I];
                Chip(L+12.+(I%4)*88.,B+43.+(I/4)*49.,81.,43.,
                     HP?Num(HP):FString(TEXT("无限")),Current==HP,Row?Pick::HeavyHealth:Pick::AAHealth,HP);
            }
        }
    }
    Shade=true;
    const double A0=L+Side+56.;
    const auto Pin=A0+8.,Py=145.+.34*Extra;
    const auto CustomMap=Mode==2?R.PersonalMap:nullptr;
#if defined(AIRSHIFT_MAC_PLAYER) || defined(AIRSHIFT_MAC_INSPECT)
    if(Mode==2||Drop||Mode==Trial::swarm){
        const double Y0=Py-18.;
        const double X0=Pin+49.;
        Text(TEXT("地图"),Pin-7.,Y0+11.,17.,White,0,true);
        double edge=X0;
        bool DetailMap=false;
        if(Mode==Trial::swarm){
            Chip(edge,Y0,128.,43.,TEXT("霜湾阵地"),!O.spaceSwarm,Pick::SwarmMap,0);
            edge+=136.;
            if(R.Installed[2]){
                Chip(edge,Y0,149.,43.,TEXT("航天基地"),O.spaceSwarm,Pick::SwarmMap,2);
                edge+=157.;
            }
            DetailMap=O.spaceSwarm&&R.Installed[2];
            Text(O.spaceSwarm?TEXT("分散部署    /    多方向轮射"):TEXT("集中部署    /    机场轮射"),X0,Y0+54.,16.,TitleInk,0,true);
        }else if(Drop){
            Chip(edge,Y0,128.,43.,TEXT("自制图"),!Setup.iceland,Pick::DropMap,0);
            edge+=136.;
            if(R.Installed[1]){
                Chip(edge,Y0,110.,43.,TEXT("攀升"),Setup.iceland,Pick::DropMap,1);
                edge+=118.;
            }
            DetailMap=Setup.iceland&&R.Installed[1];
            Text(Setup.iceland?TEXT("火山高地    /    只部署空投目标"):TEXT("霜湾群岛    /    自制摘车场地"),X0,Y0+54.,16.,TitleInk,0,true);
        }else{
            const int Current=CustomMap?(R.MapSlot?R.MapSlot:3):0;
            const int N=5;
            constexpr const TCHAR* Titles[]={TEXT("霜湾群岛"),TEXT("攀升"),TEXT("航天基地"),TEXT("个人部署"),TEXT("导入地图")};
            for(int I=0;I<N;++I){
                if((I==3&&!R.HasDraft&&Current!=3)||(I==4&&!R.HasImport&&Current!=4))continue;
                if(I>=1&&I<=2&&!R.Installed[I])continue;
                const bool Active=Current==I;
                const double D=I==1?96.:126.;
                const bool Over=Hover(edge,Y0,D,43.);
                Box(edge,Y0,D,43.,Active?Ink(0x12433f,.97f):Ink(0x07151e,Over?.97f:.85f));
                Outline(edge,Y0,D,43.,Active?Aqua:Dim(White,Over?.77:.29));
                if(Active)Box(edge,Y0+40.,D,3.,Aqua);
                Center(Titles[I],edge+D*.5,Y0+10.,18.,Over||Active?Aqua:White,true);
                Hotspot(edge,Y0,D,43.,EHot::SelectMap,I);
                edge+=D+8.;
            }
            DetailMap=CustomMap&&!CustomMap->geometryKey.empty()&&
                      ((air::detailSet(*CustomMap)=="Iceland"&&R.Installed[1])||(air::detailSet(*CustomMap)=="SpaceCenter"&&R.Installed[2]));
            if(CustomMap){
                Text(FlightString(air::mapCaption(*CustomMap,14))+TEXT("    /    ")+Num(CustomMap->routes.size())+
                     TEXT(" 个部署点    ·    M 地图工坊"),X0,Y0+54.,16.,TitleInk,0,true);
            }else Text(TEXT("默认部署    /    按 I 导入或将地图 ZIP 拖入机库"),X0,Y0+54.,16.,TitleInk,0,true);
        }
        if(DetailMap){
            edge+=12.;
            Chip(edge,Y0,91.,43.,TEXT("高模"),O.highMaps,Pick::MapDetail,1);
            Chip(edge+96.,Y0,91.,43.,TEXT("低模"),!O.highMaps,Pick::MapDetail,0);
            // The detail tier and drawable size are independent. Show the
            // actual render target here, including a resized Retina window.
            const double Q=X0+((Drop||Mode==Trial::swarm)?296.:431.);
            const double Top=Y0+49.;
            Text(TEXT("画质"),Q,Top+5.,16.,TitleInk,0,true);
            constexpr const TCHAR* Labels[]={TEXT("低"),TEXT("中"),TEXT("高")};
            for(int I=0;I<3;++I){
                const double A=Q+46.+I*47.;
                const bool Active=O.quality==I,Over=Hover(A,Top,42.,32.);
                Box(A,Top,42.,32.,Active?Ink(0x12433f,.97f):Ink(0x07151e,Over?.97f:.86f));
                Outline(A,Top,42.,32.,Active?Aqua:Dim(White,Over?.77:.29));
                Center(Labels[I],A+21.,Top+5.,17.,Over||Active?Aqua:White,true);
                Hotspot(A,Top,42.,32.,EHot::MapQuality,I);
            }
            Text(Num(R.ViewWidth)+TEXT(" × ")+Num(R.ViewHeight),Q+199.,Top+6.,16.,TitleInk,0,true);
        }
    }else
#endif
    {
        Diamond(Pin,Py+6.,8.,White,1.7);
        Box(Pin-1.8,Py+4.,3.6,3.6,Aqua);
        Text(TEXT("霜湾群岛    /    FROST BAY"),Pin+23.,Py-6.,17.,White,0,true);
    }
    const bool Inspect=R.Showroom.held||Hover(A0,Py-30.,E-A0-((Event||Practice)?346.:0.),Anchor-Py-108.);
    const auto InfoEnd=E-((Event||Practice)?365.:0.);
    if(Mode==3){
        const auto FilmButton=[&](double A,double D,const FString& Label0,EHot Action){
            const bool Active=Hover(A,Py-16.,D,44.);
            Box(A,Py-16.,D,44.,Dim(BaseInk,Active?.86:.68));
            Box(A,Py+26.,D,2.,Active?Aqua:Dim(Aqua,.57));
            Center(Label0,A+D*.5,Py-6.,17.,Active?Aqua:White,true);
            Hotspot(A,Py-16.,D,44.,Action);
        };
#ifdef AIRSHIFT_MAC_PLAYER
        FilmButton(InfoEnd-358.,170.,TEXT("B    打开回放"),EHot::OpenFilm);
#endif
        FilmButton(InfoEnd-178.,178.,TEXT("O    观察上局"),EHot::Observe);
    }else if((Mode!=2&&!Drop&&Mode!=Trial::swarm)||InfoEnd-Pin>950.)Right(Inspect?TEXT("拖动旋转     滚轮缩放     右键复位"):TEXT("离线训练    ·    0.2.15"),InfoEnd,Py-6.,17.,White,true);
    const auto CTR=Anchor-130.;
    Text(AA?TEXT("LAV-AA"):AirName[Craft],A0-3.,CTR,59.,White,0,true);
    Text(AA?TEXT("防空车"):Role[Craft],A0,CTR+77.,20.,TitleInk,0,true);
    const int Ceiling[]={1100,600,600,800};
    Line(A0+139.,CTR+81.,A0+139.,CTR+101.,Dim(White,.29));
    Text(AA?FString(TEXT("炮塔   80°")):TEXT("限高   ")+Num(Ceiling[Craft])+TEXT(" m"),A0+163.,CTR+79.,18.,Muted);
    Shade=false;
    if(Event)Briefing(E-338.,At-9.,338.,386.+.17*Extra);
    if(Practice){
        const double A=E-338.,B=At-9.,D=338.;
        Box(A,B,D,383.,Ink(0x07151f,.94f));Box(A,B,D,2.,Dim(Aqua,.83));
        Outline(A,B,D,383.,Dim(White,.19));
        if(!AA){
            Text(Drop?TEXT("空投车型"):TEXT("地面靶车"),A+18.,B+16.,20.,White,0,true);
            Right(FString::Printf(TEXT("%02d   /   06"),Target+1),E-17.,B+19.,16.,Aqua,true);
            const bool Hov=Hover(A+5.,B+57.,D-10.,132.);
            Fade(A+1.,B+53.,D-2.,147.,Dim(Aqua,Hov?.118:.059),Dim(Aqua,.013));
            for(int I=1;I<5;++I)Box(A+I*D*.2,B+54.,1.,145.,Dim(White,.04));
            Texture(R.World.Deck(15+Target),A+30.,B+49.,D-60.,(D-60.)/2.5);
            Chevron(A+22.,B+109.,-1,7.,Hov?Aqua:Muted);Chevron(E-22.,B+109.,1,7.,Hov?Aqua:Muted);
            Center(Unit(air::Drills::type(Target)),A+D*.5,B+161.,19.,White,true);
            Hotspot(A+1.,B+52.,D*.5-1.,144.,EHot::Choose,int(Pick::Target),(Target+5)%6);
            Hotspot(A+D*.5,B+52.,D*.5-1.,144.,EHot::Choose,int(Pick::Target),(Target+1)%6);
            constexpr const TCHAR* Type[]={TEXT("防空车"),TEXT("主战坦克"),TEXT("步战车"),TEXT("轻型坦克"),TEXT("突击车"),TEXT("战术车")};
            for(int I=0;I<6;++I)Chip(A+15.+(I%2)*158.,B+209.+(I/2)*56.,150.,48.,Type[I],I==Target,Pick::Target,I,17.);
        }else{
            const bool Far=Setup.standoff;
            Text(Far?TEXT("挂远打击练习"):TEXT("攻顶高度"),A+18.,B+16.,20.,White,0,true);
            Right(TEXT("AH-1035D"),E-17.,B+18.,17.,Aqua,true);
            const double T=B+54.;
            Box(A+1.,T,D-2.,115.,Dim(Aqua,.038));
            constexpr double DX[]={0.,.27,.64,.85,.91,1.},DY[]={.17,.22,.22,.31,.66,.18};
            const auto PX=[&](int I){return A+35.+(Far?I*.2:DX[I])*267.;};
            const auto PY=[&](int I){return T+(Far?34.-17.*std::cos(I*2.25):DY[I]*118.);};
            for(int I=0;I<3;++I)Line(A+19.,T+21.+I*37.,E-16.,T+21.+I*37.,Dim(White,.115));
            for(int I=1;I<6;++I){
                const double BX=PX(I),BY=PY(I);
                Line(PX(I-1),PY(I-1),BX,BY,Far||I<4?Aqua:I==4?Amber:Muted,2.1);
                Diamond(BX,BY,4.,!Far&&I==4?Amber:Aqua,1.6);
            }
            PlaneIcon(A+33.,PY(0),17.,2,White);
            if(Far){
                Text(TEXT("400–600 m   变高横移"),A+22.,T+73.,17.,TitleInk,0,true);
                Text(TEXT("800–900 m    三维斜距"),A+19.,B+181.,18.,White,0,true);
                Text(TEXT("线控导弹    持续修正弹道"),A+19.,B+212.,18.,White,0,true);
                Text(Setup.gun?TEXT("30 mm    留意横向提前量"):TEXT("20 mm 射程不足，建议换 30 mm"),A+19.,B+243.,17.,Setup.gun?Aqua:Amber,0,true);
            }else{
                Text(TEXT("500 m 以上进近"),A+22.,T+43.,16.,TitleInk,0,true);
                Text(TEXT("420 m 决策"),A+153.,T+74.,16.,Amber,0,true);
                Text(TEXT("900 m    线控导弹"),A+19.,B+181.,18.,White,0,true);
                Text(TEXT("700 m    反载具火箭弹"),A+19.,B+212.,18.,White,0,true);
                Text(TEXT("550 m    头顶盲区快修"),A+19.,B+243.,18.,White,0,true);
            }
            const double CW=(D-46.)/3.;
            for(int I=0;I<3;++I)Chip(A+15.+I*(CW+8.),B+282.,CW,47.,
                I==0?TEXT("直线"):I==1?TEXT("M 字"):TEXT("挂远打击"),I==Setup.pattern(),Pick::Evasive,I,16.);
            Text(TEXT("其他机型开发中，请等待后续版本"),A+19.,B+343.,16.,Muted);
        }
    }
    // Loadout changes stay on the active airframe. Fixed mounts show no affordance.
    if(Craft!=3||AA){
        for(int I=0;I<2;++I){
            const double D=std::min(288.,(Span-854.)*.5);
            const double A=E-(2-I)*D-(1-I)*12.,B=Anchor-118.;
            const auto Id=air::loadout(O,I!=0);
            const int Count=AA?2:I==0?air::primaryCount(Craft):air::secondaryCount(Craft);
            const int Value=AA?(I==0?Setup.gun:Setup.missile):I==0?O.primary[Craft]:O.secondary[Craft];
            const bool Over=Count>1&&Hover(A,B,D,88.);
            Fade(A,B,D,88.,Over?Ink(0x194446):Ink(0x112331,.89f),Ink(0x0a1621,.89f));
            Outline(A,B,D,88.,Over?Dim(Aqua,.63):Dim(White,.13),1.);
            Box(A,B,D,1.,Dim(White,.29));
            Text(I?TEXT("副武器"):TEXT("主武器"),A+18.,B+12.,16.,Muted,0,true);
            Right(TEXT("行程 ")+Num(air::playerRange(Id,AA?100:O.rangeScale))+TEXT(" m"),A+D-113.,B+12.,15.,Aqua,true);
            Text(Weapon(Id),A+18.,B+43.,20.,White,0,true);
            WeaponIcon(A+D-80.,B+25.,35.,Id,Over?Aqua:Muted);
            if(Count>1){
                Chevron(A+D-23.,B+45.,1,8.,Aqua,2.5);
                for(int J=0;J<Count;++J)Box(A+D-87.+J*17.,B+60.,13.,3.,Value==J?Aqua:Dim(White,.35));
                Hotspot(A,B,D,88.,EHot::Choose,int(AA?(I?Pick::AltAA:Pick::MainAA):(I?Pick::Alt:Pick::Main)),(Value+1)%Count);
            }
        }
    }else Right(TEXT("运输任务    /    无机载武器"),E,Anchor-70.,20.,Muted,true);

    const double Detail=E-478.,Cards=Detail-48.-L,B0=Anchor+75.,DeckBase=Foot-26.;
    Line(Detail-25.,Anchor+33.,Detail-25.,DeckBase,Hair,1.);
    const auto ActiveGroup=preset(O);
    Label(L,Anchor+27.,Practice?TEXT("专项训练"):Event?TEXT("选择挑战"):Mode==4?TEXT("训练课目"):Mode==3?TEXT("选择对手"):TEXT("来袭预设"));
    Right(TEXT("←   →    切换"),L+Cards,Anchor+30.,16.,Muted);
    if(Mode==4&&Craft==0){
        Chip(L+142.,Anchor+17.,156.,42.,TEXT("基础与切圈"),O.lesson<9,Pick::Lesson,0,17.);
        Chip(L+306.,Anchor+17.,178.,42.,TEXT("进阶机动与实战"),O.lesson>=9,Pick::Lesson,9,17.);
    }
    if(Mode!=4){
        const int N=Event||Practice?3:4;
        const double Gap=12.,D=(Cards-(N-1)*Gap)/N;
        const double Tall=DeckBase-B0,ArtHeight=std::min(Tall,D/2.5);
        const int Set[]={7,6,8,4};
        const int Rivals[]={9,10,11,5};
        for(int I=0;I<N;++I){
            const double A=L+I*(D+Gap);
            const int Art=Practice?12+I:Event?4+I:Mode==3?Rivals[I]:Set[I];
            const int Sel=Practice?Mode-8:Event?Mode-5:Mode==3?O.opponent:ActiveGroup;
            const bool On=I==Sel,Over=Hover(A,B0,D,Tall);
            const double Width=ArtHeight*2.5;
            const auto Tint=On?Aqua:Over?White:Muted;
            Box(A,B0,D,Tall,On?Ink(0x122f32):Over?Ink(0x233946):Ink(0x142532));
            Texture(R.World.Deck(Art),A+(D-Width)*.5,B0,Width,ArtHeight,On?1.:Over?.98:.83);
            Fade(A,B0,D,ArtHeight,Dim(BaseInk,.09),Dim(BaseInk,.02));
            Fade(A,B0+ArtHeight*.32,D,ArtHeight*.68,Dim(BaseInk,0.),Dim(BaseInk,On?.52:.66));
            Fade(A,B0,D,52.,Dim(BaseInk,.61),Dim(BaseInk,0.));
            if(On||Over){
                Outline(A,B0,D,Tall,On?Aqua:Dim(White,.71),On?2.:1.3);
                Box(A,B0+Tall-3.,D,3.,Tint);
                if(On){
                    Box(A+D-34.,B0,34.,31.,Aqua);
                    Tick(A+D-17.,B0+15.,Navy,1.12);
                    const double age=air::sat((R.UISeconds-R.SelectionAt)/.30);
                    if(age<1.)Box(A+1.,B0+1.,D-2.,Tall-2.,Dim(Aqua,.115*(1.-age)));
                }
            }else Outline(A,B0,D,Tall,Dim(White,.115),1.);
            const auto CardTitle=Practice?Z(air::courseName(8+I)):Event?Z(air::courseName(5+I)):Mode==3?FString(I==3?TEXT("轮换机型"):AirName[I]):Z(presets[I].name);
            Shade=true;
            if(Practice){
                constexpr const TCHAR* Type[]={TEXT("机载武器"),TEXT("限时拦截"),TEXT("地面防空")};
                MissionIcon(A+30.,B0+25.,8+I,White,15.);
                Text(Type[I],A+53.,B0+14.,17.,White,0,true);
            }else if(Event){
                MissionIcon(A+30.,B0+25.,5+I,White,15.);
                constexpr const TCHAR* Series[]={TEXT("生存"),TEXT("竞速"),TEXT("突围")};
                Text(Series[I],A+53.,B0+14.,17.,White,0,true);
                const auto Record=R.Book.best(5+I,O.challengeTier,Craft,O.spaceSwarm);
                if(Record.stars)Stars(A+D-83.,DeckBase-36.,Record.stars,9.);
            }else{
                Box(A+13.,B0+11.,35.,26.,Dim(Navy,.73));
                Center(FString::Printf(TEXT("%02d"),I+1),A+30.5,B0+13.,16.,White,true);
            }
            const double Ty=DeckBase-(Event||Practice?54.:49.);
            Text(CardTitle,A+18.,Ty,Event||Practice?25.:21.,On?Lime:White,0,true);
            if(!Event&&Mode==2){
                const auto& group=presets[I];
                int count=group.aa+group.road;
                for(unsigned mask=unsigned(group.mask);mask;mask>>=1)count+=int(mask&1u);
                if(D>280.||I!=2)Right(count?Num(count)+TEXT(" 项"):TEXT("无火力"),A+D-14.,Ty+4.,16.,On?Aqua:Muted);
            }
            if(Event){
                const auto tipName=Z(Trial::routeName(5+I,O.challengeTier,O.spaceSwarm));
                if(D>342.)Right(tipName,A+D-17.,B0+Tall-47.,17.,On?Aqua:TitleInk,true);
            }
            Shade=false;
            Hotspot(A,B0,D,Tall,EHot::Choose,int(Event||Practice?Pick::Course:Mode==3?Pick::Opponent:Pick::Preset),Practice?8+I:Event?I+5:I);
        }
    }else{
        const double D=(Cards-22.)/3.,Height=(DeckBase-B0-18.)/3.;
        const int First=O.lesson>=9?9:0;
        for(int I=First;I<std::min(First+9,classCount(Craft));++I){
            const double A=L+(D+11.)*((I-First)%3),B=B0+(Height+9.)*((I-First)/3);
            const bool On=I==O.lesson,Over=Hover(A,B,D,Height);
            Box(A,B,D,Height,On?Ink(0x154039):Over?Ink(0x1f3339):Dim(White,.065));
            if(On){Box(A,B,4.,Height,Aqua);Outline(A,B,D,Height,Dim(Aqua,.63));}
            Text(FString::Printf(TEXT("%02d"),I+1),A+20,B+Height*.5-10.,16.,On?Aqua:Quiet,0,true);
            Text(Z(title(Craft,I)),A+70.,B+Height*.5-13.,20.,On?Lime:White,0,true);
            if(On)Tick(A+D-27.,B+Height*.5,Aqua);
            Hotspot(A,B,D,Height,EHot::Choose,int(Pick::Lesson),I);
        }
    }
    if(Practice){
        const auto Selector=[&](double B,const FString& Name,int Value,int Low,int High,Pick Field,const FString& LabelUnit){
            Text(Name,Detail,B+9.,18.,Muted);
            const double A=Detail+106.,D=231.,P=double(Value-Low)/(High-Low);
            Box(A,B+20.,D,3.,Dim(White,.23));Box(A,B+20.,P*D,3.,Aqua);
            Box(A+P*D-3.,B+13.,6.,17.,Lime);
            Hotspot(A,B+2.,D,40.,EHot::Slider,int(Field),int(Field));
            if(Hover(A,B+2.,D,40.))Outline(A+P*D-6.,B+10.,12.,23.,Aqua);
            Right(Num(Value)+LabelUnit,E,B+8.,19.,Aqua,true);
        };
        if(AA){
            Text(TEXT("天空属于哈夫克（辅助瞄准）"),Detail,Anchor+27.,20.,White,0,true);
            Right(Key(air::Act::Mode)+(Setup.takeover?TEXT("    交还 / 接管"):TEXT("    局内切换瞄具")),E,Anchor+29.,17.,Aqua,true);
            constexpr double Starts[]={0.,98.,227.,380.};
            constexpr double Sizes[]={90.,121.,145.,98.};
            for(int I=0;I<4;++I)
                Chip(Detail+Starts[I],B0,Sizes[I],47.,Z(air::Training::leadName(I)),I==Setup.sightPreset(),Pick::LeadMode,I,17.);
            const auto Keys=[&](int Col,int Row,const FString& Name,const FString& Binding){
                const double A=Detail+Col*249.,B=B0+66.+Row*34.;
                Text(Name,A,B,17.,Muted);
                Right(Binding,A+229.,B,Binding.Len()>10?14.5:17.,White,true);
            };
            Keys(0,0,TEXT("前进倒车"),Key(air::Act::More)+TEXT(" / ")+Key(air::Act::Less));
            Keys(1,0,TEXT("车体转向"),Key(air::Act::Left)+TEXT(" / ")+Key(air::Act::Right));
            Keys(0,1,TEXT("车内开镜"),Key(air::Act::Zoom));
            Keys(1,1,TEXT("炮手视角"),Key(air::Act::Seat));
            Box(Detail,B0+134.,478.,1.,Hair);
            Text(Setup.takeover?TEXT("接管开启    自动选位、驾驶、瞄准、控热和开火"):TEXT("提示：车头朝上坡，借坡度抬高炮口。"),Detail,B0+146.,18.,Aqua,0,true);
            Text(TEXT("武直规避难度"),Detail,B0+185.,17.,Muted);
            for(int I=0;I<3;++I)Chip(Detail+148.+I*112.,B0+172.,106.,42.,Levels[I],I==O.difficulty,Pick::Level,I,17.);
        }else if(Drop){
            Text(TEXT("叫车落点"),Detail,Anchor+27.,21.,White,0,true);
            Right(TEXT("伞降 10 s   /   反推 1.5 s"),E,Anchor+30.,17.,TitleInk);
            for(int I=0;I<3;++I)Chip(Detail+I*162.,B0,154.,47.,Z(Setup.siteName(I)),I==Setup.location,Pick::Location,I);
            Chip(Detail,B0+59.,233.,46.,TEXT("自动投放    3 s"),!Setup.manual,Pick::Manual,0);
            Chip(Detail+243.,B0+59.,235.,46.,Key(air::Act::Mark)+TEXT("    手动叫车"),Setup.manual,Pick::Manual,1);
            constexpr const TCHAR* Hint[]={TEXT("岩壁遮挡侧射，从洞口正上方压下。"),TEXT("跑道净空，可练习俯冲和侧向截击。"),TEXT("从海面进近，可在落点下方开火。")};
            Text(Setup.iceland&&Setup.location==1?TEXT("沿海岸低空进近，预留抬头距离。"):
                 Setup.iceland&&Setup.location==2?TEXT("利用崖壁隐蔽，从低于落点的位置射击。"):
                 Hint[Setup.location],Detail,B0+122.,18.,White);
            Text(IsAA?TEXT("落地 0.5 秒后，AA 启动德穆兰 Pro 反击。"):TEXT("落地前击毁载具，未击毁则本轮失败。"),Detail,B0+159.,17.,IsAA?Aqua:Amber,0,true);
        }else{
            Text(TEXT("靶车设置"),Detail,Anchor+27.,21.,White,0,true);
            Text(Setup.ground.delay==air::Training::never?FString(TEXT("单次打击")):
                 TEXT("换点 ≥ ")+Num(air::Drills::minRelocation)+TEXT(" m"),Detail+111.,Anchor+30.,17.,Muted);
            Right(O.duration?Num(O.duration/60)+TEXT(" 分钟   ›"):FString(TEXT("不限时   ›")),E,Anchor+29.,17.,Aqua,true);
            Hotspot(E-140.,Anchor+14.,140.,50.,EHot::Choose,int(Pick::Time),O.duration==120?300:O.duration?0:120);
            Chip(Detail,B0,130.,46.,TEXT("静止"),!Setup.moving,Pick::Moving,0);
            Chip(Detail+140.,B0,130.,46.,TEXT("移动"),Setup.moving,Pick::Moving,1);
            if(IsAA)Chip(Detail+280.,B0,198.,46.,Setup.returnFire?TEXT("AA 还击    开"):TEXT("AA 还击    关"),Setup.returnFire,Pick::ReturnFire,!Setup.returnFire);
            Selector(B0+51.,TEXT("车速"),Setup.speed,5,85,Pick::Speed,TEXT(" km/h"));
            if(IsAA)Selector(B0+95.,TEXT("AA 准度"),Setup.accuracy,0,100,Pick::Accuracy,TEXT("%"));
            else Text(TEXT("移动时沿跑道往返，掉头前减速。"),Detail,B0+105.,18.,Muted);
        }
    }else if(Event){
        const auto Rules=Trial::rulesFor(Mode,O.challengeTier,Craft,O.wavePace);
        const auto Best=R.Book.best(Mode,O.challengeTier,Craft,O.spaceSwarm);
        const bool Open=Mode==Trial::swarm&&O.stingerFree;
        Text(Open?TEXT("不限时练习"):Z(Trial::routeName(Mode,O.challengeTier,O.spaceSwarm)),Detail,Anchor+27.,21.,White,0,true);
        Right(Open?FString(TEXT("不计入个人纪录")):Best.points>0?TEXT("个人最佳    ")+Num(Best.points):FString(TEXT("暂无通关纪录")),E,Anchor+29.,17.,!Open&&Best.points?Amber:Muted,true);
        const auto Obj=Open?FString(TEXT("持续规避毒刺")):Mode==Trial::swarm?TEXT("存活并避开 ")+Num(Rules.quota)+TEXT(" 发毒刺"):
            TEXT("飞抵终点，穿过 ")+Num(Rules.quota)+TEXT(" / ")+Num(Rules.rings)+TEXT(" 环");
        Text(Obj,Detail,B0-2.,24.,Lime,0,true);
        if(Mode==Trial::swarm){
            const bool Over=Hover(E-148.,B0-7.,148.,42.);
            Box(E-148.,B0-7.,148.,42.,Over?Ink(0x195149):Dim(White,.085));
            Cap(E-137.,B0+1.,25.,TEXT("T"),false,25.,14.);
            Center(Open?TEXT("不限时"):TEXT("01:15"),E-64.,B0+1.,20.,White,true);
            Chevron(E-14.,B0+14.,1,6.,Aqua);
            Hotspot(E-148.,B0-7.,148.,42.,EHot::Choose,int(Pick::StingerTime),!Open);
            Text(O.spaceSwarm?TEXT("离地 300 m 入场。射手分散在基地各区。"):TEXT("全机型离地 300 m 入场。射手持续轮射。"),Detail,B0+43.,18.,Muted);
            Text(Open?TEXT("保持在锁定区内。按 T 切回计时挑战。"):TEXT("飞出锁定区后可折返。按 T 切换不限时。"),Detail,B0+72.,18.,Muted);
        }else{
            Right(Clock(Rules.seconds),E,B0-2.,24.,White,true);
            Text(Mode==Trial::coast?Z(air::courses::get(Mode,O.challengeTier).detail):TEXT("两辆 AA 只打 30 mm 机炮，全程无导弹。"),Detail,B0+43.,18.,Mode==Trial::coast?Muted:Amber);
            Text(TEXT("半径 ")+Num(Rules.radius)+TEXT(" m    /    穿心加分    /    漏环 +4 秒"),Detail,B0+74.,18.,Muted);
        }
        Text(TEXT("难度"),Detail,DeckBase-44.,18.,Muted,0,true);
        const double Slot=126.;
        for(int I=0;I<3;++I)
            Chip(E-3*Slot+I*Slot,DeckBase-57.,Slot-7.,52.,Levels[I],I==O.challengeTier,Pick::Tier,I);
        Text(TEXT("Q / E"),Detail,DeckBase-18.,13.,Quiet);
    }else if(Mode==4){
        Text(TEXT("课目   ")+FString::Printf(TEXT("%02d"),O.lesson+1),Detail,Anchor+30.,17.,Aqua,0,true);
        Right(TEXT("F3  下一项"),E,Anchor+30.,16.,Muted);
        Text(Z(title(Craft,O.lesson)),Detail,B0-3.,27.,White,0,true);
        // Split at a natural pause instead of squeezing an explanation into
        // a single line. All descriptions are authored in Hangar.cpp.
        const std::string Hint=tip(Craft,O.lesson);
        const auto Stop=Hint.find("。"),Comma=Hint.find("，");
        const auto Split=std::min(Stop,Comma);
        const bool Two=Split!=std::string::npos&&Split+3<Hint.size();
        Text(FlightString(Two?Hint.substr(0,Split+3):Hint),Detail,B0+45.,18.,Muted);
        if(Two)Text(FlightString(Hint.substr(Split+3)),Detail,B0+75.,18.,Muted);
        const auto Binds=FlightString(keyLine(R.Pilot,O.lesson));
        Text(Binds,Detail,B0+111.,Binds.Len()>27?14.:16.,Aqua,0,true);
        Text(TEXT("切换座舱   ")+Key(air::Act::Seat),Detail,DeckBase-39.,17.,TitleInk);
        Button(E-214.,DeckBase-57.,214.,TEXT("观看示范    F2"),EHot::Launch,false,1);
    }else{
        const bool Duel=Mode==3;
        Text(Duel?TEXT("对手机动"):TEXT("训练规则"),Detail,Anchor+26.,21.,White,0,true);
        if(Duel){
            Right(TEXT("交错入场  /  1,500 m"),E,Anchor+30.,17.,Muted);
            constexpr const TCHAR* Styles[]={TEXT("巡航"),TEXT("机动"),TEXT("专家")};
            for(int I=0;I<3;++I)Chip(Detail+I*162.,B0,154.,39.,Styles[I],O.rivalStyle==I,Pick::Style,I,17.);
            if(O.opponent==0||O.opponent==3){
                Text(TEXT("敌机 25 mm  +"),Detail,B0+59.,16.,TitleInk,0,true);
                for(int I=0;I<3;++I)Chip(Detail+126.+I*120.,B0+48.,112.,40.,
                    I==0?TEXT("70 mm"):I==1?TEXT("雷达"):TEXT("空空"),O.rivalStore==I,Pick::RivalStore,I,16.);
            }else Text(O.opponent==1?TEXT("对手挂载    7.62 mm 机枪   +   反步兵火箭弹"):
                TEXT("对手挂载    反载具火箭弹   +   空空导弹"),Detail,B0+58.,17.,TitleInk,0,true);
        }else{
            Right(ActiveGroup<0?FString(TEXT("已自定义")):Z(presets[ActiveGroup].name),E,Anchor+29.,17.,Aqua,true);
            const bool Over=Hover(Detail,B0,478.,51.);
            Box(Detail,B0,478.,51.,Over?Ink(0x274244):Dim(White,.08));
            Text(TEXT("来袭类型与强度"),Detail+18.,B0+13.,18.,White,0,true);
            Right(TEXT("逐项设置"),E-43.,B0+13.,17.,Aqua);
            Chevron(E-21.,B0+25.,1,7.,Aqua);
            Hotspot(Detail,B0,478.,51.,EHot::Tab,1);
        }
        Text(Duel?TEXT("对手开火"):TEXT("敌方开火"),Detail+(Mode==2?245.:0.),B0+(Duel?108.:82.),18.,Muted);
        const bool Fire=O.enemyFire;
        const double B=B0+(Duel?98.:72.);
        Right(Fire?TEXT("开启"):TEXT("关闭"),E-75.,B+9.,17.,Fire?Aqua:Muted,true);
        Box(E-58.,B+7.,58.,27.,Fire?Ink(0x2da383):Ink(0x3f5056));
        Box(E-(Fire?27.:54.),B+11.,23.,19.,White);
        Hotspot(E-151.,B,151.,42.,EHot::Choose,int(Pick::Fire),0);
        const double TimeY=Mode==2?B0+68.:DeckBase-55.;
        const double TimeX=Mode==2?Detail+231.:E;
        Text(TEXT("每轮时长"),Detail,TimeY+16.,18.,Muted);
        Right(O.duration?Num(O.duration/60)+TEXT(" 分钟"):FString(TEXT("不限时")),TimeX-32.,TimeY+15.,19.,White,true);
        Chevron(TimeX-10.,TimeY+26.,1,7.,Aqua);
        Hotspot(TimeX-228.,TimeY,228.,50.,EHot::Choose,int(Pick::Time),O.duration==120?300:O.duration?0:120);
    }
    if(air::Training::adjustable(Mode)){
        const auto& Rules=Setup.rules(Mode);
        const double B=DeckBase-54.;
        const auto Cycle=[&](double A,const FString& Name,const FString& Value,Pick Field,int Previous,int Next){
            Text(Name,A,B+14.,17.,Muted);
            const double Edge=A+85.;
            for(int I=0;I<2;++I){
                const double Left=Edge+I*74.;
                const bool Over=Hover(Left,B,74.,50.);
                Box(Left,B,74.,50.,Over?Ink(0x24474b):Dim(White,.08));
                Chevron(Left+(I?57.:17.),B+25.,I?1:-1,6.,Over?White:Aqua);
                Hotspot(Left,B,74.,50.,EHot::Choose,int(Field),I?Next:Previous);
            }
            Center(Value,Edge+74.,B+13.,18.,Aqua,true);
        };
        Cycle(Detail,TEXT("自身血量"),Rules.hp?Num(Rules.hp):FString(TEXT("无限")),Pick::PlayerHealth,
              air::Training::stepHealth(Rules.hp,-1),air::Training::stepHealth(Rules.hp,1));
        Cycle(E-233.,Mode==2?TEXT("敌方重生"):TEXT("靶车重生"),RespawnLabel(Rules.delay),Pick::Respawn,
              Rules.next(-1,Mode==2),Rules.next(1,Mode==2));
    }
    Box(0,Foot,W,108.,Ink(0x07111b));
    Box(L,Foot,Span,1.,Hair);
    Cap(L,Foot+41.,50.,TEXT("Esc"));
    Text(TEXT("退出"),L+64.,Foot+42.,18.,Hover(L,Foot+25.,121.,58.)?Aqua:Muted,0,true);
    Hotspot(L,Foot+25.,121.,58.,EHot::Exit);
    Line(L+136.,Foot+35.,L+136.,Foot+73.,Hair);
    Button(L+169.,Foot+28.,191.,TEXT("操控与方案"),EHot::Tab,false,air::Settings::plansPage);
    Text(TEXT("键位"),L+396.,Foot+43.,17.,Muted);
    Text(FlightString(R.Pilot.currentPlan(air::PlanKind::Bindings)),L+455.,Foot+42.,18.,TitleInk,0,true);
    Hotspot(L+387.,Foot+24.,296.,60.,EHot::Tab,4);
#if defined(AIRSHIFT_MAC_PLAYER) || defined(AIRSHIFT_MAC_INSPECT)
    for(int I=0;I<3;++I){
        const double A0=L+690.+I*161.,B0=Foot+28.;
        const bool Over=Hover(A0,B0,152.,52.),Lit=I==2||(I==1&&CustomMap);
        Box(A0,B0,152.,52.,Dim(Over?Aqua:Lit?Ink(0x1d8f82):White,Over?.22:Lit?.24:.066));
        Outline(A0,B0,152.,52.,Dim(Over||Lit?Aqua:Muted,Over?.9:Lit?.65:.41));
        Cap(A0+11.,B0+14.,28.,I==2?TEXT("I"):I?TEXT("M"):TEXT("L"));
        Text(I==2?FString(TEXT("导入 ZIP")):I?FString(TEXT("地图工坊")):FString(TEXT("涂装工坊")),
             A0+50.,B0+14.,18.,Over||Lit?Aqua:White,0,true);
        Hotspot(A0,B0,152.,52.,I==2?EHot::ImportMap:I?EHot::MapLab:EHot::Livery);
    }
    if(Span>1850.)
#endif
    Right(Event?Z(air::courseName(Mode))+TEXT("   /   ")+Levels[O.challengeTier]:
          Z(air::courseName(Mode)),E-411.,Foot+43.,19.,TitleInk,true);
    LaunchButton(E-372.,Foot+18.,372.,72.,AA?TEXT("驾驶防空车"):Practice?TEXT("开始练习"):Mode==4?TEXT("开始实操"):Mode==Trial::swarm&&O.stingerFree?TEXT("开始练习"):Event?TEXT("开始挑战"):TEXT("开始飞行"),EHot::Launch);
}
} // namespace air_ui
