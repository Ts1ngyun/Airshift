// Off-screen Canvas adapter. The draw lists come from the shipping HUD sources.
// AppKit font metrics and tone mapping differ slightly from Windows and Slate.
#pragma once
#include "Sim/Settings.h"
#include "Sim/Chart.h"
#include "Sim/ReplayDirector.h"
#include "Sim/Hangar.h"
#include "Sim/Courses.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <array>
#define AIRSHIFT_METAL_CANVAS 1
#define TEXT(x) x
#define UTF8_TO_TCHAR(x) x
namespace inspection {
using uint8=std::uint8_t;
using uint32=std::uint32_t;
using int32=std::int32_t;
using TCHAR=char;
struct FString {
    std::string value;
    bool verbatim=false;
    FString()=default;
    FString(const char* t):value(t?t:""){}
    FString(std::string s):value(std::move(s)){}
    bool IsEmpty() const{return value.empty();}
    std::string displayed()const{return verbatim||!air_copy::book.active()?value:air_copy::book.render(value);}
    int Len() const{return int([NS(displayed()) length]);}
    static FString FromInt(int i){return std::to_string(i);}
    template<class...T> static FString Printf(const char* fmt,T...args){
        char buffer[512];int n=snprintf(buffer,sizeof(buffer),fmt,args...);
        check(n>=0&&n<int(sizeof(buffer)),"invalid display string");
        return buffer;
    }
    FString& operator+=(const FString& other){value+=other.value;verbatim|=other.verbatim;return *this;}
    friend FString operator+(FString a,const FString& b){a+=b;return a;}
};
inline FString FlightString(const std::string& s){return s;}
inline FString PilotString(const std::string& s){FString value(s);value.verbatim=true;return value;}
struct FColor {uint8 r,g,b;};
struct FLinearColor {
    CGFloat R,G,B,A;
    static FLinearColor FromSRGBColor(FColor t){return {t.r/255.,t.g/255.,t.b/255.,1.};}
    static const FLinearColor White;
    NSColor* color()const{return [NSColor colorWithSRGBRed:R green:G blue:B alpha:A];}
};
inline const FLinearColor FLinearColor::White={1.,1.,1.,1.};
struct FVector2D {
    double X,Y;
    FVector2D operator+(FVector2D a)const{return {X+a.X,Y+a.Y};}
    FVector2D operator-(FVector2D a)const{return {X-a.X,Y-a.Y};}
    FVector2D operator*(double scale)const{return {X*scale,Y*scale};}
};
struct FMath {static int RoundToInt(double x){return int(std::floor(x+.5));}};
template <typename T> struct TArray : std::vector<T> {
    bool Contains(const T& val)const{return std::find(this->begin(),this->end(),val)!=this->end();}
    void Add(T val){this->push_back(val);}
    int Num()const{return int(this->size());}
};
struct UTexture2D {
    NSImage* img=nil;
    int GetSizeX()const{return int(img.size.width);}
    int GetSizeY()const{return int(img.size.height);}
    void load(const fs::path& path){
        img=[[NSImage alloc] initWithContentsOfFile:NS(path.string())];
        check(img!=nil,"read "+path.string());
    }
    void pixels(const std::vector<uint32>& source,int side){
        auto* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:side pixelsHigh:side bitsPerSample:8
              samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
              bitmapFormat:NSBitmapFormatAlphaNonpremultiplied bytesPerRow:side*4 bitsPerPixel:32];
        check(source.size()==size_t(side)*side,"map size");
        memcpy(rep.bitmapData,source.data(),source.size()*4);
        img=[[NSImage alloc] initWithSize:NSMakeSize(side,side)];
        [img addRepresentation:rep];
    }
};
struct FWorld {
    air::Chart MapData;
    int mapVariant=-1;
    UTexture2D chart,radar,aa,lock;
    std::array<UTexture2D,21> artwork;
    UTexture2D* Deck(int n){return n>=0&&n<21?&artwork[n]:nullptr;}
    UTexture2D* Radar=&radar;
    UTexture2D* Chart=&chart;
    UTexture2D* LossAA=&aa;
    UTexture2D* LossLock=&lock;
    void update(const air::Camera& c,const air::RangeSession& g,const fs::path& content){
        if(MapData.atlas.empty()){
            for(int n=0;n<21;n++){
                char path[64]{};snprintf(path,sizeof(path),"Flight/Textures/Deck%02d.png",n);
                if(fs::is_regular_file(content/path))artwork[n].load(content/path);
            }

            aa.load(content/"Flight/Textures/aaqu.jpg");lock.load(content/"Flight/Textures/ddlx.png");
        }
        if(mapVariant!=g.terrain.variant()||MapData.atlas.empty()){
            mapVariant=g.terrain.variant();
            MapData.stamp=-1.;
            MapData.atlas=g.mapImage(air::Chart::atlasSide);
            chart.pixels(MapData.atlas,air::Chart::atlasSide);
        }
        if(MapData.update(c,g.ord.time,g.opt.mapRadius(),g.opt.mapNorth,std::max(g.terrain.extentX,g.terrain.extentY),g.terrain.personal().get()))
            radar.pixels(MapData.disc,air::Chart::side);
    }
};
struct UCanvas {int SizeX,SizeY;};
inline constexpr int BLEND_Translucent=1;
struct AAirshiftHUD {
    UCanvas canvas;
    CGContextRef context;
    NSGraphicsContext* parent;
    std::vector<std::pair<std::string,NSRect>> texts;
    int items=0;
    AAirshiftHUD(NSBitmapImageRep* img):canvas{int(img.pixelsWide),int(img.pixelsHigh)}{
        [NSGraphicsContext saveGraphicsState];
        parent=[NSGraphicsContext graphicsContextWithBitmapImageRep:img];
        context=parent.CGContext;
        CGContextSaveGState(context);
        CGContextTranslateCTM(context,0,canvas.SizeY);
        CGContextScaleCTM(context,1,-1);
        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:context flipped:YES]];
        CGContextSetShouldAntialias(context,true);
        CGContextSetInterpolationQuality(context,kCGInterpolationHigh);
    }
    ~AAirshiftHUD(){CGContextRestoreGState(context);[NSGraphicsContext restoreGraphicsState];}
    UCanvas* FlightCanvas(){return &canvas;}
    void DrawRect(FLinearColor c,float x,float y,float w,float h){
        ++items;
        CGContextSetRGBFillColor(context,c.R,c.G,c.B,c.A);
        CGContextFillRect(context,CGRectMake(x,y,w,h));
    }
    void DrawLine(float a,float b,float x,float y,FLinearColor c,float thickness){
        ++items;
        CGContextSetRGBStrokeColor(context,c.R,c.G,c.B,c.A);
        CGContextSetLineWidth(context,thickness);
        CGContextBeginPath(context);CGContextMoveToPoint(context,a,b);CGContextAddLineToPoint(context,x,y);CGContextStrokePath(context);
    }
    void DrawTexture(UTexture2D* tex,float x,float y,float w,float h,float u,float v,float du,float dv,FLinearColor c,int,float,bool){
        ++items;
        const auto size=tex->img.size;
        const auto src=NSMakeRect(u*size.width,(1.-v-dv)*size.height,du*size.width,dv*size.height);
        [tex->img drawInRect:NSMakeRect(x,y,w,h) fromRect:src operation:NSCompositingOperationSourceOver
            fraction:c.A respectFlipped:YES hints:nil];
    }
    void gradient(double x,double y,double w,double h,FLinearColor a,FLinearColor b,bool horizontal) {
        ++items;
        const CGFloat points[]={a.R,a.G,a.B,a.A,b.R,b.G,b.B,b.A};
        const CGFloat stops[]={0.,1.};
        auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto gradientRef=CGGradientCreateWithColorComponents(space,points,stops,2);
        CGContextSaveGState(context);
        CGContextClipToRect(context,CGRectMake(x,y,w,h));
        CGContextDrawLinearGradient(context,gradientRef,CGPointMake(x,y),CGPointMake(x+(horizontal?w:0.),y+(horizontal?0.:h)),0);
        CGContextRestoreGState(context);
        CGGradientRelease(gradientRef);CGColorSpaceRelease(space);
    }
    double text(const FString& s,double x,double y,double size,FLinearColor c,double align,bool bold,bool shade){
        ++items;
        const auto caption=s.displayed();
        NSString* str=NS(caption);
        const auto weight=bold?(size>34?NSFontWeightHeavy:size>19?NSFontWeightBold:NSFontWeightSemibold):NSFontWeightRegular;
        auto* font=[NSFont systemFontOfSize:std::max(8.,size) weight:weight];
        NSDictionary* attrs=@{NSFontAttributeName:font,NSForegroundColorAttributeName:c.color()};
        NSSize dim=[str sizeWithAttributes:attrs];
        NSPoint at=NSMakePoint(std::round(x-align*dim.width),std::round(y));
        check(std::isfinite(at.x+at.y+size),"non-finite text location");
        texts.emplace_back(caption,NSMakeRect(at.x,at.y,dim.width,dim.height));
        if(shade){
            auto* black=[NSColor colorWithSRGBRed:.01 green:.045 blue:.06 alpha:.76];
            [str drawAtPoint:NSMakePoint(at.x+1,at.y+1) withAttributes:@{NSFontAttributeName:font, NSForegroundColorAttributeName:black}];
        }
        [str drawAtPoint:at withAttributes:attrs];
        return dim.width;
    }
    void audit(const std::string& label){
        for(size_t i=0;i<texts.size();++i){
            const NSRect box=texts[i].second;
            if(box.origin.x<-.5||box.origin.y<-.5||NSMaxX(box)>canvas.SizeX+.5||NSMaxY(box)>canvas.SizeY+.5)
                std::cerr<<"[bounds] "<<label<<" "<<texts[i].first<<"\n";
            for(size_t j=0;j<i;++j){
                const auto overlap=NSIntersectionRect(box,texts[j].second);
                if(overlap.size.width>2.5&&overlap.size.height>.33*box.size.height)
                    std::cerr<<"[overlap] "<<label<<": "<<texts[j].first<<" + "<<texts[i].first<<"\n";
            }
        }
    }
};
} // namespace inspection
