#include "HUDPaint.h"

namespace air_ui {
namespace menu_detail {
// Shared instrument panel and key legends. All coordinates stay in Paint's
// logical space, including the complete original mouse and slider regions.
static void Panel(Paint& P,double L,double T,double Width,double Height,Color Accent){
    P.Box(L+4.,T+9.,Width,Height,Dim(Dark,.19));
    P.Fade(L,T,Width,Height,Ink(0x142330,.99f),Ink(0x09121b,.99f));
    P.Fade(L,T,Width,138.,Dim(Accent,.035),Dim(Accent,0.));
    P.Outline(L,T,Width,Height,Dim(Pearl,.145),1.);
    P.Fade(L,T,std::min(900.,Width),2.,Dim(Accent,.98),Dim(Accent,0.),true);
}

static void KeyButton(Paint& P,double A,double B,double Width,const FString& Label,const FString& Key,
                      EHot Action,bool Main=false,int Arg=0,double KeyWidth=55.){
    const bool Over=P.Hover(A,B,Width,52.);
    if(Main)P.Fade(A,B,Width,52.,Over?White:Lime,Over?White:Aqua,true);
    else{
        P.Box(A,B,Width,52.,Over?Ink(0x253e4b):Ink(0x1b2c39));
        P.Outline(A,B,Width,52.,Over?Dim(Aqua,.65):Dim(Pearl,.18),1.);
    }
    const double Pad=std::clamp(.09*Width,13.,24.);
    P.Text(Label,A+Pad,B+13.,20.,Main?Navy:White,0.,true);
    P.Cap(A+Width-KeyWidth-Pad*.72,B+11.,KeyWidth,Key,Main,30.,17.);
    P.Hotspot(A,B,Width,52.,Action,Arg);
}

static void Icon(Paint& P,int Id,double X,double Y,Color C){
    const auto Stroke=[&](double A,double B,double D,double E,double W=2.){
        P.Line(X+A,Y+B,X+D,Y+E,C,W);
    };
    // The nine tab icons also identify related sections in the guide.
    switch(Id){
    case 0:P.MissionIcon(X,Y,2,C,15.);break;
    case 1:
        P.Arc(X,Y,11.,-2.55,3.35,C,1.8,25);
        P.Arc(X,Y,6.5,-2.31,1.66,C,1.55,16);
        Stroke(0,0,9,-10);P.Box(X-2,Y-2,4,4,C);break;
    case 2:P.PlaneIcon(X,Y,14.,0,C);break;
    case 3:
        Stroke(-8,-8,8,-8);Stroke(-10,7,-5,3);Stroke(-5,3,5,3);Stroke(5,3,10,7);
        for(int D:{-1,1}){Stroke(8*D,-8,11*D,-5);Stroke(11*D,-5,13*D,6);Stroke(13*D,6,10*D,7);}
        Stroke(-8,-2,-2,-2);Stroke(-5,-5,-5,1);P.Box(X+4,Y-3,3,3,C);break;
    case 4:
        P.Outline(X-12,Y-8,24,16,C,1.9);
        for(int I=-1;I<=1;++I)P.Box(X+6*I-1.5,Y-4,3,3,C);
        Stroke(-6,3,6,3);break;
    case 5:
        P.Outline(X-12,Y-9,24,15,C,1.85);Stroke(0,6,0,10);Stroke(-6,10,6,10);
        for(int I=-1;I<=1;++I)Stroke(I*5,-2+I,I*5,I-3-(I==0?3.:0.),2.6);
        break;
    case 6:
        P.Brackets(X,Y,10.,C,1.9);
        Stroke(-6,0,-2,0);Stroke(2,0,6,0);P.Diamond(X,Y,3.5,C,1.8);break;
    case 7:
        Stroke(-12,8,-6,8);Stroke(-6,8,1,-7,2.5);Stroke(1,-7,11,-7);
        Stroke(-11,-1,-11,-6,1.3);Stroke(11,2,11,7,1.3);break;
    case 8:
        for(int D:{-1,1}){
            Stroke(0,-11,12*D,-5);Stroke(0,1,12*D,-5);
            Stroke(0,6,12*D,0);Stroke(0,11,12*D,5);
        }break;
    case 9: // Safety
        Stroke(0,-11,-12,10);Stroke(-12,10,12,10);Stroke(12,10,0,-11);
        Stroke(0,-3,0,3,2.5);P.Box(X-1.25,Y+5,2.5,2.5,C);break;
    case 10: // Licence
        P.Outline(X-8,Y-11,16,22,C,1.85);Stroke(-4,-5,4,-5);Stroke(-4,0,4,0);Stroke(-4,5,1,5);break;
    case 12: // Wheeled anti-aircraft vehicle
        Stroke(-12,4,-12,-2);Stroke(-12,-2,7,-2);Stroke(7,-2,12,2);Stroke(12,2,12,4);
        Stroke(-6,-2,-6,-7);Stroke(-6,-7,1,-7);Stroke(1,-7,1,-2);Stroke(1,-6,10,-11);
        for(int I:{-8,0,8})P.Arc(X+I,Y+5.,2.7,0.,2.*air::pi,C,1.9,10);
        break;
    case 11: // Local storage
        P.Outline(X-10,Y-10,20,20,C,1.85);P.Outline(X-5,Y+1,10,9,C,1.85);Stroke(-5,-5,5,-5);break;
    }
}

static void Caption(Paint& P,double A,double B,const FString& Label,Color Accent){
    P.Box(A,B+4.,3.5,19.,Accent);
    P.Text(Label,A+16.,B,21.,White,0.,true);
}

// These labels describe the actual channels in Pilot::dispatch. The user can
// rebind either slot, so neither the help text nor the diagrams assume WASD.
static FString Vehicle(const air::Options& O){
    return O.course==air::Training::defence?Unit(air::Unit::AA):Z(air::frameName(O.aircraft));
}
static FString Binding(const air::Options& O,air::Act Id){
    using A=air::Act;
    if(O.course==air::Training::defence){
        switch(Id){
        case A::More:return TEXT("前进");
        case A::Less:return TEXT("倒车");
        case A::Left:return TEXT("车体左转");
        case A::Right:return TEXT("车体右转");
        case A::Power:return TEXT("制动");
        case A::Zoom:return TEXT("车内按住开镜");
        case A::Seat:return TEXT("切换炮手视角");
        case A::Primary:return TEXT("切换至机炮");
        case A::Secondary:return TEXT("切换至导弹");
        case A::Mode:return O.training.takeover?TEXT("接管 / 手动"):TEXT("切换预判瞄具");
        case A::Flare:case A::Look:case A::Boost:case A::Level:
            return Z(air::actionName(Id))+TEXT("  ·  仅飞机");
        default:break;
        }
    }else if(O.course==air::Training::delivery&&O.training.manual&&Id==A::Mark)return TEXT("呼叫空投 / 标记");
    return Z(air::actionName(Id));
}
static int DrillArt(int Mode){return 12+Mode-air::Training::strike;}

static void Traverse(Paint& P,double A,double B,double Width){
    const auto& Setup=P.R.Draft.opt.training;
    const int Counts=P.R.Menu.probeCounts;
    // Fully settled optics, stationary hull, uniform horizontal input.
    // Match Drills::drive's demand gain and rate-limited 120 Hz servo.
    constexpr int Held=48,Frames=Held+36;
    const double Alpha=1.-std::exp(-36.*air::dt);
    const double Bare=.108*Counts*Setup.sensitivity*.01;
    const double Scoped=Bare*Setup.scopeSensitivity*.01;
    const double Limit=std::max(Bare,Scoped);
    const double Left=A+19.,Span=351.,Base=B+130.,Table=A+403.;
    const auto Accent=Ink(0x9bbdff);
    const Color Colors[]={Aqua,Amber,Accent,Pearl};
    P.Box(A,B,Width,150.,Ink(0x091722));
    P.Text(TEXT("炮塔水平转角"),Left,B+10.,18.,White,0,true);
    P.Right(TEXT("松手后再观察 0.3 秒"),Left+Span,B+12.,16.,Muted);
    for(int J=0;J<5;++J)P.Line(Left,Base-J*21.,Left+Span,Base-J*21.,Dim(Pearl,J?.10:.27),1.);
    const double Release=Left+Span*Held/Frames;
    P.Box(Left,Base-84.,Release-Left,84.,Dim(Aqua,.035));
    P.Line(Release,Base-86.,Release,Base+3.,Dim(Amber,.7),1.35);
    P.Text(TEXT("武器 / 视角"),Table,B+10.,17.,Muted);
    P.Right(TEXT("目标角度"),Table+298.,B+10.,17.,Muted);
    P.Right(TEXT("0.4 秒"),Table+442.,B+10.,17.,Muted);
    P.Right(TEXT("0.7 秒"),Table+590.,B+10.,17.,Muted);
    for(int I=3;I>=0;--I){
        const double Rate=(I>=2?45.:120.)*air::dt;
        const double Goal=I%2?Scoped:Bare;
        double Angle=0.,Demand=0.,AtRelease=0.,LastY=Base;
        for(int K=1;K<=Frames;++K){
            if(K<=Held)Demand+=Goal/Held;
            if(I%2)Angle+=air::clamp((Demand-Angle)*Alpha,-Rate,Rate);
            else Angle=Demand;
            if(K==Held)AtRelease=Angle;
            const double NowY=Base-82.*Angle/Limit;
            // The dashed missile trace remains readable where both coincide.
            if(I<2||K%5<3)P.Line(Left+Span*(K-1)/Frames,LastY,Left+Span*K/Frames,NowY,Colors[I],I>=2?3.9:1.8);
            LastY=NowY;
        }
        const auto Top=B+38.+26.*I;
        P.Box(Table,Top+7.,8.,8.,Colors[I]);
        P.Text(I==0?TEXT("机炮  ·  跟随"):I==1?TEXT("机炮  ·  开镜"):I==2?TEXT("导弹  ·  跟随"):TEXT("导弹  ·  开镜"),
               Table+20.,Top,17.,Colors[I],0,true);
        P.Right(FString::Printf(TEXT("%.2f°"),Goal),Table+298.,Top,18.,Colors[I]);
        P.Right(FString::Printf(TEXT("%.2f°"),AtRelease),Table+442.,Top,18.,Colors[I]);
        P.Right(FString::Printf(TEXT("%.2f°"),Angle),Table+590.,Top,18.,Colors[I]);
    }
}
static void TraverseLimits(Paint& P,double A,double B,double Width){
    const auto& Setup=P.R.Draft.opt.training;
    const auto Hair=Dim(Pearl,.14);
    P.Line(A,B,A+Width,B,Hair);
    Caption(P,A,B+18.,TEXT("瞄具转速上限"),Aqua);
    P.Text(TEXT("水平"),A+224.,B+20.,17.,Muted);
    P.Text(TEXT("俯仰"),A+434.,B+20.,17.,Muted);
    for(int I:{0,1}){
        const double V=B+57.+I*37.;
        const Color C=I?Ink(0x9bbdff):Aqua;
        P.Text(I?TEXT("防空导弹"):TEXT("机炮"),A+17.,V,18.,White,0,true);
        for(int K:{0,1}){
            const auto U=A+163.+K*204.;
            const double Cap=I?45.:K?90.:120.;
            P.Meter(U,V+10.,101.,5.,Cap/120.,C);
            P.Right(Num(Cap)+TEXT("°/s"),U+178.,V,17.,C,true);
        }
    }
    P.Line(A+578.,B+20.,A+578.,B+124.,Hair);
    P.Text(TEXT("鼠标倍率"),A+615.,B+19.,19.,White,0,true);
    P.Text(TEXT("常规"),A+615.,B+57.,18.,Muted);
    P.Right(Num(Setup.sensitivity)+TEXT("%"),A+Width-22.,B+55.,20.,Aqua,true);
    P.Text(TEXT("开镜"),A+615.,B+94.,18.,Muted);
    P.Right(FString::Printf(TEXT("%d%% × %d%% = %.1f%%"),Setup.sensitivity,Setup.scopeSensitivity,
                           Setup.sensitivity*Setup.scopeSensitivity*.01),A+Width-22.,B+93.,19.,Amber,true);
}
static FString StrikeRule(const air::Options& O){
    const auto Delay=O.training.ground.delay;
    if(O.legacy213)return TEXT("击毁后 3 秒原地重生。");
    if(Delay==air::Training::never)return TEXT("靶车被击毁后不重生。");
    const auto When=Delay==air::Training::instant?FString(TEXT("击毁后立即")):TEXT("击毁 ")+RespawnLabel(Delay)+TEXT("后");
    return When+TEXT("换点重生，相距至少 ")+Num(air::Drills::minRelocation)+TEXT(" m。");
}
static void PracticeBrief(Paint& P,double A,double B,double Width){
    const auto& O=P.R.Draft.opt;
    const bool Drop=O.course==air::Training::delivery,AA=O.course==air::Training::defence;
    const auto Target=AA?air::Unit::Heavy:air::Drills::type(O.training.type(O.course));
    P.Fade(A,B,Width,147.,Ink(0x091421),Ink(0x101d29),true);
    P.Texture(P.R.World.Deck(DrillArt(O.course)),A,B,367.5,147.);
    P.Fade(A+282.,B,86.,147.,Dim(BaseInk,0.),Ink(0x091421),true);
    P.MissionIcon(A+408.,B+35.,O.course,Aqua,19.);
    P.Text(Z(air::courseName(O.course)),A+442.,B+20.,24.,White,0.,true);
    P.Right(Unit(Target),A+Width-21.,B+25.,19.,Aqua,true);
    P.Text(AA?TEXT("车体与炮塔独立转动，炮管最大上仰角为 80°。"):
           Drop?TEXT("伞降 10 秒，反推减速 1.5 秒。命中车身才能造成伤害。"):
           StrikeRule(O),A+395.,B+68.,19.,White);
    P.Text(AA?TEXT("武直使用线控导弹和火箭弹，发射时没有锁定告警。"):
           Drop?(Target==air::Unit::AA?TEXT("落地 0.5 秒后，德穆兰 Pro 将接管 AA 反击。"):TEXT("在载具落地前击毁它，落地即判定拦截失败。")):
           O.training.moving?TEXT("靶车沿跑道往返，转弯前减速，出弯后加速。"):TEXT("靶车停在跑道上。打开移动后按设定速度往返。"),
           A+395.,B+106.,18.,Muted);
}
} // namespace menu_detail

void Paint::Notice(){
    Shade=false;
    const double Size=std::min(728.,W*.434),L=64.,E=Size-56.,T=Y-470.;
    Fade(0,0,Size,H,Ink(0x112333,.976f),Ink(0x07101a,.989f));
    Fade(Size,0,156.,H,Dim(Dark,.46),Dim(Dark,0.),true);
    Box(Size-1.,0,1.,H,Dim(Pearl,.17));
    Fade(Size-2.,T+63.,2.,H*.49,Dim(Aqua,.85),Dim(Aqua,0.));
    Badge(L+24.,T+18.);
    Text(TEXT("AIRSHIFT"),L+65.,T,29.,White,0.,true);
#if PLATFORM_MAC
    Right(TEXT("Mac    /    Metal"),E,T+8.,17.,Muted,true);
#else
    Right(TEXT("WIN64    /    UE 5.9"),E,T+8.,17.,Muted,true);
#endif
    Line(L,T+64,E,T+64,Dim(Pearl,.19),1.1);
    Text(TEXT("掠空"),L-3.,T+87.,79.,White,0,true);
    Line(L+190.,T+118.,L+180.,T+174.,Dim(Aqua,.58),1.65);
    Text(TEXT("离线飞行训练"),L+210.,T+135.,25.,Aqua,0.,true);
    Text(TEXT("游玩须知与免责声明"),L,T+216.,28.,White,0.,true);
    auto Item=[&](int Id,double B,const FString& Name,const FString& First,const FString& Second){
        menu_detail::Icon(*this,Id,L+12.,B+14.,Id==9?Amber:Aqua);
        Text(Name,L+38.,B,21.,White,0,true);
        Text(First,L,B+35.,19.,Pearl);
        Text(Second,L,B+63.,19.,Pearl);
    };
    Item(0,T+284,TEXT("独立练习"),TEXT("供个人离线娱乐与非商业练习。非《三角洲行动》官方产品，"),
         TEXT("未获官方背书。模拟数据请勿用于真实飞行、武器操作或安全决策。"));
    Item(9,T+400,TEXT("游玩安全"),TEXT("画面含闪光、快速翻转与爆炸声。请调低音量，适时休息。"),
         TEXT("感到不适请立即停止。未成年人请在监护人指导下使用。"));
    Item(10,T+516,TEXT("许可与素材"),TEXT("自有代码采用 MIT 许可。模型、贴图、录音与第三方数据"),
         TEXT("归各自权利人所有。提取、转发或商用前请另行核实授权。"));
    Item(11,T+632,TEXT("本地记录"),TEXT("阅读确认、设置和回放仅存于本机。清除本地数据会丢失记录。"),
         TEXT("请勿用于作弊或干扰其他程序。程序目录内附完整须知与许可。"));
    Line(L,T+748.,E,T+748.,Dim(White,.15),1.15);
    menu_detail::KeyButton(*this,64.,T+780.,Size-284.,TEXT("已阅读，进入机库"),TEXT("Enter"),EHot::Resume,true,0,77.);
    menu_detail::KeyButton(*this,Size-205.,T+780.,149.,TEXT("退出"),TEXT("Esc"),EHot::Exit);
    Text(TEXT("作者   GitHub  @Ts1ngyun"),L,T+881,18,Muted);
    Right(TEXT("AIRSHIFT   /   0.2.15"),E,T+883,16,Quiet,true);

    // Let the aircraft itself be the cover. Ground detail fades behind its caption.
    Fade(Size,H-312.,W-Size,312.,Dim(Dark,0.),Dim(Dark,.79));
    const double Edge=W-64.;
    Right(TEXT("霜湾群岛   ·   练习场"),Edge-25.,H-139.,20.,Aqua,true);
    Right(menu_detail::Vehicle(R.Pilot.opt),Edge-25.,H-101.,36.,White,true);
    Box(Edge-3.,H-135.,3.,75.,Aqua);
}

void Paint::Schemes(double A,double B,double Width){
    using Op=EPlanClick;
    auto& M=R.Menu;
    auto& P=R.Draft;
    const int Picked=M.planGroup;
    const auto Kind=M.group();
    const int Active=P.activePlan(Kind);
    const FString Names[]={TEXT("操控灵敏度"),TEXT("键位"),P.opt.course==air::Training::defence?TEXT("飞机机能"):TEXT("载具机能")};
    const FString Notes[]={
        P.gunner()?TEXT("保存防空车的炮塔、开镜灵敏度、纵轴反转与摇杆死区。"):TEXT("同一方案保存四机型的操控倍率和摇杆死区。"),
        P.gunner()?TEXT("保存防空车的驾驶、炮塔、战斗按键与手柄布局。"):TEXT("保存主副键、鼠标轴向、反转、瞄准方式与手柄布局。切换后教学同步更新。"),
        TEXT("保存四机型的动力、升降率、速度、惯性和模式切换。武器、镜头与操控设置独立。")};
    for(int I=0;I<3;++I){
        const double Step=(Width+12.)/3.,L=A+Step*I;
        const bool Chosen=Picked==I,Over=Hover(L,B,Step-12.,54.);
        const Color C=Chosen?Aqua:Over?White:Muted;
        if(Chosen||Over)Fade(L,B,Step-12.,54.,Dim(C,.015),Dim(C,Chosen?.15:.065));
        Box(L,B+51,Step-12.,Chosen?3.:1.3,Chosen?Aqua:Dim(Pearl,.18));
        menu_detail::Icon(*this,I==0?7:I==1?4:2,L+Step*.5-(I==0?66.:I==1?35.:56.),B+26.,C);
        Center(Names[I],L+Step*.5+15.,B+12.,21.,C,true);
        Hotspot(L,B,Step-12.,54,EHot::Plan,int(Op::Shelf),I);
    }
    Text(Notes[Picked],A,B+73,18.5,Muted);
    for(int I=0;I<air::planCount;++I){
        const auto& Slot=P.plan(Kind,I);
        const bool Used=Slot.ready(),Selected=I==M.planSlot,Live=I==Active;
        const bool Factory=air::Pilot::hasFactory(Kind,I);
        const double Top=B+121.+I*99.;
        const bool Over=Hover(A,Top,Width,87.);
        if(Selected||Over){
            Fade(A,Top,Width,87.,Selected?Ink(0x1c4443):Ink(0x243a4b),Ink(0x152533),true);
            Box(A,Top,4.,87.,Selected?Aqua:Muted);
        }else Line(A,Top+87.,A+Width,Top+87.,Dim(Pearl,.11),1.);
        Text(FString::Printf(TEXT("%02d"),I+1),A+23.,Top+26.,25.,Selected?Aqua:Quiet,0,true);
        Line(A+73.,Top+20.,A+66.,Top+67.,Dim(Pearl,.25),1.3);
        Text(Used?FlightString(Slot.name):FString(TEXT("空位")),A+93.,Top+11.,23.,Used?White:Quiet,0,true);
        if(Live)Tick(A+102.,Top+60.,Aqua,.96);
        Text(Live?TEXT("已套用"):!Used?TEXT("可保存当前设置"):Factory?TEXT("可恢复初始值"):TEXT("个人方案"),
             A+(Live?120.:94.),Top+49.,17.,Live?Aqua:Muted);
        Hotspot(A,Top,Width,87,EHot::Plan,int(Op::Card),I);
        auto Option=[&](double Left,double Size,const FString& Label,Op Action,bool Primary=false){
            const double U=A+Left,V=Top+20.;
            const bool Hot=Hover(U,V,Size,47.);
            if(Primary||Hot)Box(U,V,Size,47.,Primary?Hot?White:Aqua:Ink(0x345165));
            else if(Action==Op::Apply||!Used)Outline(U,V,Size,47.,Dim(Pearl,.28),1.);
            Center(Label,U+Size*.5,V+11,19.,Primary?Navy:Hot?White:Action==Op::Restore?Amber:Pearl,Primary);
            Hotspot(U,V,Size,47,EHot::Plan,int(Action),I);
        };
        if(Used){
            Option(467,115,TEXT("套用"),Op::Apply,Selected&&!Live);
            Option(593,118,TEXT("覆盖"),Op::Store);
            Option(722,112,TEXT("改名"),Op::Rename);
            Option(845,150,Factory?TEXT("恢复初始值"):TEXT("清空"),Op::Restore);
        }else Option(722,273,TEXT("＋    存入当前设置"),Op::Store,Selected);
    }
    // Keep shortcuts visible while a save or rename result is being shown.
    Text(TEXT("↑ ↓ 选位置      ← → 换类别      Enter 套用      S 存入      N 改名      Del 恢复或清空"),
         A,B+554.,18.,Muted);
    const int Target=Picked==0?air::Settings::sensitivityPage:Picked==1?4:2;
    Button(A+Width-194.,B+605.,194.,TEXT("调整参数    ›"),EHot::Tab,false,Target);
    if(!M.notice.empty())Text(FlightString(M.notice),A,B+618.,20.,Aqua,0,true);
    else Text(TEXT("当前方案    ")+FlightString(P.currentPlan(Kind)),A,B+618.,20.,White,0,true);
}

void Paint::Gains(double A,double B,double Width,const std::string& Field){
    using Test=air::SampleInput;
    auto& MenuState=R.Menu;
    auto& Meter=MenuState.meter;
    const auto& Opt=R.Draft.opt;
    const auto& F=Opt.craft[Opt.aircraft];
    const bool Roll=Field.find("横滚")!=std::string::npos;
    const bool Yaw=Field.find("偏航")!=std::string::npos;
    const bool KeyRoll=Field.find("键盘横滚")!=std::string::npos;
    const bool MouseRoll=F.mouseRoll||(Roll&&F.mixedAxis);
    const bool FromKey=KeyRoll||(Roll&&!MouseRoll)||(Yaw&&MouseRoll);
    const auto Kind=Roll?Test::RollKey:Yaw?Test::YawKey:Test::PitchKey;
    Meter.sample(G.jet,Opt,Kind,MenuState.probeCounts,MenuState.probeAlternate);
    const auto& Graph=FromKey?Meter.key:(Roll||Yaw)?Meter.horizontal:Meter.vertical;
    const int Count=Opt.aircraft==0?4:3;
    const FString InputLabel=FromKey?(Roll?TEXT("按键横滚"):TEXT("按键偏航")):
                             Roll?TEXT("鼠标横滚"):Yaw?TEXT("鼠标偏航"):TEXT("鼠标俯仰");
    Box(A,B,Width,150.,Ink(0x0a1520));
    const Color Colors[]={Aqua,Pearl,Amber,Ink(0x87baff)};
    const FString Lens[]={TEXT("机外"),TEXT("座舱"),TEXT("舱内放大"),TEXT("越肩")};
    const double Start=A+18.,Base=B+133.,Extent=347.;
    constexpr double Ratio=double(air::AxisTrace::press)/(air::AxisTrace::press+air::AxisTrace::coast);
    const double Release=Start+Extent*Ratio;
    Box(Start,B+44.,Release-Start,89.,Dim(Aqua,.033));
    for(int I=0;I<5;++I)Line(Start,Base-I*22.,Start+Extent,Base-I*22.,Dim(Pearl,I?.073:.25),1.);
    Line(Release,B+44.,Release,Base,Dim(Amber,.62),1.25);
    double Peak=0.;
    for(int I=0;I<Count;++I)Peak=std::max(Peak,Graph[I].peak);
    Text(InputLabel+TEXT("   /   0.4 秒"),A+15.,B+10.,17.,Muted);
    Right(FString::Printf(TEXT("峰值 %.1f°/s"),Peak),A+366.,B+10.,17.,White,true);
    if(Peak>0.)for(int I=Count-1;I>=0;--I){
        const auto& Values=Graph[I].speed;
        const double Step=Extent/double(Values.size()-1);
        for(size_t K=1;K<Values.size();++K){
            Line(Start+(K-1)*Step,Base-83.*std::abs(Values[K-1])/Peak,
                 Start+K*Step,Base-83.*std::abs(Values[K])/Peak,Colors[I],I?1.85:2.55);
        }
    }
    const double L=A+399.;
    const FString Label=Roll?TEXT("按键横滚"):Yaw?TEXT("按键偏航"):TEXT("按键俯仰");
    Text(TEXT("累计转角"),L,B+10,17,Muted);
    Right(TEXT("鼠标俯仰"),L+213,B+10,17,Muted);
    Right(MouseRoll?TEXT("鼠标横滚"):TEXT("鼠标偏航"),L+338,B+10,17,Muted);
    Right(Label,L+467,B+10,17,Muted);
    Right(TEXT("半峰耗时"),L+596,B+10,17,Muted);
    for(int I=0;I<Count;++I){
        const double Y0=B+(Count==4?37.+I*27.:42.+I*33.);
        const auto& V=Meter.vertical[I];
        const auto& Hori=Meter.horizontal[I];
        Text(Lens[I],L,Y0,17,Colors[I],0,true);
        Right(FString::Printf(TEXT("%.2f°"),V.pitch),L+213,Y0,18,Colors[I]);
        Right(FString::Printf(TEXT("%.2f°"),MouseRoll?Hori.roll:Hori.yaw),L+338,Y0,18,Colors[I]);
        Right(FString::Printf(TEXT("%.2f°"),Meter.key[I].held+Meter.key[I].tail),L+467,Y0,18,Colors[I]);
        Right(FString::Printf(TEXT("%.0f ms"),Graph[I].halfMS),L+596,Y0,17,Colors[I]);
    }
}

namespace menu_detail {
static void PadLayout(Paint& P,double A,double B,double Width){
    const auto& O=P.R.Draft.opt;
    const bool AA=O.course==air::Training::defence;
    const int Layout=AA?O.training.padLayout:O.padLayout,Dead=AA?O.training.deadzone:O.deadzone;
    const bool Swap=Layout==2,Traditional=Layout==3;
    const bool Exchange=Swap||(!AA&&Traditional&&O.aircraft==0);
    P.Box(A,B,Width,328.,Ink(0x0a1620));
    Caption(P,A+24.,B+19.,Layout?TEXT("摇杆分配"):TEXT("摇杆死区示意"),Aqua);
    P.Right(TEXT("死区    ")+Num(Dead)+TEXT("%"),A+Width-24.,B+21.,19.,Amber,true);
    for(int I=0;I<2;++I){
        const double X=A+133.+I*Width*.5,Y=B+164.,D=79.,Zone=D*.01*Dead;
        const Color Axis=Layout?Aqua:Quiet;
        const auto Hair=Dim(Pearl,.25);
        // The flight model applies a deadzone to each axis separately.
        P.Outline(X-D,Y-D,2.*D,2.*D,Hair,1.25);
        P.Box(X-Zone,Y-D,Zone*2,D*2,Dim(Amber,.09));
        P.Box(X-D,Y-Zone,D*2,Zone*2,Dim(Amber,.09));
        if(Zone>0.)P.Outline(X-Zone,Y-Zone,Zone*2,Zone*2,Dim(Amber,.8),1.65);
        P.Line(X-D,Y,X+D,Y,Hair,1.55);
        P.Line(X,Y-D,X,Y+D,Hair,1.55);
        P.Diamond(X,Y,4.,Amber);
        for(int Sign:{-1,1}){
            P.Chevron(X+Sign*(D-7.),Y,Sign,6.,Axis);
            const double V=Y+Sign*(D-7.);
            P.Line(X-6.,V-Sign*4.,X,V+Sign*2.,Axis,2.);
            P.Line(X,V+Sign*2.,X+6.,V-Sign*4.,Axis,2.);
        }
        const double L=X+118.;
        P.Text(I?TEXT("右摇杆"):TEXT("左摇杆"),L,B+91.,23.,White,0,true);
        const FString HAxis=(I!=0)==Exchange?AA?TEXT("车体转向"):TEXT("偏航"):AA?TEXT("炮塔转向"):TEXT("横滚");
        const FString VAxis=(I!=0)!=Swap?AA?(O.training.invertTurret?TEXT("炮塔反转"):TEXT("炮塔高低")):O.padInvert?TEXT("俯仰（反转）"):TEXT("俯仰"):
                            Traditional?TEXT("未分配"):AA?TEXT("前进 / 倒车"):TEXT("升降");
        P.Text(TEXT("水平"),L,B+146.,19.,Quiet);
        P.Text(Layout?HAxis:FString(TEXT("—")),L+73.,B+146.,20.,Pearl,0,true);
        P.Text(TEXT("纵向"),L,B+190.,19.,Quiet);
        P.Text(Layout?VAxis:FString(TEXT("—")),L+73.,B+190.,20.,Pearl,0,true);
    }
    P.Line(A+Width*.5,B+83.,A+Width*.5,B+245.,Dim(Pearl,.13),1.2);
    P.Text(Traditional?AA?TEXT("左扳机倒车，右扳机前进。用右肩键开火。"):TEXT("左、右扳机控制降高和升高。用右肩键开火。"):
           Layout?TEXT("左扳机瞄准，右扳机开火。更换布局后先让摇杆回中。"):
                       TEXT("选择手柄布局后启用。调大死区可以过滤摇杆在中心附近的轻微漂移。"),
           A+25.,B+278.,18.,Muted);
}

static void MissionBrief(Paint& P,double A,double B,double Width){
    using Course=air::Arcade;
    const auto& O=P.R.Draft.opt;
    const auto Rules=Course::rulesFor(O.course,O.challengeTier,O.aircraft,O.wavePace);
    const bool Swarm=O.course==Course::swarm;
    P.Fade(A,B,Width,163.,Ink(0x091421),Ink(0x101d29),true);
    P.Texture(P.R.World.Deck(O.course-1),A,B,407.5,163.);
    P.Fade(A+305.,B,103.,163.,Dim(BaseInk,0.),Ink(0x091421),true);
    P.MissionIcon(A+444.,B+39.,O.course,Aqua,19.);
    P.Text(Z(Course::routeName(O.course,O.challengeTier,O.spaceSwarm)),A+478.,B+23.,24.,White,0.,true);
    P.Right(Z(air::courseName(O.course)),A+Width-21.,B+29.,18.,Aqua,true);
    P.Text(Swarm?TEXT("毒刺射手    ")+Num(Rules.personnel)+TEXT(" 人"):
                 TEXT("穿环目标    ")+Num(Rules.quota)+TEXT(" / ")+Num(Rules.rings),
           A+430.,B+76.,20.,White,0,true);
    P.Right(Swarm&&O.stingerFree?FString(TEXT("不限时练习")):TEXT("时限    ")+Clock(Rules.seconds),
            A+Width-21.,B+76.,20.,White,true);
    P.Text(Swarm?TEXT("轮射间隔随来袭频率变化。"):O.course==Course::coast?TEXT("沿航线依次穿环，漏环罚时 4 秒。"):
           TEXT("两辆防空车使用 30 mm 机炮交叉开火。"),A+430.,B+118.,18.,Muted);
}
} // namespace menu_detail

void Paint::Menu(){
    using namespace menu_detail;
    Shade=false;
    auto& M=R.Menu;
    const auto Rows=M.rows(R.Draft);
    const auto Tabs=M.tabs(R.Draft);
    const bool Plans=M.tab==air::Settings::plansPage;
    const bool Sensitive=M.tab==air::Settings::sensitivityPage;
    if(Rows.empty()&&!Plans)return;
    const int Total=int(Rows.size());
    M.row=std::clamp(M.row,0,std::max(0,Total-1));
    R.RowsVisible=Sensitive?7:10;
    if(M.row<R.FirstRow)R.FirstRow=M.row;
    if(M.row>=R.FirstRow+R.RowsVisible)R.FirstRow=M.row-R.RowsVisible+1;
    R.FirstRow=std::clamp(R.FirstRow,0,std::max(0,Total-R.RowsVisible));
    const auto& O=R.Draft.opt;
    const bool Home=R.MenuFrom==EFlightPage::Hangar;
    const bool AA=O.course==air::Training::defence,Practice=air::Training::active(O.course);
    const auto RowLabel=[&](int I){
        if(M.tab==4&&I>0&&I<=R.Draft.bindingRows()&&Practice)return Binding(O,R.Draft.bindingAt(I-1));
        return FlightString(Rows[size_t(I)].name);
    };
    const bool Reset=air::requiresRestart(G.opt,O)||R.Playing||G.finished();
    const double L=X-705.,T=Y-466.,A=L+325.,B=T+142.,D=1018.;
    const Color Hair=Dim(Pearl,.14);
    Box(0,0,W,H,Ink(0x020a15,.68f));
    Panel(*this,L,T,1410.,932.,Aqua);
    Fade(L,T+2.,272.,930.,Ink(0x0c1b27),Ink(0x070f19));
    Line(L+272.,T,L+272.,T+932.,Hair,1.);
    Badge(L+55.,T+63.);
    Text(TEXT("AIRSHIFT"),L+99.,T+45.,28.,White,0,true);
    constexpr const TCHAR* Heading[]={TEXT("训练设置"),TEXT("来袭设置"),TEXT("飞行参数"),TEXT("手柄设置"),TEXT("键位设置"),
                                      TEXT("音画设置"),TEXT("辅助显示"),TEXT("操控灵敏度"),TEXT("方案管理")};
    Text(AA&&M.tab==2?TEXT("车辆参数"):AA&&Sensitive?TEXT("炮塔灵敏度"):Practice&&M.tab==1?TEXT("专项设置"):Heading[M.tab],
         A,T+37.,38.,White,0,true);
    if(Sensitive||M.tab==2||M.tab==4){
        const double Start=A+(Sensitive?239.:192.);
        const bool Over=Hover(Start,T+37.,173.,53.);
        Box(Start,T+37.,173.,53.,Dim(Aqua,Over?.17:.073));
        Icon(*this,8,Start+24.,T+63.,Aqua);
        Text(TEXT("方案管理"),Start+47.,T+50.,19.,Aqua,0.,true);
        Chevron(Start+150.,T+63.,1,6.,Aqua,2.);
        Hotspot(Start,T+37.,173.,53.,EHot::Tab,air::Settings::plansPage,M.tab==4?1:Sensitive||AA?0:2);
    }
    if(Sensitive){
        const double Motion=A+424.;
        const bool Tilt=O.aircraft==0||O.aircraft==3;
        const bool HoverMode=O.aircraft==0?M.probeAlternate:!M.probeAlternate;
        auto Switch=[&](double Start,double Size,const FString& Label,const FString& KeyText,EHot Event){
            Box(Start,T+37.,Size,53.,Dim(Pearl,Hover(Start,T+37.,Size,53.)?.145:.06));
            Text(Label,Start+14.,T+51.,18.,White,0.,true);
            Cap(Start+Size-45.,T+49.,32.,KeyText);
            Hotspot(Start,T+37.,Size,53.,Event);
        };
        Switch(Motion,147.,FString::Printf(TEXT("%d 计数"),M.probeCounts),TEXT("T"),EHot::ProbeCounts);
        if(Tilt&&!AA)Switch(Motion+157.,153.,HoverMode?TEXT("试算悬停"):TEXT("试算巡航"),TEXT("Z"),EHot::ProbeMode);
    }else Texture(R.World.Deck(AA?15:O.aircraft),A+D-359.,T+18.,192.5,77.);
    Right(Vehicle(O),A+D,T+31.,20.,Pearl,true);
    Right(Z(air::courseName(O.course)),A+D,T+64.,18.,Aqua,true);
    Line(A,T+108.,A+D,T+108.,Hair,1.2);
    for(int I=0;I<int(Tabs.size());++I){
        const double Y0=B+58.*I;
        const bool On=M.tab==I,Over=Hover(L,Y0,272.,54.);
        if(On||Over)Fade(L,Y0,272.,54.,On?Ink(0x1d4e4a):Ink(0x203746),On?Ink(0x113133):Ink(0x122534),true);
        if(On){Box(L,Y0,4.,54.,Aqua);Chevron(L+238.,Y0+27.,1,6.,Aqua,2.);}
        if(Practice&&I==1)MissionIcon(L+52.,Y0+26.,O.course,On?Aqua:Over?White:Quiet,16.);
        else Icon(*this,AA&&I==2?12:I,L+52.,Y0+26.,On?Aqua:Over?White:Quiet);
        Text(AA&&I==2?FString(TEXT("车辆")):Practice&&I==1?FString(TEXT("专项")):FlightString(Tabs[I]),L+89.,Y0+11.,23.,On||Over?White:Muted,0,On);
        Hotspot(L,Y0,272.,54.,EHot::Tab,I);
    }
    Line(L+32.,T+672.,L+238.,T+672.,Hair,1.);
    const auto Help=[&](int Index,const FString& K,const FString& Label){
        const double V=T+691.+Index*37.;
        Cap(L+34.,V,56.,K,false,26.,16.);
        Text(Label,L+111.,V+1.,18.,Muted);
    };
    Help(0,TEXT("Tab"),TEXT("切换分页"));
    Help(1,TEXT("↑  ↓"),Plans?TEXT("选择位置"):TEXT("选择项目"));
    Help(2,TEXT("←  →"),Plans?TEXT("更换类别"):M.tab==4&&M.row?TEXT("选主副键"):TEXT("调整数值"));
    KeyButton(*this,L+32.,T+830.,206.,TEXT("退出游戏"),TEXT("F9"),EHot::Exit,false,0,46.);
    if(Plans)Schemes(A,B,D);
    if(Sensitive&&AA)Traverse(*this,A,B,D);
    else if(Sensitive)Gains(A,B,D,Rows[size_t(M.row)].name);
    const double StartY=B+(Sensitive?162.:0.);
    for(int I=R.FirstRow;I<std::min(Total,R.FirstRow+R.RowsVisible);I++){
        const auto& Row=Rows[size_t(I)];
        const double A0=A-10.,Y0=StartY+(I-R.FirstRow)*52.;
        const bool On=I==M.row,Over=Hover(A0,Y0,D+20.,50.);
        if(On||Over)Fade(A0,Y0,D+20.,49.,On?Ink(0x1a4947):Ink(0x203847),On?Ink(0x113134):Ink(0x142634),true);
        else Line(A,Y0+50.,A+D,Y0+50.,Dim(Pearl,.074),1.);
        if(On)Box(A0,Y0,3.5,49.,Aqua);
        Text(RowLabel(I),A+18.,Y0+11.,21.,On||Over?White:Muted,0,On);
        if(Row.fixed){
            Center(FlightString(Row.value),A+737.,Y0+12.,20.,On?White:Muted,true);
            Right(TEXT("固定"),A+D-9.,Y0+14.,16.,Quiet);
            Hotspot(A0,Y0,D+20.,49.,EHot::Select,0,I);
            continue;
        }
        Hotspot(A0,Y0,D+20.,49.,EHot::Adjust,0,I);
        const bool Toggle=Row.value=="开启"||Row.value=="关闭";
        if(M.tab==4&&I>0&&I<=R.Draft.bindingRows()){
            const auto Pair=R.Draft.mapping()[size_t(R.Draft.bindingAt(I-1))];
            for(int K=0;K<2;++K){
                const double U=A+555.+K*197.;
                const bool Focus=On&&K==M.slot;
                Text(K?TEXT("副"):TEXT("主"),U,Y0+14.,16.,Focus?Aqua:Quiet);
                Box(U+32.,Y0+7.,126.,35.,Focus?Aqua:Dim(Pearl,.063));
                Center(FlightString(air::keyName(Pair[K])),U+95.,Y0+12.,19.,Focus?Navy:Pair[K]?White:Quiet,true);
            }
        }else if(Toggle){
            const bool Enabled=Row.value=="开启";
            Box(A+679.,Y0+14.,42.,21.,Enabled?Dim(Aqua,.31):Dim(Pearl,.15));
            Box(A+(Enabled?703.:682.),Y0+17.,15.,15.,Enabled?Aqua:Muted);
            Text(FlightString(Row.value),A+738.,Y0+12.,20.,Enabled?Aqua:Muted,0,true);
        }else if(Row.proportion>=0.){
            const double Rail=A+515.,V=Y0+24.,Span=334.;
            const bool Active=On||Hover(Rail,Y0,Span,49.);
            Meter(Rail,V-2.,Span,4.,Row.proportion,Active?Aqua:Muted);
            Box(Rail+Row.proportion*Span-4.,V-9.,8.,18.,Active?Aqua:White);
            Right(FlightString(Row.value),A+948.,Y0+12.,20.,On?Aqua:White,true);
            Hotspot(Rail,Y0,Span,49,EHot::Slider,0,I);
        }else Center(FlightString(Row.value),A+737.,Y0+12.,20.,On?Aqua:White,On);
        for(int Sign:{-1,1}){
            const double U=Sign<0?A+437.:A+D-55.,Width=Sign<0?68.:64.;
            const bool Hot=Hover(U,Y0,Width,49.);
            if(Hot)Box(U+7.,Y0+4.,Width-14.,41.,Dim(Aqua,.11));
            Chevron(Sign<0?A+471.:A+D-19.,Y0+24.,Sign,7.,On||Hot?Aqua:Over?White:Dim(Muted,.62),2.25);
            Hotspot(U,Y0,Width,49.,EHot::Adjust,Sign,I);
        }
    }
    if(Total>R.RowsVisible){
        const double Track=R.RowsVisible*52.-2.;
        Box(A+D+22,StartY,3,Track,Dim(White,.14));
        Box(A+D+22,StartY+Track*R.FirstRow/Total,3,Track*R.RowsVisible/Total,Aqua);
    }
    if(AA&&Sensitive&&Total<=4)TraverseLimits(*this,A,B+388.,D);
    if(Practice&&M.tab==1&&Total<=7)PracticeBrief(*this,A,B+378.,D);
    if(M.tab==3&&Total<=3)PadLayout(*this,A,B+192.,D);
    if(M.tab==1&&Total<=6&&air::Arcade::supported(O.course))MissionBrief(*this,A,B+356.,D);
    Line(A,T+684.,A+D,T+684.,Hair,1.1);
    if(!Plans){
        const auto& Selected=Rows[size_t(M.row)];
        const auto Note=AA&&M.tab==3&&M.row==0&&O.training.padLayout?
                        FString(O.training.padLayout==1?TEXT("左杆驾驶车体，右杆控制炮塔。"):
                                O.training.padLayout==2?TEXT("左杆控制炮塔，右杆驾驶车体。"):
                                TEXT("扳机控制前进与倒车，右肩键开火。")):
                        Practice&&Selected.name=="训练模式"?FString(TEXT("切换专项后，车型、武器和练习规则会按模式更新。")):
                        Practice&&Selected.name=="叫车方式"&&O.training.manual?
                        TEXT("入场后按 ")+FlightString(R.Draft.label(air::Act::Mark))+TEXT(" 呼叫空投，投放前可以先调整位置。"):
                        FlightString(Selected.note);
        Text(Note,A,T+705.,19.,Pearl);
        Right(FString::Printf(TEXT("%02d  /  %02d"),M.row+1,Total),A+D,T+705.,17.,Quiet,true);
        if(Sensitive&&AA)Text(TEXT("车体静止时，水平匀速移动鼠标 0.4 秒。开镜后两项倍率相乘，炮塔仍有转速上限。"),
                             A,T+753.,18.,Muted);
        else if(Sensitive)Text(TEXT("输入 0.4 秒后松手，再记录 0.3 秒。半峰耗时是转速达到峰值一半所需的时间。"),
                          A,T+753.,18.,Muted);
        else if(M.tab==4&&M.row)Text(TEXT("已占用的按键会交换位置。录入副键时按 Delete 可清空。"),A,T+753.,18.,Muted);
        else if(Home)Text(Practice?TEXT("按 Esc 保存并回机库，按空格直接开始专项训练。"):TEXT("按 Esc 保存并回机库，按空格直接起飞。"),A,T+753.,18.,Muted);
        else if(Reset)Text(TEXT("应用设置后将重新入场。"),A,T+753.,18.,Amber);
        else if(Practice)Text(TEXT("按 Esc 保存并继续。切换训练模式、机型、靶车或空投地点会重新入场。"),A,T+753.,18.,Muted);
        else Text(TEXT("按 Esc 保存并继续。更换机型、起点、模式或课程会重新入场。"),A,T+753.,18.,Muted);
    }
    KeyButton(*this,A,T+830.,235.,TEXT("放弃更改"),TEXT("退格"),EHot::Cancel,false,0,63.);
    if(Home)KeyButton(*this,A+D-590.,T+830.,270.,Practice?TEXT("开始训练"):TEXT("直接起飞"),TEXT("空格"),EHot::Restart,false,0,66.);
    else Button(A+D-590.,T+830.,270.,TEXT("保存并回机库"),EHot::Hangar);
    KeyButton(*this,A+D-303.,T+830.,303.,Home?TEXT("保存并回机库"):Reset?TEXT("应用并入场"):TEXT("保存并继续"),TEXT("Esc"),EHot::Resume,true,0,62.);
    if(M.saveFailed){
        Box(A,T+799.,D,27.,Ink(0x5c2d24));
        Center(TEXT("无法写入本地设置。修改仍保留，请检查磁盘可用空间和写入权限后按 Esc 重试。"),
               A+D*.5,T+801.,17.,White,true);
    }
    if(Plans&&M.confirm){
        Box(0,0,W,H,Dim(Dark,.86));
        Panel(*this,X-388.,Y-167.,776.,334.,Amber);
        const bool Save=M.confirm==int(EPlanClick::Store);
        const bool Original=air::Pilot::hasFactory(M.group(),M.planSlot);
        Center(Save?TEXT("覆盖这个方案？"):Original?TEXT("恢复初始方案？"):TEXT("清空这个位置？"),X,Y-125.,34.,White,true);
        Center(FlightString(R.Draft.plan(M.group(),M.planSlot).name),X,Y-63.,26.,Amber,true);
        Center(Save?TEXT("保留方案名，用当前设置替换已存参数。"):TEXT("当前设置保持不变。"),X,Y-6.,20.,Muted);
        KeyButton(*this,X-322.,Y+66.,303.,TEXT("取消"),TEXT("Esc"),EHot::Plan,false,int(EPlanClick::No));
        KeyButton(*this,X+19.,Y+66.,303.,TEXT("确认"),TEXT("Enter"),EHot::Plan,true,int(EPlanClick::Yes),76.);
    }
    if(M.capturing){
        Box(0,0,W,H,Dim(Dark,.85));
        Panel(*this,X-350.,Y-135.,700.,270.,Aqua);
        Center(RowLabel(M.row)+(M.slot?TEXT("    /    副键"):TEXT("    /    主键")),X,Y-97.,22.,Aqua,true);
        Center(TEXT("请按新的按键"),X,Y-39.,33.,White,true);
        Center(M.slot?TEXT("Delete 清空副键    ·    Esc 取消    ·    已占用的按键会交换"):
                      TEXT("Esc 取消    ·    主键不能清空    ·    已占用的按键会交换"),X,Y+55.,19.,Muted);
    }
}

void Paint::Guide(){
    using A=air::Act;
    using namespace menu_detail;
    Shade=false;
    const double L=X-635.,T=Y-451.,First=L+53.,End=L+1210.;
    const auto& Pilot=R.Pilot;
    const auto& O=R.Playing?G.opt:Pilot.opt;
    const bool Practice=air::Training::active(O.course),AA=O.course==air::Training::defence,Drop=O.course==air::Training::delivery;
    const auto& F=O.craft[O.aircraft];
    const auto& Layout=Pilot.mapping();
    Box(0,0,W,H,Dim(Dark,.70));
    Panel(*this,L,T,1270.,902.,Aqua);
    Text(TEXT("操作指南"),First,T+32.,39.,White,0,true);
    Line(First+201.,T+44.,First+195.,T+79.,Dim(Aqua,.6),1.65);
    Text(Vehicle(O),First+220.,T+51.,20.,Muted,0,true);
    Right(TEXT("键位方案    /    ")+FlightString(Pilot.currentPlan(air::PlanKind::Bindings)),End,T+50.,20.,Aqua,true);
    Line(First,T+109.,End,T+109.,Dim(Pearl,.17),1.);
    const double Columns[]={First,First+408.,First+816.};
    const double Ends[]={First+346.,First+754.,End};
    const auto Group=[&](int I,double B,int Sign,const FString& Title){
        Icon(*this,Sign,Columns[I]+13.,T+B+14.,Aqua);
        Text(Title,Columns[I]+39.,T+B,21.,Aqua,0,true);
    };
    const auto KeyTile=[&](double U,double V,const FString& K,double Width){
        Box(U-Width,V,Width,27.,Dim(Pearl,.076));
        Box(U-Width,V+25.,Width,2.,Dim(Pearl,.145));
        Center(K,U-Width*.5,V+2.,18.,White,true);
    };
    const auto Action=[&](int I,double B,A Id){
        const auto& Pair=Layout[size_t(Id)];
        const FString Name=Id==A::Zoom&&!AA?O.aircraft==0?TEXT("越肩 / 座舱放大"):TEXT("进座舱 / 放大"):Binding(O,Id);
        Text(Name,Columns[I],T+B+1.,19.,Pearl);
        double U=Ends[I];
        for(int K:{1,0})if(Pair[K]){
            const FString KeyText=FlightString(air::keyName(Pair[K]));
            const double Width=KeyText.Len()==1?40.:KeyText.Len()<=3?62.:92.;
            KeyTile(U,T+B,KeyText,Width);
            U-=Width+7.;
        }
        if(!Pair[0]&&!Pair[1])Right(TEXT("未绑定"),U,T+B+1.,18.,Quiet);
    };
    const auto Shortcut=[&](double B,const FString& Name,const FString& K,double Width=51.){
        Text(Name,Columns[2],T+B+1.,19.,Pearl);
        KeyTile(End,T+B,K,Width);
    };
    const Color Hair=Dim(Pearl,.12);
    for(int I:{0,1})Line(Ends[I]+31.,T+139.,Ends[I]+31.,T+731.,Hair,1.);
    if(AA){
        Group(0,131.,3,TEXT("车体驾驶"));
        constexpr A Drive[]={A::More,A::Less,A::Left,A::Right,A::Power};
        for(int I=0;I<5;++I)Action(0,174.+I*38.,Drive[I]);
        Group(0,389.,6,TEXT("炮塔与瞄具"));
        constexpr A Turret[]={A::Seat,A::Zoom,A::Mode};
        for(int I=0;I<3;++I)Action(0,434.+I*42.,Turret[I]);
        Line(Columns[0],T+576.,Ends[0],T+576.,Hair);
        Text(TEXT("移动鼠标    转动炮塔与炮口"),Columns[0],T+601.,18.,Aqua,0,true);
        Text(TEXT("鼠标不控制车体，转向独立。"),Columns[0],T+643.,17.,Muted);
        Text(TEXT("防空车有独立键位和灵敏度方案。"),Columns[0],T+683.,17.,Muted);
        Group(1,131.,0,TEXT("武器与维修"));
        constexpr A Combat[]={A::Primary,A::Secondary,A::Toggle,A::Shoot,A::Mark,A::Repair};
        for(int I=0;I<6;++I)Action(1,174.+I*38.,Combat[I]);
        Group(1,431.,4,TEXT("训练控制"));
        constexpr A Session[]={A::Map,A::Restart,A::Pause,A::Help};
        for(int I=0;I<4;++I)Action(1,475.+I*41.,Session[I]);
        Line(Columns[1],T+642.,Ends[1],T+642.,Hair);
        Text(TEXT("主武器"),Columns[1],T+665.,17.,Muted);
        Right(Weapon(air::loadout(O,false)),Ends[1],T+663.,19.,White,true);
        Text(TEXT("副武器"),Columns[1],T+703.,17.,Muted);
        Right(Weapon(air::loadout(O,true)),Ends[1],T+701.,19.,White,true);
    }else{
        Group(0,131.,2,TEXT("飞行操纵"));
        constexpr A Axes[]={A::More,A::Less,A::Left,A::Right,A::RollL,A::RollR,A::Down,A::Up};
        for(int I=0;I<8;++I)Action(0,175.+I*38.,Axes[I]);
        Group(0,502.,7,TEXT("动力与姿态"));
        constexpr A Motion[]={A::Power,A::Boost,A::Mode,A::Level};
        for(int I=0;I<4;++I)Action(0,547.+I*42.,Motion[I]);

        Group(1,131.,6,TEXT("观察与瞄准"));
        constexpr A Views[]={A::Look,A::Seat,A::Zoom,A::Map};
        for(int I=0;I<4;++I)Action(1,173.+I*34.,Views[I]);
        Group(1,320.,0,TEXT("武器与自护"));
        constexpr A Combat[]={A::Primary,A::Secondary,A::Toggle,A::Shoot,A::Mark,A::Flare,A::Repair};
        for(int I=0;I<7;++I)Action(1,361.+I*34.,Combat[I]);
        Group(1,607.,4,TEXT("训练控制"));
        constexpr A Session[]={A::Restart,A::Pause,A::Help};
        for(int I=0;I<3;++I)Action(1,647.+I*34.,Session[I]);
    }

    if(Practice){
        const auto& S=O.training;
        const auto Target=AA?air::Unit::Heavy:air::Drills::type(S.type(O.course));
        const double Left=Columns[2];
        Group(2,131.,8,Z(air::courseName(O.course)));
        Texture(R.World.Deck(DrillArt(O.course)),Left,T+177.,340.,136.);
        Text(AA?TEXT("来袭"):Drop?TEXT("空投"):TEXT("靶车"),Left,T+332.,18.,Muted);
        Right(Unit(Target),End,T+330.,19.,White,true);
        if(AA){
            Text(S.missile?TEXT("雷达导弹直射，末段自动捕获。"):TEXT("持续瞄准，防空导弹锁定后发射。"),Left,T+373.,18.,White);
            Text(TEXT("天空属于哈夫克（辅助瞄准）"),Left,T+408.,15.5,Muted);
            Right(Z(air::Training::leadName((R.Back==EFlightPage::Fly||R.Back==EFlightPage::Pause)&&G.drill.aa()?(G.drill.autopilot?3:G.drill.leadMode):S.sightPreset())),End,T+408.,16.,Aqua,true);
            Text(S.takeover?TEXT("模式键切换全自动接管与手动 Pro。"):TEXT("线控导弹和火箭弹没有锁定告警。"),Left,T+443.,17.,Amber);
        }else if(Drop){
            Text(S.manual?TEXT("按 ")+Key(A::Mark)+TEXT(" 呼叫空投。"):FString(TEXT("入场 3 秒后自动投放。")),Left,T+373.,18.,White);
            Text(TEXT("伞降 10 秒，随后反推减速 1.5 秒。"),Left,T+408.,17.,Muted);
            Text(Target==air::Unit::AA?TEXT("落地 0.5 秒后，德穆兰 Pro 将接管 AA 反击。"):TEXT("载具一旦落地，拦截即告失败。"),Left,T+443.,17.,Amber);
        }else{
            Text(S.moving?TEXT("靶车往返速度设为 ")+Num(S.speed)+TEXT(" km/h。"):FString(TEXT("靶车停在跑道上。")),Left,T+373.,18.,White);
            Text(StrikeRule(O),Left,T+408.,17.,Muted);
            Text(Target==air::Unit::AA&&S.returnFire?S.accuracy?TEXT("防空车用 30 mm 机炮还击。"):TEXT("防空车只演示弹道，不造成伤害。"):
                 TEXT("靶车不会还击。"),Left,T+443.,17.,Amber);
        }
        Group(2,493.,4,TEXT("机库与回放"));
        Shortcut(535.,TEXT("训练设置"),TEXT("Esc"));
        Shortcut(570.,TEXT("本局回放 / 结束回放"),TEXT("F5"));
        Shortcut(605.,TEXT("手动存档"),TEXT("F6"));
        Shortcut(640.,TEXT("回放存档"),TEXT("F7"));
        Shortcut(675.,TEXT("训练遥测"),TEXT("F8"));
        Shortcut(710.,TEXT("机库 · 专项训练"),TEXT("5"));
    }else{
        Group(2,131.,8,TEXT("训练与回放"));
        Shortcut(173.,TEXT("训练设置"),TEXT("Esc"));
        Shortcut(207.,TEXT("打开指南"),TEXT("F1"));
        Shortcut(241.,TEXT("教学示范 / 接管"),TEXT("F2"));
        Shortcut(275.,TEXT("下一个课目"),TEXT("F3"));
        Shortcut(309.,TEXT("狗斗观察者 / 跟拍换机位"),TEXT("O / F4"));
        Shortcut(343.,TEXT("本局回放 / 结束回放"),TEXT("F5"));
        Shortcut(377.,TEXT("手动存档"),TEXT("F6"));
        Shortcut(411.,TEXT("回放存档"),TEXT("F7"));
        Shortcut(445.,TEXT("训练遥测"),TEXT("F8"));
        Group(2,493.,2,TEXT("机库与训练"));
        Shortcut(535.,TEXT("趣味挑战 / 专项训练"),TEXT("4  /  5"),72.);
        Shortcut(570.,TEXT("切换玩法"),TEXT("←  →"),72.);
        Shortcut(605.,TEXT("切换机型"),TEXT("↑  ↓"),72.);
        Shortcut(640.,TEXT("调整挑战强度"),TEXT("Q  /  E"),72.);
        Shortcut(675.,TEXT("毒刺计时 / 不限时"),TEXT("T"));
        Shortcut(710.,TEXT("入场"),TEXT("Enter"),72.);
    }
    Line(First,T+762.,End,T+762.,Dim(Pearl,.17),1.);
    if(AA){
        Text(TEXT("按 ")+Key(A::Seat)+TEXT(" 切入炮手席，车内按住 ")+Key(A::Zoom)+TEXT(" 开 2.8 倍镜。按 ")+Key(A::Mode)+(O.training.takeover?TEXT(" 切换接管和手动。"):TEXT(" 切换预判瞄具。")),
             First,T+788.,18.5,White);
        Text(TEXT("提示：车头朝上坡可抬高射界。鼠标转动炮塔，炮管相对车体最多上仰 80°。"),First,T+827.,18.5,Muted);
    }else{
        const FString Horizontal=F.mixedAxis?TEXT("偏航与横滚联动"):F.mouseRoll?TEXT("横滚"):TEXT("偏航");
        Text(TEXT("鼠标左右控制")+Horizontal+TEXT("，可在飞行参数中调整。按住 ")+Key(A::Map)+TEXT(" 查看全图。"),First,T+788.,18.5,White);
        if(Drop)Text(TEXT("落点    ")+Z(O.training.siteName(O.training.location))+TEXT("       瞄准车身，降落伞和吊索不计伤害。"),First,T+827.,18.5,Muted);
        else if(air::Training::adjustable(O.course)&&!O.legacy213){
            const auto& Rules=O.training.rules(O.course);
            const auto Health=Rules.hp?Num(Rules.hp):FString(TEXT("无限（坠毁仍结束）"));
            Text(TEXT("机库可调    自身血量  ")+Health+TEXT("       敌方重生  ")+RespawnLabel(Rules.delay)+
                 (Rules.delay==air::Training::authored?TEXT("（各目标遵循地图设置）"):TEXT("")),First,T+827.,18.5,Muted);
        }
        else Text(O.aircraft==0?TEXT("固定翼切换模式后需等冷却结束，过渡期间按键不会生效。"):
             O.aircraft==3?TEXT("运输机可切换巡航与悬停，驾驶位没有武器。"):
             TEXT("进入座舱后可放大观察，放大灵敏度可单独调整。"),First,T+827.,18.5,Muted);
    }
    KeyButton(*this,L+913.,T+798.,297.,TEXT("返回"),TEXT("Esc"),EHot::Resume,true,0,62.);
}

namespace menu_detail {
static void Stat(Paint& P,double A,double B,double Step,int Index,const FString& Name,const FString& Value){
    const double U=A+Index*Step;
    if(Index)P.Line(U-23.,B+7.,U-23.,B+71.,Dim(Pearl,.14),1.2);
    P.Text(Name,U,B,18.,Muted);
    P.Text(Value,U,B+29.,31.,White,0.,true);
}

static UTexture2D* LossImage(Paint& P){
    if(P.G.alive()||P.G.ord.losses.empty())return nullptr;
    const auto& Last=P.G.ord.losses.back();
    if(Last.owner==air::Unit::AA)return P.R.World.LossAA;
    return Last.locked?P.R.World.LossLock:nullptr;
}

// The wide log shows the firing unit. In the narrow race column the weapon
// and timestamp identify each hit, leaving room for the actual HP values.
// Only shown after the action stops. Counts are from the most recent
// airframe, never totals from a previously destroyed opponent.
static void RivalReview(Paint& P,double L,double T,bool tall=false){
    const auto& R=P.G.traffic.rivalPilot;
    if(!R.thinking||R.rack.empty())return;
    const auto& A=R.plan;
    const auto& S=R.review;
    const auto& rack=R.rack.front();
    const auto& clip=rack.mag(R.primary);
    const bool Heat=rack.spec(R.primary).heat>0.;
    const double X=L+26.,E=L+350.,Height=tall?748.:560.;
    const auto Hair=Dim(Pearl,.16);
    Panel(P,L,T,376.,Height,Aqua);
    Caption(P,X,T+32.,TEXT("对手复盘"),Aqua);
    P.Right(Clock(R.age),E,T+34.,18.,Muted,true);
    P.Text(Z(air::frameName(R.body.cfg.aircraft)),X,T+77.,26.,White,0,true);
    P.Right(R.style==2?TEXT("专家"):R.style==1?TEXT("机动"):TEXT("巡航"),E,T+83.,17.,Aqua,true);
    P.Line(X,T+120.,E,T+120.,Hair,1.);
    const auto row=[&](double y,const FString& label,const FString& value,Color tone){
        P.Text(label,X,T+y,18.,Muted);
        P.Right(value,E,T+y-1.,19.,tone,true);
    };
    row(143.,Weapon(R.primary),Num(S.primaryShots)+TEXT("  发"),White);
    row(181.,Weapon(R.secondary),Num(S.secondaryShots)+TEXT("  发"),White);
    if(Heat){
        row(225.,TEXT("主炮峰值热量"),Num(S.heat*100.)+TEXT(" %"),S.overheated?Red:Aqua);
        P.Meter(X,T+259.,E-X,4.,S.heat,S.overheated?Red:Aqua);
    }else{
        row(225.,TEXT("主武器余弹"),Num(clip.rounds)+TEXT("  /  ")+Num(clip.capacity),Aqua);
        P.Meter(X,T+259.,E-X,4.,double(clip.rounds)/std::max(1,clip.capacity),Aqua);
    }
    row(292.,TEXT("快修启动"),Num(A.repairs)+TEXT("  次"),White);
    row(330.,TEXT("释放热诱"),Num(A.flares)+TEXT("  次"),White);
    if(R.body.cfg.aircraft==0){
        row(368.,TEXT("加力飞行"),Seconds(S.boost),White);
        row(406.,TEXT("悬停飞行"),Seconds(S.hover),White);
    }else{
        row(368.,TEXT("交替开火"),Num(S.swaps)+TEXT("  次"),White);
        row(406.,TEXT("开火轮次"),Num(A.bursts)+TEXT("  轮"),White);
    }
    if(tall){
        P.Line(X,T+459.,E,T+459.,Hair,1.);
        row(484.,TEXT("首发后最长停火"),S.first>=0.?Seconds(S.pause):FString(TEXT("—")),White);
        if(R.body.cfg.aircraft==0)row(526.,TEXT("主副武器交替"),Num(S.swaps)+TEXT("  次"),White);
        else row(526.,TEXT("合计发射"),Num(S.primaryShots+S.secondaryShots)+TEXT("  发"),White);
        row(568.,TEXT("首发时间"),S.first>=0.?Seconds(S.first):FString(TEXT("未开火")),White);
    }
    P.Line(X,T+Height-102.,E,T+Height-102.,Hair,1.);
    row(Height-82.,tall?TEXT("最后动作"):TEXT("当前动作"),Z(R.intention()),Aqua);
    P.Text(TEXT("仅统计最近一架对手的实际操作"),X,T+Height-42.,15.,Quiet);
}


static void LossLog(Paint& P,double A,double B,double Width,int Limit,bool Compact=false){
    const auto& O=P.G.ord;
    const int N=std::min(Limit,int(O.losses.size()));
    const double End=A+Width;
    Caption(P,A,B,TEXT("受损记录"),N?Red:Aqua);
    if(!N){
        P.Tick(A+12.,B+80.,Aqua,1.35);
        P.Text(TEXT("本局未受损"),A+40.,B+64.,22.,Aqua,0,true);
        P.Text(O.unlimited?FString(TEXT("耐久    无限")):TEXT("剩余耐久    ")+FString::Printf(TEXT("%.1f"),O.hp),A,B+113.,19.,Muted);
        P.Meter(A,B+157.,std::min(Width,406.),4.,O.hp/O.maxHealth,Aqua);
        return;
    }
    P.Right(int(O.losses.size())>Limit?TEXT("最近 ")+Num(Limit)+TEXT(" 次"):TEXT("共 ")+Num(N)+TEXT(" 次"),
            End,B+3.,17.,Quiet,true);
    const double Source=A+(Compact?87.:136.),Damage=End-(Compact?84.:203.);
    P.Text(TEXT("时间"),A,B+43.,17.,Quiet);
    P.Text(Compact?TEXT("武器"):TEXT("伤害来源"),Source,B+43.,17.,Quiet);
    P.Right(TEXT("损失"),Damage,B+43.,17.,Quiet);
    P.Right(Compact?TEXT("耐久"):TEXT("剩余耐久"),End,B+43.,17.,Quiet);
    for(int I=0;I<N;++I){
        const auto& Event=O.losses[O.losses.size()-1-I];
        const double Y=B+79.+I*(Compact?35.:43.);
        const double Font=Compact?17.:19.;
        if(I==0)P.Fade(A-7.,Y-5.,Width+14.,Compact?31.:36.,Dim(Red,.105),Dim(Red,.02),true);
        P.Text(Seconds(Event.time),A,Y,Font,Muted);
        const FString Name=Event.weapon==air::Weapon::Crash?
            (Event.source&&air::isAirUnit(Event.owner)?Unit(Event.owner)+TEXT(" · 相撞"):FString(Compact?TEXT("撞击"):TEXT("撞击地形或建筑"))):
                           Compact?Weapon(Event.weapon):Unit(Event.owner)+TEXT("    ·    ")+Weapon(Event.weapon);
        P.Text(Name,Source,Y,Font,Pearl,0,true);
        P.Right(FString::Printf(TEXT("−%.1f"),Event.amount),Damage,Y,Font,Red,true);
        P.Right(O.unlimited?FString(TEXT("无限")):FString::Printf(TEXT("%.1f"),Event.remaining),End,Y,Font,White,true);
        if(!Compact)P.Meter(End-163.,Y+10.,89.,4.,Event.remaining/O.maxHealth,Event.remaining<.3*O.maxHealth?Red:Event.remaining<.6*O.maxHealth?Amber:Aqua);
    }
}


// A drill is evaluated by its own result, not by the arcade quota or the
// pilot's survival alone. A replay tape may also end before the exercise.
static void PracticeReport(Paint& P){
    using Result=air::Drills::Result;
    const auto& G=P.G;
    const auto& D=G.drill;
    const auto& O=G.ord;
    const auto& Setup=G.opt.training;
    const bool Replay=P.R.Page==EFlightPage::ReplayDone;
    const bool Down=D.result==Result::Lost||!G.alive();
    const bool Strike=D.strike(),Drop=D.delivery(),AA=D.aa();
    const bool LandAA=Drop&&D.target==air::Unit::AA;
    const bool Timed=Strike&&G.ended()&&!Down;
    const bool Complete=D.won()||(Timed&&D.targets>0);
    const bool Ended=D.done()||Timed||Down;
    const Color Tone=Down?Red:Complete?Aqua:Ended?Amber:Pearl;
    const auto Hair=Dim(Pearl,.15);
    const double L=P.X-691.,T=P.Y-419.,Body=L+46.,E=L+1336.,Side=L+939.,Main=Side-Body-54.,Span=E-Side;
    P.Box(0,0,P.W,P.H,Dim(Dark,.69));
    Panel(P,L,T,1382.,838.,Tone);
    P.MissionIcon(Body+18.,T+49.,D.mode,Tone,22.);
    P.Text(TEXT("专项训练    /    ")+Z(air::courseName(D.mode)),Body+60.,T+32.,24.,White,0,true);
    P.Right(Vehicle(G.opt)+TEXT("     /     ")+(Replay?TEXT("回放战报"):TEXT("训练战报")),E,T+37.,19.,Muted,true);
    P.Line(Body,T+91.,E,T+91.,Hair,1.2);
    P.Fade(L,T+92.,913.,134.,Dim(Tone,.105),Dim(Tone,0.),true);
    P.Box(L,T+92.,4.,134.,Tone);
    FString Title=Replay?TEXT("回放结束"):TEXT("训练记录");
    FString Why=TEXT("本段记录结束时，训练尚未完成。");
    if(Down){
        Title=AA?TEXT("防空车损毁"):TEXT("座机损毁");
        if(!O.losses.empty()){
            const auto& Last=O.losses.back();
            Why=Last.weapon==air::Weapon::Crash?(Last.source&&air::isAirUnit(Last.owner)?
                 TEXT("与 ")+Unit(Last.owner)+TEXT(" 相撞，耐久耗尽。"):FString(TEXT("撞击地形或建筑，耐久耗尽。"))):
                TEXT("最后一击来自 ")+Unit(Last.owner)+TEXT("    /    ")+Weapon(Last.weapon);
        }else Why=TEXT("载具耐久耗尽，本轮训练结束。");
    }else if(D.result==Result::Defended){
        Title=TEXT("防空成功");
        Why=O.unlimited?FString(TEXT("已击毁来袭武直。防空车为无限耐久。")):
            TEXT("已击毁来袭武直。防空车剩余耐久 ")+FString::Printf(TEXT("%.1f"),O.hp)+TEXT("。");
    }else if(D.result==Result::Intercept){
        Title=TEXT("拦截成功");
        Why=LandAA&&D.landed?TEXT("已击毁着陆的防空车。"):
                             TEXT("已在空投载具落地前将其击毁。");
    }else if(D.result==Result::Touchdown){
        Title=TEXT("拦截失败");
        Why=TEXT("目标已落地。除防空车外，其他载具须在落地前击毁。");
    }else if(Timed){
        Title=Complete?TEXT("打击完成"):TEXT("时间已到");
        Why=Complete?TEXT("本轮训练结束，共击毁 ")+Num(D.targets)+TEXT(" 辆靶车。"):FString(TEXT("时限内未击毁靶车。"));
    }else if(AA){
        Title=Replay?TEXT("对练回放"):TEXT("对练记录");
        Why=Z(air::Training::leadName(D.autopilot?3:D.leadMode))+TEXT("    /    ")+Z(air::Training::patternName(D.standoff?2:int(D.evasive)))+
            (D.proShots?TEXT("    /    Pro 对齐命中 ")+Num(D.proHits)+TEXT(" / ")+Num(D.proShots):FString());
    }else if(Drop&&D.landed&&LandAA)Why=TEXT("防空车已落地，注意 AA 反击。");
    else if(Drop&&!D.called)Why=TEXT("本段记录结束时，尚未呼叫空投。");
    P.Text(Title,Body-2.,T+103.,48.,Tone,0,true);
    P.Text(Why,Body,T+177.,20.,Pearl,0,true);
    P.Right(Clock(O.time),Body+Main,T+105.,46.,White,true);
    P.Right(TEXT("本轮用时"),Body+Main,T+179.,18.,Muted);
    const auto Metric=[&](int I,const FString& Label,const FString& V){Stat(P,Body,T+244.,217.,I,Label,V);};
    Metric(0,TEXT("发射"),Num(O.fired));
    Metric(1,TEXT("命中"),Num(O.hits));
    Metric(2,TEXT("命中率"),O.fired?FString::Printf(TEXT("%.1f%%"),100.*O.hits/O.fired):FString(TEXT("—")));
    Metric(3,TEXT("击毁"),Num(D.targets));
    P.Line(Body,T+340.,Body+Main,T+340.,Hair,1.2);
    P.Line(Side-28.,T+116.,Side-28.,T+683.,Hair,1.2);
    LossLog(P,Body,T+370.,Main,5);
    if(O.losses.empty()){
        P.Texture(P.R.World.Deck(AA?2:15+Setup.type(D.mode)),Body+437.,T+373.,382.,152.8);
        P.Center(Unit(D.target),Body+628.,T+540.,18.,Muted,true);
        if(AA)P.Center(TEXT("来袭机型"),Body+628.,T+570.,16.,Quiet);
    }
    if(auto* Image=LossImage(P)){
        const double Ratio=double(Image->GetSizeX())/std::max(1,Image->GetSizeY());
        const double BW=std::min(Span,162.*Ratio);
        P.Box(Side,T+111.,Span,162.,Dim(Dark,.60));
        P.Texture(Image,Side+(Span-BW)*.5,T+111.+(162.-BW/Ratio)*.5,BW,BW/Ratio);
    }else P.Texture(P.R.World.Deck(DrillArt(D.mode)),Side,T+111.,Span,Span/2.5);
    Caption(P,Side,T+305.,AA?TEXT("防空记录"):Drop?TEXT("空投记录"):TEXT("打击记录"),Aqua);
    const auto Item=[&](int Row,const FString& Label,const FString& Value,Color C=White){
        const double B=T+358.+Row*51.;
        P.Text(Label,Side,B,18.,Muted);
        P.Right(Value,E,B-1.,19.,C,true);
        if(Row<5)P.Line(Side,B+36.,E,B+36.,Dim(Pearl,.088),1.);
    };
    if(AA)Item(0,TEXT("我方累计承伤"),FString::Printf(TEXT("%.1f"),D.received),O.losses.empty()?Aqua:Amber);
    else Item(0,TEXT("目标"),Unit(D.target));
    Item(1,AA?TEXT("武直累计承伤"):TEXT("造成伤害"),FString::Printf(TEXT("%.1f"),D.dealt),Aqua);
    Item(2,TEXT("最后命中距离"),D.damageTicks?Num(D.lastDistance)+TEXT(" m"):FString(TEXT("—")));
    if(AA){
        Item(3,TEXT("敌机攻顶"),Num(D.passes)+TEXT(" 次"));
        Item(4,TEXT("敌方线控导弹"),Num(D.wireShots)+TEXT(" 发"));
        Item(5,TEXT("敌方火箭弹"),Num(D.rocketShots)+TEXT(" 发"));
    }else if(Drop){
        Item(3,TEXT("落点"),Z(air::Training::site(Setup.location)));
        Item(4,TEXT("空投用时"),D.released?Seconds(D.cargoTime):FString(TEXT("尚未投放")));
        Item(5,TEXT("空投阶段"),!D.released?TEXT("等待投放"):D.landed?LandAA&&!Ended?TEXT("已落地 · 可攻击"):TEXT("已落地"):
             D.cargoTime>=air::Drills::descent?TEXT("反推减速"):TEXT("伞降"),Tone);
    }else{
        Item(3,TEXT("靶车设定"),Setup.moving?Num(Setup.speed)+TEXT(" km/h"):FString(TEXT("静止")));
        Item(4,TEXT("最快击毁"),D.targets?Seconds(D.bestTime):FString(TEXT("—")));
        Item(5,TEXT("对方还击"),D.target==air::Unit::AA&&Setup.returnFire?
            TEXT("AA 30 mm  ·  ")+Num(Setup.accuracy)+TEXT("%"):FString(TEXT("关闭")));
    }
    P.Line(Body,T+718.,E,T+718.,Hair,1.2);
    KeyButton(P,Body,T+747.,214.,TEXT("返回机库"),TEXT("Esc"),EHot::Hangar);
    KeyButton(P,Body+229.,T+747.,218.,Replay?TEXT("重新播放"):TEXT("回放本局"),TEXT("F5"),EHot::Replay);
    P.Button(Body+462.,T+747.,210.,TEXT("训练设置"),EHot::Tab);
    P.LaunchButton(E-368.,T+742.,368.,62.,TEXT("再来一局"),EHot::Resume);
}

static Color GateColor(int Result){
    return Result==3?Amber:Result==2?Aqua:Result==1?Red:Dim(Quiet,.54);
}
static void GateMark(Paint& P,double X,double Y,int Result,double Radius){
    const Color C=GateColor(Result);
    P.Arc(X,Y,Radius,0.,2.*air::pi,C,Result?2.:1.4,20);
    if(Result==3)P.Arc(X,Y,Radius*.33,0.,2.*air::pi,C,Radius*.45,12);
    if(Result==2)P.Tick(X,Y,C,Radius*.078);
    if(Result==1)for(int S:{-1,1})
        P.Line(X-Radius*.39,Y-Radius*.39*S,X+Radius*.39,Y+Radius*.39*S,C,2.2);
}

static void GateReview(Paint& P,double A,double B,double Width){
    const auto& Round=P.G.arcade;
    const int Count=std::clamp(Round.rules.rings,0,int(Round.gates.size()));
    if(!Count)return;
    Caption(P,A,B,TEXT("穿环复盘"),Aqua);
    P.Text(TEXT("将鼠标移至环号查看偏差"),A+126.,B+4.,17.,Muted);
    const FString Legend[]={TEXT("未到"),TEXT("漏环"),TEXT("通过"),TEXT("穿心")};
    for(int I=3;I>=0;--I){
        const double U=A+Width-65.-I*92.;
        GateMark(P,U,B+14.,I,9.);
        P.Text(Legend[I],U+18.,B+3.,17.,Pearl);
    }
    // Keep the largest relative error in focus until the pilot points at a
    // different aperture. Never infer a crossing from the final camera pose.
    const int Rows=Count>14?2:1,Cols=(Count+Rows-1)/Rows;
    const double Step=Width/Cols,Top=B+(Rows==2?43.:64.);
    int Picked=0,Hovered=-1;
    double Worst=-1.;
    for(int I=0;I<Count;++I){
        const auto& Gate=Round.gates[I];
        if(Gate.result&&Gate.radius>0.){
            const double Ratio=std::hypot(Gate.offsetSide,Gate.offsetUp)/Gate.radius;
            if(Ratio>Worst){Worst=Ratio;Picked=I;}
        }
        if(P.Hover(A+Step*(I%Cols),Top+57.*(I/Cols),Step,57.))Hovered=I;
    }
    if(Hovered>=0)Picked=Hovered;
    for(int I=0;I<Count;++I){
        const int Result=Round.gates[I].result;
        const double X=A+Step*(I%Cols+.5),Y=Top+57.*(I/Cols)+17.;
        const Color C=GateColor(Result);
        if(I==Picked){
            P.Box(X-Step*.46,Y-17.,Step*.92,54.,Dim(C,.12));
            P.Box(X-Step*.46,Y+35.,Step*.92,2.,C);
        }
        if(I%Cols&&Step>40.)P.Line(X-Step+17.,Y,X-17.,Y,Dim(Pearl,.19),1.1);
        GateMark(P,X,Y,Result,11.5);
        P.Center(FString::Printf(TEXT("%02d"),I+1),X,Y+13.,16.,I==Picked?White:Result?Pearl:Quiet,true);
    }
    const auto& Gate=Round.gates[Picked];
    const bool Crossed=Gate.result!=0;
    const Color C=GateColor(Gate.result);
    const double Distance=std::hypot(Gate.offsetSide,Gate.offsetUp);
    const double Centre=A+79.,Y=B+240.,Left=A+169.;
    P.Fade(A,Y-67.,Width,134.,Ink(0x091521),Ink(0x0c1a26),true);
    // Uniform scale preserves both direction and distance on large misses.
    const double Scale=57./std::max({1.,Gate.radius,Distance});
    const double Outer=Gate.radius*Scale;
    const Color Hair=Dim(Pearl,.23);
    P.Line(Centre-64.,Y,Centre+64.,Y,Hair,1.);
    P.Line(Centre,Y-61.,Centre,Y+61.,Hair,1.);
    P.Arc(Centre,Y,Outer,0.,2.*air::pi,Dim(Aqua,.84),2.,40);
    P.Arc(Centre,Y,Outer*.38,0.,2.*air::pi,Dim(Amber,.68),1.5,25);
    if(Crossed){
        const double X=Centre+Gate.offsetSide*Scale,V=Y-Gate.offsetUp*Scale;
        P.Line(Centre,Y,X,V,C,1.6);
        P.Diamond(X,V,6.,C,2.7);
        P.Box(X-2.,V-2.,4.,4.,White);
    }
    P.Text(FString::Printf(TEXT("第 %02d 环"),Picked+1)+TEXT("    /    ")+Legend[Gate.result],
           Left,Y-53.,22.,Crossed?C:Muted,0,true);
    const double End=A+Width-23.;
    P.Right(FString::Printf(TEXT("半径 %.1f m"),Gate.radius),End,Y-49.,18.,Muted,true);
    if(Crossed){
        const auto Offset=[](double V,const FString& Low,const FString& High,const FString& Zero){
            return std::abs(V)<.05?Zero:(V<0.?Low:High)+FString::Printf(TEXT("  %.1f m"),std::abs(V));
        };
        const FString Readout=Offset(Gate.offsetSide,TEXT("偏左"),TEXT("偏右"),TEXT("水平居中"))+
                              TEXT("      /      ")+Offset(Gate.offsetUp,TEXT("偏低"),TEXT("偏高"),TEXT("高度居中"));
        P.Text(Readout,Left,Y-12.,20.,White,0,true);
        P.Right(FString::Printf(TEXT("距环心 %.1f m"),Distance),End,Y-10.,18.,Pearl,true);
        P.Text(Gate.result==1?FString::Printf(TEXT("超出外沿 %.1f m，罚时 4 秒，连穿中断。"),std::max(0.,Distance-Gate.radius)):
               Gate.result==3?FString(TEXT("穿过内圈，获得穿心加分。")):
               FString::Printf(TEXT("距离穿心区还差 %.1f m。"),std::max(0.,Distance-Gate.radius*.38)),Left,Y+28.,18.,Muted);
    }else{
        P.Text(TEXT("本次飞行没有穿过这一环。"),Left,Y-12.,20.,White,0,true);
        P.Text(TEXT("未到达的环不罚时。若已飞过入口，先绕回正面再穿环。"),Left,Y+28.,18.,Muted);
    }
}
} // namespace menu_detail

void Paint::Scorecard(){
    using namespace menu_detail;
    using Trial=air::Arcade;
    Shade=false;
    const auto& A=G.arcade;
    const auto& Scores=R.Book;
    const auto Previous=Scores.best(A.mode,A.tier,A.craft,A.scattered);
    const bool Replay=R.Page==EFlightPage::ReplayDone;
    const bool Success=A.won(),Down=A.finish==Trial::Finish::Down;
    const bool Race=A.race(),AA=A.mode==Trial::blockade;
    const Color Tone=Success?Aqua:Down?Red:Amber;
    const double L=X-691.,T=Y-419.,Body=L+46.,E=L+1336.,Side=L+939.,Main=Side-Body-54.;
    const auto Hair=Dim(Pearl,.15);
    const auto Level=A.tier==0?TEXT("轻松"):A.tier==1?TEXT("标准"):TEXT("困难");
    const FString Title=Success?TEXT("挑战成功"):Down?TEXT("座机损毁"):
        A.finish==Trial::Finish::Time?TEXT("时间耗尽"):
        A.finish==Trial::Finish::Short?TEXT("未达目标"):Replay?TEXT("回放结束"):TEXT("飞行结束");
    Box(0,0,W,H,Dim(Dark,.64));
    Panel(*this,L,T,1382.,838.,Tone);
    MissionIcon(Body+18.,T+49.,A.mode,Tone,22.);
    const FString Route=A.legacy&&Race?FString(TEXT("旧版航线")):Z(Trial::routeName(A.mode,A.tier,A.scattered));
    Text(Z(air::courseName(A.mode))+TEXT("    /    ")+Route+TEXT("    ·    ")+Level,Body+60.,T+32.,24.,White,0,true);
    Right(Z(air::frameName(A.craft))+TEXT("     /     ")+(Replay?TEXT("回放战报"):TEXT("挑战战报")),E,T+37.,19.,Muted,true);
    Line(Body,T+91.,E,T+91.,Hair,1.2);
    Fade(L,T+92.,913.,134.,Dim(Tone,.105),Dim(Tone,0.),true);
    Box(L,T+92.,4.,134.,Tone);
    Text(Title,Body-2.,T+103.,48.,Tone,0,true);
    FString Target=Race?TEXT("穿环  "):TEXT("规避  ");
    Target+=Num(A.progress());
    if(Race)Target+=TEXT(" / ")+Num(A.rules.rings);
    else Target+=TEXT(" 发");
    if(A.unlimited)Target+=TEXT("     /     不限时练习");
    else{
        Target+=TEXT("      目标  ")+Num(A.rules.quota);
        if(Race)Target+=TEXT("      罚时  ")+Seconds(A.penalty);
        else Target+=TEXT("      存活  ")+Seconds(A.elapsed);
    }
    Text(Target,Body,T+177.,20.,Pearl,0,true);
    Right(A.unlimited?Clock(A.elapsed):Num(A.points),Body+Main,T+105.,48.,White,true);
    Right(Success?TEXT("含通关奖励    +")+Num(A.bonus):FString(A.unlimited?TEXT("练习时长"):TEXT("本局得分")),
          Body+Main,T+179.,18.,Muted);
    const auto Cell=[&](int I,const FString& Name,const FString& Value){Stat(*this,Body,T+244.,217.,I,Name,Value);};
    Cell(0,Race?TEXT("用时"):TEXT("来袭弹数"),Race?Seconds(A.elapsed):Num(A.launched));
    Cell(1,Race?TEXT("穿心"):TEXT("同时来袭峰值"),Num(Race?A.centres:A.peakIncoming));
    Cell(2,Race?TEXT("最长连穿"):TEXT("最长连躲"),Num(A.peak));
    if(A.mode==Trial::coast)Cell(3,TEXT("剩余时间"),Seconds(A.remaining()));
    else Cell(3,AA?TEXT("击毁防空车"):TEXT("击倒射手"),Num(A.kills));
    Line(Body,T+340.,Body+Main,T+340.,Hair,1.2);
    Line(Side-28.,T+116.,Side-28.,T+675.,Hair,1.2);
    if(Race)GateReview(*this,Body,T+365.,Main);
    else LossLog(*this,Body,T+370.,Main,5);
    const double Span=E-Side;
    if(auto* Image=LossImage(*this)){
        const double Ratio=double(Image->GetSizeX())/std::max(1,Image->GetSizeY());
        const double BW=std::min(Span,162.*Ratio);
        Box(Side,T+111.,Span,162.,Dim(Dark,.60));
        Texture(Image,Side+(Span-BW)*.5,T+111.+(162.-BW/Ratio)*.5,BW,BW/Ratio);
    }else{
        Texture(R.World.Deck(A.mode-1),Side,T+111.,Span,Span/2.5);
        Fade(Side,T+111.,Span,Span/2.5,Dim(BaseInk,0.),Dim(BaseInk,.48));
    }
    if(!A.unlimited)Stars(Side+16.,T+305.,A.rating(),16.);
    Right(A.unlimited?TEXT("不限时练习"):Success?TEXT("已通关"):A.done()?TEXT("未通关"):TEXT("未完成"),E,T+290.,22.,Tone,true);
    const bool Best=!Replay&&Scores.improved;
    Text(A.unlimited?TEXT("计时挑战最佳"):Best?Scores.previous?TEXT("刷新个人最佳"):TEXT("首次通关"):TEXT("个人最佳"),
         Side,T+339.,19.,Best?Amber:White,0,true);
    Right(Previous.points?Num(Previous.points)+TEXT("  分"):FString(TEXT("暂无纪录")),E,T+339.,20.,Previous.points?Amber:Muted,true);
    Line(Side,T+383.,E,T+383.,Hair,1.2);
    if(Race&&!G.ord.losses.empty()){
        LossLog(*this,Side,T+400.,Span,5,true);
        Text(TEXT("全数穿环得两星，其中至少 ")+Num((A.rules.rings+1)/2)+TEXT(" 次穿心得三星。"),
             Body,T+677.,17.,Muted);
        if(AA)Text(TEXT("机炮开火  ")+Num(A.gunShots)+TEXT(" 发      受击  ")+Num(A.gunHits)+TEXT(" 次"),Side,T+647.,17.,Muted);
    }else{
        Caption(*this,Side,T+407.,A.unlimited?TEXT("不限时练习"):TEXT("星级目标"),Aqua);
        if(Race){
            Text(TEXT("全数穿环得两星。"),Side,T+453.,19.,White);
            Text(TEXT("全数穿环且至少穿心 ")+Num((A.rules.rings+1)/2)+TEXT(" 次得三星。"),Side,T+489.,18.,Muted);
            if(AA)Text(TEXT("机炮开火  ")+Num(A.gunShots)+TEXT(" 发      受击  ")+Num(A.gunHits)+TEXT(" 次"),Side,T+546.,18.,Pearl,0,true);
            else Text(TEXT("漏环罚时 4 秒，连穿重新计数。"),Side,T+546.,18.,Pearl);
            Text(TEXT("本局未受损"),Side,T+589.,18.,Aqua,0,true);
        }else if(A.unlimited){
            Text(TEXT("在射手视野内，毒刺会持续轮流发射。"),Side,T+454.,18.,White);
            Text(TEXT("返回机库按 T，切换至计时挑战。"),Side,T+496.,18.,Muted);
        }else{
            Text(TEXT("存活 ")+Num(A.rules.seconds)+TEXT(" 秒并达到规避目标。"),Side,T+449.,18.,White);
            for(int I=0;I<3;++I){
                const int Goal=A.rules.quota+I*A.rules.starStep;
                const double B=T+495.+49.*I;
                Text(I==0?TEXT("一星"):I==1?TEXT("两星"):TEXT("三星"),Side,B,17.,Muted);
                Meter(Side+61.,B+10.,Span-167.,5.,double(A.dodges)/std::max(1,Goal),A.dodges>=Goal?Aqua:Muted);
                Right(Num(A.dodges)+TEXT(" / ")+Num(Goal)+TEXT(" 发"),E,B,17.,Pearl,true);
            }
        }
    }
    if(!Replay&&Scores.failed)Text(TEXT("纪录未保存，请检查本地存储空间。"),Side,T+677.,16.,Red);
    else if(Replay)Text(TEXT("回放不计入个人最佳。"),Side,T+677.,16.,Muted);
    else if(!Success)Text(A.unlimited?TEXT("不限时练习不计入通关纪录。"):TEXT("通关后按机型和强度保存最佳得分。"),Side,T+677.,16.,Muted);
    Line(Body,T+718.,E,T+718.,Hair,1.2);
    KeyButton(*this,Body,T+747.,214.,TEXT("返回机库"),TEXT("Esc"),EHot::Hangar);
    KeyButton(*this,Body+229.,T+747.,218.,Replay?TEXT("重新播放"):TEXT("回放本局"),TEXT("F5"),EHot::Replay);
    Button(Body+462.,T+747.,218.,A.mode==Trial::coast?TEXT("跟拍回放"):TEXT("阵地回放"),EHot::Replay,false,2);
    LaunchButton(E-368.,T+742.,368.,62.,TEXT("再来一局"),EHot::Resume);
}

void Paint::Debrief(){
    using namespace menu_detail;
    if(G.arcade.active()){Scorecard();return;}
    if(G.drill.active()){Shade=false;PracticeReport(*this);return;}
    Shade=false;
    const bool Replay=R.Page==EFlightPage::ReplayDone;
    auto* Picture=LossImage(*this);
    const auto& O=G.ord;
    const bool Review=!Picture&&G.opt.course==3&&G.traffic.rivalPilot.thinking;
    const double L=X-(Picture||Review?695.:506.),T=Y-374.,Body=L+55.,E=L+957.;
    const Color Hair=Dim(Pearl,.155),Tone=G.alive()?Aqua:Red;
    Box(0,0,W,H,Dim(Dark,.64));
    Panel(*this,L,T,1012.,748.,Tone);
    if(Review)RivalReview(*this,L+1026.,T,true);
    if(Picture){
        const double Height=334.*Picture->GetSizeY()/std::max(1,Picture->GetSizeX());
        Panel(*this,L+1026.,T,376.,748.,Red);
        Caption(*this,L+1051.,T+53.,TEXT("最后一击"),Red);
        const auto& Blow=O.losses.back();
        Text(Unit(Blow.owner)+TEXT("    /    ")+Weapon(Blow.weapon),L+1051.,T+104.,18.,Muted);
        Texture(Picture,L+1047.,T+362.-Height*.5,334.,Height);
        Center(FString::Printf(TEXT("−%.1f  HP"),Blow.amount),L+1214.,T+595.,36.,Red,true);
        Center(TEXT("受击时间    ")+Seconds(Blow.time),L+1214.,T+654.,19.,Muted);
    }
    Text(Replay?TEXT("回放结束"):G.ended()?TEXT("练习时间已到"):TEXT("本次飞行结束"),Body,T+37.,40.,White,0,true);
    Right(Z(air::frameName(G.opt.aircraft)),E,T+36.,21.,Pearl,true);
    Right(Z(air::courseName(G.opt.course)),E,T+67.,18.,Tone,true);
    Line(Body,T+111.,E,T+111.,Hair,1.25);
    Stat(*this,Body,T+131.,231.,0,TEXT("飞行时间"),Clock(O.time));
    Stat(*this,Body,T+131.,231.,1,TEXT("发射"),Num(O.fired));
    Stat(*this,Body,T+131.,231.,2,TEXT("命中"),Num(O.hits));
    Stat(*this,Body,T+131.,231.,3,TEXT("击毁"),Num(O.kills));
    Line(Body,T+224.,E,T+224.,Hair,1.25);
    LossLog(*this,Body,T+246.,E-Body,7);
    if(O.losses.empty()){
        Texture(R.World.Deck(G.opt.aircraft),Body+426.,T+262.,469.,187.6);
        Line(Body,T+465.,E,T+465.,Hair,1.15);
        Text(TEXT("规避来袭    ")+Num(O.dodges)+TEXT(" 发"),Body,T+501.,21.,Pearl,0,true);
        Text(TEXT("其中热诱干扰    ")+Num(O.shields)+TEXT(" 发"),Body+249.,T+501.,21.,Pearl,0,true);
        Right(Replay?TEXT("按 F5 再次播放"):TEXT("按 F5 回看本局飞行"),E,T+504.,18.,Muted);
    }
    Line(Body,T+606.,E,T+606.,Hair,1.2);
    Button(Body,T+638.,157.,TEXT("返回机库"),EHot::Hangar);
    KeyButton(*this,L+223.,T+638.,159.,TEXT("设置"),TEXT("Esc"),EHot::Tab);
    KeyButton(*this,L+393.,T+638.,198.,Replay?TEXT("重新播放"):TEXT("回放本局"),TEXT("F5"),EHot::Replay,false,0,48.);
    if(G.opt.course==3){
        KeyButton(*this,L+604.,T+638.,159.,TEXT("观察者"),TEXT("O"),EHot::Observe,false,0,42.);
        KeyButton(*this,L+774.,T+638.,183.,TEXT("重新入场"),TEXT("Enter"),EHot::Resume,true,0,62.);
    }else KeyButton(*this,L+604.,T+638.,353.,TEXT("确认重新入场"),TEXT("Enter"),EHot::Resume,true,0,76.);
}

void Paint::Overlay(){
    using namespace menu_detail;
    Shade=false;
    const auto Page=R.Page;
    if(Page==EFlightPage::Error){
        Box(0,0,W,H,Dark);
        Center(TEXT("无法载入训练数据"),X,Y-85.,36.,Red,true);
        Center(R.Fault,X,Y-20.,22.,White);
        Center(TEXT("请检查程序是否解压完整，或用 Tools/UE.ps1 重新生成资源。"),X,Y+40.,19.,Muted);
        return;
    }
    if(Page==EFlightPage::Notice)Notice();
    else if(Page==EFlightPage::LessonNotice){
        Box(0.,0.,W,H,Dim(Dark,.77));
        const double L=X-408.,T=Y-210.;
        Panel(*this,L,T,816.,420.,Amber);
        MissionIcon(L+59.,T+61.,4,Amber,23.);
        Text(TEXT("教学须知"),L+103.,T+36.,34.,White,0,true);
        Right(TEXT("飞行教学"),L+769.,T+46.,18.,Muted);
        Line(L+45.,T+101.,L+771.,T+101.,Dim(Pearl,.20));
        Text(TEXT("所有的教学项目暂时均未经过人工核验"),L+47.,T+131.,27.,White,0,true);
        Text(TEXT("仅供参考，可能有相当一部分是错的"),L+47.,T+179.,25.,Amber,0,true);
        const bool Over=Hover(L+40.,T+235.,303.,52.);
        const auto Tint=R.HideLessonNotice||Over?Aqua:Muted;
        Box(L+48.,T+249.,24.,24.,Tint);
        Box(L+50.,T+251.,20.,20.,Ink(0x0f202a));
        if(R.HideLessonNotice){
            Line(L+53.,T+261.,L+59.,T+266.,Aqua,3.);
            Line(L+59.,T+266.,L+68.,T+255.,Aqua,3.);
        }
        Text(TEXT("以后不再提醒"),L+86.,T+245.,22.,Over?White:Pearl,0,true);
        Text(TEXT("空格"),L+248.,T+249.,17.,Muted);
        Hotspot(L+40.,T+235.,303.,52.,EHot::SuppressLesson);
        KeyButton(*this,L+45.,T+313.,295.,TEXT("返回机库"),TEXT("Esc"),EHot::Cancel);
        KeyButton(*this,L+363.,T+313.,408.,R.LessonPreview?TEXT("开始演示"):TEXT("开始练习"),TEXT("Enter"),EHot::Resume,true,0,76.);
    }
    else if(Page==EFlightPage::Hangar)Hangar();
    else if(Page==EFlightPage::Settings)Menu();
    else if(Page==EFlightPage::Guide)Guide();
    else if(Page==EFlightPage::Debrief||Page==EFlightPage::ReplayDone)Debrief();
    else if(Page==EFlightPage::Exit){
        Box(0,0,W,H,Dim(Dark,.76));
        Panel(*this,X-345.,Y-156.,690.,312.,Amber);
        Center(TEXT("结束本次训练？"),X,Y-104.,33.,White,true);
        Center(TEXT("设置和最新一局的回放会保存在本机。"),X,Y-43.,20.,Muted);
        KeyButton(*this,X-291.,Y+47.,260.,TEXT("返回"),TEXT("Esc"),EHot::Cancel);
        KeyButton(*this,X+3.,Y+47.,288.,TEXT("保存并退出"),TEXT("Enter"),EHot::Exit,true,0,76.);
    }else if(Page==EFlightPage::Pause){
        const auto& A=G.arcade;
        Box(0,0,W,H,Dim(Dark,.65));
        const bool Duel=G.opt.course==3&&G.traffic.rivalPilot.thinking;
        const double Mid=X-(Duel?195.:0.);
        if(Duel)RivalReview(*this,Mid+429.,Y-280.);
        Panel(*this,Mid-415.,Y-280.,830.,560.,Aqua);
        const double L=Mid-336.,E=Mid+336.;
        MissionIcon(L+18.,Y-207.,G.opt.course,Aqua,22.);
        Text(R.Playing?TEXT("回放暂停"):A.active()?TEXT("挑战暂停"):TEXT("训练暂停"),L+61.,Y-232.,36.,White,0,true);
        Right(Vehicle(G.opt),E,Y-217.,20.,Pearl,true);
        Line(L,Y-165.,E,Y-165.,Dim(Pearl,.15),1.25);
        FString Course=Z(air::courseName(G.opt.course));
        const auto& D=G.drill;
        if(D.active())Course+=TEXT("   /   ")+Unit(D.target);
        if(A.active()){
            Course+=TEXT("   /   ");
            Course+=A.legacy&&A.race()?FString(TEXT("旧版航线")):Z(air::Arcade::routeName(A.mode,A.tier,A.scattered));
        }
        Text(Course,L,Y-139.,22.,Aqua,0,true);
        Right(D.strike()&&G.opt.duration?TEXT("剩余    ")+Clock(std::ceil(std::max(0.,G.opt.duration-G.ord.time))):
              D.active()?TEXT("已用时    ")+Clock(G.ord.time):
              A.active()&&!A.unlimited?TEXT("剩余    ")+Clock(std::ceil(A.remaining())):
              TEXT("已飞行    ")+Clock(G.ord.time),E,Y-140.,22.,White,true);
        if(A.active()){
            FString Progress=FString(A.race()?TEXT("穿环  "):TEXT("规避  "))+Num(A.progress());
            if(A.race())Progress+=TEXT(" / ")+Num(A.rules.rings);
            else Progress+=TEXT(" 发");
            Progress+=A.unlimited?TEXT("       最佳连躲  ")+Num(A.peak):
                      TEXT("       目标  ")+Num(A.rules.quota)+TEXT("       ")+Num(A.points)+TEXT(" 分");
            Text(Progress,L,Y-92.,19.,Muted);
        }else if(D.active()){
            FString Progress;
            if(D.aa())Progress=Z(air::Drills::stage(D.phase))+TEXT("      敌机距离  ")+Num(D.gap)+TEXT(" m");
            else if(D.delivery()){
                if(!D.called)Progress=TEXT("按 ")+Key(air::Act::Mark)+TEXT(" 呼叫空投");
                else if(!D.released)Progress=TEXT("距离投放  ")+Seconds(D.wait);
                else if(D.landed)Progress=D.target==air::Unit::AA?TEXT("防空车已着陆，注意 AA 反击"):TEXT("目标已着陆，拦截失败");
                else Progress=FString(D.cargoTime>=air::Drills::descent?TEXT("反推减速"):TEXT("伞降"))+TEXT("      距离着陆  ")+Seconds(D.remaining());
            }else Progress=TEXT("已击毁  ")+Num(D.targets)+TEXT(" 辆")+(D.retired?FString(TEXT("      靶车不重生")):
                            D.resetIn>0.?TEXT("      重生倒计时  ")+RespawnTime(D.resetIn):
                            G.opt.training.moving?TEXT("      靶车设定  ")+Num(G.opt.training.speed)+TEXT(" km/h"):FString(TEXT("      靶车静止")));
            Text(Progress,L,Y-100.,19.,White,0,true);
            Text(TEXT("发射  ")+Num(G.ord.fired)+TEXT("       命中  ")+Num(G.ord.hits)+TEXT("       造成伤害  ")+FString::Printf(TEXT("%.1f"),D.dealt),
                 L,Y-61.,18.,Muted);
        }else{
            Text(TEXT("发射  ")+Num(G.ord.fired)+TEXT("       命中  ")+Num(G.ord.hits)+TEXT("       击毁  ")+Num(G.ord.kills),L,Y-92.,19.,Muted);
            if(G.opt.course==2&&!G.opt.legacy213){
                const auto Next=G.traffic.nextLife();
                Text(Next.waiting?Num(Next.waiting)+TEXT(" 个待重生      ")+Unit(Next.kind)+TEXT("  ")+RespawnTime(Next.remaining):
                     TEXT("敌方重生  ")+RespawnLabel(G.opt.training.custom.delay),L,Y-56.,17.,Aqua);
            }
        }
        Right(G.ord.unlimited?FString(TEXT("耐久   无限")):FString::Printf(TEXT("耐久   %.1f"),G.ord.hp),
              E,Y-92.,19.,G.ord.hp<.3*G.ord.maxHealth?Red:Muted,true);
        if(D.aa())Right(FString::Printf(TEXT("我方承伤  %.1f"),D.received),E,Y-61.,18.,Amber,true);
        KeyButton(*this,L,Y-8.,312.,TEXT("设置"),TEXT("Esc"),EHot::Tab);
        KeyButton(*this,Mid+24.,Y-8.,312.,R.Playing?TEXT("继续回放"):D.aa()?TEXT("继续驾驶"):TEXT("继续飞行"),TEXT("Enter"),EHot::Resume,true,0,76.);
        KeyButton(*this,L,Y+67.,312.,TEXT("操作指南"),TEXT("F1"),EHot::Help);
        KeyButton(*this,Mid+24.,Y+67.,312.,R.Playing?TEXT("结束回放"):TEXT("回放本局"),TEXT("F5"),EHot::Replay);
        if(G.opt.course==3){
            Button(L,Y+142.,204.,TEXT("返回机库"),EHot::Hangar);
            KeyButton(*this,Mid-103.,Y+142.,206.,TEXT("双机观察"),TEXT("O"),EHot::Observe);
            Button(E-204.,Y+142.,204.,TEXT("重新入场"),EHot::Restart);
        }else if(D.aa()&&!R.Playing){
            Button(L,Y+142.,204.,TEXT("返回机库"),EHot::Hangar);
            Button(Mid-103.,Y+142.,206.,TEXT("结算对练  T"),EHot::EndPractice);
            Button(E-204.,Y+142.,204.,TEXT("重新入场"),EHot::Restart);
        }else{
            Button(L,Y+142.,312.,TEXT("返回机库"),EHot::Hangar);
            Button(Mid+24.,Y+142.,312.,TEXT("重新入场"),EHot::Restart);
        }
    }
}
} // namespace air_ui
