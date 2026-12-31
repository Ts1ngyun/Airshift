// Imported images are decoded once, orientation-corrected, stripped of
// camera metadata, and packed with each vehicle's own transform set.
// No original path is kept, no URL is fetched, and no asset is overwritten.
#pragma once
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
namespace air_livery {
constexpr size_t maxImageFile=48u<<20,maxDocument=27u<<20,maxImageSide=2048;
template<typename T>struct Owner {
    T handle;
    explicit Owner(T value):handle(value){}
    Owner(const Owner&)=delete;
    Owner& operator=(const Owner&)=delete;
    ~Owner(){if(handle)CFRelease(handle);}
    operator T()const{return handle;}
};
inline NSData* localFile(NSURL* file,size_t cap){
    check(file.isFileURL,"仅支持本机文件");
    NSNumber *size=nil,*regular=nil,*link=nil;
    [file getResourceValue:&regular forKey:NSURLIsRegularFileKey error:nil];
    [file getResourceValue:&link forKey:NSURLIsSymbolicLinkKey error:nil];
    [file getResourceValue:&size forKey:NSURLFileSizeKey error:nil];
    check(regular.boolValue&&!link.boolValue&&size.unsignedLongLongValue,"找不到可读文件");
    check(size.unsignedLongLongValue<=cap,"文件过大，请选 48 MB 以内的图片");
    NSData* bytes=[NSData dataWithContentsOfURL:file options:0 error:nil];
    check(bytes.length&&bytes.length<=cap,"文件读取失败");
    return bytes;
}
inline std::shared_ptr<Picture> decode(Preview& video,NSData* bytes){
    check(bytes.length&&bytes.length<=maxImageFile,"图片数据无效");
    auto props=@{(__bridge NSString*)kCGImageSourceShouldCache:@NO};
    Owner<CGImageSourceRef> input(CGImageSourceCreateWithData((__bridge CFDataRef)bytes,(__bridge CFDictionaryRef)props));
    check(input.handle&&CGImageSourceGetCount(input)>0,"无法识别图片");
    const CFStringRef type=CGImageSourceGetType(input);
    check(type&&(CFEqual(type,CFSTR("public.jpeg"))||CFEqual(type,CFSTR("public.png"))),"仅支持 PNG 或 JPEG 图片");
    NSDictionary* metadata=CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(input,0,nullptr));
    const uint64_t iw=[metadata[(__bridge NSString*)kCGImagePropertyPixelWidth] unsignedLongLongValue];
    const uint64_t ih=[metadata[(__bridge NSString*)kCGImagePropertyPixelHeight] unsignedLongLongValue];
    check(iw&&ih&&iw<=32768&&ih<=32768&&iw*ih<=80000000ull,"图片尺寸过大，请先缩小到 8000 万像素以内");
    auto opts=@{(__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
                (__bridge NSString*)kCGImageSourceCreateThumbnailWithTransform:@YES,
                (__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize:@(maxImageSide),
                (__bridge NSString*)kCGImageSourceShouldCacheImmediately:@YES};
    Owner<CGImageRef> src(CGImageSourceCreateThumbnailAtIndex(input,0,(__bridge CFDictionaryRef)opts));
    check(src.handle,"图片不完整或已经损坏");
    const auto w=CGImageGetWidth(src),h=CGImageGetHeight(src);
    check(w&&h&&w<=maxImageSide&&h<=maxImageSide,"无法缩放图片");
    std::vector<unsigned char> rgba(w*h*4);
    Owner<CGColorSpaceRef> space(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
    Owner<CGContextRef> ctx(CGBitmapContextCreate(rgba.data(),w,h,8,w*4,space,
        CGBitmapInfo(kCGImageAlphaPremultipliedLast)|CGBitmapInfo(kCGBitmapByteOrder32Big)));
    check(ctx.handle,"无法分配图片内存");
    CGContextSetBlendMode(ctx,kCGBlendModeCopy);
    CGContextDrawImage(ctx,CGRectMake(0,0,w,h),src);
    auto output=std::make_shared<Picture>();
    {
        // Encoding a fresh RGB(A) bitmap drops EXIF, GPS and all path fields.
        Owner<CGImageRef> clean(CGBitmapContextCreateImage(ctx));
        check(clean.handle,"无法提取图片");
        NSMutableData* png=[NSMutableData data];
        Owner<CGImageDestinationRef> dest(CGImageDestinationCreateWithData((__bridge CFMutableDataRef)png,
                                                                        CFSTR("public.png"),1,nullptr));
        check(dest.handle,"无法转换图片");
        CGImageDestinationAddImage(dest,clean,nullptr);
        check(CGImageDestinationFinalize(dest)&&png.length&&png.length<maxDocument-65536,"无法保存图片副本");
        output->png=png;
        output->icon=[[NSImage alloc] initWithData:png];
    }
    bool visible=false;
    // Store premultiplied *linear* reflectance. Filtering at the edge of
    // transparent lettering then has no black halo, even at a distance.
    for(size_t k=0;k<w*h;k++){
        auto* pix=rgba.data()+4*k;
        const unsigned alpha=pix[3];if(!alpha)continue;
        visible=true;
        if(alpha==255)continue;
        for(int c=0;c<3;++c){
            const double v=std::min(1.,double(pix[c])/alpha);
            const double linear=(v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4))*double(alpha)/255.;
            const double srgb=linear<=.0031308?12.92*linear:1.055*std::pow(linear,1./2.4)-.055;
            pix[c]=std::uint8_t(255.*sat(srgb)+.5);
        }
    }
    check(visible,"整张图片都透明，请选择有可见内容的图片");
    auto texture=video.texture(int(w),int(h),MTLPixelFormatRGBA8Unorm_sRGB,true);
    [texture replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:rgba.data() bytesPerRow:w*4];
    auto* buffer=[video.queue commandBuffer];auto* blit=[buffer blitCommandEncoder];
    [blit generateMipmapsForTexture:texture];[blit endEncoding];[buffer commit];[buffer waitUntilCompleted];
    errorIf(buffer.error);
    output->pixels=texture;
    return output;
}
inline NSURL* url(const fs::path& p){return [NSURL fileURLWithPath:NS(p.string())];}
inline fs::path document(const fs::path& home,int k){return home/"Liveries"/(string(keys[k])+".airpaint");}
inline NSData* encode(const Design& d,int k){
    check(d.art&&d.art->png,"没有可保存的图片");
    NSMutableArray* values=[NSMutableArray array];
    for(const auto& l:d.layer){
        check(l.valid(),"涂装参数无效");
        [values addObject:@[@(l.dx),@(l.dy),@(l.size),@(l.angle),@(l.opacity),@(l.uFlip),@(l.vFlip),@(l.active)]];
    }
    NSDictionary* state=@{@"format":@"Airshift Paint",@"version":@1,@"body":NS(keys[k]),
                         @"image":d.art->png,@"faces":values,@"linked":@(d.link)};
    NSData* bytes=[NSPropertyListSerialization dataWithPropertyList:state format:NSPropertyListBinaryFormat_v1_0
                                options:0 error:nil];
    check(bytes.length>0&&bytes.length<=maxDocument,"保存涂装失败");
    return bytes;
}
inline Design parse(Preview& video,NSData* bytes,int k){
    check(bytes.length>0&&bytes.length<=maxDocument,"涂装文件大小无效");
    NSPropertyListFormat format{};
    NSDictionary* root=[NSPropertyListSerialization propertyListWithData:bytes options:NSPropertyListImmutable
                            format:&format error:nil];
    check(format==NSPropertyListBinaryFormat_v1_0&&[root isKindOfClass:NSDictionary.class]&&
          [root[@"format"] isEqual:@"Airshift Paint"]&&[root[@"version"] isEqual:@1]&&
          [root[@"body"] isEqual:NS(keys[k])]&&[root[@"image"] isKindOfClass:NSData.class],"涂装文件格式无效");
    auto validFlag=[](id v){return [v isKindOfClass:NSNumber.class]&&([v isEqual:@YES]||[v isEqual:@NO]);};
    NSArray* layers=root[@"faces"];
    check([layers isKindOfClass:NSArray.class]&&layers.count==sides&&validFlag(root[@"linked"]),"涂装参数不完整");
    Design result;
    result.link=[root[@"linked"] boolValue];
    for(int f=0;f<sides;f++){
        NSArray* v=layers[f];
        check([v isKindOfClass:NSArray.class]&&v.count==8,"投影面参数不完整");
        for(id n in v)check([n isKindOfClass:NSNumber.class],"投影面数据损坏");
        for(int j=5;j<=7;++j)check(validFlag(v[j]),"投影面开关无效");
        auto& l=result.layer[f];
        l={ [v[0] doubleValue],[v[1] doubleValue],[v[2] doubleValue],[v[3] doubleValue],[v[4] doubleValue],
            bool([v[5] boolValue]),bool([v[6] boolValue]),bool([v[7] boolValue]) };
        check(l.valid(),"投影面参数超出范围");
    }
    result.art=decode(video,root[@"image"]);
    return result;
}
inline void load(Preview& video,const fs::path& home){
    for(int k=0;k<fleet;++k)@autoreleasepool{
        try{
            video.livery.issue[k]=false;
            const auto file=document(home,k);
            if(!fs::exists(file)){video.livery.active[k]={};continue;}
            check(!fs::is_symlink(home/"Liveries"),"无法读取涂装目录");
            auto d=parse(video,localFile(url(file),maxDocument),k);
            video.livery.apply(video.gpu,video.models,k,std::move(d));
        }catch(const std::exception&){
            // A bad user file must never prevent flight or affect another slot.
            video.livery.active[k]={};video.livery.issue[k]=true;
        }
    }
}
inline void save(Preview& video,const fs::path& home,int k,const Design& d){
    const auto file=document(home,k);
    check(!fs::is_symlink(home/"Liveries"),"涂装目录不可用，请使用普通文件夹");
    if(d.painted())video.livery.shape[k].buildDepth(video.gpu,units[k],*video.models.airframe(units[k]));
    if(d.art){
        NSData* data=encode(d,k);
        fs::create_directories(file.parent_path());
        check([data writeToURL:url(file) options:NSDataWritingAtomic error:nil],"保存失败，请检查本机可用空间及写入权限");
    }else if(fs::exists(file)){
        check(fs::is_regular_file(file)&&!fs::is_symlink(file),"无法还原此项，请检查本机涂装目录");
        check(fs::remove(file),"无法还原此项");
    }
    video.livery.apply(video.gpu,video.models,k,d);
    video.livery.issue[k]=false;
}
} // namespace air_livery
