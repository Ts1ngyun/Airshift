// Included inside the shared inspection namespace.
struct UTexture2D {
    Image image;
    Com<ID2D1Bitmap> cached;
    uint64_t generation=0;
    int GetSizeX() const {return int(image.w);}
    int GetSizeY() const {return int(image.h);}
    void load(const fs::path& file){image.read(file,true);cached.Reset();}
    void pixels(const std::vector<uint32>& src,int side){
        check(src.size()==size_t(side)*side,"地图缓存尺寸");
        image.w=image.h=side;
        image.bytes.resize(src.size()*4);
        auto* p=image.bytes.data();
        for(uint32 c:src){
            unsigned a=c>>24;
            *p++=(unsigned char)((((c>>16)&255)*a+127)/255);
            *p++=(unsigned char)((((c>>8)&255)*a+127)/255);
            *p++=(unsigned char)(((c&255)*a+127)/255);
            *p++=(unsigned char)a;
        }
        if(cached&&FAILED(cached->CopyFromMemory(nullptr,image.bytes.data(),side*4)))cached.Reset();
    }
    ID2D1Bitmap* forTarget(ID2D1RenderTarget* rt,uint64_t id){
        if(generation!=id||!cached){
            cached.Reset();generation=id;
            if(!image.w||!image.h)return nullptr;
            auto props=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
            dx(rt->CreateBitmap(D2D1::SizeU(image.w,image.h),image.bytes.data(),image.w*4,props,cached.GetAddressOf()),"界面贴图");
        }
        return cached.Get();
    }
};
