// WIC is local to the calling thread. A worker never touches the D3D device.
#pragma once
#include "Renderer.h"
#include "PaintFormat.h"
#include "../MacPreview/DeckState.h"
namespace air_livery {
using air_packs::M;
using air_packs::require;
using air_paint::Bytes;
inline fs::path document(const fs::path& home,int k){return home/"Liveries"/(string(keys[k])+".airpaint");}
inline Image decodePNG(const Bytes& blob){
    const auto* p=blob.data();const size_t size=blob.size();
#include "PngChecks.inl"
    auto init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    require(SUCCEEDED(init)||init==RPC_E_CHANGED_MODE,"无法初始化图像组件。");
    struct Scope {bool stop;~Scope(){if(stop)CoUninitialize();}} scope{SUCCEEDED(init)};
    Com<IWICImagingFactory> factory;
    dx(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)),"载具图像组件");
    Com<IWICStream> stream;dx(factory->CreateStream(&stream),"涂装数据");
    dx(stream->InitializeFromMemory(const_cast<BYTE*>(p),DWORD(size)),"涂装图像");
    Com<IWICBitmapDecoder> decoder;
    dx(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder),"读取涂装");
    UINT frames=0;dx(decoder->GetFrameCount(&frames),"涂装图层");require(frames==1,"请使用单张 PNG。");
    Com<IWICBitmapFrameDecode> frame;dx(decoder->GetFrame(0,&frame),"读取涂装像素");
    Image out;dx(frame->GetSize(&out.w,&out.h),"涂装尺寸");
    require(w==out.w&&h==out.h,"涂装尺寸不一致。");
    Com<IWICBitmapSource> pixels;dx(WICConvertBitmapSource(GUID_WICPixelFormat32bppRGBA,frame.Get(),&pixels),"涂装格式");
    out.bytes.resize(w*h*4);dx(pixels->CopyPixels(nullptr,4*w,UINT(out.bytes.size()),out.bytes.data()),"涂装解码");
    for(size_t i=3;i<out.bytes.size();i+=4)if(out.bytes[i])return out;
    throw std::runtime_error("图片没有可见像素。");
}
inline Bytes cleanPNG(const Image& image){
    const auto w=image.w,h=image.h;
    require(w&&w<=2048&&h&&h<=2048&&image.bytes.size()==w*h*4,"请选择最长边不超过 2048 的图片。");
    Bytes out{137,80,78,71,13,10,26,10};
    auto append=[](Bytes& b,uint32_t u){for(int k=3;k>=0;k--)b.push_back(uint8_t(u>>(8*k)));};
    auto chunk=[&](const char* name,const Bytes& data){
        append(out,uint32_t(data.size()));auto base=out.size();out.insert(out.end(),name,name+4);
        out.insert(out.end(),data.begin(),data.end());append(out,uint32_t(crc32(0,out.data()+base,uInt(data.size()+4))));
    };
    Bytes ihdr;append(ihdr,w);append(ihdr,h);ihdr.insert(ihdr.end(),{8,6,0,0,0});chunk("IHDR",ihdr);
    Bytes rows((w*4+1)*h);
    for(size_t k=0;k<h;++k)memcpy(rows.data()+k*(w*4+1)+1,image.bytes.data()+k*w*4,w*4);
    // Stored DEFLATE blocks. The shared desktop zlib contains only its
    // inflater and checksums. Even at 2048x2048 the PNG stays below 17 MiB.
    Bytes packed{0x78,0x01};packed.reserve(rows.size()+4096);
    for(size_t off=0;off<rows.size();){
        const uint16_t n=uint16_t(std::min<size_t>(65535,rows.size()-off));
        packed.push_back(off+n==rows.size()?1:0);
        for(auto len:{n,uint16_t(~n)}){packed.push_back(uint8_t(len));packed.push_back(uint8_t(len>>8));}
        packed.insert(packed.end(),rows.begin()+off,rows.begin()+off+n);off+=n;
    }
    append(packed,uint32_t(adler32(1,rows.data(),uInt(rows.size()))));
    chunk("IDAT",packed);chunk("IEND",{});return out;
}
inline std::shared_ptr<Picture> picture(Preview& video,Bytes png){
    auto img=decodePNG(png);auto p=std::make_shared<Picture>();
    p->png=std::move(png);p->ratio=double(img.w)/img.h;
    p->pixels=video.rgba(img.w,img.h,img.bytes.data());return p;
}
inline Design read(Preview& video,const fs::path& file,int k){
    require(air_packs::plain(file),"请选择本地涂装。");
    auto blob=air_packs::doc::bytes(file,27*M);Bytes png;Design d;
    auto body=air_paint::Reader(blob).decode(d,png);
    require(body==keys[k],"此涂装的车型与当前车型不同。");
    d.art=picture(video,std::move(png));return d;
}
inline void load(Preview& video,const fs::path& home){
    auto& bank=video.livery;
    for(int i=0;i<fleet;i++){
        try{
            bank.issue[i]=false;
            auto p=document(home,i);
            if(!fs::exists(p)){bank.active[i]={};continue;}
            require(air_packs::plain(p.parent_path(),true),"涂装文件夹不可用。");
            bank.apply(video.gpu.Get(),video.models,i,read(video,p,i));
        }catch(...){bank.issue[i]=true;bank.active[i]={};}
    }
}
inline void save(Preview& video,const fs::path& home,int k,Design d){
    auto p=document(home,k);
    air_packs::prepare(p.parent_path());
    if(d.art){
        auto blob=air_paint::Writer{}.encode(d,keys[k],d.art->png);
        air_packs::saveText(p,string(reinterpret_cast<char*>(blob.data()),blob.size()));
    }else if(air_packs::plain(p))fs::remove(p);
    video.livery.apply(video.gpu.Get(),video.models,k,std::move(d));
    video.livery.issue[k]=false;
}
}
namespace air_workshop {
void downloadCancellable(const string&,const fs::path&,uint64_t,const Progress&,const std::atomic_bool*);
inline string checkPaint(const fs::path& file){
    auto blob=air_packs::doc::bytes(file,27*M);air_paint::Bytes png;air_livery::Design d;
    string id=air_paint::Reader(blob).decode(d,png);
    require(vehicle(id),"未知载具。");air_livery::decodePNG(png);return id;
}
}
