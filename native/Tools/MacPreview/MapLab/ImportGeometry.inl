struct ImportSettings {
    int unit=0;       // file / m / cm / mm
    int axis=0;       // auto / Z up / Y up
    int turns=0;      // clockwise quarter turns about vertical
    bool mirror=false;
};
struct ImportSummary {
    double width=0.,depth=0.,height=0.;
    size_t faces=0,missing=0,degenerate=0;
    bool yUp=false;
    double scale=1.;
    string message;
};
struct Extrema {
    Vec3 lo{1.e18,1.e18,1.e18},hi{-1.e18,-1.e18,-1.e18};
    void add(Vec3 p){
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    Vec3 size()const{return hi-lo;}
};
struct Tint {
    double r=1.,g=1.,b=1.;
    Tint operator*(Tint t)const{return {r*t.r,g*t.g,b*t.b};}
    uint32_t packed()const{
        auto c=[](double d){
            ensure(std::isfinite(d),"材质颜色无效。");
            const auto f=sat(d);
            return uint32_t(std::round(255.*(f<=.0031308?12.92*f:1.055*std::pow(f,1./2.4)-.055)));
        };
        return c(r)|(c(g)<<8)|(c(b)<<16)|0xff000000u;
    }
};
struct Paint { int texture=-1;Tint tint{.42,.45,.44}; };
struct Corner {Vec3 point,normal;double u=0.,v=0.;Tint color{};};
Vec3 posOf(const Vertex& v){return {v.x,v.y,v.z};}
Vec3 normOf(const Vertex& v){return {v.nx,v.ny,v.nz};}
Vec3 crossOf(Vec3 a,Vec3 b){return air::cross(a,b);}
Vec3 rebase(Vec3 p,bool yUp,const ImportSettings& settings){
    if(yUp)p={p.x,-p.z,p.y};
    if(settings.mirror)p.y=-p.y;
    for(int i=0;i<settings.turns;++i)p={-p.y,p.x,p.z};
    return p;
}
void compact(Surface& s){
    // Reuse identical indexed corners without merging UV seams or hard edges.
    constexpr uint32_t empty=std::numeric_limits<uint32_t>::max();
    const size_t n=std::min(size_t(1)<<18,std::bit_ceil(std::max<size_t>(64,s.vertices.size()*2)));
    vector<uint32_t> last(n,empty);
    uint32_t used=0;
    for(size_t i=0;i<s.vertices.size();++i){
        auto& v=s.vertices[i];
        auto words=std::bit_cast<std::array<uint32_t,9>>(v);
        for(size_t k=0;k<8;++k)if(words[k]==0x80000000u)words[k]=0;
        v=std::bit_cast<Vertex>(words);
        uint32_t h=2166136261u;
        for(auto x:words)h=(h^x)*16777619u;
        h^=h>>16;h*=0x85ebca6bu;h^=h>>13;h*=0xc2b2ae35u;h^=h>>16;
        size_t key=h&(n-1);
        for(size_t probe=0;probe<7;++probe){
            auto id=last[key];
            if(id==empty||std::memcmp(&v,&s.vertices[id],sizeof(v))==0)break;
            key=(key+1)&(n-1);
        }
        auto& j=last[key];
        if(j==empty||std::memcmp(&v,&s.vertices[j],sizeof(v))!=0){
            j=used++;s.vertices[j]=v;
        }
        s.indices[i]=j;
    }
    s.vertices.resize(used);
    if(used*5<s.vertices.capacity()*4)s.vertices.shrink_to_fit();
}
Image decodeTexture(NSData* data,size_t budget){
    const auto b=bytes(data);
    constexpr unsigned char png[]={137,'P','N','G',13,10,26,10};
    ensure(b.size()>8&&b.size()<=imageBytes&&
           ((b[0]==255&&b[1]==216&&b[2]==255)||!std::memcmp(b.data(),png,8)),"只读取 PNG 和 JPEG 底色贴图。");
    auto src=CGImageSourceCreateWithData((__bridge CFDataRef)data,nullptr);
    ensure(src!=nullptr,"无法读取模型贴图。");
    NSDictionary* props=CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(src,0,nullptr));
    const auto w=[props[(__bridge NSString*)kCGImagePropertyPixelWidth] doubleValue];
    const auto h=[props[(__bridge NSString*)kCGImagePropertyPixelHeight] doubleValue];
    if(!(w>=1.&&h>=1.&&w<=16384.&&h<=16384.&&w*h<=67108864.)){
        CFRelease(src);throw std::runtime_error("贴图分辨率过大。");
    }
    const int limit=std::min(4096,int(std::max(w,h)));
    NSDictionary* opts=@{(__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
        (__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize:@(limit),
        (__bridge NSString*)kCGImageSourceCreateThumbnailWithTransform:@YES};
    auto image=CGImageSourceCreateThumbnailAtIndex(src,0,(__bridge CFDictionaryRef)opts);CFRelease(src);
    ensure(image!=nullptr,"无法解码模型贴图。");
    Image out;out.width=unsigned(CGImageGetWidth(image));out.height=unsigned(CGImageGetHeight(image));
    auto count=size_t(out.width)*out.height*4;
    if(!count||out.width>4096||out.height>4096||count>budget){
        CGImageRelease(image);throw std::runtime_error("贴图内存超出限制。");
    }
    out.rgba.resize(count);
    auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx=CGBitmapContextCreate(out.rgba.data(),out.width,out.height,8,4*out.width,space,
                        kCGImageAlphaPremultipliedLast|CGBitmapInfo(kCGBitmapByteOrder32Big));
    CGColorSpaceRelease(space);
    if(ctx){CGContextDrawImage(ctx,CGRectMake(0.,0.,out.width,out.height),image);CGContextRelease(ctx);}
    CGImageRelease(image);ensure(ctx!=nullptr,"无法创建模型贴图。");
    // Airshift's static surfaces are opaque. Keep the unassociated base colour.
    for(size_t i=0;i<out.rgba.size();i+=4){
        auto a=out.rgba[i+3];
        if(a&&a<255)for(int k=0;k<3;++k)out.rgba[i+k]=uint8_t(std::min(255,(int(out.rgba[i+k])*255+a/2)/a));
        out.rgba[i+3]=255;
    }
    return out;
}
struct Builder {
    std::shared_ptr<MapLayout> map=std::make_shared<MapLayout>();
    Companions files;
    ImportSettings settings;
    ImportSummary summary;
    Extrema raw;
    std::map<int,size_t> batch;
    std::map<string,int> textures;
    size_t remaining=maxTextureBytes;
    bool haveAnchor=false;
    Vec3 anchor{};
    explicit Builder(const fs::path& file,ImportSettings options):files{file.parent_path()},settings(options){
        map->name=utf(cleanName(ns(file.stem().string())));
    }
    template<class Fetch>int texture(const string& key,Fetch fetch){
        if(auto it=textures.find(key);it!=textures.end())return it->second;
        int index=-1;
        @autoreleasepool {
            try{
                ensure(map->textures.size()<maxImages&&remaining>=4,"模型包含太多贴图。");
                NSData* data=fetch();
                Image t=decodeTexture(data,remaining);
                remaining-=t.rgba.size();index=int(map->textures.size());
                t.name="MapLab_"+std::to_string(index);
                map->textures.push_back(std::move(t));
            }catch(const std::runtime_error&){++summary.missing;}
        }
        textures.emplace(key,index);
        return index;
    }
    void triangle(const std::array<Corner,3>& points,const Paint& paint){
        const auto& a=points[0].point;
        const auto rawNormal=crossOf(points[1].point-a,points[2].point-a);
        ensure(rawNormal.valid(),"模型包含无效坐标。");
        if(rawNormal.length2()<1.e-26){++summary.degenerate;return;}
        ensure(++summary.faces<=MapLayout::maxTriangles,"模型超过 150 万个三角面，请合并 LOD 或减少细分。");
        if(!haveAnchor){anchor=a;haveAnchor=true;}
        const auto face=rawNormal.unit();
        auto [it,isNew]=batch.try_emplace(paint.texture,map->meshes.size());
        if(isNew){
            auto& dst=map->meshes.emplace_back();
            dst.name="MapGeometry_"+std::to_string(it->second);
            dst.texture=paint.texture<0?"Scenery":map->textures.at(size_t(paint.texture)).name;
        }
        auto& mesh=map->meshes.at(it->second);
        for(auto& v:points){
            auto p=v.point-anchor;
            ensure(std::abs(p.x)<1.e10&&std::abs(p.y)<1.e10&&std::abs(p.z)<1.e10&&
                   std::abs(v.u)<1.e6&&std::abs(v.v)<1.e6,"模型包含超限顶点或纹理坐标。");
            auto n=v.normal.length2()>1.e-16?v.normal.unit():face;
            raw.add(p);
            mesh.indices.push_back(uint32_t(mesh.vertices.size()));
            mesh.vertices.push_back(Vertex{float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z),
                                         float(v.u),float(v.v),(paint.tint*v.color).packed()});
        }
    }
    MapLayoutPtr finish(bool obj,bool gltf){
        ensure(summary.faces>0,"没有可显示的静态三角网格。");
        const auto span=raw.size();
        const bool yUp=settings.axis==2||(!settings.axis&&(gltf||(obj&&span.y<span.z&&span.y<span.x)));
        summary.yUp=yUp;
        auto a=rebase(raw.lo,yUp,settings),b=rebase(raw.hi,yUp,settings);
        const Vec3 offset{.5*(a.x+b.x),.5*(a.y+b.y),std::min(a.z,b.z)};
        const double width=std::abs(a.y-b.y),depth=std::abs(a.x-b.x),height=std::abs(a.z-b.z);
        const bool guessCm=obj&&std::max({width,depth,height})>6000.;
        summary.scale=settings.unit==3?.001:settings.unit==2?.01:settings.unit==1?1.:guessCm?.01:1.;
        summary.width=width*summary.scale;summary.depth=depth*summary.scale;summary.height=height*summary.scale;
        ensure(std::max(summary.width,summary.depth)<=2*MapLayout::radius+.001&&summary.height<=maxZ+.001,
               "地形超出 20 km 或高于 2000 m，请更换导入单位或竖轴。");
        ensure(std::max({summary.width,summary.depth,summary.height})>.02,"模型太小，请改用米或确认导出比例。");
        for(auto& s:map->meshes){
            for(auto& v:s.vertices){
                auto p=(rebase(posOf(v),yUp,settings)-offset)*summary.scale;
                const auto n=rebase(normOf(v),yUp,settings);
                v.x=float(clamp(p.x,-MapLayout::radius,MapLayout::radius));
                v.y=float(clamp(p.y,-MapLayout::radius,MapLayout::radius));
                v.z=float(clamp(p.z,0.,maxZ));v.nx=float(n.x);v.ny=float(n.y);v.nz=float(n.z);
            }
            compact(s);
            if(settings.mirror)for(size_t i=0;i<s.indices.size();i+=3)std::swap(s.indices[i+1],s.indices[i+2]);
        }
        validateGeometry(*map);
        map->start={-std::min(9450.,std::max(600.,summary.depth*.5+300.)),0.,0.};
        return map;
    }
};
string ufText(ufbx_string s){return s.length?string(s.data,s.length):string{};}
Vec3 ufPos(ufbx_vec3 s){return {s.x,s.y,s.z};}
NSData* objMtl(NSData* raw,Companions& files){
    // Explicitly supply MTL bytes; the library itself has no file I/O.
    string_view text((const char*)raw.bytes,raw.length);
    while(!text.empty()){
        const auto eol=text.find('\n');
        auto line=text.substr(0,eol);
        if(line.size()<2048&&line.starts_with("mtllib")&&line.size()>7&&(line[6]==' '||line[6]=='\t')){
            auto file=trim(ns(line.substr(7)));
            if([file hasPrefix:@"\""]&&[file hasSuffix:@"\""]&&file.length>2)
                file=[file substringWithRange:NSMakeRange(1,file.length-2)];
            return files.file(file,{".mtl"},8*MiB);
        }
        if(eol==string_view::npos)break;
        text.remove_prefix(eol+1);
    }
    return nil;
}
void importUfbx(Builder& b,NSData* raw,bool obj){
    ufbx_load_opts cfg{};
    cfg.file_format=obj?UFBX_FILE_FORMAT_OBJ:UFBX_FILE_FORMAT_FBX;
    cfg.generate_missing_normals=true;
    cfg.ignore_animation=true;cfg.skip_skin_vertices=true;
    cfg.temp_allocator.memory_limit=512*MiB;
    cfg.result_allocator.memory_limit=640*MiB;
    cfg.node_depth_limit=96;
    cfg.load_external_files=false;cfg.ignore_missing_external_files=true;
    NSData* __attribute__((objc_precise_lifetime)) mtl=nil;
    if(obj){
        try{mtl=objMtl(raw,b.files);}
        catch(const std::exception&){++b.summary.missing;}
        if(mtl)cfg.obj_mtl_data={mtl.bytes,mtl.length};
    }else{
        if(!b.settings.unit)cfg.target_unit_meters=1.;
        if(!b.settings.axis)cfg.target_axes=ufbx_axes_right_handed_z_up;
    }
    ufbx_error error{};
    std::unique_ptr<ufbx_scene,decltype(&ufbx_free_scene)> scene(ufbx_load_memory(raw.bytes,raw.length,&cfg,&error),ufbx_free_scene);
    ensure(bool(scene),"无法读取 FBX 或 OBJ。请导出静态模型，检查文件和贴图。");
    std::unordered_map<const ufbx_material*,Paint> palette;
    auto material=[&](const ufbx_material* m){
        if(!m)return Paint{};
        if(auto it=palette.find(m);it!=palette.end())return it->second;
        Paint p;
        const auto& src=m->pbr.base_color.has_value?m->pbr.base_color:m->fbx.diffuse_color;
        if(src.has_value&&src.value_components>=3)p.tint={src.value_vec3.x,src.value_vec3.y,src.value_vec3.z};
        auto t=src.texture?src.texture:m->fbx.diffuse_color.texture;
        if(t){
            auto relative=ufText(t->relative_filename);
            if(relative.empty())relative=ufText(t->filename);
            string key=t->content.size?"embedded-"+std::to_string(t->typed_id):"file-"+relative;
            p.texture=b.texture(key,[&]()->NSData*{
                if(t->content.size){
                    ensure(t->content.size<=imageBytes,"内嵌贴图过大。");
                    return dataView({static_cast<const std::uint8_t*>(t->content.data),t->content.size});
                }
                return b.files.file(ns(relative),{".png",".jpg",".jpeg"},imageBytes);
            });
            if(p.texture>=0&&!src.has_value)p.tint={1.,1.,1.};
        }
        palette.emplace(m,p);return p;
    };
    size_t work=0;
    vector<uint32_t> corners;
    for(auto* node:scene->nodes){
        auto* mesh=node->mesh;
        if(!mesh||!node->visible||!mesh->num_triangles)continue;
        work+=mesh->num_triangles;
        ensure(work<=MapLayout::maxTriangles&&mesh->max_face_triangles<16384,"模型超过三角面限制，请简化网格并三角化。");
        const auto& world=node->geometry_to_world;
        const auto normal=ufbx_matrix_for_normals(&world);
        const bool reverse=ufbx_matrix_determinant(&world)<0;
        corners.resize(mesh->max_face_triangles*3);
        for(size_t fi=0;fi<mesh->faces.count;++fi){
            if(fi<mesh->face_hole.count&&mesh->face_hole.data[fi])continue;
            auto face=mesh->faces.data[fi];if(face.num_indices<3)continue;
            const auto count=ufbx_triangulate_face(corners.data(),corners.size(),mesh,face);
            size_t mat=fi<mesh->face_material.count?mesh->face_material.data[fi]:0;
            const auto paint=material(mat<node->materials.count?node->materials.data[mat]:nullptr);
            for(uint32_t i=0;i<count;++i){
                std::array<Corner,3> tri{};
                for(uint32_t c=0;c<3;++c){
                    auto index=corners[3*i+c];
                    ensure(index<mesh->num_indices,"模型面顶点索引无效。");
                    auto& v=tri[reverse?2-c:c];
                    v.point=ufPos(ufbx_transform_position(&world,ufbx_get_vertex_vec3(&mesh->vertex_position,index)));
                    if(mesh->vertex_normal.exists)v.normal=ufPos(ufbx_transform_direction(&normal,ufbx_get_vertex_vec3(&mesh->vertex_normal,index)));
                    if(mesh->vertex_uv.exists){
                        auto uv=ufbx_get_vertex_vec2(&mesh->vertex_uv,index);
                        v.u=uv.x;v.v=1.-uv.y;
                    }
                    if(mesh->vertex_color.exists){
                        auto color=ufbx_get_vertex_vec4(&mesh->vertex_color,index);
                        v.color={color.x,color.y,color.z};
                    }
                }
                b.triangle(tri,paint);
            }
        }
    }
}
