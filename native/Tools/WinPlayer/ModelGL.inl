struct Reader {
    Builder& b;
    J root;
    vector<Blob> extra;
    vector<Bytes> buffers;
    std::set<size_t> visited;
    std::map<size_t,Shade> palette;
    size_t work=0;
    const J &nodes,&meshes,&accessors,&views,&materials,&textures,&images;
    static J extract(Bytes raw,bool glb,Bytes& binary){
        if(!glb)return header(raw,96*MiB);
        ensure(raw.size()>=20&&scalar<uint32_t>(raw.data())==0x46546c67&&scalar<uint32_t>(raw.data()+4)==2&&
               scalar<uint32_t>(raw.data()+8)==raw.size(),"GLB 文件头无效。");
        auto body=raw.subspan(12);J json;
        while(!body.empty()){
            ensure(body.size()>=8,"GLB 文件被截断。");
            auto len=scalar<uint32_t>(body.data()),kind=scalar<uint32_t>(body.data()+4);
            body=body.subspan(8);ensure(len&&len%4==0&&len<=body.size(),"GLB 块长度无效。");
            if(json.is_null()){
                ensure(kind==0x4e4f534a,"GLB 缺少 JSON 头。");
                json=header(body.first(len),24*MiB);
            }else if(kind==0x004e4942){
                ensure(binary.empty(),"GLB 有多个主数据块。");binary=body.first(len);
            }
            body=body.subspan(len);
        }
        return json;
    }
    Reader(Builder& dst,Bytes raw,bool glb,Bytes& binary):b(dst),root(extract(raw,glb,binary)),
        nodes(items(root,"nodes",maxRecords)),meshes(items(root,"meshes",maxRecords)),
        accessors(items(root,"accessors",maxRecords)),views(items(root,"bufferViews",maxRecords)),
        materials(items(root,"materials",8192,true)),textures(items(root,"textures",8192,true)),
        images(items(root,"images",8192,true)){
        ensure(root.at("asset").at("version")=="2.0","仅支持 glTF 2.0 静态模型。");
        for(auto& key:items(root,"extensionsRequired",128,true))
            ensure(key=="KHR_texture_transform"||key=="KHR_materials_unlit"||key=="KHR_mesh_quantization",
                   "不支持此扩展，请导出无 Draco 或 Meshopt 压缩的模型。");
        size_t total=0;
        for(auto& d:items(root,"buffers",512)){
            auto size=air_packs::doc::countOf(d.at("byteLength"),modelBytes);
            total+=size;ensure(total<=modelBytes,"glTF 缓冲区超过 256 MB。");
            Bytes src=binary;
            if(d.contains("uri")){
                auto file=b.files.uri(d.at("uri"),false);
                ensure(file.size()==size,"外部缓冲区长度与模型声明不符。");
                extra.push_back(std::move(file));src=extra.back();
            }else ensure(buffers.empty(),"仅第一个 GLB 缓冲区允许无路径。");
            ensure(size<=src.size(),"模型缓冲区被截断。");buffers.push_back(src.first(size));
        }
        const auto& scenes=items(root,"scenes",8192,true);
        if(!scenes.empty()){
            const auto& scene=scenes.at(count(root,"scene",scenes.size()-1));
            for(auto& arg:items(scene,"nodes",maxRecords))node(idx(arg,nodes.size()),{},0);
        }else{
            vector<bool> child(nodes.size(),false);
            for(auto& n:nodes)for(auto& k:items(n,"children",maxRecords,true))child[idx(k,nodes.size())]=true;
            for(size_t i=0;i<nodes.size();++i)if(!child[i])node(i,{},0);
        }
    }
    Slice slice(const J& key)const{
        const auto& d=views.at(idx(key,views.size()));
        ensure(!field(d,"extensions").contains("EXT_meshopt_compression"),"请先关闭 Meshopt 压缩。");
        auto src=buffers.at(idx(d.at("buffer"),buffers.size()));
        auto off=count(d,"byteOffset",src.size()),n=air_packs::doc::countOf(d.at("byteLength"),src.size()-off);
        return {src.subspan(off,n),count(d,"byteStride",252)};
    }
    Stream stream(const J& key)const{
        if(key.is_null())return {};
        const auto& d=accessors.at(idx(key,accessors.size()));
        ensure(!d.contains("sparse"),"暂不支持稀疏顶点。");
        auto view=slice(d.at("bufferView"));
        auto& type=d.at("type");size_t k=type=="SCALAR"?1:type=="VEC2"?2:type=="VEC3"?3:type=="VEC4"?4:0;
        auto c=count(d,"componentType",5126);
        size_t width=c==5120||c==5121?1:c==5122||c==5123?2:c==5125||c==5126?4:0;
        ensure(k&&width,"glTF 顶点类型不支持。");
        auto off=count(d,"byteOffset",view.source.size()),n=count(d,"count",maxVertices);
        size_t step=view.stride?view.stride:width*k,avail=view.source.size()-off;
        ensure(n&&step>=width*k&&avail>=width*k&&n-1<=(avail-width*k)/step,"glTF 顶点缓冲区越界。");
        return {view.source.data()+off,n,step,c,width,k,d.value("normalized",false)};
    }
    Shade paint(const J& key){
        Shade a;if(key.is_null())return a;
        auto n=idx(key,materials.size());
        if(auto i=palette.find(n);i!=palette.end())return i->second;
        auto& d=field(materials.at(n),"pbrMetallicRoughness");
        if(!d.is_null()){
            auto f=tuple<4>(field(d,"baseColorFactor"),{1.,1.,1.,1.});a.paint.tint={f[0],f[1],f[2]};
            auto& t=field(d,"baseColorTexture");
            if(!t.is_null()){
                auto& tex=textures.at(idx(t.at("index"),textures.size()));auto image=idx(tex.at("source"),images.size());
                auto uv=count(t,"texCoord",64);auto& x=field(field(t,"extensions"),"KHR_texture_transform");
                if(!x.is_null()){
                    uv=count(x,"texCoord",64,uv);auto offset=tuple<2>(field(x,"offset"),{});
                    auto scale=tuple<2>(field(x,"scale"),{1.,1.});
                    double rot=x.contains("rotation")?air_packs::doc::number(x.at("rotation"),-1.e5,1.e5):0.;
                    a.u=offset[0];a.v=offset[1];a.su=scale[0];a.sv=scale[1];a.c=std::cos(rot);a.s=std::sin(rot);
                }
                a.uv="TEXCOORD_"+std::to_string(uv);
                a.paint.texture=b.texture("image"+std::to_string(image),[&](){
                    auto& img=images.at(image);
                    return img.contains("uri")?b.files.uri(img.at("uri"),true):dataView(slice(img.at("bufferView")).source);
                });
            }
        }
        palette.emplace(n,a);return a;
    }
    void primitive(const J& p,const Affine& world){
        auto mode=count(p,"mode",6,4);if(mode<4)return;
        auto shade=paint(field(p,"material"));auto& attrs=p.at("attributes");
        auto pos=stream(field(attrs,"POSITION")),normal=stream(field(attrs,"NORMAL")),uv=stream(field(attrs,shade.uv));
        auto tint=stream(field(attrs,"COLOR_0")),ids=stream(field(p,"indices"));
