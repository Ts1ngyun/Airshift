// The full .airmap carries world-space buffers with a versioned JSON header.
// A small JSON file retains only the deployment to overlay on the same model.
// No source file names, absolute paths, executable objects or external links.
static_assert(std::endian::native==std::endian::little&&sizeof(Vertex)==36);
struct UnitInfo {Unit kind;const char* id;const char* label;double speed;};
constexpr UnitInfo types[]={
    {Unit::Infantry,"infantry","步兵",6.},
    {Unit::AA,"aa","防空车",28.},
    {Unit::Tank,"tank","主战坦克",25.},
    {Unit::Hauler,"ifv","步战车",32.},
    {Unit::LightTank,"lightTank","轻型坦克",38.},
    {Unit::Runner,"assault","突击车",50.},
    {Unit::Light,"light","战术车",45.},
    {Unit::Laser,"laser","镭射指示器",0.}
};
const UnitInfo& info(Unit kind){
    for(const auto& t:types)if(t.kind==kind)return t;
    throw std::runtime_error("未知部署单位。");
}
// Headings travel between a radians editor, degree-based JSON and a
// bit-exact replay. Use a single representation on both sides of the first
// save so e.g. -90 and 270 cannot invalidate the user's own recording.
double wrapDegrees(double degrees){
    const double turn=std::fmod(std::fmod(degrees,360.)+360.,360.);
    const double q=std::round(turn*1.e8)/1.e8;
    return q>=360.?0.:q;
}
struct Plan {
    string name="霜湾训练场";
    Vec3 start{-580.,0.,0.};
    double altitude=400.,yaw=0.;
    vector<MapRoute> routes;
    Plan()=default;
    explicit Plan(const MapLayout& m):name(m.name),start(m.start),altitude(m.playerAGL),yaw(m.yaw),routes(m.routes){}
    void set(MapLayout& m)const{
        m.name=name;m.start=start;m.playerAGL=altitude;m.yaw=wrapDegrees(yaw/rad)*rad;m.routes=routes;
        for(auto& r:m.routes)r.yaw=wrapDegrees(r.yaw/rad)*rad;
    }
};
double speedLimit(Unit u){return u==Unit::Laser?0.:u==Unit::Infantry?25.:100.;}
void validate(const Plan& p,bool custom){
    const auto point=[&](Vec3 v){
        ensure(v.valid()&&std::abs(v.x)<=(custom?MapLayout::radius:2992.)&&
               std::abs(v.y)<=(custom?MapLayout::radius:2392.)&&v.z>=0.&&v.z<=maxZ,
               "部署坐标越界，或高度不在 0 至 2000 米之间。");
    };
    ensure(goodName(ns(p.name))&&p.altitude>=50.&&p.altitude<=1100.&&std::abs(p.yaw)<=2*pi+1.e-8,
           "地图名称、出生高度或方向不正确。");
    point(p.start);
    ensure(p.routes.size()<=MapLayout::maxRoutes,"最多设置 64 个刷新点。");
    for(const auto& r:p.routes){
        ensure(MapLayout::allowed(r.kind)&&!r.points.empty()&&r.points.size()<=MapLayout::maxWaypoints,"部署点或路径数量不正确。");
        ensure(r.kind!=Unit::Laser||(r.points.size()==1&&!r.loop),"镭射指示器只能固定放置。");
        ensure((r.kph==0.||r.kph>=1.)&&r.kph<=speedLimit(r.kind)&&(r.respawn==0.||r.respawn>=1.)&&r.respawn<=300.&&
               std::abs(r.yaw)<=2.*pi+1.e-8,"路线速度、朝向或刷新时间不正确。");
        for(size_t i=0;i<r.points.size();i++){
            point(r.points[i]);
            if(i)ensure((r.points[i]-r.points[i-1]).length()>.20,"相邻路径点太近，请稍微分开。");
        }
        if(r.loop&&r.points.size()>2)ensure((r.points.back()-r.points.front()).length()>.20,
                "环线首尾会自动连接，请删除首尾重合的路径点。");
    }
}
void validateGeometry(const MapLayout& m){
    ensure(m.meshes.size()<=maxMeshes&&m.textures.size()<=maxImages,"材质批次过多，请合并后再导入。");
    size_t faces=0,vertices=0,textureBytes=0;
    std::set<string> names;
    bool hasChart=false;
    for(const auto& t:m.textures){
        // MapLab_Color and MapLab_Base are owned by the Metal renderer.
        const bool chart=air::tacticalHalf(t.name)>0.;
        if(chart){
            ensure(!hasChart&&t.width>=2&&t.width==t.height,"地图只能有一张方形战术底图。");
            hasChart=true;
        }
        ensure(t.name.starts_with("MapLab_")&&t.name.size()>7&&t.name.size()<=64&&
            (chart||t.name.find_first_not_of("0123456789",7)==string::npos)&&names.emplace(t.name).second
            &&t.width&&t.height&&t.width<=4096&&t.height<=4096&&t.rgba.size()==size_t(t.width)*t.height*4,
            "贴图不完整或名称重复。");
        textureBytes+=t.rgba.size();ensure(textureBytes<=maxTextureBytes,"贴图合计超过 256 MB。");
    }
    for(const auto& g:m.meshes){
        ensure(!g.indices.empty()&&!g.vertices.empty()&&g.indices.size()%3==0&&g.name.size()<=128&&
            (g.texture=="Scenery"||(names.contains(g.texture)&&!air::tacticalHalf(g.texture))),"模型的网格或材质索引无效。");
        faces+=g.indices.size()/3;vertices+=g.vertices.size();
        ensure(faces<=MapLayout::maxTriangles&&vertices<=maxVertices,"模型超过 150 万个三角面。");
        for(auto i:g.indices)ensure(i<g.vertices.size(),"模型三角面索引越界。");
        for(const auto& v:g.vertices){
            const double length=double(v.nx)*v.nx+double(v.ny)*v.ny+double(v.nz)*v.nz;
            ensure(std::abs(v.x)<=MapLayout::radius&&std::abs(v.y)<=MapLayout::radius&&v.z>=0.&&v.z<=maxZ&&
                std::abs(v.u)<1.e6&&std::abs(v.v)<1.e6&&length>.01&&length<4.,"模型坐标或法线无效，请检查单位和轴向。");
        }
    }
}
string fingerprint(const MapLayout* m){
    if(!m||m->meshes.empty())return "frost-bay";
    CC_SHA256_CTX ctx;CC_SHA256_Init(&ctx);
    auto record=[&](const void* data,size_t n){
        uint64_t size=n;
        CC_SHA256_Update(&ctx,&size,sizeof(size));
        if(n)CC_SHA256_Update(&ctx,data,CC_LONG(n));
    };
    for(const auto& g:m->meshes){
        record(g.vertices.data(),g.vertices.size()*sizeof(Vertex));
        record(g.indices.data(),g.indices.size()*sizeof(uint32_t));
        record(g.texture.data(),g.texture.size());
    }
    for(const auto& t:m->textures){
        record(t.name.data(),t.name.size());record(&t.width,sizeof(t.width));record(&t.height,sizeof(t.height));
        record(t.rgba.data(),t.rgba.size());
    }
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256_Final(digest,&ctx);
    return hashText(digest);
}
NSArray* coords(Vec3 p){return @[@(p.x),@(p.y),@(p.z)];}
Vec3 getPoint(id value){
    auto p=list(value,3);ensure(p.count==3,"坐标应包含 X、Y、Z 三项。");
    return {number(p[0],-MapLayout::radius,MapLayout::radius),number(p[1],-MapLayout::radius,MapLayout::radius),number(p[2],0.,maxZ)};
}
NSMutableDictionary* metadata(const Plan& p,const string& identity){
    validate(p,identity!="frost-bay");
    NSMutableArray* routes=[NSMutableArray arrayWithCapacity:p.routes.size()];
    for(const auto& r:p.routes){
        NSMutableArray* points=[NSMutableArray arrayWithCapacity:r.points.size()];
        for(auto v:r.points)[points addObject:coords(v)];
        [routes addObject:@{@"unit":ns(info(r.kind).id),@"speedKmh":@(r.kph),@"respawnSeconds":@(r.respawn),
           @"headingDegrees":@(wrapDegrees(r.yaw/rad)),@"loop":@(r.loop),@"points":points}];
    }
    return [@{@"format":@"Airshift-MapLab",@"version":@1,@"mapName":ns(p.name),@"geometry":ns(identity),
        @"axes":@"X north, Y east, Z up, metres",
        @"player":@{@"ground":coords(p.start),@"heightAGL":@(p.altitude),@"headingDegrees":@(wrapDegrees(p.yaw/rad))},
        @"routes":routes} mutableCopy];
}
string geometryId(NSDictionary* root){
    ensure([root[@"format"] isEqual:@"Airshift-MapLab"]&&positive(root[@"version"],99)==1,"无法识别配置文件版本。");
    const auto id=utf(root[@"geometry"]);
    ensure(id=="frost-bay"||id.size()==64,"缺少地形标识。");
    return id;
}
Plan parsePlan(NSDictionary* root,const string& identity){
    ensure(geometryId(root)==identity,"此配置对应另一张地图。请先加载该地图的完整 .airmap 文件。");
    Plan p;
    p.name=utf(root[@"mapName"]);auto player=dictionary(root[@"player"]);
    p.start=getPoint(player[@"ground"]);
    p.altitude=number(player[@"heightAGL"],50.,1100.);
    p.yaw=number(player[@"headingDegrees"],-360.,360.)*rad;
    for(id obj in list(root[@"routes"],MapLayout::maxRoutes)){
        auto row=dictionary(obj);
        auto code=utf(row[@"unit"]);
        auto found=std::find_if(std::begin(types),std::end(types),[&](const UnitInfo& t){return code==t.id;});
        ensure(found!=std::end(types),"不支持此部署单位。");
        MapRoute route;route.kind=found->kind;
        route.kph=number(row[@"speedKmh"],0.,speedLimit(route.kind));
        route.respawn=number(row[@"respawnSeconds"],0.,300.);
        route.yaw=number(row[@"headingDegrees"],-360.,360.)*rad;
        route.loop=flag(row[@"loop"]);
        for(id point in list(row[@"points"],MapLayout::maxWaypoints))route.points.push_back(getPoint(point));
        p.routes.push_back(std::move(route));
    }
    validate(p,identity!="frost-bay");return p;
}
constexpr string_view magic="AIRMAP01";
NSData* encodeProject(const MapLayout& m){
    validateGeometry(m);
    auto meta=metadata(Plan(m),fingerprint(&m));
    auto geometry=[NSMutableArray new],images=[NSMutableArray new];
    size_t n=0;
    for(const auto& g:m.meshes){
        [geometry addObject:@{@"name":ns(g.name),@"texture":ns(g.texture),@"vertices":@(g.vertices.size()),@"indices":@(g.indices.size())}];
        n+=g.vertices.size()*sizeof(Vertex)+g.indices.size()*sizeof(uint32_t);
    }
    for(const auto& t:m.textures){
        [images addObject:@{@"name":ns(t.name),@"width":@(t.width),@"height":@(t.height)}];
        n+=t.rgba.size();
    }
    meta[@"surfaces"]=geometry;meta[@"images"]=images;
    auto header=jsonOf(meta);
    n+=magic.size()+4+header.length+CC_SHA256_DIGEST_LENGTH;
    ensure(n<=projectBytes,"完整地图超出 488 MB，请减小模型或贴图。");
    auto file=[NSMutableData dataWithCapacity:n];
    [file appendBytes:magic.data() length:magic.size()];uint32_t length=uint32_t(header.length);
    [file appendBytes:&length length:4];
    [file appendData:header];
    for(const auto& g:m.meshes){
        [file appendBytes:g.vertices.data() length:g.vertices.size()*sizeof(Vertex)];
        [file appendBytes:g.indices.data() length:g.indices.size()*sizeof(uint32_t)];
    }
    for(const auto& t:m.textures)[file appendBytes:t.rgba.data() length:t.rgba.size()];
    unsigned char sum[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(file.bytes,CC_LONG(file.length),sum);[file appendBytes:sum length:sizeof(sum)];
    ensure(file.length==n,"写入地图包时长度不一致。");
    return file;
}
MapLayoutPtr decodeProject(NSData* file){
    Bytes b=bytes(file);
    ensure(b.size()>=12+CC_SHA256_DIGEST_LENGTH&&b.size()<=projectBytes&&!std::memcmp(b.data(),magic.data(),8),
           "请选择 Airshift 导出的完整地图。");
    unsigned char check[CC_SHA256_DIGEST_LENGTH];
    b=b.first(b.size()-sizeof(check));CC_SHA256(b.data(),CC_LONG(b.size()),check);
    ensure(std::memcmp(b.data()+b.size(),check,sizeof(check))==0,"地图文件不完整，请重新导出。");
    auto n=scalar<uint32_t>(b.data()+8);b=b.subspan(12);ensure(n<=maxJson&&n<=b.size(),"地图头长度不正确。");
    auto root=decodeJson(dataView(b.first(n)),maxJson);b=b.subspan(n);
    auto m=std::make_shared<MapLayout>();const auto layoutId=geometryId(root);
    parsePlan(root,layoutId).set(*m);
    auto take=[&](auto& out,size_t count){
        using T=typename std::decay_t<decltype(out)>::value_type;
        ensure(count&&count<=b.size()/sizeof(T),"地图缺少网格或贴图数据。");
        out.resize(count);
        auto len=count*sizeof(T);
        std::memcpy(out.data(),b.data(),len);b=b.subspan(len);
    };
    size_t vertices=0,indices=0,textureBytes=0;
    for(id obj in list(root[@"surfaces"],maxMeshes)){
        auto d=dictionary(obj);auto& g=m->meshes.emplace_back();
        g.name=utf(d[@"name"]);g.texture=utf(d[@"texture"]);
        size_t nv=positive(d[@"vertices"],maxVertices),ni=positive(d[@"indices"],maxVertices);
        vertices+=nv;indices+=ni;
        ensure(vertices<=maxVertices&&indices<=maxVertices,"模型超出三角面上限。");
        take(g.vertices,nv);take(g.indices,ni);
    }
    for(id obj in list(root[@"images"],maxImages)){
        auto t=dictionary(obj);auto& im=m->textures.emplace_back();
        im.name=utf(t[@"name"]);
        im.width=unsigned(positive(t[@"width"],4096));im.height=unsigned(positive(t[@"height"],4096));
        auto count=size_t(im.width)*im.height*4;textureBytes+=count;
        ensure(textureBytes<=maxTextureBytes,"贴图内存超出限制。");
        take(im.rgba,count);
    }
    ensure(b.empty(),"地图包尾部含有多余数据。");
    validateGeometry(*m);
    ensure(fingerprint(m.get())==layoutId,"地图模型校验未通过。");
    m->geometryKey=layoutId;
    return m;
}
fs::path storage(const fs::path& home){return home/"MapLab";}
static void checkInstalled(const fs::path& home,const air::MapLayout& map){
    for(int slot=1;slot<=2;++slot)
        if(map.geometryKey==air_packs::catalog[slot-1].key)
            ensure(air_packs::ready(home,slot),"请先安装此部署对应的地图包。草稿已保留。");
}
MapLayoutPtr load(const fs::path& home) noexcept{
    @autoreleasepool {
        try{
            const auto folder=storage(home);
            if(!fs::exists(folder/"project.airmap")||fs::exists(folder/"disabled"))return {};
            auto map=decodeProject(readLocal(folder/"project.airmap",projectBytes));
            checkInstalled(home,*map);return map;
        }catch(const std::exception&){return {};}
    }
}
void persist(const fs::path& home,MapLayoutPtr m){
    const auto folder=storage(home);std::error_code ec;
    fs::create_directories(folder,ec);
    ensure(!ec&&!fs::is_symlink(folder),"无法建立地图工坊的本地目录。");
    if(m){
        checkInstalled(home,*m);
        atomicSave(folder/"project.airmap",encodeProject(*m));
        fs::remove(folder/"disabled",ec);
        ensure(!ec,"启用地图失败，请检查目录权限。");
    }else{
        atomicSave(folder/"disabled",[@"Frost Bay\n" dataUsingEncoding:NSUTF8StringEncoding]);
    }
}

// The existing disable marker doubles as the bundled-selection record. A user
// can always go back to the last edited project without rewriting that file.
MapLayoutPtr readChecked(const fs::path& p){
    @autoreleasepool {return decodeProject(readLocal(p,projectBytes));}
}
MapLayoutPtr builtin(const fs::path& flight,int index,const fs::path& home) noexcept{
    @autoreleasepool{
        try{
            if(index!=1&&index!=2)return {};
            if(!home.empty()&&air_packs::ready(home,index))
                return air_packs::verify(readChecked,air_packs::baseFile(home,index),index);
            if(!home.empty())return {}; // release presets require an installed package
            const auto p=flight/"Maps"/(index==1?"Iceland.airmap":"SpaceCenter.airmap");
            return decodeProject(readLocal(p,projectBytes));
        }catch(const std::exception&){return {};}
    }
}
Selection choose(const fs::path& home,const fs::path& flight,int requested) noexcept{
    Selection result;
    @autoreleasepool{
        try{
            const auto dir=storage(home),saved=dir/"project.airmap",marker=dir/"disabled";
            std::error_code ec;
            result.saved=fs::is_regular_file(saved,ec);
            auto index=requested;
            if(index==-1){
                if(!fs::exists(marker))index=result.saved?3:0;
                else {
                    auto pick=readLocal(marker,128);
                    index=[pick isEqualToData:[@"Iceland\n" dataUsingEncoding:NSUTF8StringEncoding]]?1:
                          [pick isEqualToData:[@"SpaceCenter\n" dataUsingEncoding:NSUTF8StringEncoding]]?2:
                          [pick isEqualToData:[@"Workshop\n" dataUsingEncoding:NSUTF8StringEncoding]]?4:0;
                }
            }
            ensure(index>=0&&index<=4,"地图不存在。");
            if(index==3)result.map=decodeProject(readLocal(saved,projectBytes));
            else if(index==4)result.map=readChecked(air_packs::lastUser(home));
            else if(index)result.map=builtin(flight,index,home);
            ensure(!index||result.map,"未找到地图文件。");
            if(index>=3&&result.map)checkInstalled(home,*result.map);
            if(requested>=0){
                fs::create_directories(dir,ec);
                ensure(!ec&&!fs::is_symlink(dir),"无法保存地图选择。");
                if(index==3){
                    fs::remove(marker,ec);
                    ensure(!ec,"无法恢复个人部署。");
                }else{
                    NSString* choice=index==1?@"Iceland\n":index==2?@"SpaceCenter\n":index==4?@"Workshop\n":@"Frost Bay\n";
                    atomicSave(marker,[choice dataUsingEncoding:NSUTF8StringEncoding]);
                }
            }
            result.index=index;
        }catch(const std::exception&){result.failed=true;result.map.reset();}
    }
    return result;
}
