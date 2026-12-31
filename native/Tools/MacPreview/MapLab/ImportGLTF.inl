// glTF 2.0 static subset. Validate every byte range before touching a scalar.
// Neither GLB nor glTF nodes are handed to an object or scene deserializer.
namespace gl {
constexpr size_t maxRecords=150000;
double optional(NSDictionary* d,NSString* key,double fallback,double lo,double hi){
    return d[key]?number(d[key],lo,hi):fallback;
}
size_t count(NSDictionary* d,NSString* key,size_t max,size_t fallback=0){
    return d[key]?positive(d[key],max):fallback;
}
template<size_t N>std::array<double,N> tuple(id obj,std::array<double,N> def){
    if(!obj)return def;
    auto a=list(obj,N);ensure(a.count==N,"glTF 变换矩阵或颜色通道不完整。");
    for(size_t i=0;i<N;++i)def[i]=number(a[i],-1.e12,1.e12);
    return def;
}
size_t index(id value,size_t count){
    ensure(count>0,"glTF 引用了空列表。");
    return positive(value,count-1);
}
struct Affine {
    Vec3 x{1.,0.,0.},y{0.,1.,0.},z{0.,0.,1.},origin{};
    Vec3 direction(Vec3 v)const{return x*v.x+y*v.y+z*v.z;}
    Vec3 apply(Vec3 v)const{return origin+direction(v);}
    Affine combine(const Affine& child)const{
        return {direction(child.x),direction(child.y),direction(child.z),apply(child.origin)};
    }
    double det()const{return air::dot(x,crossOf(y,z));}
    Vec3 normal(Vec3 v)const{
        const auto n=crossOf(y,z)*v.x+crossOf(z,x)*v.y+crossOf(x,y)*v.z;
        return det()<0.?-n:n;
    }
    static Affine of(NSDictionary* node){
        if(node[@"matrix"]){
            const auto m=tuple<16>(node[@"matrix"],{});
            ensure(m[3]==0.&&m[7]==0.&&m[11]==0.&&std::abs(m[15]-1.)<.000001,"glTF 节点仅支持仿射变换。");
            return {{m[0],m[1],m[2]},{m[4],m[5],m[6]},{m[8],m[9],m[10]},{m[12],m[13],m[14]}};
        }
        const auto t=tuple<3>(node[@"translation"],{});
        const auto q=tuple<4>(node[@"rotation"],{0.,0.,0.,1.});
        const auto scale=tuple<3>(node[@"scale"],{1.,1.,1.});
        auto rot=air::Quat{q[3],q[0],q[1],q[2]}.unit();
        return {rot.rotate({scale[0],0.,0.}),rot.rotate({0.,scale[1],0.}),rot.rotate({0.,0.,scale[2]}),{t[0],t[1],t[2]}};
    }
};
struct Slice {Bytes source;size_t stride=0;};
struct Stream {
    const std::uint8_t* start=nullptr;
    size_t len=0,spacing=0,component=0,width=0,channels=0;
    bool normalized=false;
    bool has()const{return start!=nullptr;}
    double get(size_t i,size_t k=0)const{
        ensure(i<len&&k<channels,"glTF 顶点索引超出网格范围。");
        const auto* p=start+i*spacing+k*width;
        switch(component){
            case 5120:{auto n=scalar<int8_t>(p);return normalized?std::max(-1.,n/127.):n;}
            case 5121:{auto n=scalar<uint8_t>(p);return normalized?n/255.:n;}
            case 5122:{auto n=scalar<int16_t>(p);return normalized?std::max(-1.,n/32767.):n;}
            case 5123:{auto n=scalar<uint16_t>(p);return normalized?n/65535.:n;}
            case 5125:return scalar<uint32_t>(p);
            default:{const auto n=scalar<float>(p);ensure(std::isfinite(n),"glTF 存在无法显示的顶点数据。");return n;}
        }
    }
    Vec3 vector3(size_t i)const{return {get(i),get(i,1),get(i,2)};}
};
struct Shade {
    Paint paint;
    string uv="TEXCOORD_0";
    double u=0.,v=0.,su=1.,sv=1.,c=1.,s=0.;
};
struct Reader {
    Builder& b;
    NSDictionary* root=nil;
    NSArray* nodes=nil,*meshes=nil,*materials=nil,*streams=nil,*views=nil,*images=nil,*textures=nil;
    NSMutableArray<NSData*>* buffers=[NSMutableArray new];
    NSData* binary=nil;
    std::set<size_t> visited;
    std::map<size_t,Shade> cached;
    size_t work=0;
    explicit Reader(Builder& dst):b(dst){}
    void read(NSData* file,bool glb){
        if(glb){
            auto body=bytes(file);
            ensure(body.size()>=20&&scalar<uint32_t>(body.data())==0x46546c67&&scalar<uint32_t>(body.data()+4)==2&&
                 scalar<uint32_t>(body.data()+8)==body.size(),"GLB 文件头无效，请选择 glTF 2.0 静态模型。");
            body=body.subspan(12);
            while(!body.empty()){
                ensure(body.size()>=8,"GLB 数据块不完整。");
                const size_t n=scalar<uint32_t>(body.data());
                const auto type=scalar<uint32_t>(body.data()+4);
                body=body.subspan(8);ensure(n%4==0&&n<=body.size(),"GLB 数据块长度无效。");
                if(!root){
                    ensure(type==0x4e4f534a,"GLB 缺少清单。");
                    root=decodeJson(dataView(body.first(n)),24*MiB);
                }else if(type==0x004e4942){
                    ensure(binary==nil,"GLB 包含多个二进制主块。");
                    binary=dataView(body.first(n));
                }
                body=body.subspan(n);
            }
        }else root=decodeJson(file,96*MiB);
        auto asset=dictionary(root[@"asset"]);ensure([asset[@"version"] isEqual:@"2.0"],"只支持 glTF 2.0 静态模型。");
        for(id key in list(root[@"extensionsRequired"],128,true)){
            ensure([key isEqual:@"KHR_texture_transform"]||[key isEqual:@"KHR_materials_unlit"]||
                   [key isEqual:@"KHR_mesh_quantization"],"此模型使用了不支持的扩展或压缩，请导出无 Draco 或 Meshopt 压缩的静态模型。");
        }
        size_t total=0;
        for(id obj in list(root[@"buffers"],512)){
            NSDictionary* d=dictionary(obj);
            const size_t size=positive(d[@"byteLength"],modelBytes);
            total+=size;ensure(total<=modelBytes,"glTF 缓冲区超过 256 MB。");
            auto value=d[@"uri"]?b.files.uri(d[@"uri"],false):binary;
            ensure(value&&size<=value.length&&size>0,"glTF 缓冲区缺失或被截断。");
            [buffers addObject:(value.length==size?value:[value subdataWithRange:NSMakeRange(0,size)])];
        }
        nodes=list(root[@"nodes"],maxRecords);meshes=list(root[@"meshes"],maxRecords);
        streams=list(root[@"accessors"],maxRecords);views=list(root[@"bufferViews"],maxRecords);
        materials=list(root[@"materials"],8192,true);textures=list(root[@"textures"],8192,true);images=list(root[@"images"],8192,true);
        auto scenes=list(root[@"scenes"],8192,true);
        if(scenes.count){
            auto scene=dictionary(scenes[index(root[@"scene"]?:@0,scenes.count)]);
            for(id arg in list(scene[@"nodes"],maxRecords))node(index(arg,nodes.count),{},0);
        }else{
            vector<bool> child(nodes.count,false);
            for(id obj in nodes)for(id k in list(dictionary(obj)[@"children"],maxRecords,true))child[index(k,nodes.count)]=true;
            for(size_t k=0;k<nodes.count;++k)if(!child[k])node(k,{},0);
        }
    }
    Slice slice(id key)const{
        auto v=dictionary(views[index(key,views.count)]);
        if(v[@"extensions"])ensure(!dictionary(v[@"extensions"])[@"EXT_meshopt_compression"],"请先关闭 Meshopt 压缩。");
        auto src=bytes(buffers[index(v[@"buffer"],buffers.count)]);
        const auto off=count(v,@"byteOffset",src.size());
        size_t n=positive(v[@"byteLength"],src.size()-off);
        return {src.subspan(off,n),count(v,@"byteStride",252)};
    }
    Stream stream(id key)const{
        if(!key)return {};
        const auto d=dictionary(streams[index(key,streams.count)]);
        ensure(!d[@"sparse"],"暂不支持稀疏顶点，请导出完整网格。");
        auto view=slice(d[@"bufferView"]);
        id type=d[@"type"];size_t k=[type isEqual:@"SCALAR"]?1:[type isEqual:@"VEC2"]?2:[type isEqual:@"VEC3"]?3:[type isEqual:@"VEC4"]?4:0;
        size_t component=positive(d[@"componentType"],5126);
        auto width=component==5120||component==5121?1U:component==5122||component==5123?2U:component==5125||component==5126?4U:0U;
        ensure(width&&k,"glTF 顶点类型不支持。");
        auto off=count(d,@"byteOffset",view.source.size());
        size_t n=positive(d[@"count"],maxVertices),stride=view.stride?view.stride:width*k;
        const auto available=view.source.size()-off;
        ensure(n&&stride>=width*k&&available>=width*k&&(n-1)<=(available-width*k)/stride,"glTF 顶点缓冲区越界。");
        return {view.source.data()+off,n,stride,component,width,k,d[@"normalized"]?flag(d[@"normalized"]):false};
    }
    Shade paint(id arg){
        Shade a;if(!arg)return a;
        const auto n=index(arg,materials.count);
        if(auto it=cached.find(n);it!=cached.end())return it->second;
        const auto m=dictionary(materials[n]);
        if(id p=m[@"pbrMetallicRoughness"]){
            auto d=dictionary(p);
            const auto f=tuple<4>(d[@"baseColorFactor"],{1.,1.,1.,1.});
            a.paint.tint={f[0],f[1],f[2]};
            if(id t=d[@"baseColorTexture"]){
                auto slot=dictionary(t);
                auto tex=dictionary(textures[index(slot[@"index"],textures.count)]);
                const auto image=index(tex[@"source"],images.count);
                size_t uv=count(slot,@"texCoord",64);
                if(slot[@"extensions"]){
                    auto props=dictionary(slot[@"extensions"]);
                    if(id obj=props[@"KHR_texture_transform"]){
                        auto x=dictionary(obj);
                        uv=count(x,@"texCoord",64,uv);
                        const auto origin=tuple<2>(x[@"offset"],{}),scale=tuple<2>(x[@"scale"],{1.,1.});
                        double rot=optional(x,@"rotation",0.,-1.e5,1.e5);
                        a.u=origin[0];a.v=origin[1];a.su=scale[0];a.sv=scale[1];a.c=std::cos(rot);a.s=std::sin(rot);
                    }
                }
                a.uv="TEXCOORD_"+std::to_string(uv);
                a.paint.texture=b.texture("image"+std::to_string(image),[&]()->NSData*{
                    auto img=dictionary(images[image]);
                    if(img[@"uri"])return b.files.uri(img[@"uri"],true);
                    return dataView(slice(img[@"bufferView"]).source);
                });
            }
        }
        cached.emplace(n,a);return a;
    }
    void primitive(NSDictionary* part,const Affine& world){
        size_t mode=count(part,@"mode",6,4);
        if(mode<4)return;
        const auto shade=paint(part[@"material"]);
        auto attrs=dictionary(part[@"attributes"]);
        auto pos=stream(attrs[@"POSITION"]),normal=stream(attrs[@"NORMAL"]),uv=stream(attrs[ns(shade.uv)]);
        auto tint=stream(attrs[@"COLOR_0"]),ids=stream(part[@"indices"]);
        ensure(pos.channels==3&&(!normal.has()||normal.channels==3)&&(!uv.has()||uv.channels==2)&&
               (!tint.has()||tint.channels>=3),"glTF 节点缺少位置或属性类型不匹配。");
        ensure(!ids.has()||(ids.channels==1&&!ids.normalized&&
            (ids.component==5121||ids.component==5123||ids.component==5125)),"glTF 索引类型无效。");
        const auto total=ids.has()?ids.len:pos.len;
        ensure(total>=3&&(mode!=4||total%3==0),"glTF 三角面数量不正确。");
        const auto faces=mode==4?total/3:total-2;
        work+=faces;
        ensure(work<=MapLayout::maxTriangles,"模型包含超过 150 万个三角面。");
        const bool mirrored=world.det()<0.;
        for(size_t i=0;i<faces;++i){
            size_t first=mode==4?i*3:i;
            std::array<size_t,3> order{mode==6?0:first,first+1,first+2};
            if((mode==5&&(i&1))!=mirrored)std::swap(order[0],order[1]);
            std::array<Corner,3> tri{};
            for(size_t j=0;j<3;++j){
                const size_t k=ids.has()?size_t(ids.get(order[j])):order[j];
                auto& v=tri[j];v.point=world.apply(pos.vector3(k));
                if(normal.has())v.normal=world.normal(normal.vector3(k));
                if(tint.has()){
                    const auto c=tint.vector3(k);v.color={c.x,c.y,c.z};
                }
                if(uv.has()){
                    const auto x=uv.get(k,0)*shade.su,y=uv.get(k,1)*shade.sv;
                    v.u=shade.u+x*shade.c-y*shade.s;v.v=shade.v+x*shade.s+y*shade.c;
                }
            }
            b.triangle(tri,shade.paint);
        }
    }
    void node(size_t key,const Affine& parent,int depth){
        ensure(depth<=96&&visited.insert(key).second,"glTF 层级循环引用或嵌套过深。");
        auto n=dictionary(nodes[key]);
        const auto world=parent.combine(Affine::of(n));
        ensure(world.origin.valid()&&std::isfinite(world.det()),"glTF 节点变换超出范围。");
        if(id mesh=n[@"mesh"]){
            auto m=dictionary(meshes[index(mesh,meshes.count)]);
            if(n[@"extensions"])ensure(!dictionary(n[@"extensions"])[@"EXT_mesh_gpu_instancing"],"请将实例变换烘焙到静态模型。");
            for(id obj in list(m[@"primitives"],maxRecords))primitive(dictionary(obj),world);
        }
        for(id arg in list(n[@"children"],maxRecords,true))node(index(arg,nodes.count),world,depth+1);
    }
};
}
MapLayoutPtr importMesh(const fs::path& file,ImportSettings opt,ImportSummary* summary=nullptr){
    auto format=ext(file);
    ensure(hasSuffix(format,{".fbx",".obj",".glb",".gltf"}),"请选择从虚幻引擎导出的 FBX、OBJ、GLB 或 glTF 静态模型。");
    ensure(opt.unit>=0&&opt.unit<=3&&opt.axis>=0&&opt.axis<=2&&opt.turns>=0&&opt.turns<=3,"模型导入参数无效。");
    NSData* __attribute__((objc_precise_lifetime)) raw=readLocal(file,modelBytes);
    Builder b(file,opt);
    const bool gltf=format==".glb"||format==".gltf",obj=format==".obj";
    if(gltf)gl::Reader(b).read(raw,format==".glb");
    else importUfbx(b,raw,obj);
    auto m=b.finish(obj,gltf);
    if(summary)*summary=b.summary;
    return m;
}
