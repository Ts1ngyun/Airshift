// All decoders receive bounded memory. Companion references can only descend from
// the selected file's directory. Components are opened one at a time, no links.
constexpr size_t MiB=1024*1024;
constexpr size_t modelBytes=256*MiB,projectBytes=488*MiB,imageBytes=64*MiB;
constexpr size_t maxTextureBytes=256*MiB,maxImages=192,maxMeshes=2048;
constexpr size_t maxVertices=MapLayout::maxTriangles*3,maxJson=4*MiB;
constexpr double maxZ=2000.;
void ensure(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
NSString* ns(string_view s){
    return [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding]?:@"";
}
string utf(NSString* s){
    ensure([s isKindOfClass:NSString.class],"文本格式不正确。");
    auto p=s.UTF8String;
    ensure(p&&std::strlen(p)==[s lengthOfBytesUsingEncoding:NSUTF8StringEncoding],"文本含不可用的字符。");
    return p;
}
NSString* trim(NSString* s){return [s stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];}
bool goodName(NSString* s){
    return [s isKindOfClass:NSString.class]&&s.length>0&&s.length<=48&&trim(s).length!=0&&
        [s rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location==NSNotFound;
}
NSString* cleanName(NSString* s){
    auto t=trim([s componentsSeparatedByCharactersInSet:NSCharacterSet.controlCharacterSet].firstObject);
    if(t.length>44)t=[t substringWithRange:[t rangeOfComposedCharacterSequencesForRange:NSMakeRange(0,44)]];
    return goodName(t)?t:@"自定义地图";
}
fs::path pathOf(NSURL* u){
    ensure(u.isFileURL&&u.fileSystemRepresentation,"请选择本地文件。");
    return u.fileSystemRepresentation;
}
NSURL* urlOf(const fs::path& p){return [NSURL fileURLWithFileSystemRepresentation:p.c_str() isDirectory:NO relativeToURL:nil];}
string ext(const fs::path& f){
    auto s=f.extension().string();
    for(auto& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
struct FD {
    int value=-1;
    explicit FD(int n):value(n){}
    FD(const FD&)=delete; FD& operator=(const FD&)=delete;
    ~FD(){if(value>=0)::close(value);}
};
NSData* readRegular(int fd,size_t limit){
    struct stat st{};
    ensure(fd>=0&&!::fstat(fd,&st)&&S_ISREG(st.st_mode),"找不到文件，或无权读取该文件。");
    ensure(st.st_size>0&&uint64_t(st.st_size)<=limit,"文件为空或超过读取上限。");
    auto data=[NSMutableData dataWithLength:NSUInteger(st.st_size)];
    ensure(data!=nil,"没有足够内存。");
    auto out=static_cast<std::uint8_t*>(data.mutableBytes);
    size_t pos=0;
    while(pos<data.length){
        auto bytes=::read(fd,out+pos,std::min(MiB,data.length-pos));
        if(bytes<0&&errno==EINTR)continue;
        ensure(bytes>0,"文件读取中断，请重新选择。");
        pos+=size_t(bytes);
    }
    return data;
}
NSData* readLocal(const fs::path& p,size_t limit){
    FD f(::open(p.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC));
    return readRegular(f.value,limit);
}
bool hasSuffix(const string& s,std::initializer_list<const char*> extensions){
    for(const auto* x:extensions)if(s==x)return true;
    return false;
}
struct Companions {
    fs::path folder;
    size_t budget=384*MiB;
    int count=0;
    NSData* file(NSString* name,std::initializer_list<const char*> types,size_t limit){
        ensure(name&&name.length&&name.length<1024,"模型引用了不可用的文件名。");
        auto relative=[name stringByReplacingOccurrencesOfString:@"\\" withString:@"/"];
        ensure(![relative hasPrefix:@"/"]&&![relative containsString:@":"]&&
               [relative rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location==NSNotFound,
               "模型引用了外部路径，只允许当前目录内的素材。");
        auto pieces=[relative componentsSeparatedByString:@"/"];
        ensure(pieces.count>0&&pieces.count<=24&&hasSuffix(ext(utf(pieces.lastObject)),types),"引用的素材类型不可用。");
        ensure(count++<1024&&budget>0,"模型引用的文件过多。");
        FD d(::open(folder.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC));
        ensure(d.value>=0,"模型目录不可读。");
        for(NSUInteger i=0;i<pieces.count;++i){
            NSString* part=pieces[i];
            if([part isEqualToString:@"."])continue;
            ensure(part.length&&![part isEqualToString:@".."],"模型素材不在所选文件夹内。");
            int mode=O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK;
            if(i+1<pieces.count)mode|=O_DIRECTORY;
            int next=::openat(d.value,utf(part).c_str(),mode);
            ensure(next>=0,"未能读取附属文件，请把它放在模型所在目录内。");
            ::close(d.value);d.value=next;
        }
        auto data=readRegular(d.value,std::min(limit,budget));
        budget-=data.length;
        return data;
    }
    NSData* uri(NSString* ref,bool isImage){
        ensure([ref isKindOfClass:NSString.class],"附属文件缺少路径。");
        const size_t limit=isImage?imageBytes:modelBytes;
        if([ref hasPrefix:@"data:"]){
            const auto comma=[ref rangeOfString:@","];
            ensure(comma.location!=NSNotFound&&comma.location<100&&[ [ref substringToIndex:comma.location] hasSuffix:@";base64"]&&
                   ref.length<=std::min(budget,limit)*4/3+128,"内嵌资源过大或格式不支持。");
            auto data=[[NSData alloc]initWithBase64EncodedString:[ref substringFromIndex:comma.location+1] options:0];
            ensure(data.length&&data.length<=std::min(budget,limit),"内嵌资源数据不完整。");budget-=data.length;
            return data;
        }
        auto name=ref.stringByRemovingPercentEncoding;
        if(isImage)return file(name,{".png",".jpg",".jpeg"},limit);
        return file(name,{".bin"},limit);
    }
};
Bytes bytes(NSData* d){return {static_cast<const std::uint8_t*>(d.bytes),size_t(d.length)};}
NSData* dataView(Bytes b){return [NSData dataWithBytesNoCopy:const_cast<std::uint8_t*>(b.data()) length:b.size() freeWhenDone:NO];}
template<class T>T scalar(const std::uint8_t* p){
    T out;std::memcpy(&out,p,sizeof(T));return out;
}
void atomicSave(const fs::path& dest,NSData* data){
    ensure(data&&[data writeToURL:urlOf(dest) options:NSDataWritingAtomic error:nil],"无法写入，请检查磁盘空间和目录权限。");
}
NSDictionary* dictionary(id obj){
    ensure([obj isKindOfClass:NSDictionary.class],"参数表格式不正确。");
    return obj;
}
NSArray* list(id obj,size_t limit,bool optional=false){
    if(!obj&&optional)return @[];
    ensure([obj isKindOfClass:NSArray.class]&&((NSArray*)obj).count<=limit,"列表格式不正确或条目过多。");
    return obj;
}
double number(id obj,double lo,double hi){
    ensure([obj isKindOfClass:NSNumber.class]&&CFGetTypeID((__bridge CFTypeRef)obj)!=CFBooleanGetTypeID(),"参数应为数值。");
    const double n=[obj doubleValue];
    ensure(std::isfinite(n)&&n>=lo&&n<=hi,"数值超出地图允许范围。");
    return n;
}
size_t positive(id obj,size_t hi){
    const double n=number(obj,0.,double(hi));
    ensure(std::trunc(n)==n,"索引应为整数。");
    return size_t(n);
}
bool flag(id obj){
    ensure(obj&&CFGetTypeID((__bridge CFTypeRef)obj)==CFBooleanGetTypeID(),"开关项格式不正确。");
    return [obj boolValue];
}
NSDictionary* decodeJson(NSData* data,size_t max){
    ensure(data&&data.length<=max,"配置文件过大。");
    id root=[NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    ensure([root isKindOfClass:NSDictionary.class],"文件未包含有效的 JSON 配置。");
    return root;
}
NSData* jsonOf(id obj){
    ensure([NSJSONSerialization isValidJSONObject:obj],"配置中有无效参数。");
    auto data=[NSJSONSerialization dataWithJSONObject:obj options:NSJSONWritingPrettyPrinted|NSJSONWritingSortedKeys|NSJSONWritingWithoutEscapingSlashes error:nil];
    ensure(data&&data.length<=maxJson,"配置内容超过限制。");return data;
}
string hashText(Bytes data){
    unsigned char digest[CC_SHA256_DIGEST_LENGTH]={};
    CC_SHA256(data.data(),CC_LONG(data.size()),digest);
    constexpr char digits[]="0123456789abcdef";
    string s;s.reserve(64);
    for(auto c:digest){s+=digits[c>>4];s+=digits[c&15];}
    return s;
}
