#pragma once
#include "AirshiftGameMode.h"
#include "FlightRun.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Styling/CoreStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"

namespace air_ui {
using Color=FLinearColor;
inline Color Ink(uint32 RGB,float A=1.f){
    Color Value=Color::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB)));
    Value.A=A;return Value;
}
inline Color Dim(Color V,double A){V.A=float(A);return V;}
inline const Color White=Ink(0xf1fbff);
inline const Color Muted=Ink(0xb3c4c7);
inline const Color Aqua=Ink(0x4ff7c1);
inline const Color Pearl=Ink(0xe2eefd);
inline const Color Lime=Ink(0xbcffd5);
inline const Color BaseInk=Ink(0x071115);
inline const Color Quiet=Ink(0x9cb2b7);
inline const Color Orange=Ink(0xffad54);
inline const Color Amber=Ink(0xffc666);
inline const Color Red=Ink(0xff694f);
inline const Color Navy=Ink(0x0a1a1c);
inline const Color Dark=Ink(0x080f14);
inline const Color Shadow=Ink(0x030e16,.72f);
inline FString Z(const char* S){return FString(UTF8_TO_TCHAR(S));}
inline FString Num(double N){return FString::FromInt(FMath::RoundToInt(N));}
inline FString Seconds(double N){return FString::Printf(TEXT("%.1f s"),N);}
inline FString RespawnLabel(int Delay){
    if(Delay==air::Training::authored)return TEXT("按地图");
    if(Delay==air::Training::never)return TEXT("不重生");
    if(Delay==air::Training::instant)return TEXT("秒重生");
    return Num(Delay)+TEXT(" 秒");
}
inline FString RespawnTime(double Left){
    if(Left<=0.)return TEXT("等待空位");
    // Round up so a living timer never reads 0.0 on the last few ticks.
    return Seconds(std::ceil(Left*10.-1.e-8)*.1);
}
inline FString Clock(double N){return FString::Printf(TEXT("%02d:%02d"),int(N)/60,int(N)%60);}
inline FString Weapon(air::Weapon Id){return Z(air::weaponName(Id));}
inline FString Unit(air::Unit Id){return Z(air::unitName(Id));}

