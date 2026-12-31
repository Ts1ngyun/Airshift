// Windows desktop glue. The world, camera and inputs remain in Source/Airshift.
#pragma once
#include "Sim/RangeSession.h"
#include "Sim/Panel.h"
#include "Sim/AirShadow.h"
#include "Sim/Showroom.h"
#include "Sim/Settings.h"
#include "Sim/Chart.h"
#include "Sim/Hangar.h"
#include "Sim/Courses.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <map>
#include <memory>
#include <utility>
#include <vector>
#include <set>
#include <stdexcept>
#include <chrono>
#include <functional>
#include <optional>
#include <mutex>
#include <thread>
#include <unordered_map>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <commctrl.h>
#include <d3d11.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <mmsystem.h>
#include <xinput.h>
#include "../Desktop/MapReader.h"
#undef TEXT
#undef DrawText
#undef DrawIcon
#undef LoadImage
#undef PlaySound
#undef near
#undef far
#undef small
#undef interface
#undef Yield
#undef GetObject
#undef MemoryBarrier
#undef GetCurrentTime
#undef IGNORE
#undef OPAQUE
#undef TRANSPARENT
#undef RGB
#undef DELETE
#undef MessageBox
#undef GetMessage
#undef CreateWindow
#undef CreateFont
#undef LoadMenu
#undef DrawState
#undef MoveFile
#undef ERROR
#undef min
#undef max
#undef Help
#undef GetClassName
#undef SendMessage
using namespace air;
using std::string;
using std::wstring;
namespace fs=std::filesystem;
template<class T> using Com=Microsoft::WRL::ComPtr<T>;
using Tex=Com<ID3D11ShaderResourceView>;
using Buffer=Com<ID3D11Buffer>;
struct alignas(16) F4 {float x=0,y=0,z=0,w=0;};
static F4 vec(Vec3 v,double w=0){return {float(v.x),float(v.y),float(v.z),float(w)};}
static void check(bool flag,const string& msg){if(!flag)throw std::runtime_error(msg);}
static void dx(HRESULT hr,const string& stage){
    if(FAILED(hr)){
        char code[20];std::snprintf(code,sizeof(code)," (0x%08lX)",(unsigned long)hr);
        throw std::runtime_error(stage+code);
    }
}
static wstring wide(std::string_view text){
    if(text.empty())return {};
    const int n=MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),nullptr,0);
    wstring out(n,L' ');MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),out.data(),n);return out;
}
static string narrow(std::wstring_view text){
    if(text.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);
    string out(n,' ');WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),out.data(),n,nullptr,nullptr);return out;
}
static string pathText(const fs::path& p){return narrow(p.native());}
static double secondsNow(){
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}
static HWND mainWindow=nullptr;
static std::optional<string> renameDialog(const string& initial);
static Com<IWICImagingFactory> wic;
static void startImages(){
    dx(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(wic.GetAddressOf())),"Windows 图像组件");
}
struct Image {
    UINT w=0,h=0;
    std::vector<unsigned char> bytes;
    void read(const fs::path& file,bool ui=false,int maxSide=8192){
        Com<IWICBitmapDecoder> decoder;
        dx(wic->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder),"读取 "+pathText(file.filename()));
        Com<IWICBitmapFrameDecode> frame;dx(decoder->GetFrame(0,&frame),"图片帧");
        dx(frame->GetSize(&w,&h),"图片尺寸");
        check(w&&h&&w<=UINT(maxSide)&&h<=UINT(maxSide),"图片超过支持的分辨率。");
        Com<IWICFormatConverter> conv;dx(wic->CreateFormatConverter(&conv),"图片转换");
        dx(conv->Initialize(frame.Get(),ui?GUID_WICPixelFormat32bppPBGRA:GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone,nullptr,0.,WICBitmapPaletteTypeCustom),"解码图片");
        bytes.resize(size_t(w)*h*4);
        dx(conv->CopyPixels(nullptr,w*4,UINT(bytes.size()),bytes.data()),"读取像素");
    }
    void write(const fs::path& file) const{
        Com<IWICStream> stream;dx(wic->CreateStream(&stream),"图像流");
        dx(stream->InitializeFromFilename(file.c_str(),GENERIC_WRITE),"写入截图");
        Com<IWICBitmapEncoder> enc;dx(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc),"PNG");
        dx(enc->Initialize(stream.Get(),WICBitmapEncoderNoCache),"PNG 编码器");
        Com<IWICBitmapFrameEncode> out;dx(enc->CreateNewFrame(&out,nullptr),"PNG 帧");
        dx(out->Initialize(nullptr),"初始化 PNG");dx(out->SetSize(w,h),"PNG 尺寸");
        auto fmt=GUID_WICPixelFormat32bppBGRA;dx(out->SetPixelFormat(&fmt),"PNG 格式");
        check(fmt==GUID_WICPixelFormat32bppBGRA&&bytes.size()==size_t(w)*h*4,"截图格式");
        dx(out->WritePixels(h,w*4,UINT(bytes.size()),const_cast<BYTE*>(bytes.data())),"写入像素");
        dx(out->Commit(),"保存帧");dx(enc->Commit(),"保存 PNG");
    }
};
