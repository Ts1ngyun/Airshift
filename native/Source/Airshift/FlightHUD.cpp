#include "HUDPaint.h"
#include "HAL/PlatformMemory.h"

namespace air_ui {
using air::Act;
using air::rad;
using air::pi;

void Paint::Map(bool Large){
    if(!Large&&!G.opt.mapSpan)return;
    const double D=Large?782.:250.;
    const double A=Large?X:42+D*.5,B=Large?Y:43+D*.5;
    const double L=A-D*.5,T=B-D*.5;
    const auto Nose=Eye.bodyRot.forward();
    const double Course=std::atan2(Nose.y,Nose.x);
    const auto& Chart=R.World.MapData;
    const double Extent=std::max(G.terrain.extentX,G.terrain.extentY);
    const auto Local=G.terrain.personal();
    double Half=Large?Extent:double(G.opt.mapRadius());
    // The two embedded fields include a long approach apron. Initially fit
    // the area of operations. Expand when a pilot or an edited route leaves
    // it. One isotropic UV crop and one transform keep icons on the roads.
    if(Large&&Local&&air::supportsDetail(*Local)){
        const air::TacticalLayer base(Local.get());
        double radius=base.tile?base.half:(G.drill.delivery()?720.:1000.);
        auto include=[&](const air::Vec3& v){
            radius=std::max(radius,std::max(std::abs(v.x),std::abs(v.y))+62.);
        };
        include(Eye.bodyPos);
        if(G.drill.delivery())include(G.drill.pad);
        else for(const auto& route:Local->routes)for(const auto& p:route.points)include(p);
        Half=std::min(Extent,radius);
    }
    const double Factor=D/(2.*Half),Edge=D*.5-11.;
    const double Rotation=Large?0.:Chart.rotation;
    auto Point=[&](air::Vec3 At,bool Pin=false){
        auto P=Large?air::Vec3{At.y,-At.x,0}:Chart.point(At);
        const double Dist=std::hypot(P.x,P.y)*Factor;
        if(!Large&&Pin&&Dist>Edge)P=P*(Edge/Dist);
        return FVector2D(A+P.x*Factor,B+P.y*Factor);
    };
    auto In=[&](FVector2D P){
        return Large?(std::abs(P.X-A)<D*.5&&std::abs(P.Y-B)<D*.5):std::hypot(P.X-A,P.Y-B)<=Edge+.1;
    };
    if(Large){
        Box(0,0,W,H,Dim(Dark,.69));
        Box(L-72,T-93,D+144,D+187,Ink(0x091418,.98f));
        Text(Local?FlightString(air::mapCaption(*Local,16))+(G.arcade.scattered?TEXT("    /    分散毒刺阵地"):G.drill.delivery()?TEXT("    /    摘车练习"):TEXT("    /    部署图")):FString(TEXT("霜湾群岛     /     空域图")),L,T-61,27,White,0,true);
        Right(Key(Act::Map)+TEXT("    收起"),L+D,T-53,18,Aqua);
        Texture(R.World.Chart,L,T,D,D,1.,Half/Extent);
        for(int I=1;I<6;++I){
            const double K=I*D/6.;
            Box(L+K,T,1,D,Dim(White,.12));Box(L,T+K,D,1,Dim(White,.12));
        }
        const double LimitX=std::min(Half,G.terrain.extentY)*Factor,LimitY=std::min(Half,G.terrain.extentX)*Factor;
        Outline(A-LimitX,B-LimitY,2.*LimitX,2.*LimitY,Dim(Aqua,.8));
        Center(TEXT("N"),A,T+9,17,White,true);
        if(G.arcade.mode==air::Arcade::swarm&&G.ord.waveSpec(air::Weapon::Stinger).detect>0.){
            const auto& Profile=G.ord.waveSpec(air::Weapon::Stinger);
            Text(TEXT("以阵地中心估算    随高度变化"),L,T+D+31,18,Muted);
            Text(TEXT("探测  ")+Num(Profile.detect)+TEXT(" m"),L+330,T+D+31,18,White,0,true);
            Text(TEXT("锁定  ")+Num(Profile.lock)+TEXT(" m"),L+490,T+D+31,18,Amber,0,true);
            Right(TEXT("行程  ")+Num(Profile.range)+TEXT(" m"),L+D,T+D+31,18,Aqua,true);
        }else if(G.drill.aa()){
            Text(TEXT("白色车头    青色炮塔    橙色武直"),L,T+D+31,18,White);
            Right(TEXT("小地图箭头指向上坡，百分数为坡度"),L+D,T+D+31,17,Aqua);
        }else if(G.drill.delivery()){
            Text(TEXT("每格  ")+Num(2.*Half/6.)+TEXT(" m    /    ")+Z(G.opt.training.siteName(G.opt.training.location)),L,T+D+31,18,Muted);
            Right(G.drill.landed?(G.drill.target==air::Unit::AA?G.drill.dropArmed()?TEXT("已落地    /    德穆兰 Pro 已接管"):TEXT("已落地    /    仍可击毁防空车"):TEXT("载具已落地")):
                  G.drill.released?TEXT("空投进行中    /    青色为落点"):TEXT("等待投放    /    青色为落点"),L+D,T+D+31,18,Aqua);
        }else if(Local){
            Text(TEXT("每格  ")+Num(2.*Half/6.)+TEXT(" m    /    ")+Num(Local->routes.size())+TEXT(" 个部署点"),L,T+D+31,18,Muted);
            Right(TEXT("细线为走线    橙色为训练目标"),L+D,T+D+31,18,Aqua);
        }else Text(TEXT("每格  ")+Num(2.*Extent/6.)+TEXT(" m     白色为本机     绿色为补给     橙色为训练目标"),L,T+D+31,18,Muted);
    }else{
        Texture(R.World.Radar,L,T,D,D,.91);
        Arc(A,B,D*.5+1.,0.,2.*pi,Dim(Dark,.65),6.,90);
        Arc(A,B,D*.5+3.,0.,2.*pi,Dim(White,.55),1.25,90);
        Arc(A,B,D*.28,0.,2.*pi,Dim(White,.19),1.,56);
        for(int K=0;K<12;++K){
            const double Angle=Rotation+K*pi/6.;
            const double NX=std::sin(Angle),NY=-std::cos(Angle);
            Line(A+NX*(D*.5-5),B+NY*(D*.5-5),A+NX*(D*.5+3),B+NY*(D*.5+3),
                 Dim(White,K%3?.31:.8),K%3?1.:2.);
        }
        Center(TEXT("N"),A+std::sin(Rotation)*(D*.5-15),B-std::cos(Rotation)*(D*.5-15)-9,14,White,true);
        Box(A-63,T+D+12,126,27,Dim(Dark,.70));
        Center(Key(Act::Map)+TEXT("    ")+Num(G.opt.mapRadius())+TEXT(" m"),A,T+D+16,15,White,true);
    }
    if(G.mapTrail.size()>1){
        for(size_t I=1;I<G.mapTrail.size();++I){
            const auto P=Point(G.mapTrail[I-1]),Q=Point(G.mapTrail[I]);
            if(!In(P)||!In(Q))continue;
            Line(P.X,P.Y,Q.X,Q.Y,Dim(Aqua,.19+.56*double(I)/G.mapTrail.size()),1.65);
        }
    }
    if(!G.drill.aa())for(const auto& Site:G.terrain.supply){
        const auto P=Point(Site,true);
        if(Large&&!In(P))continue;
        const double Len=Large?7.:4.;
        const auto Tone=G.ord.supplyCool>0?Muted:Aqua;
        Mark(P.X-Len,P.Y,P.X+Len,P.Y,Tone,2.4);
        Mark(P.X,P.Y-Len,P.X,P.Y+Len,Tone,2.4);
    }
    // Challenge routes stay on the map. No ESP rectangles over soldiers.
    if(G.arcade.mode==air::Arcade::swarm){
        const auto P=Point(G.arcade.focus,true);
        const auto True=Point(G.arcade.focus);
        const bool Visible=In(True);
        if(Visible&&!G.arcade.scattered){
            const auto& Profile=G.ord.waveSpec(air::Weapon::Stinger);
            // Project the slant ranges onto map level at the player's current
            // altitude. Individual launchers still test their own 3D distance.
            const double DZ=Profile.sourceDistances?Eye.bodyPos.z-G.arcade.focus.z:0.;
            const auto Band=[&](double Slant,Color BandColor,double Width){
                if(Slant<=std::abs(DZ))return;
                const double Radius=std::sqrt(Slant*Slant-DZ*DZ)*Factor;
                if(Radius<3.)return;
                for(int I=0;I<48;++I){
                    const double Lo=I*pi/24.,Hi=Lo+.068;
                    const FVector2D Start(P.X+std::cos(Lo)*Radius,P.Y+std::sin(Lo)*Radius);
                    const FVector2D End(P.X+std::cos(Hi)*Radius,P.Y+std::sin(Hi)*Radius);
                    if(In(Start)&&In(End))Line(Start.X,Start.Y,End.X,End.Y,BandColor,Width);
                }
            };
            if(Large)Band(Profile.detect,Dim(White,.78),1.7);
            Band(Profile.lock,Dim(Amber,.88),Large?2.15:1.5);
        }
        if(!Large||G.arcade.scattered)for(const auto& Actor:G.traffic.targets){
            if(Actor.hp<=0)continue;
            const auto Q=Point(Actor.pos);
            if(!In(Q))continue;
            Box(Q.X-2.,Q.Y-2.,4.,4.,Amber);
        }
        if(!Visible||Large){Diamond(P.X,P.Y,Large?12.:6.,Amber,2.);MissionIcon(P.X,P.Y,5,Amber,Large?8.:5.);}
        if(Large)Text(G.arcade.scattered?TEXT("分散阵地"):TEXT("毒刺阵地"),P.X+22,P.Y-30,17.,Amber,0,true);
    }else if(G.arcade.race()){
        const auto& CourseRun=G.arcade;
        auto Prev=Point(CourseRun.start);
        for(int K=0;K<CourseRun.rules.rings;++K){
            const auto& Gate=CourseRun.gates[K];
            const bool Next=K==CourseRun.cursor;
            const auto Q=Point(Gate.centre);
            const auto P=Point(Gate.centre,Next);
            const auto Tone=Next?Aqua:Gate.result==1?Red:Gate.result==3?Amber:Gate.result==2?Aqua:Muted;
            if(In(Prev)&&In(Q))Mark(Prev.X,Prev.Y,Q.X,Q.Y,Dim(Tone,.63),1.5);
            Prev=Q;
            if(!In(P))continue;
            const double Radius=Large?7.:Next?6.:3.;
            Arc(P.X,P.Y,Radius,0,2.*pi,Dim(Dark,.6),4.,18);
            Arc(P.X,P.Y,Radius,0,2.*pi,Tone,Next?3.:1.65,18);
            if(Next)Arc(P.X,P.Y,Radius+4.,0,2.*pi,Tone,1.35,18);
            if(Large)Right(Num(K+1),P.X-18.,P.Y-10.,15,Tone,true);
        }
    }
    const auto PracticeMap=G.terrain.personal();
    if(Large&&PracticeMap&&!G.drill.delivery())for(const auto& Route:PracticeMap->routes){
        const auto Count=Route.points.size();if(!Count)continue;
        const auto Start=Point(Route.points[0]);
        if(In(Start))Diamond(Start.X,Start.Y,4.,Dim(Aqua,.72),1.);
        if(Route.kph<=0.||Count<2)continue;
        for(size_t K=1;K<Count+size_t(Route.loop);++K){
            const auto U=Point(Route.points[K-1]),V=Point(Route.points[K%Count]);
            if(In(U)&&In(V))Line(U.X,U.Y,V.X,V.Y,Dim(Aqua,.42),1.7);
        }
    }
    for(const auto& Actor:G.traffic.targets){
        if(Actor.hp<=0||(Actor.kind==air::Unit::Infantry&&!(Large&&PracticeMap)))continue;
        if(Actor.kind==air::Unit::Laser&&Actor.id!=G.ping&&!(Large&&PracticeMap))continue;
        const bool Selected=G.ping==Actor.id||G.ord.lockId==Actor.id;
        const auto P=Point(Actor.pos,Selected||G.duel()||G.drill.active());
        if(!In(P))continue;
        const double Size=Large?4.3:G.drill.active()?4.05:2.8;
        const Color C=Selected?Aqua:Actor.kind==air::Unit::AA?Ink(0xff8757):Amber;
        const auto Forward=Actor.rot.forward();
        const double Angle=std::atan2(Forward.y,Forward.x)+Rotation;
        if(air::isAirUnit(Actor.kind)){
            for(double Side:{-1.,1.})Mark(P.X+std::sin(Angle)*Size*1.9,P.Y-std::cos(Angle)*Size*1.9,
                P.X-std::sin(Angle+Side*.71)*Size*2.,P.Y+std::cos(Angle+Side*.71)*Size*2.,C,2.);
        }else{
            if(Actor.kind==air::Unit::AA)Diamond(P.X,P.Y,Size*1.65,C,2.);
            else Box(P.X-Size,P.Y-Size,2*Size,2*Size,C);
            if(Actor.vel.length2()>1.)Mark(P.X,P.Y,P.X+Size*2.6*std::sin(Angle),P.Y-Size*2.6*std::cos(Angle),C,1.7);
        }
        if(Large&&(Actor.kind==air::Unit::AA||Selected||air::isAirUnit(Actor.kind))){
            const bool NearEdge=P.X>A+D*.5-137;
            Text(Unit(Actor.kind),P.X+(NearEdge?-11.:11.),P.Y-10,15,C,NearEdge?1.:0.,true);
        }
    }
    if(G.drill.active()){
        const auto& V=G.drill;
        if(V.aa()){
            // The same eight metres are stencilled on the roadside boards.
            // Draw short segments so the road clips at the moving disc edge.
            for(double Yaw:{0.,pi*.5,pi,pi*1.5}){
                const auto Along=air::Vec3{std::cos(Yaw),std::sin(Yaw),0};
                const auto Across=air::Vec3{-Along.y,Along.x,0.};
                const auto Lane=[&](double S0,double Side=0.){return Point(V.pad+Along*S0+Across*Side);};
                if(Large){
                    const auto P=Lane(12.),Q=Lane(100.);
                    if(In(P)&&In(Q))Line(P.X,P.Y,Q.X,Q.Y,Dim(Aqua,.71),3.);
                    continue;
                }
                const auto Forward=Lane(42.),Base=Lane(32.);
                const double Bearing=std::atan2(Forward.Y-Base.Y,Forward.X-Base.X);
                const auto Track=FVector2D(std::cos(Bearing),std::sin(Bearing));
                const auto Side=FVector2D(-Track.Y,Track.X);
                for(int K=1;K<=10;++K){
                    const auto From=Lane(K*9.),To=Lane(K*9.+9.);
                    if(!In(From)||!In(To))continue;
                    Line(From.X,From.Y,To.X,To.Y,Dim(Dark,.58),std::max(4.,10.*Factor));
                    Line(From.X,From.Y,To.X,To.Y,Dim(K<=4?Aqua:White,K<=4?.5:.22),1.45);
                }
                for(double Station:{28.,42.}){
                    if(Half>170.&&Station<40.)continue;
                    const auto Top=Lane(Station);
                    if(std::hypot(Top.X-A,Top.Y-B)<16.||!In(Top))continue;
                    for(double Sign:{-1.,1.}){
                        const auto End=Top-Track*5.8+Side*(Sign*5.8);
                        if(In(End))Mark(Top.X,Top.Y,End.X,End.Y,Aqua,2.2);
                    }
                }
                const auto Info=Lane(63.);
                const double D0=std::hypot(Info.X-A,Info.Y-B);
                if(G.opt.hints&&Half<=170.&&D0>30.&&D0<Edge-22.){
                    const auto At=[&](double Travel){
                        const auto Q=V.pad+Along*Travel;
                        return G.terrain.wheelSurface(Q.x,Q.y);
                    };
                    Box(Info.X-19.,Info.Y-10.,38.,20.,Dim(Dark,.8));
                    Center(Num((At(32.)-At(24.))*12.5)+TEXT("%"),Info.X,Info.Y-9.,14.,White,true);
                }
            }
        }else if(V.delivery()){
            const auto P=Point(V.pad,true);
            if(!V.released||Large)MissionIcon(P.X,P.Y,9,Aqua,Large?13.:9.);
            if(Large){const bool left=P.X>A+D*.5-98.;Text(TEXT("叫车落点"),P.X+(left?-17.:17.),P.Y+15.,16.,Aqua,left?1.:0.,true);}
        }else if(G.opt.training.moving&&Large){
            const auto axis=air::Quat::euler(8.*rad,0.,0.).forward()*362.;
            const auto U=Point(V.pad-axis),T0=Point(V.pad+axis);
            Mark(U.X,U.Y,T0.X,T0.Y,Dim(Aqua,.77),2.);
        }
    }
    if(G.pingLeft>0&&!G.ping){
        const auto P=Point(G.waypoint,true);if(In(P))Brackets(P.X,P.Y,Large?18:7,Aqua);
    }
    const auto Player=Point(Eye.bodyPos);
    const double Length=Large?17.:12.,Angle=Course+Rotation;
    const FVector2D F(std::sin(Angle),-std::cos(Angle)),RightAxis(-F.Y,F.X);
    const auto Head=Player+F*Length;
    // Use the turret ring's azimuth on a slope. Projecting the pitch axis
    // onto the ground would flip this mark by 180° as it crossed the zenith.
    const double Sight=G.drill.aa()?Angle+G.drill.gunYaw:
                       Rotation+std::atan2(Eye.rot.forward().y,Eye.rot.forward().x);
    if(G.drill.aa()){
        const auto Tip=Player+FVector2D(std::sin(Sight),-std::cos(Sight))*(Large?33.:26.);
        Mark(Player.X,Player.Y,Tip.X,Tip.Y,Aqua,2.4);
        Arc(Tip.X,Tip.Y,2.6,0.,pi*2.,Aqua,2.,12);
    }
    for(double Sign:{-1.,1.}){
        const auto End=Player-F*(Length*.7)+RightAxis*(Sign*Length*.67);
        Mark(Head.X,Head.Y,End.X,End.Y,White,2.9);Mark(End.X,End.Y,Player.X,Player.Y,White,2.2);
        if(!Large){
            const double Look=Sight+Sign*Eye.hfov(W/H)*.5*rad;
            Line(Player.X,Player.Y,Player.X+std::sin(Look)*D*.26,Player.Y-std::cos(Look)*D*.26,Dim(Aqua,.47),1.5);
        }
    }
}
void Paint::Compass(){
    const auto F=Eye.bodyRot.forward();
    const double Deg=std::fmod((std::atan2(F.y,F.x)+(G.drill.aa()?G.drill.gunYaw:0.))/rad+720.,360.);
    const double T=43.;
    const int Mid=FMath::RoundToInt(Deg/5);
    for(int K=Mid-10;K<=Mid+10;++K){
        const double D=(K*5.-Deg)*6.44;
        if(std::abs(D)>308||std::abs(D)<46.)continue;
        const int Angle=(K*5+720)%360;
        const Color C=Dim(White,air::clamp(1.7-std::abs(D)/186.,.22,1));
        const bool Major=(K%3)==0;
        Mark(X+D,T,X+D,T+(Major?15:8),C,1.4);
        if(Major){
            const FString Label=Angle==0?TEXT("N"):Angle==90?TEXT("E"):Angle==180?TEXT("S"):Angle==270?TEXT("W"):Num(Angle);
            Center(Label,X+D,T+19,16,C,true);
        }
    }
    Box(X-37,T-8,74,38,Dim(Dark,.69));
    Center(FString::Printf(TEXT("%03d"),int32(FMath::RoundToInt(Deg)%360)),X,T-6,25,White,true);
    Mark(X-6,T+35,X,T+41,Aqua);Mark(X+6,T+35,X,T+41,Aqua);
}
void Paint::Targeting(){
    if(Eye.rear||G.jet.observing())return;
    const double Width=Canvas->SizeX,Height=Canvas->SizeY;
    auto Project=[&](air::Vec3 P,double& A,double& B){
        if(!Eye.project(P,Width,Height,A,B))return false;
        A/=S;B/=S;return A>20&&A<W-20&&B>98&&B<H-70;
    };
    double TargetX=X,TargetY=Y;
    const bool Has=!Eye.rear&&Project(Eye.aimOrigin+Eye.aimDir*(G.drill.aa()?430.:300.),TargetX,TargetY);
    if(Eye.pilot&&!G.jet.observing()&&!G.drill.aa()){TargetX=X;TargetY=Y;}
    // Keep contact annotations off the fuselage and lower canopy rim.
    auto Covered=[&](double A,double B){
        if(G.drill.aa())return false;
        if(Eye.pilot)return G.opt.cockpit&&B>H*.815&&std::abs(A-X)<H*.45;
        return B>Y+38&&B<Y+201&&std::abs(A-X)<193;
    };
    if(!G.drill.aa())for(const auto& Site:G.terrain.supply){
        double A,B;
        if(!Project(Site,A,B)||Covered(A,B))continue;
        // Suppress only a supply symbol occluding the fixed pilot readouts.
        // The chart remains accurate. Never move a target, the sight or an alarm.
        if(Eye.pilot){
            const double Spread=std::min(X*.51,405.);
            const auto Dx=std::abs(A-X)-Spread;
            if(Dx>-16.&&Dx<121.&&B>Y-44.&&B<Y+24.)continue;
        }
        const auto Distance=(Site-Eye.bodyPos).length();
        const auto C=Dim(Aqua,Distance>1200?.66:.97);
        if(G.terrain.trace(Eye.pos,Site)<Distance-20)continue;
        Arc(A,B,11,0,2*pi,C,1.5,16);Mark(A-6,B,A+6,B,C,2.5);Mark(A,B-6,A,B+6,C,2.5);
        const auto Delta=G.jet.pos-Site;
        const bool Near=G.jet.cfg.data210&&G.jet.cfg.data212&&
            std::max({std::abs(Delta.x),std::abs(Delta.y),std::abs(Delta.z)})<=G.ord.rules().stationHint;
        if(Near)Center(G.station?TEXT("已进站"):TEXT("靠近中心"),A,B+17,16,Aqua,true);
        else if(Distance<650)Center(Num(Distance)+TEXT(" m"),A,B+17,16,C,true);
    }
    // The view stays clear until a deliberate mark, hit or a real weapon lock.
    // The map can show general movement without drawing boxes over the world.
    for(size_t N=0;N<G.traffic.targets.size();++N){
        const auto& Target=G.traffic.targets[N];
        if(Target.hp<=0)continue;
        const bool Lock=Target.id==G.ord.lockId&&G.ord.lock>0.;
        const bool Ping=Target.id==G.ping&&G.pingLeft>0;
        const bool Hit=Target.id==G.hit.target&&G.ord.time-G.lastHit<3.;
        if(!(Lock||Ping||Hit)||!G.visible(Target,Eye))continue;
        const auto& Prev=N<G.previous.size()?G.previous[N]:Target;
        const auto Pos=Target.id==Prev.id&&(Target.pos-Prev.pos).length()<12?air::mix(Prev.pos,Target.pos,R.Fraction):Target.pos;
        double A,B;
        if(!Project(Pos,A,B)||Covered(A,B))continue;
        const double D=(Eye.bodyPos-Pos).length();
        const auto C=Lock?(G.ord.lock>.99?Red:Amber):Ping?Aqua:White;
        // First-person AA lock progress is an instrument around the bore.
        // A lock target can be outside the small optical window.
        if(Lock&&G.drill.aa()&&(Eye.pilot||G.drill.centredSight)){
            Arc(TargetX,TargetY,23.,-pi*.5,-pi*.5+2.*pi*G.ord.lock,C,2.4);
            continue;
        }
        if(Lock)Arc(A,B,22,-pi*.5,-pi*.5+2*pi*G.ord.lock,C,2.4);
        if(Ping){Mark(A-7,B-18,A,B-11,C,2.1);Mark(A+7,B-18,A,B-11,C,2.1);}
        // In AA the range card already follows the only opponent. No health
        // banner may sit on the tracked sight or its moving lead marker.
        if((Hit||Ping)&&!G.drill.aa()){
            const double At=air::clamp(A,128.,W-128.);
            const double Top=B>200?B-86.:B+35.;
            Box(At-112,Top,224,45,Dim(Dark,.74));
            Text(Unit(Target.kind),At-102,Top+5,16,White,0,true);
            Right(Num(D)+TEXT(" m"),At+102,Top+6,15,White);
            const double Limit=Target.kind==air::Unit::Infantry||Target.kind==air::Unit::Laser?30.:100.;
            Meter(At-101,Top+32,160,5,Target.hp/Limit,Target.hp<.3*Limit?Red:Aqua);
            Right(Target.unlimited?FString(TEXT("无限")):Num(Target.hp),At+102,Top+22,16,White,true);
        }else if(Lock)Center(Num(D)+TEXT(" m"),A,B-53,17,C,true);
    }
    if(G.pingLeft>0&&!G.ping){
        double A,B;
        if(Project(G.waypoint,A,B)){Diamond(A,B,12,Aqua);Center(Num((G.waypoint-Eye.bodyPos).length())+TEXT(" m"),A,B+22,17,Aqua);}
    }
    if(!Has)return;
    const double A=TargetX,B=TargetY;
    // ASUE hud.js:301-315. Same shot model and sight as the current tick.
    // The AA optic has one bore reticle. Keep the range solution on
    // the side panel and distinguish the true lead marker from point of aim.
    if(G.opt.showArc&&G.ord.prediction&&!((Eye.pilot||G.drill.centredSight)&&G.drill.aa())) {
        const auto& Impact=*G.ord.prediction;
        double Px,Py;
        if(Project(Impact.pos,Px,Py)&&std::hypot(Px-A,Py-B)>7.) {
            Mark(A,B,Px,Py,Dim(Aqua,.59),1.);
            Arc(Px,Py,6.,0,2*pi,Aqua,1.5,24);
            if(G.second)Text(FString::Printf(TEXT("%.2f s"),Impact.seconds),Px+14,Py,12,Aqua);
        }
    }
    // One unboxed lead pip. Anchor the angular correction to the actual
    // reticle, including cockpit view, recoil and third-person parallax.
    if(G.opt.flightAssist&&G.cue&&G.cue.weapon==G.selected()&&!G.drill.aa()&&
       !Eye.rear&&!G.jet.observing()){
        const auto* Track=G.actor(G.cue.target);
        double U,V,X0,Y0;
        if(Track&&G.visible(*Track,Eye)&&
           Project(Eye.aimOrigin+Eye.aimDir*300.,X0,Y0)&&
           Project(Eye.aimOrigin+G.cue.direction*300.,U,V)){
            U+=A-X0;V+=B-Y0;
            const double Span=std::hypot(U-A,V-B);
            if(!Covered(U,V)&&Span>3.&&U>26.&&U<W-26.&&V>90.&&V<H-90.){
                const double Size=Span<17.?7.:9.;
                const auto Tint=Ink(0x77f6ce,.95);
                Arc(U,V,Size,0.,pi*2,Dim(Dark,.85),4.,32);
                Arc(U,V,Size,0.,pi*2,Tint,1.65,32);
                if(Span>17.){
                    const double dx=(U-A)/Span,dy=(V-B)/Span;
                    Mark(U-dx*Size,V-dy*Size,U-dx*(Size+7.),V-dy*(Size+7.),Tint,1.9);
                    Box(U-1.25,V-1.25,2.5,2.5,Tint);
                }
            }
        }
    }
    Sight(A,B);
    if(G.ord.time-G.lastHit<.21){
        for(double I:{-1.,1.})for(double J:{-1.,1.})
            Mark(A+I*22,B+J*22,A+I*31,B+J*31,G.ord.time-G.killTime<.21?Red:Amber,3.);
    }
}
void Paint::Sight(double A,double B){
    using Wp=air::Weapon;
    const Wp Kind=G.selected();
    // Source clips 01-39-07 (34.0, 152.37, 180.43 s) and 01-43-37
    // (35.8 s). Every glyph shares the same projected firing reference.
    const double U=std::min(H/1080.,1.12);
    const Color Tone=Kind!=Wp::None&&G.ord.mag(Kind).hot?Red:Ink(0xf6fbff,.88f);
    const auto Fine=Dim(Tone,Eye.pilot?.84:.68);
    auto Bar=[&](double x,double y,double ex,double ey,Color col,double weight=1.25){
        const double x1=A+x*U,y1=B+y*U,x2=A+ex*U,y2=B+ey*U;
        Line(x1+.4,y1+.7,x2+.4,y2+.7,Ink(0x07161c,.37f),weight+.9);
        Line(x1,y1,x2,y2,col,weight);
    };
    auto Point=[&](double x,double y,double r,Color col){
        Box(A+x*U-r-.45,B+y*U-r-.45,2*r+.9,2*r+.9,Dim(Dark,.49));
        Box(A+x*U-r,B+y*U-r,2*r,2*r,col);
    };
    auto Plus=[&](double r){Bar(-r,0,r,0,Fine);Bar(0,-r,0,r,Fine);};
    if(Kind==Wp::AA20||Kind==Wp::AA30){
        const auto Scope=Eye.pilot?Ink(0x102a2d,.95):Tone;
        Arc(A,B,13.*U,0.,2.*pi,Dim(Dark,.65),3.1,32);
        Arc(A,B,13.*U,0.,2.*pi,Dim(White,.93),1.35,32);
        Point(0,0,2.,Eye.pilot?Ink(0xf85e33):Amber);
        for(int I:{-1,1}){
            Bar(I*18.,0.,I*67.,0.,Tone,1.85);
            Bar(0.,I*18.,0.,I*32.,Tone,1.5);
            for(int J=1;J<5;++J)Bar(I*(J*10.+17.),-3.,I*(J*10.+17.),3.,Tone,1.4);
            if(Eye.pilot){
                Bar(I*16.,-2.,I*72.,-2.,Scope,1.25);
                for(int N=1;N<=4;++N){
                    const double PY=23.+N*13.;
                    Bar(0.,PY,I*(11.-N*1.5),PY+4.,Scope,1.65);
                }
            }
        }
    }else if(Kind==Wp::Cannon25||Kind==Wp::Cannon30){
        const double radius=19.25*U;
        Arc(A,B,radius,0.,2*pi,Dim(Dark,Eye.pilot?.58:.38),Eye.pilot?2.8:2.1,48);
        Arc(A,B,radius,0.,2*pi,Fine,Eye.pilot?1.37:1.12,48);
        Point(0,0,1.65,Tone);
    }else if(Kind==Wp::Cannon20||Kind==Wp::MG762){
        for(double D:{-1.,1.}){
            Bar(D*15,0,D*43,0,Fine,1.7);Bar(D*30,0,D*59,0,Tone,2.15);
            const int count=Kind==Wp::Cannon20?2:1;
            for(int N=0;N<count;++N)Bar(0,28.+N*16.,D*8,35.+N*16.,Tone,1.75);
        }
        Point(0,0,1.7,Tone);
    }else if(Kind==Wp::Vehicle||Kind==Wp::Rocket70||Kind==Wp::Infantry) {
        Plus(6.);
        // One dot per ready rocket. Empty tubes stay faintly visible.
        const auto& Mag=G.ord.mag(Kind);
        const int columns=Kind==Wp::Vehicle?1:2;
        const int rows=std::clamp((Mag.capacity+4*columns-1)/(4*columns),1,5);
        for(int Side=0;Side<2;++Side){
            const double D=Side?1.:-1.;
            Bar(D*52,-23,D*52,23,Tone,1.5);
            for(int N:{-1,1})Bar(D*52,N*23,D*46,N*23,Tone,1.5);
            Bar(D*60,0,D*83,0,Dim(White,.25),.85);
            const int slots=(Mag.capacity+1-Side)/2;
            const int height=std::max(rows,(slots+columns-1)/columns);
            for(int N=0;N<slots;++N){
                const int K=N*2+Side;
                const double X0=43.-(N%columns)*8.;
                const double Y0=(N/columns-(height-1)*.5)*(height<5?9.:7.75);
                Point(D*X0,Y0,1.56,K<Mag.rounds?Ink(0xf7df91,.94f):Dim(White,.18));
            }
        }
    }else if(Kind==Wp::Wire){
        Plus(5.);
        for(int D:{-1,1}){
            Bar(14*D,0,38*D,0,Tone,1.7);Bar(0,14*D,0,28*D,Fine);
            Bar(40*D,-5,40*D,5,Fine);
        }
    }else if(Kind==Wp::JetRadar||Kind==Wp::AARadar){
        Point(0,0,1.6,Tone);
        for(double V:{0.,pi})Arc(A,B,31*U,V-.77,V+.77,Fine,1.35,18);
        for(double D:{-1.,1.})Bar(D*25,0,D*39,0,Fine);
    }else if(Kind!=Wp::None){
        const bool has=G.ord.lockId>0;
        const double f=has?air::sat(G.ord.lock):0.;
        const double r=(f>=.999?19.:30.-f*5.);
        const auto col=has?(f>=.999?Red:Amber):Tone;
        Point(0,0,1.5,col);
        for(int k=0;k<4;++k){
            const double dx=std::cos(k*pi*.5),dy=std::sin(k*pi*.5);
            for(double d:{-1.,1.})Bar(r*dx,r*dy,(r-7.)*dx+dy*d*7.,(r-7.)*dy-dx*d*7.,col,1.75);
        }
        if(f>0.&&f<.999)Arc(A,B,35.*U,-pi*.5,2.*pi*f-pi*.5,col,1.9,48);
    }else{
        // Unarmed transport: a small reference for marking, no gun sight.
        for(int D:{-1,1})Bar(D*8,0,D*23,0,Fine);
        Point(0,0,1.25,Fine);
    }
}
void Paint::Gunner(){
    const auto& V=G.drill;
    const double A=44.,B=H-228.,D=348.;
    const double Remaining=G.ord.hp/G.ord.maxHealth;
    const auto Hue=Remaining<.3?Red:Remaining<.6?Amber:Aqua;
    const bool Saved=Shade;Shade=false;
    Fade(A,B,D,126.,Dim(BaseInk,.91),Dim(BaseInk,.67),true);
    Box(A,B,3.,126.,Hue);
    // Hull points up. The azimuth hand is the physical turret, not mouse demand.
    const double CX=A+55.,CY=B+60.;
    Arc(CX,CY,39.,0,pi*2,Dim(White,.28),1.6,56);
    for(int I:{-1,1}){
        for(int N=0;N<4;++N)Box(CX+I*17.-3.,CY-22.+12.*N,6.,9.,Dim(White,.52));
        Line(CX+I*11.,CY+22.,CX+I*11.,CY-19.,White,2.);
        Line(CX+I*11.,CY-19.,CX,CY-25.,White,2.);
    }
    Line(CX-11.,CY+22.,CX+11.,CY+22.,White,2.);
    Arc(CX,CY,7.,0.,2.*pi,Aqua,2.5,18);
    Line(CX,CY,CX+39.*std::sin(V.gunYaw),CY-39.*std::cos(V.gunYaw),Aqua,3.2);
    Text(TEXT("LAV-AA"),A+114.,B+12.,18.,White,0,true);
    Right(G.ord.unlimited?FString(TEXT("无限")):Num(G.ord.hp),A+D-17.,B+6.,24.,Hue,true);
    for(int I=0;I<10;++I)Meter(A+114.+I*21.45,B+42.,19.5,5.,Remaining*10.-I,Hue);
    Text(V.gear<0?FString(TEXT("R")):V.gear?TEXT("D")+Num(V.gear):FString(TEXT("N")),A+114.,B+57.,20.,Aqua,0,true);
    Text(Num(std::abs(V.driveSpeed)*3.6)+TEXT(" km/h"),A+162.,B+57.,19.,White,0,true);
    Right(Num(G.jet.rpm)+TEXT(" rpm"),A+D-17.,B+60.,15.,Muted);
    Text(TEXT("车身倾角"),A+114.,B+92.,16.,Muted);
    Right(FString::Printf(TEXT("%+.1f°"),V.hullPitch/rad),A+D-17.,B+89.,19.,V.hullPitch>rad*4.?Aqua:White,true);
    const double C=X+std::min(417.,W*.234),Z=Y-18.;
    if(Eye.pilot){
        // The optic uses the turret's own projection, never an aircraft panel.
        for(double U:{-1.,1.}){
            const double Q=X+U*std::min(490.,H*.44);
            for(double T:{-1.,1.}){
                const double E=Y+T*227.;
                Mark(Q,E,Q-44.*U,E,Dim(White,.69),1.5);
                Mark(Q,E,Q,E-34.*T,Dim(White,.69),1.5);
            }
        }
        // The bottom-right optic key shows zoom. Leave the centre entirely
        // free for the shot, target, confirmation and lead cues.
    }
    const bool Limit=V.gunPitch>=79.89*rad;
    const auto Tint=Limit?Amber:White;
    const double Z0=std::asin(air::clamp(Eye.aimDir.z,-1.,1.))/rad;
    const double Gap=V.maxElevation(G.jet)/rad;
    const int Mid=int(std::floor(Z0/5.));
    // A narrow tinted tape keeps the elevation readable against sunlit clouds.
    Fade(C-5.,Z-133.,75.,265.,Dim(BaseInk,.46),Dim(BaseInk,.31),true);
    Box(C-5.,Z+135.,93.,31.,Dim(BaseInk,.57));
    if(Limit)Box(C-5.,Z+166.,93.,31.,Dim(BaseInk,.57));
    for(int I=Mid-4;I<=Mid+5;++I){
        const int Value=I*5;
        if(Value>90||Value< -45)continue;
        const double At=Z+(Z0-Value)*6.6;
        if(std::abs(At-Z)>129.)continue;
        const auto Color0=Value>Gap?Dim(Red,.98):Dim(White,.94);
        Mark(C,At,C+(I%2?9.:19.),At,Color0,1.8);
        if(!(I%2)&&std::abs(At-Z)>19.){Shade=true;Text(Num(Value),C+27.,At-9.,14.,Color0,0,true);Shade=false;}
    }
    Box(C-5.,Z-18.,93.,36.,Dim(BaseInk,.86));Box(C-5.,Z-18.,2.5,36.,Limit?Amber:Aqua);
    Text(FString::Printf(TEXT("%+.1f°"),std::abs(Z0)<.05?0.:Z0),C+4.,Z-13.,20.,Tint,0,true);
    if(Eye.pilot){
        Box(C-5.,Z-165.,76.,29.,Dim(BaseInk,.64));
        Text(TEXT("炮管仰角"),C+1.,Z-162.,15.,White,0,true);
    }
    const bool Gaining=Gap>80.25;
    Shade=true;
    Text(TEXT("可达 ")+Num(Gap)+TEXT("°"),C-4.,Z+140.,16.,Gaining?Aqua:White,0,true);
    if(Limit)Text(TEXT("仰角已满"),C-4.,Z+169.,16.,Amber,0,true);
    if(!G.traffic.targets.empty()){
        const auto& Enemy=G.traffic.targets.front();
        const auto Kind=G.selected();
        const auto& Row=G.ord.spec(Kind);
        const bool Cannon=Kind==air::Weapon::AA20||Kind==air::Weapon::AA30;
        const auto& Lead=V.lead;
        const bool Visual=Lead.optical&&V.leadMode==1;
        const bool Computed=Lead.visible&&Cannon&&V.leadMode&&(Visual||Enemy.hp>0.);
        const bool IsPro=V.leadMode==2;
        const auto Signal=!Computed?Muted:!Lead.reachable?Amber:Lead.aligned?Lime:IsPro?Aqua:White;
        const double L0=44.,B0=G.opt.mapSpan?357.:48.,Width=307.;
        if(Cannon&&(V.leadMode||G.opt.hints)){
            const double Height=V.leadMode?145.:77.;
            Fade(L0,B0,Width,Height,Dim(BaseInk,.89),Dim(BaseInk,.66),true);
            Box(L0,B0,3.,Height,IsPro?Aqua:Muted);
            Text(TEXT("天空属于哈夫克（辅助瞄准）"),L0+14.,B0+9.,15.,Pearl,0,true);
            Right(Key(Act::Mode),L0+Width-14.,B0+9.,14.,Muted,true);
            Line(L0+14.,B0+35.,L0+Width-14.,B0+35.,Dim(White,.18),1.);
            Text(air_ui::Z(air::Training::leadName(V.autopilot?3:V.leadMode)),L0+14.,B0+44.,19.,IsPro?Aqua:White,0,true);
            const FString State=!V.leadMode?FString(TEXT("手动估距")):!Computed?
                (Visual?(Lead.rangeEstimate>Row.range?FString(TEXT("超出行程")):FString(TEXT("搜索轮廓"))):
                V.gap>Row.range?FString(TEXT("超出行程")):FString(TEXT("等待解算"))):
                !Lead.reachable?FString(TEXT("射界外")):Lead.aligned?
                (IsPro?FString(TEXT("弹道已校准")):FString(TEXT("已对准"))):
                Visual?FString(TEXT("视觉估距")):FString(TEXT("跟随提前点"));
            Right(State,L0+Width-14.,B0+46.,16.,Signal,true);
            if(V.leadMode){
                const double S0=L0+15.,S1=L0+Width-15.,Zero=B0+104.;
                // A side profile of the ACTUAL arc above the line joining
                // muzzle and impact. Only its vertical axis is magnified.
                Line(S0,Zero,S1,Zero,Dim(Pearl,.39),1.3);
                if(Computed){
                    const auto Dist=Lead.time*Row.speed;
                    double LastX=S0,LastY=Zero;
                    for(int N=1;N<=28;++N){
                        const double A0=N/28.,T0=air::mix(S0,S1,A0);
                        const double Height0=A0*Lead.drop-air::Ordnance::dropAt(Row,Dist*A0);
                        const double E0=Zero-std::min(Height0*28.,Height0*97./std::max(.01,Lead.drop));
                        Line(LastX,LastY,T0,E0,Signal,1.65);
                        if(N==7||N==14||N==21)Line(T0,E0,T0,Zero,Dim(Signal,.32),1.);
                        LastX=T0;LastY=E0;
                    }
                    Arc(S1,Zero,3.4,0.,2.*pi,Signal,2.,14);
                    Text(FString::Printf(TEXT("飞行  %.2f s"),Lead.time),S0,B0+115.,16.,Pearl,0,true);
                    Right(FString::Printf(TEXT("抬高  %.2f m"),Lead.drop),S1,B0+115.,16.,Pearl,true);
                }else{
                    Text(Num(Row.speed)+TEXT(" m/s"),S0,B0+115.,16.,Muted);
                    Right(Num(Row.range)+TEXT(" m"),S1,B0+115.,16.,Muted);
                }
            }
        }
        if(Computed&&(Visual||G.visible(Enemy,Eye))){
            // Keep the marker on the same 430 m collimation plane as the
            // sight itself, including third-person parallax. No target box.
            double U=0.,T0=0.,Ex=0.,Ey=0.;
            const bool Show=Eye.project(Eye.aimOrigin+Lead.bore*430.,W,H,U,T0)&&
                          Eye.project(Visual?Lead.observed:Enemy.pos,W,H,Ex,Ey)&&U>72.&&U<W-72.&&T0>110.&&T0<H-107.;
            if(Show){
                const double Radius=IsPro?12.:9.;
                // An outlying computed solution is not a second crosshair.
                // Show only a bearing notch until the true solution enters
                // the small optical window. Never fake a centred prediction.
                const double Span=std::hypot(U-X,T0-Y);
                const double Travel=H*air::Drills::leadWindow;
                if((Eye.pilot||G.drill.centredSight)&&Span>Travel){
                    const double Phi=std::atan2(T0-Y,U-X);
                    Arc(X,Y,Travel,Phi-.15,Phi+.15,Dim(Dark,.86),5.,12);
                    Arc(X,Y,Travel,Phi-.15,Phi+.15,Signal,2.1,12);
                    Shade=Saved;return;
                }
                const double Len=std::hypot(U-Ex,T0-Ey);
                if(Len>Radius+13.&&((!Eye.pilot&&!G.drill.centredSight)||std::hypot(Ex-X,Ey-Y)<=Travel*1.7)){
                    const double AX=(Ex-U)/Len,AY=(Ey-T0)/Len;
                    for(double I=Radius+4.;I<Len-10.&&I<340.;I+=10.){
                        Line(U+AX*I,T0+AY*I,U+AX*(I+6.),T0+AY*(I+6.),Dim(Dark,.57),3.);
                        Line(U+AX*I,T0+AY*I,U+AX*(I+6.),T0+AY*(I+6.),Dim(Signal,.93),1.45);
                    }
                }
                for(int I=0;I<4;++I){
                    const double Begin=I*.5*pi+(IsPro?.21:0.);
                    const double End=(I+1)*.5*pi-(IsPro?.21:0.);
                    Arc(U,T0,Radius,Begin,End,Dim(Dark,.81),4.,10);
                    Arc(U,T0,Radius,Begin,End,Signal,2.,10);
                }
                if(!Lead.aligned&&(!Eye.pilot||Span>17.)){
                    Box(U-2.,T0-2.,4.,4.,Dim(Dark,.88));
                    Box(U-1.,T0-1.,2.,2.,Signal);
                }
            }
        }
    }
    Shade=Saved;
}

void Paint::Exercise(){
    const auto& V=G.drill;
    const auto& Config=G.opt.training;
    const bool Drop=V.delivery(),AA=V.aa();
    const auto Accent=AA?Amber:Aqua;
    const auto* T=G.traffic.targets.empty()?nullptr:&G.traffic.targets.front();
    const bool Live=T&&T->hp>0.;
    const bool Optical=AA&&V.leadMode==1&&V.lead.optical;
    const bool Found=Optical&&V.lead.rangeEstimate>0.;
    const auto Focus=Optical?V.lead.observed:Live?T->pos:V.focus;
    const double Distance=(Focus-Eye.bodyPos).length();
    const double E=W-44.,L=E-385.,B=38.;
    const bool Saved=Shade;Shade=false;
    Fade(L,B,385.,153.,Dim(BaseInk,.89),Dim(BaseInk,.72),true);
    Box(L,B,3.,47.,Accent);
    MissionIcon(L+29.,B+24.,V.mode,Accent,17.);
    Text(Z(air::courseName(V.mode)),L+55.,B+10.,21.,White,0,true);
    const auto Time=Drop?(!V.called?TEXT("待叫车"):!V.released?Seconds(V.wait):V.landed?FString(TEXT("已着陆")):Seconds(V.remaining())):
        Clock(V.strike()&&G.opt.duration?std::max(0.,std::ceil(G.opt.duration-G.ord.time)):G.ord.time);
    Right(Time,E-17.,B+8.,23.,Drop&&V.released&&V.remaining()<3.&&!V.landed?Amber:White,true);
    Box(L+16.,B+47.,353.,1.,Dim(White,.18));
    Text(Unit(V.target),L+17.,B+60.,18.,Pearl,0,true);
    Right(V.strike()&&!Live?(V.resetIn>0.?TEXT("重生倒计时  ")+RespawnTime(V.resetIn):RespawnLabel(Config.ground.delay)):
          V.resetIn>0.?TEXT("刷新  ")+Seconds(V.resetIn):
          Optical?(Found?TEXT("约 ")+Num(std::round(V.lead.rangeEstimate/10.)*10.)+TEXT(" m"):FString(TEXT("—  m"))):
          Num(Distance)+TEXT(" m"),E-17.,B+58.,19.,White,true);
    FString Help;
    Color Tone=Accent;
    if(Drop){
        const double Width=353.;
        Box(L+16.,B+95.,Width,5.,Dim(White,.16));
        const double Rest=V.remaining()/air::Drills::flight;
        Box(L+16.,B+95.,Width*Rest,5.,V.cargoTime>=10.?Amber:Aqua);
        Box(L+16.+Width*air::Drills::burn/air::Drills::flight,B+91.,2.,13.,White);
        const FString State=!V.called?FString(TEXT("等待指令")):!V.released?FString(TEXT("准备投放")):V.dropArmed()?FString(TEXT("德穆兰 Pro")):V.landed?FString(TEXT("落地继续")):
            V.cargoTime>=10.?FString(TEXT("反推减速")):TEXT("伞降   ")+Num(air::Drills::fall(V.cargoTime))+TEXT(" m");
        Text(Z(Config.siteName(Config.location)),L+17.,B+116.,17.,Muted);
        Right(State,E-17.,B+113.,19.,V.cargoTime>=10.&&!V.landed?Amber:Aqua,true);
        if(!V.called)Help=Key(Act::Mark)+TEXT("    呼叫空投");
        else if(!V.released&&Config.location==0)Help=TEXT("准备压头    从洞口正上方射击");
        else if(!V.released&&Config.location==2)Help=TEXT("抬头观察    可从崖下截击");
        else if(V.dropArmed()){Help=V.dropClear?TEXT("30 mm 反击中    尽快脱离炮线"):TEXT("火控已启动    利用地形避开炮线");Tone=Amber;}
        else if(V.dropCrew()){Help=TEXT("反击倒计时    ")+Seconds(air::Drills::activation-V.landingAge);Tone=Amber;}
        else if(V.landed)Help=TEXT("AA 无主动防御，继续攻击");
        else if(V.cargoTime>=10.){Help=V.target==air::Unit::AA?V.oldSight?TEXT("AA 落地后仍可攻击"):TEXT("落地 0.5 秒后，AA 将反击"):TEXT("反推已点火，落地前击毁");Tone=Amber;}
        else if(Config.location==0)Help=TEXT("洞口正上方    水平偏差 ")+Num(std::hypot(Eye.bodyPos.x-V.pad.x,Eye.bodyPos.y-V.pad.y))+TEXT(" m");
        else if(Config.location==2)Help=FString::Printf(TEXT("相对落点   %+.0f m"),Eye.bodyPos.z-V.pad.z);
        else Help=V.target==air::Unit::AA?V.oldSight?TEXT("AA 落地后仍可攻击"):TEXT("落地 0.5 秒后，AA 将反击"):TEXT("落地前击毁空投载具");
    }else if(AA){
        const bool Exposed=Live&&((G.ord.time-G.lastHit<=3.&&G.hit.target==T->id)||(G.ping==T->id&&G.pingLeft>0.));
        if(Exposed){
            const auto HP=T->unlimited?FString(TEXT("无限")):Num(T->hp)+TEXT(" / ")+Num(V.heavyMax);
            Center(HP,L+193.,B+60.,17.,T->hp<.6*V.heavyMax?Amber:Aqua,true);
            Meter(L+17.,B+95.,351.,4.,T->hp/V.heavyMax,T->hp<.6*V.heavyMax?Amber:Aqua);
        }
        else Box(L+17.,B+96.,351.,1.,Dim(White,.18));
        const bool Special=V.manoeuvre==air::AttackRoute::Move::Counter||V.manoeuvre==air::AttackRoute::Move::Dodge||V.manoeuvre==air::AttackRoute::Move::Shadow;
        const auto Label=Special?V.manoeuvreName():V.standoff?"挂远打击":V.evasive&&V.phase==air::Drills::Phase::Approach?V.manoeuvreName():air::Drills::stage(V.phase);
        const auto Readout=Optical?(Found?TEXT("已捕捉轮廓"):TEXT("搜索武直")):Z(*Label?Label:air::Drills::stage(V.phase));
        Text(Readout,L+17.,B+114.,18.,Accent,0,true);
        Fade(L,B+153.,385.,42.,Dim(BaseInk,.9),Dim(BaseInk,.75),true);
        Box(L+17.,B+153.,351.,1.,Dim(White,.14));
        Text(FString::Printf(TEXT("我方承伤  %.1f"),V.received),L+17.,B+163.,16.5,White,0,true);
        Right(FString::Printf(TEXT("武直承伤  %.1f"),V.dealt),E-17.,B+163.,16.5,Aqua,true);
        Right(Optical?FString(TEXT("光学观测")):TEXT("相对阵地   ")+Num(V.level)+TEXT(" m"),E-17.,B+114.,17.,Muted);
        const auto& Row=G.ord.spec(G.selected());
        const auto Ray=Focus-Eye.aimOrigin;
        const double Angle=std::atan2(Ray.z,std::hypot(Ray.x,Ray.y));
        if(V.autopilot)Help=Z(V.crewState())+(V.holdFire?TEXT("  /  控热    "):TEXT("  /  Pro    "))+Key(air::Act::Mode)+TEXT("  手动");
        else if(Config.takeover)Help=TEXT("手动控制    ")+Key(air::Act::Mode)+TEXT("  恢复接管");
        else if(Optical&&!Found){
            if(!Eye.pilot)Help=Key(air::Act::Seat)+TEXT("  切入炮手席，观察武直轮廓");
            else if(Eye.zoom<.5)Help=Key(air::Act::Zoom)+TEXT("  按住开镜，观察武直轮廓");
            else Help=TEXT("将武直移入视野中央");
        }
        else if(Angle>V.maxElevation(G.jet)+.004)Help=TEXT("提示：车头朝上坡，借坡抬高射界");
        else if(Distance>Row.range)Help=TEXT("超出行程   ")+Num(Row.range)+TEXT(" m 内开火");
        else if(Row.lock>0&&Distance>Row.lock)Help=TEXT("等待进入 ")+Num(Row.lock)+TEXT(" m 锁定区");
        else if(Row.terminal)Help=TEXT("直射发射    末段自动捕获");
        else if(G.selected()==air::Weapon::AA20||G.selected()==air::Weapon::AA30){
            Help=V.leadMode==2?TEXT("对准分段圆环，补偿出膛散布"):
                 V.leadMode?TEXT("跟随提前点，留意武直变向"):TEXT("手动瞄准    注意弹速与下坠");
        }
        else Help=TEXT("保持准星，完成锁定");
    }else{
        const double V0=Live?T->vel.length()*3.6:0.;
        Text(!Live?FString(TEXT("已击毁")):Config.moving?TEXT("移动   ")+Num(V0)+TEXT(" km/h"):FString(TEXT("静止靶")),L+17.,B+95.,17.,Accent,0.,true);
        Right(TEXT("命中  ")+Num(G.ord.hits)+TEXT("      击毁  ")+Num(V.targets),E-17.,B+95.,17.,White,true);
        const auto& Row=G.ord.spec(G.selected());
        if(!Live&&V.resetIn>0.)Meter(L+17.,B+133.,351.,3.,V.resetIn/std::max(1,Config.ground.delay),Accent);
        else Meter(L+17.,B+133.,351.,3.,Live?air::sat(Distance/std::max(1.,Row.range)):0.,Distance>Row.range?Amber:Accent);
        if(V.retired)Help=TEXT("按 ")+Key(Act::Restart)+TEXT(" 重新练习");
        else if(!Live)Help=G.opt.legacy213?TEXT("等待下一辆靶车"):TEXT("下一辆靶车将在跑道另一处入场");
        else if(V.stationChange>0.&&G.ord.time-V.lastContact<3.)Help=TEXT("新靶车距击毁点  ")+Num(V.stationChange)+TEXT(" m");
        else if(!Row.damage[int(V.target)]){Help=TEXT("当前武器无法伤害该靶车");Tone=Amber;}
        else if(V.target==air::Unit::AA&&Config.returnFire)Help=TEXT("AA 还击   ·   准度 ")+Num(Config.accuracy)+TEXT("%");
        else Help=TEXT("最大行程    ")+Num(Row.range)+TEXT(" m");
    }
    if((G.opt.hints||(Drop&&!V.called))&&!Help.IsEmpty()){
        const double HB=B+(AA?201.:159.);
        Fade(L+21.,HB,364.,36.,Dim(BaseInk,.05),Dim(BaseInk,.82),true);
        Box(E-3.,HB,3.,36.,Tone);
        Right(Help,E-15.,HB+7.,17.,Tone,true);
    }
    Shade=Saved;
    // An inactive optic has no world position. Never project a default
    // vector as a screen-edge hint or expose a route outside the image.
    if(!G.opt.hints||Eye.rear||(!Live&&V.strike())||(Optical&&!Found))return;
    // A single bearing cue, never a body rectangle or through-wall marker.
    // Use the shared occlusion path before showing any world-space hint.
    double U=0.,T0=0.;
    const auto Ray=Eye.rot.conj().rotate(Focus-Eye.pos);
    const bool InFront=Eye.project(Focus,W,H,U,T0);
    if(!InFront||U<145.||U>W-145.||T0<131.||T0>H-165.){
        const auto Az=std::atan2(Ray.y,Ray.x);
        const auto Elev=std::atan2(Ray.z,std::hypot(Ray.y,Ray.x));
        const double Ty=Elev>0.?152.:H-281.;
        const double Px=X+air::clamp(Az*217.,-456.,456.);
        const double Sgn=Elev>0.?-1.:1.;
        const auto C=Drop?Aqua:Amber;
        if(std::abs(Az)>1.1){
            const auto sign=Az>0.?1:-1;
            Chevron(X+sign*(X-111.),Y,sign,14.,C,3.);
        }else{
            for(int Side:{-1,1})Mark(Px+Side*10,Ty-Sgn*7.,Px,Ty,C,2.5);
            Center(AA?TEXT("武直"):Drop?TEXT("空投"):TEXT("靶车"),Px,Ty-Sgn*26.-9.,16.,C,true);
        }
        return;
    }
    if(Live&&(G.ord.lockId==T->id||G.ping==T->id||(G.ord.time-G.lastHit<3.&&G.hit.target==T->id)))return;
    const auto D=Focus-Eye.pos;
    if(G.terrain.trace(Eye.pos,Focus)<D.length()-.25)return;
    const auto C=Drop?Aqua:Amber;
    if(AA&&Eye.pilot)return;
    if(!Drop||!V.released){
        const double Height=AA?19.:26.;
        for(double Sign:{-1.,1.})Mark(U+Sign*10.,T0-Height-8.,U,T0-Height,C,2.85);
        if(V.strike()&&G.ord.time-V.lastContact<3.&&T0>170.){
            const bool Old=Shade;Shade=false;
            const double Mid=T0-Height-32.;
            Box(U-49.,Mid-3.,98.,27.,Dim(BaseInk,.72));
            Center(Num(Distance)+TEXT(" m"),U,Mid,17.,White,true);
            Shade=Old;
        }
    }else{
        const double Dy=air::clamp(20.+H*16./std::max(1.,Distance),38.,139.);
        if(T0>Dy+115.)MissionIcon(U,T0-Dy,9,Dim(C,.88),12.);
    }
}


void Paint::Readouts(){
    using Wp=air::Weapon;
    const bool Jet=G.craft()==air::Unit::Jet;
    const bool Tilt=G.craft()==air::Unit::Transport;
    // No attitude ladder or central MFD. Keep the combat sight and
    // directional threat arcs clear, including on narrow displays.
    if(G.drill.aa())Gunner();
    else{
        const double Offset=std::min(X*.55,530.);
        const double Top=Y-12.;
        const bool Dock=!Eye.pilot&&!R.Playing&&!G.inLesson();
        if(Eye.pilot){
            const double Spread=std::min(X*.51,405.);
            Right(Num(G.jet.vel.length()*3.6)+TEXT("  KM/H"),X-Spread,Y-11,18,White,true);
            Text(Num(G.agl)+TEXT("  M"),X+Spread,Y-11,18,G.agl<30.?Amber:White,0,true);
            // Body pitch is independent of head movement and bank. Preserve
            // the open centre, including when a trainee switches seats.
            const double Pitch=std::asin(air::clamp(Eye.bodyRot.forward().z,-1.,1.))/rad;
            const double At=X+Spread;
            Fade(At-7.,Y+15.,132.,31.,Dim(BaseInk,.60),Dim(BaseInk,.28),true);
            Box(At-7.,Y+15.,2.,31.,Aqua);
            Text(TEXT("俯仰"),At+1.,Y+20.,15.,Pearl,0,true);
            Text(FString::Printf(TEXT("%+.1f°"),std::abs(Pitch)<.05?0.:Pitch),At+42.,Y+17.,19.,White,0,true);
        }else if(!Dock){
            const double Baseline=H-91.;
            Right(Num(G.jet.vel.length()*3.6)+TEXT("  KM/H"),X-191,Baseline-10,17,White,true);
            Text(Num(G.agl)+TEXT("  M"),X+191,Baseline-10,17,G.agl<30.?Amber:White,0,true);
        }
        const double M=H-125.;
        FString Caption=Jet||Tilt?Z(air::modeName(G.jet.mode)):G.grounded?TEXT("已着地"):TEXT("旋翼飞行");
        const bool Switching=G.jet.mode==air::JetMode::Entering||G.jet.mode==air::JetMode::Leaving;
        const bool Cooling=Jet&&G.jet.cool>0.;
        if(Jet||Tilt){
            if(Switching)Caption+=TEXT("   ")+Num((G.jet.mode==air::JetMode::Entering?G.jet.blend:1.-G.jet.blend)*100.)+TEXT("%");
            else Caption+=Cooling?TEXT("   ")+Seconds(G.jet.cool):TEXT("    [ ")+Key(Act::Mode)+TEXT(" ]");
        }
        if(G.modeRejected>0&&Jet)Center(Switching?TEXT("切换中"):Cooling?TEXT("切换冷却中"):TEXT("可再次切换"),
            X,H-172,15,Cooling||Switching?Amber:Aqua,true);
        const double Hull=G.ord.hp/G.ord.maxHealth;
        const auto Health=G.ord.unlimited?FString(TEXT("无限")):Num(G.ord.hp);
        const auto Integrity=Hull<.35?Red:Hull<.6?Amber:White;
        if(Dock){
            const double L=44.,T=H-212.,D=354.;
            Fade(L,T,D,108,Dim(BaseInk,.83),Dim(BaseInk,.54),true);
            Box(L,T,3,108,Hull<.6?Integrity:Aqua);
            PlaneIcon(L+42,T+31,25,G.opt.aircraft,Integrity);
            Text(Caption,L+84,T+12,17,Cooling?Amber:White,0,true);
            Right(Health,L+D-17,T+4,27,Integrity,true);
            for(int I=0;I<10;++I)Meter(L+84+25.6*I,T+41,23.,6,Hull*10.-I,Integrity);
            if(Jet)Meter(L+84,T+52,253,3.,Switching?G.jet.blend:G.jet.heat,G.jet.hot?Red:Switching?Aqua:Amber);
            Box(L+17,T+63,D-34.,1.,Dim(White,.18));
            Text(TEXT("航速"),L+18,T+76,15,Muted);
            Text(Num(G.jet.vel.length()*3.6)+TEXT(" km/h"),L+66,T+72,20,White,0,true);
            Text(TEXT("离地"),L+195,T+76,15,Muted);
            Right(Num(G.agl)+TEXT(" m"),L+D-18,T+72,20,G.agl<30.?Amber:White,true);
        }else if(!Eye.pilot){
            // External-view flight and airframe status.
            Box(X-168,M,336,66,Dim(Dark,.4));
            PlaneIcon(X-134,M+33,24,G.opt.aircraft,Integrity);
            Text(Caption,X-96,M+8,17,Cooling?Amber:White,0,true);
            Right(Health,X+150,M+3,26,Integrity,true);
            for(int I=0;I<10;++I)Meter(X-96+24.6*I,M+42,22.5,6,Hull*10.-I,Integrity);
            if(Jet)Meter(X-96,M+54,244,2.5,Switching?G.jet.blend:G.jet.heat,G.jet.hot?Red:Switching?Aqua:Amber);
        }else{
            const double Bottom=H-73.;
            const double At=Jet||Tilt?X+78.:X;
            if(Jet||Tilt)Right(Caption,X-26,Bottom,17,Cooling?Amber:White,true);
            PlaneIcon(At-80,Bottom+11,15,G.opt.aircraft,Integrity);
            Meter(At-58,Bottom+9,96,4,Hull,Integrity);
            Text(Health,At+48,Bottom-1,18,Integrity,0,true);
            if(Jet)Meter(X-149,Bottom+25,123,2.5,Switching?G.jet.blend:G.jet.heat,G.jet.hot?Red:Amber);
        }
        if(G.jet.boost||G.jet.hot)
            Center(G.jet.hot?FString(TEXT("加力过热")):TEXT("加力   ")+Num(100*G.jet.heat)+TEXT("%"),
                X-Offset,Top+185,17,G.jet.hot?Red:Aqua,true);
    }
    // Ordnance summary anchored to the bottom right, independent of the
    // screen centre and with no arbitrary model scale or FOV multiplier.
    const double A=W-394,T=H-212;
    const auto Wep=G.selected();
    const auto& Mag=G.ord.mag(Wep);
    const auto& Spec=G.ord.spec(Wep);
    const bool Armed=Wep!=Wp::None;
    const bool Thermal=Spec.heat>0;
    const Color Load=Mag.hot?Red:Thermal&&Mag.heat>.73?Amber:Aqua;
    Fade(A,T,350,92,Dim(BaseInk,.64),Dim(BaseInk,.81),true);
    Box(A,T,3,92,Armed?Load:Muted);
    if(Armed){
        WeaponIcon(A+61,T+28,43,Wep,White);
        Text(Weapon(Wep),A+115,T+14,19,White,0,true);
        Right(Thermal?FString(TEXT("∞")):Num(Mag.rounds)+TEXT(" / ")+Num(Mag.capacity),
            A+332,T+5,Thermal?32:26,Mag.hot||(!Thermal&&!Mag.rounds)?Red:White,true);
        if(!Thermal&&Mag.capacity>0){
            const double Cell=314./Mag.capacity;
            for(int I=0;I<Mag.capacity;++I)Box(A+18+I*Cell,T+48,Cell-2.,4,I<Mag.rounds?White:Dim(White,.24));
        }else Meter(A+18,T+48,314,4,Mag.heat,Load);
        const auto Status=Mag.hot?FString(TEXT("过热")):
            Thermal?TEXT("热量  ")+Num(Mag.heat*100.)+TEXT("%"):
            Mag.reload>.01?TEXT("装填  ")+Seconds(Mag.reload):
            G.ord.lockId>0?G.ord.lock>=.999?FString(TEXT("已锁定")):TEXT("锁定  ")+Num(G.ord.lock*100.)+TEXT("%"):
            G.ord.detectedId>0?TEXT("探测  ")+Num(G.ord.detectedDistance)+TEXT(" m"):
            FString(TEXT("就绪"));
        Text(Status,A+18,T+62,16,Mag.hot?Red:White,0,true);
        Right(TEXT("[ ")+Key(Act::Toggle)+TEXT(" ]   ")+Weapon(air::loadout(G.opt,!G.second)),A+332,T+62,16,Muted);
    }else{
        PlaneIcon(A+46,T+46,26,G.opt.aircraft,White);
        Text(Unit(G.craft()),A+102,T+16,20,White,0,true);
        Text(TEXT("无机载武器"),A+102,T+50,16,Muted);
    }
    auto Skill=[&](double L,Act Action,double Cool,double Active){
        const bool Repair=Action==Act::Repair;
        const auto Tone=Active>0?Aqua:Cool>0?Amber:White;
        const double U=T+99;
        Box(L,U,171,67,Dim(BaseInk,.72));
        if(Active>0.||Cool>0.){
            const double Span=Repair?G.ord.repairSpan:G.ord.flareSpan;
            const double Period=Repair?G.ord.repairPeriod:G.ord.flarePeriod;
            const double Phase=Active>0.?Active/std::max(Span,.001):1.-Cool/std::max(Period,.001);
            Meter(L,U+64.,171.,3.,Phase,Tone);
        }
        if(Repair){
            Box(L+15,U+30,25,6,Tone);Box(L+24.5,U+20,6,26,Tone);
        }else{
            for(int K=-1;K<=1;++K){
                const double PX=L+27+K*12,PY=U+22+std::abs(K)*7;
                Line(L+27+K*3,U+45,PX,PY+5,Tone,2.3);
                Box(PX-2.5,PY-2.5,5,5,Tone);
            }
        }
        const bool Interrupted=Repair&&G.ord.time-G.ord.interruptedAt<1.6;
        const bool Passive=Repair&&G.ord.regenerating;
        Text(Interrupted?TEXT("维修中断"):Passive?TEXT("自然恢复"):Repair?TEXT("维修"):TEXT("热诱"),
            L+56,U+9,16,Interrupted?Amber:Passive?Aqua:Muted);
        Right(Key(Action),L+154,U+9,15,White,true);
        Text(Active>0?TEXT("生效  ")+Seconds(Active):Cool>0?Seconds(Cool):FString(TEXT("就绪")),L+56,U+32,18,Tone,0,true);
    };
    if(G.drill.aa()){
        Box(A,T+99.,171.,67.,Dim(BaseInk,.72));
        Text(Eye.pilot?TEXT("按住开镜"):TEXT("切入炮手席"),A+18.,T+108.,16.,Muted);
        Right(Key(Eye.pilot?Act::Zoom:Act::Seat),A+155.,T+108.,15.,White,true);
        Text(Eye.pilot?(Eye.zoom>.995?TEXT("放大  2.8×"):TEXT("炮手视角")):TEXT("外部视角"),A+17.,T+132.,18.,Aqua,0,true);
    }else if(G.opt.defense||G.arcade.active()||G.drill.active())Skill(A,Act::Flare,G.ord.flareCool,G.ord.flareLeft);
    Skill(A+179,Act::Repair,G.ord.repairCool,G.ord.repairLeft);
    if(G.ord.time-G.lastHit<1.47){
        const auto& Event=G.hit;
        const bool Killed=Event.remaining<=0;
        if(G.drill.aa()){
            const auto Row=Y+250.;
            const auto Info=(Killed?TEXT("击落    "):TEXT("命中    "))+Unit(Event.victim)+
                FString::Printf(TEXT("      %.1f m      −%.2f"),Event.distance,Event.amount);
            Box(X-172.,Row-8.,344.,40.,Dim(BaseInk,.74));
            Center(Info,X,Row,18.,Killed?Amber:White,true);
        }else{
            const auto Info=(Killed?TEXT("击毁    "):TEXT("命中    "))+Unit(Event.victim)+TEXT("    ")+Num(Event.distance)+
                TEXT(" m    −")+Num(Event.amount)+TEXT("    剩余 ")+Num(Event.remaining);
            Center(Info,X,Eye.pilot?H*.698:H-205,19,Killed?Amber:White,true);
        }
    }
    double Row=T-41;
    if(G.ord.time-G.lastDamage<1.48){
        const auto& Event=G.damage;
        Right(Unit(Event.owner)+TEXT("    ")+Weapon(Event.weapon)+TEXT("    −")+Num(Event.amount),W-46,Row,19,Red,true);
        Row-=37;
    }
    if(!Eye.rear&&!G.jet.observing()){
        for(auto I=G.ord.courses.rbegin();I!=G.ord.courses.rend();++I){
            if(I->until<=G.ord.time||I->limit<=0)continue;
            const bool IsOver=!I->reason.empty(),Guiding=Wep==Wp::Wire;
            const auto State=IsOver?FlightString(I->reason):Guiding?FString(TEXT("引导中")):
                I->settling?FString(TEXT("转向中")):FString(TEXT("脱控"));
            const auto Hue=IsOver?Muted:Guiding?Aqua:Amber;
            if(G.opt.telemetry){
                Box(A,Row,350,32,Dim(Dark,.75));
                Text(FString::Printf(TEXT("%.2f s      %.1f m/s      %.1f°/s"),I->elapsed,I->speed,I->turnRate),
                     A+12,Row+3,15,White);
                Row-=29;
            }
            Box(A,Row,350,32,Dim(Dark,.75));
            Text(TEXT("线控 ")+Num(I->id),A+12,Row+5,16,White);
            Center(Num(std::floor(I->metres+1.e-8))+TEXT(" / ")+Num(I->limit)+TEXT(" m"),A+165,Row+5,16,White);
            Right(State,A+338,Row+5,16,Hue);
            Meter(A,Row+29,350,2,I->metres/I->limit,Hue);
            Row-=37;
        }
    }
    if(G.station>0)
        Center(G.ord.supplyCool>0?TEXT("补给点    冷却 ")+Seconds(G.ord.supplyCool):FString(TEXT("已进入补给区")),
               X,Eye.pilot?Y-77.:H-162,18,Aqua,true);
}
void Paint::Threat(){
    using Stage=air::AlertStage;
    const auto& Cues=G.ord.alerts;
    if(Cues.empty()||G.ord.flareLeft>0)return;
    const auto Layout=G.warning.layout(Cues,air::AlertListener::from(G.jet),G.jet.pos,W*S,H*S,
                                      G.ord.enhanced(),G.selected()!=air::Weapon::None,G.opt.showTypes,G.ord.time);
    if(Layout.slots.empty())return;
    // 720p clips: the active arcs, not a permanent ring, describe the
    // circle. AH-1035D at 141.67 s has two distinct symbols on one arc.
    const double U=std::min(H/1080.,1.16);
    auto Glyph=[&](double A,double B,double D,Stage Phase,Color Tone,double Weight){
        if(Phase==Stage::Laser){
            Arc(A,B,D*.66,0,2*pi,Tone,Weight,20);
            for(int Sign:{-1,1}){
                Line(A+D*.45*Sign,B,A+D*1.15*Sign,B,Tone,Weight);
                Line(A,B+D*.45*Sign,A,B+D*1.15*Sign,Tone,Weight);
            }
        }else if(Phase==Stage::Incoming){
            Diamond(A,B,D*.8,Tone,Weight);
            for(double dx:{-1.,1.})for(double dy:{-1.,1.})
                Line(A+D*dx*.24,B+D*dy*.24,A+D*dx*.83,B+D*dy*.83,Tone,Weight);
        }else{
            Diamond(A,B,D,Tone,Weight);
            if(Phase==Stage::Locked)Diamond(A,B,D*.49,Tone,Weight);
        }
    };
    const auto Bundles=air::WarningView::bundles(Layout,Cues);
    const auto& Front=Bundles.front();
    const auto& First=Cues[Front.index];
    const auto Phase=First.stage;
    double Plate=Layout.slots.front().radius/S+23.;
    for(auto It=Bundles.rbegin();It!=Bundles.rend();++It){
        const auto& Slot=*It;
        const auto& Cue=Cues[Slot.index];
        const auto Tone=Ink(Slot.color,.97f);
        const double Radius=Slot.radius/S;
        const double Weight=Cue.stage==Stage::Pending?2.4:Cue.stage==Stage::Incoming?3.5:2.8;
        // Each arc keeps the actual bearing. Separate close glyphs without
        // moving the bearing even when a second round is still counting down.
        const double Extent=Slot.half;
        Arc(X,Y,Radius,Slot.bearing-Extent,Slot.bearing+Extent,Dim(Dark,.4),Weight+1.7,36);
        Arc(X,Y,Radius,Slot.bearing-Extent,Slot.bearing+Extent,Tone,Weight,36);
        if(std::sin(Slot.bearing)>.65)Plate=std::max(Plate,Radius+23.*U);
    }
    // Draw the symbols over their arcs, then count only the highest-priority
    // state. An outer countdown can no longer mask an inbound track.
    for(const auto& Slot:Bundles){
        const auto& Cue=Cues[Slot.index];
        const auto Tone=Ink(Slot.color,.97f);
        const double D=(Cue.stage==Stage::Incoming?19.:15.)*U;
        const double Radius=Slot.radius/S;
        const double A=X+std::cos(Slot.angle)*Radius,B=Y+std::sin(Slot.angle)*Radius;
        Glyph(A,B,D,Cue.stage,Dim(Dark,.48),3.3);
        Glyph(A,B,D,Cue.stage,Tone,2.25);
        if(Slot.count>1&&Cue.stage==Phase){
            const double SX=X+std::cos(Slot.angle)*(Radius-37.*U),SY=Y+std::sin(Slot.angle)*(Radius-37.*U);
            Box(SX-20.*U,SY-12.*U,40.*U,24.*U,Dim(Dark,.83));
            Center(TEXT("×")+Num(Slot.count),SX,SY-10.*U,16.*U,White,true);
        }
    }
    const bool Early=Phase==Stage::Laser||Phase==Stage::Pending;
    const auto ColorKey=Ink(Front.color,.91f);
    const auto Fore=Early?Dark:White;
    const double B=Y+Plate;
    FString Label=Phase==Stage::Incoming?TEXT("导弹来袭"):Phase==Stage::Laser?TEXT("镭射锁定"):
        Phase==Stage::Locked?TEXT("导弹锁定"):TEXT("导弹锁定中");
    const auto Total=std::count_if(Layout.slots.begin(),Layout.slots.end(),[&](const auto& Slot){return Cues[Slot.index].stage==Phase;});
    if(Total>1)Label+=TEXT("  × ")+Num(double(Total));
    const double Width=((Phase==Stage::Pending?179.:155.)+(Total>1?49.:0.))*U,Height=34.*U;
    Box(X-Width*.5,B,Width,Height,Early?ColorKey:Ink(0xc0202c,.89f));
    Box(X-Width*.5,B,Height,Height,Dim(Dark,.18));
    const bool Original=Shade;Shade=false;
    Glyph(X-Width*.5+Height*.50,B+Height*.5,10.*U,Phase,Fore,1.95);
    Center(Label,X+Height*.43,B+4.4*U,19.5*U,Fore,true);
    Shade=Original;
    if(Phase==Stage::Pending)Box(X-Width*.5,B+Height-2.4,Width*air::sat(First.progress),2.4,Ink(0xfff8cf));
    if(G.opt.showTypes){
        FString Types;
        TArray<int> Seen;
        for(const auto& Row:Cues){
            if(Row.stage==Stage::Laser||Seen.Contains(int(Row.weapon)))continue;
            if(!Types.IsEmpty())Types+=TEXT("    /    ");
            Types+=Weapon(Row.weapon);
            Seen.Add(int(Row.weapon));
            if(Seen.Num()==2)break;
        }
        if(!Types.IsEmpty()){
            const double Span=std::min(W-20.,std::max(206.,Types.Len()*16.));
            const double At=B+Height;
            Box(X-Span*.5,At,Span,27,Dim(Dark,.8));
            Center(Types,X,At+4,15,White,true);
        }
    }
}
void Paint::Instructor(){
    if(!G.inLesson()&&!R.Playing)return;
    if(G.inLesson()){
        const double B=106.,Half=std::min(398.,W*.282);
        const int Steps=G.coached()||G.opt.lesson>=9?3:2;
        const int Stage=G.passed?Steps:Steps==3?G.courseStep.phase:G.lessonBits?1:0;
        const auto Signal=G.passed?Lime:Aqua;
        const double Start=X-Half,End=X+Half;
        const double CardH=G.coached()?107.:85.;
        Fade(Start,B,Half*2.,CardH,Dim(BaseInk,.91),Dim(BaseInk,.68),true);
        Box(Start,B,3.,CardH,Signal);
        const auto Prefix=R.Playing?TEXT("回放"):R.Demonstrate?TEXT("示范"):TEXT("实操");
        const auto Title=Z(air::hangar::title(G.opt.aircraft,G.opt.lesson));
        const bool Saved=Shade;Shade=false;
        Text(FString(Prefix)+TEXT("    /    ")+Title,Start+19.,B+10.,18.,Signal,0,true);
        Right(R.Playing?TEXT("F5  结束"):R.Demonstrate?TEXT("F2  接管    F3  下一项"):TEXT("F2  示范    F3  下一项"),End-19.,B+11.,16.,Muted);
        Center(FlightString(G.progress()),X,B+10.,16.,Signal,true);
        const auto Task=FlightString(G.task(R.Pilot));
        const double Size=air::clamp((Half*2.-42.)/std::max(1,int(Task.Len())),13.,18.);
        Text(Task,Start+19.,B+(G.coached()?38.:42.),Size,White,0,true);
        double Arc=0.;
        if(G.coached()){
            const auto Detail=FlightString(G.lessonReadout());
            const double DetailSize=air::clamp((Half*2.-42.)/std::max(1,int(Detail.Len())),12.,16.);
            Text(Detail,Start+19.,B+68.,DetailSize,Muted,0,true);
            const auto& Log=G.courseStep;
            if((G.opt.lesson==9||G.opt.lesson==10)&&Stage==1)Arc=Log.sweep/(6.*air::pi);
            if(G.opt.lesson==16&&Stage==2)Arc=Log.travel/(2.*air::pi);
            if(G.opt.lesson==15&&Stage==1)Arc=std::min(Log.bursts,Log.goodHits)/3.;
        }
        const double Segment=(Half*2.-38.+5.)/Steps;
        for(int I=0;I<Steps;++I){
            const auto Tone=I<Stage?Signal:I==Stage?Dim(Signal,Arc>0.?.26:.62):Dim(White,.18);
            const double Left=Start+19.+I*Segment,Bar=B+CardH-9.;
            Box(Left,Bar,Segment-5.,3.,Tone);
            if(I==Stage&&Arc>0.)Box(Left,Bar,(Segment-5.)*air::clamp(Arc,0.,1.),3.,Signal);
        }
        Shade=Saved;
    }
    // AA tapes carry vehicle controls. Reserve the full lower card for the
    // chassis, wheels, gear and HP. Do not reuse the flight Q/E/attitude grid.
    const bool Gunner=G.drill.aa();
    const double L=44.,T=H-(Gunner?332.:253.);
    const auto& Cmd=G.last;
    const auto& F=Cmd.flight;
    const bool Showing=R.Playing||R.Demonstrate;
    auto Keycap=[&](Act Id,int Col,int Row,bool Down){
        const double A=L+Col*(Gunner?70.:63.),B=T+Row*45.;
        const double Width=Gunner?64.:57.;
        const auto& Binding=(Gunner?R.Pilot.gunnerKeys:R.Pilot.mapping())[size_t(Id)];
        const bool Second=!Showing&&Binding[1]&&R.Input.active(Binding[1]);
        const bool First=!Showing&&Binding[0]&&R.Input.active(Binding[0]);
        const auto Label=FlightString(Gunner?air::keyName(Binding[0]?Binding[0]:Binding[1]):
              Second?air::keyName(Binding[1]):First?air::keyName(Binding[0]):R.Pilot.lessonKey(Id,true));
        const bool On=Down||(!Showing&&R.Pilot.held(R.Input,Id));
        Box(A,B,Width,39,On?Aqua:Dim(Dark,.68));
        if(!On)Outline(A,B,Width,39,Dim(White,.25),1.);
        const bool Save=Shade;Shade=false;
        Center(Label,A+Width*.5,B+(Label.Len()>3?11:8),Label.Len()>3?13.:18.,On?Dark:White,true);
        Shade=Save;
    };
    if(Gunner){
        const auto& U=G.drill.steering;
        Text(G.drill.autopilot?TEXT("接管操作"):TEXT("防空车操作"),L,T-34,15,Aqua,0,true);
        Right(Eye.pilot?TEXT("炮手视角"):TEXT("外部视角"),L+344.,T-34,15,White,true);
        Keycap(Act::Left,0,0,U.yaw<-.01);Keycap(Act::More,1,0,U.throttle>.01);
        Keycap(Act::Right,2,0,U.yaw>.01);Keycap(Act::Shoot,3,0,Cmd.fire);
        if(Eye.pilot)Keycap(Act::Zoom,4,0,U.zoom);
        else Keycap(Act::Secondary,4,0,Cmd.select==2);
        Keycap(Act::Power,0,1,U.brake);Keycap(Act::Less,1,1,U.throttle<-.01);
        Keycap(Act::Repair,2,1,Cmd.repair);Keycap(Act::Seat,3,1,U.view);
        Keycap(Act::Mode,4,1,F.mode);
        return;
    }
    Text(Showing?TEXT("操作示范"):TEXT("当前操作"),L,T-34,15,Aqua,0,true);
    Right(Key(Act::Seat)+TEXT("  切视角"),L+246,T-34,15,White);
    Keycap(Act::RollL,0,0,F.roll<-.01);Keycap(Act::More,1,0,F.throttle>.01);
    Keycap(Act::RollR,2,0,F.roll>.01);Keycap(Act::Up,3,0,F.pitch>.01);
    Keycap(Act::Left,0,1,F.yaw<-.01);Keycap(Act::Less,1,1,F.throttle<-.01);
    Keycap(Act::Right,2,1,F.yaw>.01);Keycap(Act::Down,3,1,F.pitch<-.01);
    if(G.opt.lesson==4){
        Keycap(Act::Mark,0,2,Cmd.mark);
        if(G.opt.aircraft==3)Keycap(Act::Look,1,2,F.look);
        else Keycap(Act::Shoot,1,2,Cmd.fire);
        if(G.coached()&&G.courseStep.phase==2&&G.opt.aircraft!=3){
            if(G.opt.aircraft==0)Keycap(Act::Boost,2,2,F.boost);
            else Keycap(Act::Power,2,2,F.brake);
        }else Keycap(Act::Zoom,2,2,F.zoom);
    }else if(G.opt.lesson>=14){
        const bool Hover=G.opt.lesson>=15;
        if(Hover)Keycap(Act::Mode,0,2,F.mode);else Keycap(Act::Boost,0,2,F.boost);
        Keycap(Act::Power,1,2,F.brake);
        if(G.opt.lesson==16)Keycap(Act::Zoom,2,2,F.zoom);
        else Keycap(Act::Shoot,2,2,Cmd.fire);
    }else{
        Keycap(Act::Boost,0,2,F.boost);Keycap(Act::Power,1,2,F.brake);
        if(G.opt.lesson==2||(G.coached()&&G.opt.lesson==6&&G.courseStep.phase==2))Keycap(Act::Look,2,2,F.look);
        else if(G.opt.lesson==5)Keycap(Act::Flare,2,2,Cmd.flare);
        else if(G.opt.lesson==6)Keycap(Act::Mark,2,2,Cmd.mark);
        else if(G.opt.lesson==13)Keycap(Act::Shoot,2,2,Cmd.fire);
        else if(G.opt.lesson>=7)Keycap(Act::Level,2,2,F.balance);
        else Keycap(Act::Mode,2,2,F.mode);
    }
    Keycap(Act::Seat,3,2,F.view);
    const double X0=L+123,Y0=T+166.;
    Box(L,Y0-25,246,51,Dim(Dark,.66));
    Center(TEXT("鼠标"),L+29,Y0-10,15,Muted);
    Mark(X0-43,Y0,X0+43,Y0,Muted,1.);
    Mark(X0,Y0-20,X0,Y0+20,Muted,1.);
    const double DX=air::clamp(F.dx*2.,-41.,41.),DY=air::clamp(F.dy*2.,-18.,18.);
    Line(X0,Y0,X0+DX,Y0+DY,Aqua,2.);
    Arc(X0+DX,Y0+DY,4.,0,2*pi,Aqua,2.4,12);
    Right(F.zoom?TEXT("瞄准"):Cmd.fire?TEXT("开火"):F.look?TEXT("观察"):TEXT(""),L+232,Y0-10,14,Aqua);
}
void Paint::Mission(){
    const auto& A=G.arcade;
    const auto& Rules=A.rules;
    const bool Sprint=A.race(),Clear=!A.unlimited&&A.progress()>=Rules.quota;
    const auto Accent=A.mode==air::Arcade::blockade?Amber:Aqua;
    const double End=W-44.,L=End-359.,B=39.;
    const bool Saved=Shade;Shade=false;
    Fade(L,B,359.,146.,Dim(BaseInk,.85),Dim(BaseInk,.63),true);
    Box(L,B,3,46,Accent);
    MissionIcon(L+28.,B+24.,A.mode,Accent,17.);
    Text(Z(air::courseName(A.mode)),L+56.,B+10.,20.,White,0,true);
    Right(A.unlimited?TEXT("∞   ")+Clock(A.elapsed):Clock(std::ceil(A.remaining())),End-16.,B+7.,25.,!A.unlimited&&A.remaining()<=10?Red:White,true);
    Box(L+16.,B+47.,327.,1.,Dim(White,.18));
    const FString Obj=Sprint?TEXT("穿环"):TEXT("规避");
    Text(Obj,L+17.,B+59.,17.,Muted);
    const auto Prog=Sprint?Num(A.cleared)+TEXT(" / ")+Num(Rules.rings):Num(A.dodges)+TEXT(" 发");
    Text(Prog,L+68.,B+55.,22.,Clear?Aqua:White,0,true);
    if(Clear)Tick(L+168.,B+70.,Aqua);
    else if(!A.unlimited)Text(TEXT("目标 ")+Num(Rules.quota),L+151.,B+60.,16.,Muted,0,true);
    Right(A.unlimited?TEXT("最佳连躲  ")+Num(A.peak):Num(A.points)+TEXT("  分"),End-16.,B+56.,21.,White,true);
    const int Cells=A.unlimited?1:Sprint?Rules.rings:Rules.quota;
    const double Cell=330./Cells;
    for(int I=0;I<Cells;++I){
        const int Result=A.unlimited?0:Sprint?A.gates[I].result:(I<A.dodges?2:0);
        Box(L+16.+Cell*I,B+93.,Cell-3.,5.,Result==3?Amber:Result==2?Aqua:Result==1?Red:Dim(White,.21));
    }
    if(Sprint){
        Text(TEXT("连穿  ")+Num(A.chain)+TEXT("       穿心  ")+Num(A.centres),L+17.,B+112.,17.,Muted,0,true);
        Right(A.mode==air::Arcade::blockade?TEXT("防空车  ")+Num(A.live):TEXT("罚时  ")+Seconds(A.penalty),End-16.,B+112.,17.,A.penalty?Amber:Muted,true);
    }else{
        Text(TEXT("来袭  ")+Num(A.launched)+TEXT("       连躲  ")+Num(A.chain),L+17.,B+112.,17.,Muted,0,true);
        Right(TEXT("在场  ")+Num(A.live)+TEXT(" 人"),End-16.,B+112.,17.,Muted,true);
    }
    FString Status;
    Color Tone=Accent;
    if(Sprint&&A.cursor&&A.elapsed-A.signalAt<1.85){
        const int Type=A.gates[A.cursor-1].result;
        Status=Type==1?TEXT("漏环     罚时 4 秒"):Type==3?TEXT("穿心     +425"):TEXT("通过     +300");
        Tone=Type==1?Red:Type==3?Amber:Aqua;
    }else if(A.mode==air::Arcade::blockade){
        if(A.elapsed<5.)Status=TEXT("机炮开火倒计时    ")+Seconds(5.-A.elapsed);
        else if(A.elapsed<9.5)Status=TEXT("仅机炮    热诱无法拦截炮弹");
    }else if(A.mode!=air::Arcade::coast){
        if(A.elapsed<5.)Status=TEXT("开局保护    ")+Seconds(5.-A.elapsed);
        else if(G.ord.flareLeft>0.)Status=TEXT("热诱保护    ")+Seconds(G.ord.flareLeft);
        else if(!Sprint&&A.elapsed-A.chainAt<1.55)Status=TEXT("规避成功    × ")+Num(A.chain);
        else if(A.protectedLow)Status=TEXT("近地隐匿    阻止新锁定");
        else if(!Sprint&&Clear)Status=TEXT("规避达标    坚持到计时结束");
        else if(!Sprint&&A.observing>0&&!A.inLockBand&&G.ord.alerts.empty()){
            Status=TEXT("进入探测区    锁定距离 ")+Num(G.ord.waveSpec(air::Weapon::Stinger).lock)+TEXT(" m");
            Tone=Muted;
        }
    }
    if(!Status.IsEmpty()){
        Fade(L+49,B+153,310,36,Dim(Dark,.0),Dim(Dark,.82),true);
        Box(End-3,B+153,3,36,Tone);
        Right(Status,End-16.,B+160.,17.,Tone,true);
    }
    Shade=Saved;
}

void Paint::RouteHints(){
    const auto& A=G.arcade;
    if(A.done()||!A.active())return;
    auto Guide=A.focus;
    if(A.scattered){
        double best=1.e14;
        for(const auto& T:G.traffic.targets)if(T.hp>0.){
            const auto range=(T.pos-Eye.bodyPos).length2();
            if(range<best){best=range;Guide=T.pos;}
        }
    }
    const auto Delta=Guide-Eye.bodyPos;
    const auto Nose=Eye.bodyRot.forward();
    const double Turn=std::atan2(Delta.y*Nose.x-Delta.x*Nose.y,Delta.y*Nose.y+Delta.x*Nose.x)/rad;
    const bool Sprint=A.race();
    const double Dist=Delta.length();
    const bool Far=!Sprint&&Dist>G.ord.waveSpec(air::Weapon::Stinger).lock+45.;
    if(!Sprint&&(!Far||(!A.unlimited&&A.progress()>=A.rules.quota)))return;
    const auto Tone=Sprint?(A.mode==air::Arcade::coast?Aqua:Amber):Amber;
    const double PX=X+air::clamp(Turn*6.44,-312.,312.);
    const double B=101.,L=PX-105.;
    const bool Saved=Shade;Shade=false;
    Box(L,B,210.,33.,Dim(Dark,.71));
    if(std::abs(Turn)>5.){
        const int Sign=Turn>=0?1:-1;
        for(int I=0;I<2;++I)Chevron(PX+Sign*(83.+I*9.),B+16.,Sign,6.,I?Tone:Dim(Tone,.53),2.3);
    }
    const FString Route=Sprint?FString::Printf(TEXT("%02d / %02d"),A.cursor+1,A.rules.rings):
        A.elapsed<5?FString(TEXT("毒刺阵地")):FString(TEXT("折返阵地"));
    Center(Route+TEXT("    ")+Num(Dist)+TEXT(" m"),PX,B+6.,16.,Tone,true);
    Box(PX-15.,B,30.,2.,Tone);
    if(Sprint&&A.cursor<A.rules.rings){
        const auto Here=A.gates[A.cursor].centre;
        const auto Previous=A.cursor?A.gates[A.cursor-1].centre:A.start;
        const auto Path=Here-Previous;
        const bool More=A.cursor+1<A.rules.rings;
        const auto Next=More?A.gates[A.cursor+1].centre-Here:air::Vec3{};
        const double Heading=std::atan2(Path.x*Next.y-Path.y*Next.x,Path.x*Next.x+Path.y*Next.y)/rad;
        const double Dz=Here.z-Eye.bodyPos.z;
        const auto Slope=std::abs(Dz)<5.?FString(TEXT("平飞")):Dz>0.?TEXT("爬升 ")+Num(Dz)+TEXT(" m"):TEXT("下降 ")+Num(-Dz)+TEXT(" m");
        const auto Corner=!More?FString(TEXT("终点")):std::abs(Heading)<9.?FString(TEXT("直行")):
            (Heading>0.?TEXT("右转 "):TEXT("左转 "))+Num(std::abs(Heading))+TEXT("°");
        Box(L,B+33.,210.,31.,Dim(Dark,.60));
        Center(Slope+TEXT("    /    ")+Corner,PX,B+36.,15.,White,true);
    }
    Shade=Saved;
}


// Replay only. Compact edge readouts leave the two flight paths clear.
// No combat widget, target assist, ballistic hint, or cockpit instrumentation.
void Paint::Observer(){
    if(R.Clean&&!R.Seeking)return;
    using Mode=air::ReplayDirector::Mode;
    auto mode=R.Director.mode;
    const auto& actor=G.traffic.rivalPilot;
    const bool other=!G.traffic.targets.empty()&&G.traffic.targets.front().hp>0.;
    const auto* enemy=other?&G.traffic.targets.front():nullptr;
    const double L=46.,E=W-L,T=36.,B=H-127.;
    const bool live=G.watchingRival();
    const double span=enemy?(G.jet.pos-enemy->pos).length():0.;
    Fade(0.,0.,W,161.,Dim(Dark,.88),Dim(Dark,0.));
    Fade(0.,H-192.,W,192.,Dim(Dark,0.),Dim(Dark,.94));
    const auto Tone=R.Still?Amber:Aqua;
    const Color Rival=Ink(0xffb06d);
    // Readouts use the actual active hull and weapon rack. A replacement
    // pilot never inherits the previous aircraft's flight or repair state.
    const auto Info=[&](bool red){
        const double A=red?E-407.:L;
        const auto accent=red?Rival:Aqua;
        const auto* hull=red?live?&actor.body:nullptr:&G.jet;
        const auto* gun=red?live?&actor.rack.front():nullptr:&G.ord;
        const auto title=red?enemy?Unit(enemy->kind):FString(TEXT("等待下一架")):Z(air::frameName(G.opt.aircraft));
        const auto hp=red?other?enemy->hp:0.:G.ord.hp;
        const auto spd=red?enemy?enemy->vel.length():0.:G.jet.vel.length();
        Box(A,T+2.,4.,62.,accent);
        Text(red?TEXT("对手"):TEXT("本机"),A+16.,T-2.,18.,accent,0,true);
        Text(title,A+73.,T-5.,23.,White,0,true);
        if(hull||other){
            Right(Num(spd*3.6)+TEXT(" km/h"),A+403.,T-5.,22.,White,true);
            Text(Num(hp)+TEXT(" HP"),A+16.,T+31.,17.,White,0,true);
            Meter(A+17.,T+58.,77.,3.,hp/std::max(1.,gun?gun->maxHealth:100.),accent);
        }
        if(hull&&gun){
            FString state=red?Z(actor.intention()):Z(air::modeName(hull->mode));
            if(gun->flareLeft>0.)state+=TEXT("  ·  热诱");
            else if(gun->repairLeft>0.)state+=TEXT("  ·  快修");
            Text(state,A+113.,T+31.,17.,Pearl,0,true);
            if(hull->cfg.aircraft==0){
                Right(hull->hot?TEXT("加力过热"):hull->boost?TEXT("加力中"):TEXT("加力热量"),A+403.,T+31.,16.,hull->hot?Red:accent,true);
                Meter(A+326.,T+58.,77.,3.,hull->heat,hull->hot?Red:accent);
            }
        }
    };
    Info(false);Info(true);
    constexpr const TCHAR* Names[]={TEXT("双机"),TEXT("本机"),TEXT("对手"),TEXT("自由")};
    const double Strip=408.,Cell=Strip*.25;
    for(int i=0;i<4;++i){
        const double A=X-Strip*.5+Cell*i;
        const bool selected=i==int(mode);
        Box(A,T,Cell-2.,39.,selected?Aqua:Dim(Dark,.65));
        Center(Num(i+1)+TEXT("   ")+Names[i],A+Cell*.5,T+7.,17.,selected?Dark:White,true);
    }
    if(other)Center(TEXT("间距    ")+Num(span)+TEXT(" m"),X,T+51.,17.,Pearl,true);
    else if(mode==Mode::Rival||mode==Mode::Pair)Center(TEXT("对手暂离    ·    跟随本机"),X,T+51.,17.,Muted,true);
    if(other&&(mode==Mode::Pair||mode==Mode::Free)){
        auto rival=enemy->pos;
        if(!G.previous.empty()){
            const auto& prev=G.previous.front();
            if(prev.id==enemy->id&&prev.hp>0.&&(prev.pos-rival).length2()<144.)rival=air::mix(prev.pos,rival,R.Fraction);
        }
        double ax=0.,ay=0.,bx=0.,by=0.;
        const bool left=Eye.project(Eye.bodyPos,W,H,ax,ay),right=Eye.project(rival,W,H,bx,by);
        const auto MarkAircraft=[&](air::Vec3 point,double x,double y,bool rightHand,Color tint,const FString& name){
            const double distance=(point-Eye.pos).length();
            if(distance<90.||x<30.||x>W-30.||y<114.||y>B-12.||G.terrain.trace(Eye.pos,point)<distance-1.)return;
            const double size=air::clamp(H*4./(distance*Eye.baseLens),10.,88.);
            const double side=x<size+82.?1.:x>W-size-82.?-1.:rightHand?1.:-1.;
            const double origin=x+side*(size+8.),tx=origin+side*32.;
            const bool below=y<156.;
            const double lineY=y+(below?15.:-15.);
            if(tx<42.||tx>W-42.)return;
            Line(origin,y,origin+side*13.,lineY,tint,1.6);
            Line(origin+side*13.,lineY,tx+side*21.,lineY,tint,1.6);
            Center(name,tx,y+(below?19.:-40.),16.,tint,true);
        };
        if(left)MarkAircraft(Eye.bodyPos,ax,ay,ax>bx,Aqua,TEXT("本机"));
        if(right)MarkAircraft(rival,bx,by,bx>=ax,Rival,TEXT("对手"));
    }
    const double length=double(R.Playback.data.size());
    const double elapsed=double(R.PlayingTick);
    const double fill=elapsed/std::max(1.,length);
    const FString Time=Clock(elapsed*air::dt)+FString::Printf(TEXT(".%03d"),int(R.PlayingTick%120)*1000/120);
    Box(L,B+3.,3.,23.,Tone);
    Text(R.Seeking?TEXT("定位中"):R.Still?TEXT("已定格"):TEXT("观察者"),L+12.,B+1.,18.,Tone,0,true);
    Text(Time+TEXT("    /    ")+Clock(length*air::dt),L+103.,B-1.,19.,White,0,true);
    Right(mode==Mode::Free?TEXT("WASD  移动     Q / E  降升     Shift  加速     鼠标  环视     滚轮  焦距"):
         TEXT("鼠标  环绕     滚轮  远近     Tab  切换机位"),E,B,17.,Pearl,true);
    Meter(L,B+45.,E-L,3.,fill,Aqua);
    Box(L+fill*(E-L)-2.,B+39.,4.,15.,White);
    if(R.Seeking)Box(L+double(R.SeekTo)/std::max(1.,length)*(E-L)-1.,B+39.,2.,15.,Amber);
    Text(TEXT("空格  播放 / 定格       ←  →  跳 5 秒       ,  .  逐帧       V  隐藏界面"),L,B+70.,17.,White,0,true);
    Right(TEXT("O  原始视角       Esc  菜单       退格  返回机库"),E,B+70.,17.,Pearl,true);
}
void Paint::Flight(){
    Shade=true;
    if(R.Playing&&R.Observing){Observer();return;}
    if(G.showingCrash()&&G.releasing()){
        Center(TEXT("Enter  跳过"),W*.5,H-66.,16,White);
        return;
    }
    if(R.Playing&&R.ObserverSeat>=2&&G.watchingRival()){
        const auto& Enemy=G.traffic.rivalPilot;
        const auto& Stats=Enemy.review;
        const auto& Rig=Enemy.rack.front();
        const auto& Target=G.traffic.targets.front();
        const bool Jet=Target.kind==air::Unit::Jet;
        const bool Firing=Stats.first>=0.&&Enemy.age-Enemy.lastBurst<.18;
        const double End=W-50.,L=50.;
        Fade(0.,0.,W,190.,Dim(Dark,.81),Dim(Dark,0.));
        Fade(0.,H-208.,W,208.,Dim(Dark,0.),Dim(Dark,.86));
        Box(L,46.,4.,53.,Aqua);
        Text(R.ObserverSeat==2?TEXT("对手机尾    /    狗斗回放"):TEXT("对手侧面    /    狗斗回放"),L+18.,42.,17.,Aqua,0,true);
        Text(Z(air::frameName(Enemy.body.cfg.aircraft))+TEXT("     ")+Z(Enemy.intention()),L+18.,68.,26.,White,0,true);
        Right(Num(Target.vel.length()*3.6)+TEXT(" km/h       间距  ")+Num((G.jet.pos-Target.pos).length())+TEXT(" m"),End,42.,20.,White,true);
        FString State=Jet?Z(air::modeName(Enemy.body.mode)):FString(TEXT(""));
        if(Enemy.body.boost)State+=TEXT("    加力");
        if(Rig.flareLeft>0.)State+=TEXT("    热诱  ")+Seconds(Rig.flareLeft);
        if(Rig.repairLeft>0.)State+=TEXT("    快修  ")+Seconds(Rig.repairLeft);
        else if(Rig.time-Rig.interruptedAt<1.3)State+=TEXT("    快修中断");
        else if(Rig.regenerating)State+=TEXT("    自然恢复");
        Right(State,End,76.,18.,Aqua,true);
        const double B=H-146.;
        const auto store=[&](double x,air::Weapon mount,int count){
            const auto& mag=Rig.mag(mount);
            const bool gun=Rig.spec(mount).heat>0.,chosen=Enemy.selected==mount;
            const bool live=Firing&&mount==Stats.last;
            const auto tint=live?Amber:chosen?Aqua:Pearl;
            Box(x,B,312.,72.,Dim(BaseInk,.79));
            Box(x,B,3.,72.,tint);
            Text(Weapon(mount),x+15.,B+8.,19.,tint,0,true);
            Right(Num(count)+TEXT(" 发"),x+297.,B+8.,19.,White,true);
            Text(gun?TEXT("热量  ")+Num(mag.heat*100.)+TEXT(" %"):
                TEXT("余弹  ")+Num(mag.rounds)+TEXT(" / ")+Num(mag.capacity),x+15.,B+37.,16.,Muted);
            Right(live?TEXT("开火"):chosen&&gun&&Enemy.plan.cooling?TEXT("散热"):
                  chosen&&Rig.spec(mount).lock&&Rig.lock>0.?TEXT("锁定  ")+Num(100.*Rig.lock)+TEXT(" %"):
                  chosen?TEXT("已选用"):TEXT("待选"),x+297.,B+37.,16.,tint,true);
            const double value=gun?mag.heat:double(mag.rounds)/std::max(1,mag.capacity);
            Meter(x+15.,B+61.,282.,3.,value,mag.hot?Red:tint);
        };
        store(L,Enemy.primary,Stats.primaryShots);
        store(L+322.,Enemy.secondary,Stats.secondaryShots);
        Right(TEXT("主副交替  ")+Num(Stats.swaps)+TEXT(" 次      快修  ")+Num(Enemy.plan.repairs)+TEXT(" 次      热诱  ")+Num(Enemy.plan.flares)+TEXT(" 次"),End,B+11.,18.,Pearl,true);
        Right(TEXT("O  观察者       F4  换机位       ")+Key(Act::Seat)+TEXT("  返回座舱       F5  结束回放"),End,B+44.,18.,White,true);
        Text(Clock(G.ord.time),L,H-55.,16.,White,0,true);
        Meter(L+72.,H-46.,End-L-72.,3.,double(R.PlayingTick)/std::max(1.,double(R.Playback.data.size())),Aqua);
        return;
    }
    if(G.arcade.active()&&R.Playing&&R.ObserverSeat>=2){
        const auto& A=G.arcade;
        const bool Detail=R.ObserverSeat==3;
        const FString View=A.mode==air::Arcade::swarm?(Detail?TEXT("射手近景"):TEXT("阵地全景")):
            A.mode==air::Arcade::blockade&&!Detail?TEXT("防空阵地"):Detail?TEXT("侧向跟拍"):TEXT("尾随跟拍");
        Fade(0,0,W,166.,Dim(Dark,.65),Dim(Dark,0.));
        Fade(0,H-147.,W,147.,Dim(Dark,0.),Dim(Dark,.71));
        Box(47,53,10,10,Aqua);
        Text(TEXT("回放    /    ")+View,74,43,22.,White,0,true);
        Right(Z(air::courseName(A.mode))+TEXT("    /    ")+Z(air::frameName(A.craft)),W-48.,45.,19.,White,true);
        Text(Clock(A.elapsed)+TEXT("     ")+(A.race()?TEXT("穿环  ")+Num(A.cleared):TEXT("来袭  ")+Num(A.launched)+TEXT("   规避  ")+Num(A.dodges)),48,H-85.,19.,White,0,true);
        Right(TEXT("F4  切换机位       ")+Key(Act::Seat)+TEXT("  座舱       F5  结束回放"),W-48.,H-84.,18.,White,true);
        Meter(48,H-39,W-96.,3.,double(R.PlayingTick)/std::max(1.,double(R.Playback.data.size())),Aqua);
        return;
    }
    if(G.mapOpen){Map(true);Threat();return;}
    Compass();
    Targeting();
    Readouts();
    Map(false);
    if(G.arcade.active()){
        Mission();
        RouteHints();
    }else if(G.drill.active()){
        Exercise();
    }else if(G.coached()){
        const double Left=W-402.;
        const auto Elapsed=G.passed?G.courseStep.since:G.ord.time;
        Fade(Left,38.,358.,81.,Dim(BaseInk,.68),Dim(BaseInk,.86),true);
        Box(Left,38.,3.,36.,G.passed?Lime:Aqua);
        Text(Unit(G.craft())+TEXT("   /   飞行教学"),Left+16.,46.,18.,White,0,true);
        Right(Clock(Elapsed),W-59.,41.,23.,White,true);
        Box(Left+16.,76.,326.,1.,Dim(White,.19));
        Text(TEXT("课目  ")+Num(G.opt.lesson+1)+TEXT("  /  ")+Num(air::hangar::classCount(G.opt.aircraft)),Left+16.,87.,17.,Muted);
        if(G.passed)Right(TEXT("已完成"),W-59.,86.,17.,Lime,true);
        else if(G.ord.fired)Right(TEXT("命中  ")+Num(G.ord.hits)+TEXT("  /  ")+Num(G.ord.fired),W-59.,86.,17.,Aqua,true);
        else Right(TEXT("不限时"),W-59.,86.,17.,Aqua,true);
    }else{
        const double Remaining=G.opt.duration?std::max(0.,std::ceil(G.opt.duration-G.ord.time)):G.ord.time;
        const double Left=W-402.;
        Fade(Left,38.,358.,81.,Dim(BaseInk,.68),Dim(BaseInk,.86),true);
        Box(Left,38.,3.,36.,Aqua);
        Text(Unit(G.craft())+TEXT("   /   ")+Z(air::courseName(G.opt.course)),Left+16.,46.,18.,White,0,true);
        Right(Clock(Remaining),W-59.,41.,23.,G.opt.duration&&G.opt.duration-G.ord.time<10?Red:White,true);
        Box(Left+16.,76.,326.,1.,Dim(White,.19));
        Text(TEXT("命中  ")+Num(G.ord.hits)+TEXT("        击毁  ")+Num(G.ord.kills),Left+16.,87.,17.,Muted);
        Right(Num(G.score)+TEXT("  分"),W-59,84.,19.,Aqua,true);
        if(G.high){
            Box(W-288,125,242,43,Ink(0x501a12,.9f));
            Box(W-288,125,3,43,Amber);
            Text(TEXT("高威胁目标"),W-270,135,18,Amber,0,true);
            Right(Seconds(G.markedLeft),W-63,132,22,White,true);
        }
    }
    // AA has an extra damage row and a hint strip ending at y=275.
    // Other drills finish their hint strip at 233.
    double ReplayY=G.drill.aa()?286.:G.arcade.active()||G.drill.active()?247.:G.high?179.:129.;
    if(G.opt.course==2){
        const auto Next=G.traffic.nextLife();
        if(Next.waiting){
            const double Left=W-402.,Top=ReplayY-4.;
            Fade(Left,Top,358.,43.,Dim(BaseInk,.68),Dim(BaseInk,.86),true);
            Box(Left,Top,3.,43.,Aqua);
            Text(Next.waiting>1?Num(Next.waiting)+TEXT(" 个待重生    /    下一个"):
                 Unit(Next.kind)+TEXT("  重生"),Left+16.,Top+10.,17.,White,0,true);
            Right(RespawnTime(Next.remaining),W-59.,Top+7.,20.,Aqua,true);
            ReplayY+=49.;
        }
    }
    if(R.Playing)Right(R.CanObserve()?TEXT("回放中    O 观察者    F4 换机位    F5 结束"):G.arcade.active()?TEXT("回放中    F4 换机位    F5 结束"):TEXT("回放中    F5 结束"),W-48,ReplayY,18,Aqua,true);
    Instructor();
    const double Edge=G.terrain.room(Eye.bodyPos);
    if(G.returning||Edge<325.){
        const auto Note=G.returning?FString(TEXT("已到边界    /    自动返场")):TEXT("距边界  ")+Num(std::max(0.,Edge))+TEXT(" m    向内转向");
        Center(Note,X,G.coached()?229.:G.inLesson()?199.:G.arcade.active()?153.:122.,20,Amber,true);
    }
    if(G.opt.hints&&!Eye.pilot&&!R.Playing&&!G.inLesson()){
        Fade(44,H-98,354,51,Dim(BaseInk,.69),Dim(BaseInk,.37),true);
        Text(TEXT("Esc  设置      ")+Key(Act::Help)+TEXT("  指南      ")+Key(Act::Pause)+TEXT("  暂停"),59,H-94,14,Muted);
        if(G.drill.aa())Text(Key(Act::Seat)+TEXT("  炮手      ")+Key(Act::Power)+TEXT("  制动      ")+Key(Act::Mode)+(G.opt.training.takeover?TEXT("  接管"):TEXT("  瞄具")),59,H-72.,14.,White);
        else Text(Key(Act::Seat)+TEXT("  座舱      ")+Key(Act::Zoom)+(G.craft()==air::Unit::Jet?TEXT("  越肩      "):TEXT("  瞄准      "))+Key(Act::Look)+TEXT("  观察"),59,H-72,14,White);
    }
    if(G.opt.telemetry){
        const double B=H-465.;
        Box(44,B,365,169,Dim(Dark,.7));
        Text(FString::Printf(TEXT("%.0f fps  /  %.1f ms  /  %.1f°  /  %d × %d"),R.FPS,1000./std::max(1.,R.FPS),Eye.vfov,
            R.ViewWidth,R.ViewHeight),57,B+10,15,Aqua,0,true);
        Text(FString::Printf(TEXT("120 Hz  /  %d t  /  %.1f m/s  /  %.1f RPM"),int(G.ticks),G.jet.vel.length(),G.jet.rpm),
            57,B+37,15,White);
        const auto& F=G.last.flight;
        Text(FString::Printf(TEXT("P  %+.2f    Y  %+.2f    R  %+.2f    Δ  %.1f  %.1f"),F.pitch,F.yaw,F.roll,F.dx,F.dy),57,B+62,15,White);
        const auto& Trail=G.altitudeTrail;
        if(Trail.size()>=2){
            const auto Bounds=std::minmax_element(Trail.begin(),Trail.end());
            const double Lo=*Bounds.first,Hi=*Bounds.second,Span=std::max(10.,Hi-Lo),Top=(Hi+Lo+Span)*.5;
            const double L=57.,T=B+92.,Width=338.,Step=(Width-109.)/75.;
            auto AltitudeY=[&](double Height){return T+(Top-Height)/Span*58;};
            for(size_t I=1;I<Trail.size();++I){
                const double End=L+Width-double(Trail.size()-1-I)*Step;
                Line(End-Step,AltitudeY(Trail[I-1]),End,AltitudeY(Trail[I]),Aqua,1.6);
            }
            Text(Num(G.agl)+TEXT(" m"),L,T+17,18,Aqua);
        }
    }
    Threat();
}
} // namespace air_ui

void FAirshiftRun::Hud(AAirshiftHUD* Target){
    if(Audit.Smoke||(!Initialized&&Page!=EFlightPage::Error))return;
    Hot.Reset();
    air_ui::Paint Brush(*this,Target);
    // Resizing can redraw the previous pose before the next pawn tick.
    ViewWidth=Brush.Canvas->SizeX;
    ViewHeight=Brush.Canvas->SizeY;
    if(!Audit.Photo){
        if(Page==EFlightPage::Fly)Brush.Flight();
        else Brush.Overlay();
        if(MessageUntil>UISeconds){
            const double Top=Eye.pilot?Brush.Y-273.:Brush.H-323.;
            Brush.Box(Brush.X-242,Top,484,49,air_ui::Dim(air_ui::Dark,.86));
            Brush.Center(Message,Brush.X,Top+12,19,air_ui::White,true);
        }
    }
    if(Audit.Enabled)Audit.FinishFrame(*this,Target);
}