struct Paint {
    FAirshiftRun& R;
    AAirshiftHUD* Hud;
    UCanvas* Canvas;
    air::RangeSession& G;
    const air::Camera& Eye;
    double S,W,H,X,Y;
    bool Shade=true;
    Paint(FAirshiftRun& In,AAirshiftHUD* Draw):R(In),Hud(Draw),Canvas(Draw->FlightCanvas()),G(In.Game),Eye(In.Eye){
        S=std::min(double(Canvas->SizeX)/1660.,double(Canvas->SizeY)/1080.);
        S=std::max(.01,S);
        W=Canvas->SizeX/S;H=Canvas->SizeY/S;X=W*.5;Y=H*.5;
    }
    FString Key(air::Act A)const{return FlightString(R.Pilot.label(A));}
    void Box(double A,double B,double Width,double Height,Color C){
        if(Width>0.&&Height>0.&&C.A>0.)Hud->DrawRect(C,float(A*S),float(B*S),float(Width*S),float(Height*S));
    }
    void Line(double A,double B,double ToX,double ToY,Color C,double Size=1.55){
        Hud->DrawLine(float(A*S),float(B*S),float(ToX*S),float(ToY*S),C,float(std::max(1.,S*Size)));
    }
    void Mark(double A,double B,double ToX,double ToY,Color C,double Size=2.){
        if(Shade)Line(A,B,ToX,ToY,Dim(Dark,.52),Size+2.);
        Line(A,B,ToX,ToY,C,Size);
    }
    void Outline(double A,double B,double Width,double Height,Color C,double Size=1.4){
        Line(A,B,A+Width,B,C,Size);Line(A,B+Height,A+Width,B+Height,C,Size);
        Line(A,B,A,B+Height,C,Size);Line(A+Width,B,A+Width,B+Height,C,Size);
    }
    void Arc(double A,double B,double Radius,double Start,double End,Color C,double Size=1.8,int Segments=32){
        double L=A+std::cos(Start)*Radius,T=B+std::sin(Start)*Radius;
        for(int K=1;K<=Segments;K++){
            const double Angle=air::mix(Start,End,K/double(Segments));
            const double M=A+std::cos(Angle)*Radius,N=B+std::sin(Angle)*Radius;
            Line(L,T,M,N,C,Size);L=M;T=N;
        }
    }
    void Diamond(double A,double B,double Radius,Color C,double Size=1.8){
        Mark(A-Radius,B,A,B-Radius,C,Size);Mark(A,B-Radius,A+Radius,B,C,Size);
        Mark(A+Radius,B,A,B+Radius,C,Size);Mark(A,B+Radius,A-Radius,B,C,Size);
    }
    void Brackets(double A,double B,double Radius,Color C,double Size=2.){
        for(int I:{-1,1})for(int J:{-1,1}){
            Mark(A+I*Radius,B+J*Radius,A+I*Radius*.53,B+J*Radius,C,Size);
            Mark(A+I*Radius,B+J*Radius,A+I*Radius,B+J*Radius*.53,C,Size);
        }
    }
    double Text(const FString& Content,double A,double B,double Size,Color C,double Align=0,bool Bold=false){
        if(Content.IsEmpty())return 0;
        const float Points=float(std::max(7.,std::round(Size*.75*S)));
        const auto Font=FCoreStyle::GetDefaultFontStyle(Bold?TEXT("Bold"):TEXT("Regular"),Points);
        const double Width=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(Content),Font).X;
        const FVector2D At(std::round(A*S-Align*Width),std::round(B*S));
        // UE 5.9 Canvas checks the backing UFont even with a Slate composite.
        FCanvasTextItem Item(At,FText::FromString(Content),UEngine::GetMediumFont(),C);
        Item.SlateFontInfo=Font;
        if(Shade)Item.EnableShadow(Shadow,FVector2D(1.,1.));
        Canvas->DrawItem(Item);
        return Width/S;
    }
    void Center(const FString& Str,double A,double B,double Size,Color C,bool Bold=false){Text(Str,A,B,Size,C,.5,Bold);}
    void Right(const FString& Str,double A,double B,double Size,Color C,bool Bold=false){Text(Str,A,B,Size,C,1.,Bold);}
    void Meter(double A,double B,double Width,double Height,double Value,Color C){
        Box(A,B,Width,Height,Dim(White,.18));
        Box(A,B,Width*air::sat(Value),Height,C);
    }
    bool Hover(double A,double B,double Width,double Height) const {
        const double M=R.Input.pointerX/S,N=R.Input.pointerY/S;
        return M>=A&&M<A+Width&&N>=B&&N<B+Height;
    }
    void Hotspot(double A,double B,double Width,double Height,EHot Action,int Arg=0,int Row=-1){
        R.Region(A*S,B*S,Width*S,Height*S,Action,Arg,Row);
    }
    // The gradient fades are applied before glyphs. Keep the same layout on
    // low detail and on the native Metal host; no blur of the rendered sight.
    void Fade(double A,double B,double Width,double Height,Color From,Color To,bool Horizontal=false){
        if(Width<=0||Height<=0)return;
#ifdef AIRSHIFT_METAL_CANVAS
        Hud->gradient(A*S,B*S,Width*S,Height*S,From,To,Horizontal);
#else
        const int Steps=std::clamp(int((Horizontal?Width:Height)*S/5.),5,52);
        const double DX=Horizontal?Width/Steps:0.,DY=Horizontal?0.:Height/Steps;
        for(int I=0;I<Steps;I++){
            const float T=float((I+.5)/Steps);
            const auto Tint=From*(1.f-T)+To*T;
            Box(A+I*DX,B+I*DY,Horizontal?DX+.05:Width,Horizontal?Height:DY+.05,Tint);
        }
#endif
    }
    void Cap(double A,double B,double Width,const FString& Label,bool Light=false,double Height=27.,double Size=16.){
        const auto FG=Light?Navy:White;
        Box(A,B,Width,Height,Light?Dim(Navy,.065):Dim(White,.063));
        Outline(A,B,Width,Height,Dim(FG,.41),1.);
        Center(Label,A+Width*.5,B+(Height-Size)*.5-1.,Size,FG,true);
    }
    void Chevron(double A,double B,int Sign,double D,Color C,double Thickness=2.){
        Line(A-Sign*D*.42,B-D,A+Sign*D*.42,B,C,Thickness);
        Line(A+Sign*D*.42,B,A-Sign*D*.42,B+D,C,Thickness);
    }
    void Tick(double A,double B,Color C,double D=1.){
        Line(A-7*D,B-D,A-2*D,B+4*D,C,2.8*D);
        Line(A-2*D,B+4*D,A+7*D,B-5*D,C,2.8*D);
    }
    void Stars(double A,double B,int N,double D=10.){
        for(int I=0;I<3;++I){
            const double PX=A+I*D*2.65;
            const auto C=I<N?Amber:Dim(White,.29);
            for(int J=0;J<5;J++){
                const double R=air::pi*2./5.,U=J*R-.5*air::pi;
                // Concentric strokes keep all five tips sharp on both canvases.
                const int Steps=I<N?std::max(2,int(std::ceil(D*.60))):1;
                const double DX=std::cos(U)*D,DY=std::sin(U)*D;
                for(int Sign:{-1,1}){
                    const double IX=std::cos(U+Sign*R*.5)*D*.45,IY=std::sin(U+Sign*R*.5)*D*.45;
                    for(int K=0;K<Steps;++K){
                        const double F=1.-K/double(Steps);
                        Line(PX+DX*F,B+DY*F,PX+IX*F,B+IY*F,C,1.8);
                    }
                }
            }
        }
    }
    void LaunchButton(double A,double B,double Width,double Height,const FString& Label,EHot Action){
        const bool Over=Hover(A,B,Width,Height);
        const auto C=Over?White:Aqua;
        Fade(A,B,Width,Height,Over?White:Lime,C,true);
        Box(A,B,5,Height,Dim(White,.86));
        for(int J=0;J<3;++J)Chevron(A+30+J*9,B+Height*.5,1,10.,Dim(Navy,.18+J*.21),3.6);
        Text(Label,A+72,B+Height*.5-16.,25,Navy,0,true);
        Cap(A+Width-94,B+Height*.5-15.,73.,TEXT("Enter"),true,30.);
        Hotspot(A,B,Width,Height,Action,0);
    }
    void Button(double A,double B,double Width,const FString& Str,EHot Action,bool Main=false,int Arg=0){
        const bool Over=Hover(A,B,Width,52);
        const Color Bg=Main?Over?White:Aqua:Over?Ink(0x2b4852):Ink(0x1e313a);
        if(Main)Fade(A,B,Width,52,Over?White:Lime,Bg,true);
        else{
            Box(A,B,Width,52,Bg);
            Outline(A,B,Width,52,Over?Dim(Aqua,.55):Dim(White,.15),1.);
        }
        Center(Str,A+Width*.5,B+13,20,Main?Navy:White,true);
        Hotspot(A,B,Width,52,Action,Arg);
    }
    void Badge(double A,double B){
        for(int D:{-1,1}){
            Line(A,B-14,A+24*D,B+4,Aqua,4);
            Line(A,B-4,A+16*D,B+8,Aqua,3);
            Line(A,B+6,A+7*D,B+11,Aqua,2);
        }
    }
    void Hangar();
    void Briefing(double A,double B,double D,double Height);
    void Mission();
    void Scorecard();
    void RouteHints();
    void MissionIcon(double A,double B,int Mode,Color C,double Size=20.);
    void Schemes(double A,double B,double Width);
    void Gains(double A,double B,double Width,const std::string& Field);
    void Instructor();
    void Notice();
    void WeaponIcon(double A,double B,double D,air::Weapon Id,Color C);
    void PlaneIcon(double A,double B,double D,int Kind,Color C);
    void Texture(UTexture2D* Image,double A,double B,double Width,double Height,double Alpha=1.,double Crop=1.){
        if(Image)Hud->DrawTexture(Image,float(A*S),float(B*S),float(Width*S),float(Height*S),
            float((1.-Crop)*.5),float((1.-Crop)*.5),float(Crop),float(Crop),Dim(FLinearColor::White,Alpha),BLEND_Translucent,1.f,false);
    }
    void Menu();
    void Overlay();
    void Guide();
    void Debrief();
    void Map(bool Large);
    void Compass();
    void Readouts();
    void Exercise();
    void Gunner();
    void Targeting();
    void Sight(double A,double B);
    void Threat();
    void Observer();
    void Flight();
};
} // namespace air_ui
