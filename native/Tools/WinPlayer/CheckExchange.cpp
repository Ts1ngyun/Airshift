// macOS data-only check for the portable components. No Windows app is started.
#include "ModelIO.h"
#include "PaintFormat.h"
#include <iostream>
#include <ImageIO/ImageIO.h>
#include <CoreGraphics/CoreGraphics.h>
namespace air_model {
Image decodeTexture(const Blob& data,size_t budget,unsigned maxSide,bool opaque){
    auto d=CFDataCreate(nullptr,data.data(),data.size());
    auto source=CGImageSourceCreateWithData(d,nullptr);CFRelease(d);
    ensure(source,"ImageIO");auto image=CGImageSourceCreateImageAtIndex(source,0,nullptr);CFRelease(source);
    ensure(image,"bitmap");
    Image out;out.width=CGImageGetWidth(image);out.height=CGImageGetHeight(image);
    auto len=out.width*out.height*4;ensure(len<=budget&&out.width<=maxSide&&out.height<=maxSide,"dimensions");
    out.rgba.resize(len);
    auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx=CGBitmapContextCreate(out.rgba.data(),out.width,out.height,8,4*out.width,space,
                                   kCGImageAlphaPremultipliedLast|CGBitmapInfo(kCGBitmapByteOrder32Big));CGColorSpaceRelease(space);
    ensure(ctx,"Context");CGContextDrawImage(ctx,CGRectMake(0,0,out.width,out.height),image);
    CGContextRelease(ctx);CGImageRelease(image);
    return out;
}
}
struct Layer {
    double dx,dy,size,angle,opacity;bool uFlip,vFlip,active;
    bool valid()const{return std::abs(dx)<=1.25&&std::abs(dy)<=1.25&&size>=.025&&size<=3.&&
                         std::abs(angle)<=180.&&opacity>=0.&&opacity<=1.;}
};
struct Design {bool link;std::array<Layer,6> layer;};
int main(int argc,char** argv){
    using namespace air_model;
    try{
        ensure(argc==3,"usage: CheckExchange fixtures output");
        fs::path source(argv[1]),home(argv[2]);fs::create_directories(home);
        for(auto name:{"场地.obj","场地.gltf","场地.glb","inline.gltf","flat.obj","场地.fbx"}){
            if(!fs::exists(source/name)&&string(name)=="场地.fbx")continue;
            ImportSummary summary;auto map=importMesh(source/name,{},summary);
            ensure(summary.faces==2&&summary.missing==0,"fixture import failed");
            if(string(name).starts_with("场地.")&&string(name)!="场地.fbx")ensure(map->textures.size()==1,"missing texture");
            auto plan=air_packs::doc::metadata(*map);
            plan["mapName"]="测试地图";
            plan["routes"].push_back({{"unit","aa"},{"speedKmh",30.},{"respawnSeconds",8},{"headingDegrees",37.},
                {"loop",false},{"points",J::array({{5.,20.,3.},{8.,40.,4.}})}});
            auto changed=update(map,plan);
            auto saved=saveProject(home,*changed);
            ensure(encode(*saved)==encode(*changed)&&saved->routes.at(0).points.size()==2,"AIRMAP01 round-trip");
            std::cout<<name<<" mesh + plan + AIRMAP01 OK\n";
        }
        for(auto name:{"invalid.obj","bad.glb","escape.gltf","url.gltf","alias.gltf","overflow.gltf","cycle.gltf"}){
            ImportSummary summary;bool denied=false;
            try{importMesh(source/name,{},summary);}catch(const std::runtime_error&){denied=true;}
            ensure(denied,"bad model accepted");std::cout<<name<<" rejected\n";
        }
        auto original=air_packs::doc::bytes(source/"sample.airpaint",32*MiB);
        Blob pic;Design style{};auto id=air_paint::Reader(original).decode(style,pic);
        ensure(id=="jet"&&style.layer[0].active&&style.layer[1].angle==-30&&style.link,"paint fields");
        auto result=air_paint::Writer{}.encode(style,id,pic);
        air_packs::saveText(home/"roundtrip.airpaint",string(reinterpret_cast<const char*>(result.data()),result.size()));
        std::cout<<"Airshift Paint OK\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
