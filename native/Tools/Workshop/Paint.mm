// MIT. The workshop uses the same six projection faces as the livery editor.
// Validate before the image can reach the game, including in a headless CLI.
#include "Apple.h"
#include "Workshop.h"
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include <cmath>
namespace air_workshop {
namespace {
template<class T> struct Ref {
    T p;
    ~Ref(){if(p)CFRelease(p);}
};
void checkPNG(NSData* image){
    const auto* p=static_cast<const unsigned char*>(image.bytes);
    const size_t size=image.length;
    require(size>44&&size<27*M-65536&&!memcmp(p,"\x89PNG\r\n\x1a\n",8),"请使用编辑器保存的 PNG 涂装。");
    // Allow only a single raster, its palette, and standard colour metadata.
    // Reject author metadata, text, animation, or data after IEND.
    bool done=false,hasSize=false;
    uint32_t w=0,h=0;
    auto number=[](const unsigned char* b){return uint32_t(b[0])<<24|uint32_t(b[1])<<16|uint32_t(b[2])<<8|b[3];};
    size_t chunks=0;
    for(size_t offset=8;offset<size;){
        require(!done&&size-offset>=12&&++chunks<=65536,"PNG 结构不正确。");
        const size_t n=number(p+offset);
        const std::string_view name(reinterpret_cast<const char*>(p+offset+4),4);
        require(n<=size-offset-12&&uint32_t(crc32(0,p+offset+4,uInt(n+4)))==number(p+offset+8+n),"PNG 校验失败。");
        if(offset==8){
            require(name=="IHDR"&&n==13,"涂装图像头损坏。");
            w=number(p+offset+8);h=number(p+offset+12);
            require(w&&h&&w<=2048&&h<=2048,"涂装最长边不能超过 2048 像素。");
        }else if(name=="eXIf"){
            // ImageIO adds this canonical TIFF record even to brand-new
            // sRGB bitmaps. Permit only these three fields with values
            // derived entirely from IHDR. No camera, GPS, author or text.
            std::array<unsigned char,68> srgb{
                77,77,0,42,0,0,0,8,0,1,135,105,0,4,0,0,0,1,0,0,0,26,0,0,0,0,0,3,
                160,1,0,3,0,0,0,1,0,1,0,0,160,2,0,4,0,0,0,1,0,0,0,0,
                160,3,0,4,0,0,0,1,0,0,0,0,0,0,0,0};
            for(int i=0;i<4;++i){
                srgb[51-i]=static_cast<unsigned char>(w>>(8*i));
                srgb[63-i]=static_cast<unsigned char>(h>>(8*i));
            }
            require(!hasSize&&n==srgb.size()&&!memcmp(p+offset+8,srgb.data(),n),"图片含额外 EXIF 字段，请在涂装编辑器中重新保存。");
            hasSize=true;
        }else if(name=="IEND"){require(n==0,"PNG 结束标记错误。");done=true;}
        else require(name=="IDAT"||name=="PLTE"||name=="tRNS"||name=="gAMA"||name=="cHRM"||
                     name=="sRGB"||name=="pHYs"||name=="cICP"||name=="sBIT"||name=="bKGD"||
                     (name=="iCCP"&&n<128*1024),"图片带有额外信息，请从本机涂装编辑器重新保存。");
        offset+=12+n;
    }
    require(done,"涂装图片被截断。");
    Ref<CGImageSourceRef> input{CGImageSourceCreateWithData((__bridge CFDataRef)image,nullptr)};
    require(input.p&&CGImageSourceGetCount(input.p)==1&&CGImageSourceGetStatus(input.p)==kCGImageStatusComplete,
            "涂装图片无法读取。");
    Ref<CGImageRef> pixels{CGImageSourceCreateImageAtIndex(input.p,0,nullptr)};
    require(pixels.p&&CGImageGetWidth(pixels.p)==w&&CGImageGetHeight(pixels.p)==h,"涂装图片尺寸无效。");
    std::vector<unsigned char> rgba(4*w*h);
    Ref<CGColorSpaceRef> color{CGColorSpaceCreateWithName(kCGColorSpaceSRGB)};
    Ref<CGContextRef> ctx{CGBitmapContextCreate(rgba.data(),w,h,8,w*4,color.p,
        CGBitmapInfo(kCGImageAlphaPremultipliedLast)|CGBitmapInfo(kCGBitmapByteOrder32Big))};
    require(ctx.p,"无法校验涂装像素。");
    CGContextDrawImage(ctx.p,CGRectMake(0,0,w,h),pixels.p);
    require(CGImageSourceGetStatusAtIndex(input.p,0)==kCGImageStatusComplete,"涂装图片数据损坏。");
    for(size_t k=3;k<rgba.size();k+=4)if(rgba[k])return;
    throw std::runtime_error("涂装里没有可见像素。");
}
bool flag(id obj){return obj&&CFGetTypeID((__bridge CFTypeRef)obj)==CFBooleanGetTypeID();}
bool numeric(id obj){return [obj isKindOfClass:NSNumber.class]&&!flag(obj)&&std::isfinite([obj doubleValue]);}
}
std::string checkPaint(const fs::path& path){
    @autoreleasepool {
        auto data=readFile(path,27*M);
        auto* raw=[NSData dataWithBytes:data.data() length:data.size()];
        NSPropertyListFormat fmt{};
        NSDictionary* root=[NSPropertyListSerialization propertyListWithData:raw options:NSPropertyListImmutable
                                 format:&fmt error:nil];
        require(fmt==NSPropertyListBinaryFormat_v1_0&&[root isKindOfClass:NSDictionary.class]&&root.count==6&&
                [root[@"format"] isEqual:@"Airshift Paint"]&&numeric(root[@"version"])&&[root[@"version"] isEqual:@1]&&
                [root[@"body"] isKindOfClass:NSString.class]&&[root[@"image"] isKindOfClass:NSData.class]&&
                flag(root[@"linked"]),"请选择有效的 .airpaint。");
        NSString* body=root[@"body"];
        const char* utf8=body.UTF8String;
        require(utf8&&vehicle(utf8)&&[body lengthOfBytesUsingEncoding:NSUTF8StringEncoding]==strlen(utf8),"未知载具。");
        NSArray* faces=root[@"faces"];
        require([faces isKindOfClass:NSArray.class]&&faces.count==6,"涂装应有六个投影面。");
        for(NSArray* f in faces){
            require([f isKindOfClass:NSArray.class]&&f.count==8,"涂装参数不完整。");
            for(int j=0;j<8;j++)require(j<5?numeric(f[j]):flag(f[j]),"涂装参数格式无效。");
            auto v=[&](int i){return [f[i] doubleValue];};
            require(std::abs(v(0))<=1.25&&std::abs(v(1))<=1.25&&v(2)>=.025&&v(2)<=3.&&
                    std::abs(v(3))<=180.&&v(4)>=0.&&v(4)<=1.,"涂装参数超出编辑器范围。");
        }
        checkPNG(root[@"image"]);
        return string(utf8);
    }
}
}
