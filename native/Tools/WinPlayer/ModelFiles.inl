// Local static models only. Decode buffers in memory. No external URI handlers.
using Blob=air_packs::ByteVec;
using J=air_packs::doc::Json;
using Bytes=std::span<const uint8_t>;
inline Blob dataView(Bytes b){ensure(b.size()<=imageBytes,"内嵌图片太大。");return {b.begin(),b.end()};}
template<class T> T scalar(const uint8_t* bytes){T v;std::memcpy(&v,bytes,sizeof v);return v;}
inline string label(const fs::path& file){
    auto name=pathText(file.stem());return air_packs::doc::title(name)?name:"自建训练场";
}
inline string lower(string s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
inline string ext(const fs::path& file){return lower(pathText(file.extension()));}
inline string percentDecode(string_view in){
    auto hex=[](char c)->int{
        if(c>='0'&&c<='9')return c-'0';
        if(c>='a'&&c<='f')return c-'a'+10;
        if(c>='A'&&c<='F')return c-'A'+10;
        throw std::runtime_error("模型引用的文件名编码无效。");
    };
    ensure(in.size()<4096,"模型引用的文件名过长。");
    string s;
    for(size_t i=0;i<in.size();++i){
        if(in[i]!='%'){s+=in[i];continue;}
        ensure(i+2<in.size(),"模型引用的文件名编码无效。");
        s+=char(16*hex(in[i+1])+hex(in[i+2]));i+=2;
    }
    return s;
}
inline Blob decode64(string_view s,size_t limit){
    static constexpr string_view abc="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    ensure(s.size()<=4*((limit+2)/3)&&s.size()%4==0,"模型内嵌数据过大或错误。");
    Blob b;b.reserve(s.size()/4*3);
    unsigned cur=0,bits=0;size_t pad=0;
    for(auto c:s){
        if(c=='='){++pad;continue;}
        auto n=abc.find(c);
        ensure(!pad&&n!=string_view::npos,"模型内嵌数据损坏。");
        cur=(cur<<6)|unsigned(n);bits+=6;
        if(bits>=8){bits-=8;b.push_back(uint8_t(cur>>bits));}
    }
    ensure(pad<=2&&bits==pad*2&&b.size()<=limit,"模型内嵌数据长度无效。");
    return b;
}
struct Companions {
    fs::path root;size_t total=0,files=0;
    Blob file(string name,std::initializer_list<string_view> allowed,size_t cap){
        ensure(++files<=1024&&name.size()<4096&&!name.empty(),"模型引用文件太多或无效。");
        for(auto& c:name){
            if(c=='\\')c='/';
            ensure((unsigned char)c>=32&&string_view(":*?|<>\"").find(c)==string_view::npos,"请使用模型目录下的相对路径。");
        }
        ensure(name[0]!='/'&&air_packs::plain(root,true),"模型引用不能离开所在目录。");
        auto path=root;string_view s=name;
        while(!s.empty()){
            auto slash=s.find('/');auto seg=s.substr(0,slash);
            if(seg=="."&&slash!=s.npos){s.remove_prefix(2);continue;}
            ensure(!seg.empty()&&seg.back()!='.'&&seg.back()!=' '&&seg.size()<=255,"请使用模型目录下的普通文件。");
            auto head=lower(string(seg.substr(0,seg.find('.'))));
            ensure(head!="con"&&head!="aux"&&head!="prn"&&head!="nul"&&
                   !(head.size()==4&&(head.starts_with("com")||head.starts_with("lpt"))),"模型文件名被系统保留。");
            fs::path component{std::u8string(seg.begin(),seg.end())};
            ensure(pathText(component)==seg,"模型引用名称编码无效。");path/=component;
            ensure(air_packs::plain(path,slash!=s.npos),"找不到模型引用的本地文件。");
            if(slash==s.npos)break;
            s.remove_prefix(slash+1);
        }
        auto suffix=ext(path);ensure(std::find(allowed.begin(),allowed.end(),suffix)!=allowed.end(),"不支持此模型引用。");
        auto data=air_packs::doc::bytes(path,std::min<size_t>(cap,512*MiB-total));
        total+=data.size();return data;
    }
    Blob uri(const J& value,bool image){
        const auto& src=value.get_ref<const string&>();string_view s=src;
        if(s.starts_with("data:")){
            auto start=s.find(',');
            ensure(start<=80&&s.substr(0,start).ends_with(";base64"),"只支持内嵌 base64 数据。");
            return decode64(s.substr(start+1),image?imageBytes:modelBytes);
        }
        auto name=percentDecode(s);
        if(image)return file(name,{".png",".jpg",".jpeg"},imageBytes);
        return file(name,{".bin",".buffer"},modelBytes);
    }
};
inline Blob objMtl(const Blob& data,Companions& files){
    string_view text(reinterpret_cast<const char*>(data.data()),data.size());
    while(!text.empty()){
        auto end=text.find('\n');auto line=text.substr(0,end);
        if(line.size()<2048&&line.starts_with("mtllib")&&line.size()>7&&(line[6]==' '||line[6]=='\t')){
            line.remove_prefix(7);
            auto a=line.find_first_not_of(" \t\r"),b=line.find_last_not_of(" \t\r");
            if(a==line.npos)return {};
            line=line.substr(a,b-a+1);
            if(line.size()>2&&line.front()=='"'&&line.back()=='"')line=line.substr(1,line.size()-2);
            return files.file(string(line),{".mtl"},8*MiB);
        }
        if(end==text.npos)break;
        text.remove_prefix(end+1);
    }
    return {};
}
#ifdef _WIN32
inline Image decodeTexture(const Blob& b,size_t budget,unsigned maxSide=4096,bool opaque=true){
    constexpr uint8_t png[]={137,'P','N','G',13,10,26,10};
    ensure(b.size()>8&&b.size()<=imageBytes&&
           ((b[0]==255&&b[1]==216&&b[2]==255)||!std::memcmp(b.data(),png,8)),"只读取 PNG 和 JPEG 图片。");
    Com<IWICImagingFactory> factory;
    dx(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)),"系统图片解码");
    Com<IWICStream> stream;dx(factory->CreateStream(&stream),"新建贴图数据");
    dx(stream->InitializeFromMemory(const_cast<BYTE*>(b.data()),DWORD(b.size())),"图片数据");
    Com<IWICBitmapDecoder> decoder;
    dx(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder),"解析图片");
    UINT count=0;dx(decoder->GetFrameCount(&count),"读取图片帧数");ensure(count==1,"请选择单张图片。");
    Com<IWICBitmapFrameDecode> frame;dx(decoder->GetFrame(0,&frame),"读取贴图");
    UINT w=0,h=0;dx(frame->GetSize(&w,&h),"读取尺寸");
    ensure(w&&h&&w<=16384&&h<=16384&&uint64_t(w)*h<=67108864,"贴图像素数量超限。");
    Com<IWICBitmapScaler> scale;IWICBitmapSource* src=frame.Get();
    if(std::max(w,h)>maxSide){
        auto denom=std::max(w,h);w=std::max(1u,(w*maxSide+denom/2)/denom);h=std::max(1u,(h*maxSide+denom/2)/denom);
        dx(factory->CreateBitmapScaler(&scale),"图片缩放器");
        dx(scale->Initialize(frame.Get(),w,h,WICBitmapInterpolationModeFant),"缩小贴图");src=scale.Get();
    }
    ensure(uint64_t(w)*h*4<=budget,"图片超出容量限制。");
    Com<IWICBitmapSource> pixels;dx(WICConvertBitmapSource(GUID_WICPixelFormat32bppRGBA,src,&pixels),"贴图通道");
    Image out;out.width=w;out.height=h;out.rgba.resize(size_t(w)*h*4);
    dx(pixels->CopyPixels(nullptr,4*w,UINT(out.rgba.size()),out.rgba.data()),"读取像素");
    if(opaque)for(size_t i=3;i<out.rgba.size();i+=4)out.rgba[i]=255;
    return out;
}
#else
// A platform test adapter can supply PNG/JPEG pixels without linking a desktop host.
Image decodeTexture(const Blob&,size_t,unsigned maxSide=4096,bool opaque=true);
#endif
