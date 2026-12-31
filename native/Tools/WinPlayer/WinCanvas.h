// Retain the desktop Canvas draw list, with a single premultiplied GPU overlay.
#pragma once
#include "Platform.h"
#include "../MacPreview/DeckLanguage.h"
#include "WinHudTypes.inl"
namespace inspection {
struct AAirshiftHUD {
    UCanvas canvas{};
    Com<ID2D1Factory> factory;
    Com<IDWriteFactory> fonts;
    Com<ID2D1RenderTarget> rt;
    Com<ID2D1SolidColorBrush> brush;
    std::map<int,Com<IDWriteTextFormat>> formats;
    std::wstring family=L"Microsoft YaHei UI";
    uint64_t generation=0;
    unsigned items=0;
    void start(){
        dx(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()),"Direct2D");
        dx(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
             reinterpret_cast<IUnknown**>(fonts.GetAddressOf())),"DirectWrite");
        Com<IDWriteFontCollection> list;
        if(SUCCEEDED(fonts->GetSystemFontCollection(&list))){
            for(auto name:{L"Microsoft YaHei UI",L"Microsoft YaHei",L"PingFang SC",L"SimHei",L"Segoe UI"}){
                BOOL found=FALSE;UINT32 n=0;
                if(SUCCEEDED(list->FindFamilyName(name,&n,&found))&&found){family=name;break;}
            }
        }
    }
    void set(ID3D11Texture2D* texture,int w,int h){
        canvas={w,h};++generation;brush.Reset();rt.Reset();
        Com<IDXGISurface> surface;
        dx(texture->QueryInterface(IID_PPV_ARGS(surface.GetAddressOf())),"界面交换缓冲");
        auto p=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        dx(factory->CreateDxgiSurfaceRenderTarget(surface.Get(),&p,&rt),"创建 HUD 图层");
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        dx(rt->CreateSolidColorBrush(D2D1::ColorF(1.f,1.f,1.f,1.f),&brush),"界面画笔");
    }
    void begin(){items=0;rt->BeginDraw();rt->Clear(D2D1::ColorF(0.f,0.f,0.f,0.f));}
    void finish(){dx(rt->EndDraw(),"绘制训练信息");}
    UCanvas* FlightCanvas(){return &canvas;}
    static D2D1_COLOR_F ink(FLinearColor c){return D2D1::ColorF(float(c.R),float(c.G),float(c.B),float(c.A));}
    ID2D1SolidColorBrush* color(FLinearColor c){brush->SetColor(ink(c));return brush.Get();}
    void DrawRect(FLinearColor c,float x,float y,float w,float h){
        ++items;rt->FillRectangle(D2D1::RectF(x,y,x+w,y+h),color(c));
    }
    void DrawLine(float a,float b,float x,float y,FLinearColor c,float thickness){
        ++items;rt->DrawLine({a,b},{x,y},color(c),thickness);
    }
    void DrawTexture(UTexture2D* tex,float x,float y,float w,float h,float u,float v,float du,float dv,
                     FLinearColor c,int,float,bool){
        if(!tex)return;
        auto bitmap=tex->forTarget(rt.Get(),generation);if(!bitmap)return;
        ++items;
        auto a=float(tex->GetSizeX()),b=float(tex->GetSizeY());
        auto src=D2D1::RectF(a*u,b*v,a*(u+du),b*(v+dv));
        rt->DrawBitmap(bitmap,D2D1::RectF(x,y,x+w,y+h),float(c.A),D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,src);
    }
    void gradient(double x,double y,double w,double h,FLinearColor a,FLinearColor b,bool horizontal){
        ++items;
        D2D1_GRADIENT_STOP stops[]={{0,ink(a)},{1,ink(b)}};
        Com<ID2D1GradientStopCollection> list;
        dx(rt->CreateGradientStopCollection(stops,2,D2D1_GAMMA_2_2,D2D1_EXTEND_MODE_CLAMP,&list),"渐变");
        Com<ID2D1LinearGradientBrush> grad;
        auto pos=D2D1::LinearGradientBrushProperties({float(x),float(y)},
                                                  {float(x+(horizontal?w:0)),float(y+(horizontal?0:h))});
        dx(rt->CreateLinearGradientBrush(pos,list.Get(),&grad),"背景");
        rt->FillRectangle(D2D1::RectF(float(x),float(y),float(x+w),float(y+h)),grad.Get());
    }
    double text(const FString& s,double x,double y,double size,FLinearColor c,double align,bool bold,bool shade){
        auto str=wide(s.displayed());if(str.empty())return 0;
        ++items;
        const int step=std::clamp(int(std::round(size*4)),32,2048);
        auto& f=formats[step*2+int(bold)];
        if(!f){
            dx(fonts->CreateTextFormat(family.c_str(),nullptr,bold?DWRITE_FONT_WEIGHT_BOLD:DWRITE_FONT_WEIGHT_NORMAL,
                   DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,step*.25f,L"zh-CN",&f),"界面字体");
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        Com<IDWriteTextLayout> run;
        dx(fonts->CreateTextLayout(str.c_str(),UINT32(str.size()),f.Get(),32768,2048,&run),"界面排版");
        DWRITE_TEXT_METRICS m{};run->GetMetrics(&m);
        const auto px=float(std::round(x-align*m.widthIncludingTrailingWhitespace));
        const auto py=float(std::round(y-std::max(0.,(m.height-1.26*size)*.5)));
        if(shade)rt->DrawTextLayout({px+1,py+1},run.Get(),color({.01,.045,.06,.76}));
        rt->DrawTextLayout({px,py},run.Get(),color(c));
        return m.widthIncludingTrailingWhitespace;
    }
};
} // namespace inspection
