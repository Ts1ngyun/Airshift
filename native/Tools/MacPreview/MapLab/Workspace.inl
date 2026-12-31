namespace air_maplab::ui {
// An advisory check. Runtime ground following resolves the exact accessible
// surface. Clip the work on unusually dense models and very long routes.
string routeWarning(const Document& d){
    auto& g=*d.ground;size_t remaining=55000,budget=6000000;
    for(size_t k=0;k<d.plan.routes.size();++k){
        auto& r=d.plan.routes[k];const auto n=r.points.size();if(n<2||!r.kph)continue;
        for(size_t i=1;i<n+size_t(r.loop&&n>=3);++i){
            Vec3 a=r.points[i-1],b=r.points[i%n],previous=a;
            const double length=std::hypot(a.x-b.x,a.y-b.y);
            const int steps=std::max(1,int(std::ceil(length/3.)));
            auto warning=[&](const char* label){
                return std::to_string(k+1)+" 号"+string(info(r.kind).label)+"的第 "+std::to_string(i)+" 段"+label+
                    "。实际行驶中遇到障碍会停下或折返。";
            };
            for(int j=1;j<=steps;++j){
                auto p=mix(a,b,double(j)/steps);
                if(!remaining--)return "路线较长，部分路段未预检。行驶时遇到障碍会停下或折返。";
                if(g.custom()&&std::abs(p.x)<=g.halfX&&std::abs(p.y)<=g.halfY){
                    auto tile=g.bin(p.x,g.halfX)*Ground::cells+g.bin(p.y,g.halfY);
                    const auto cost=g.grid[size_t(tile)].size()+g.large.size();
                    if(budget<cost)return "模型较密，部分路段未预检。行驶时遇到障碍会停下或折返。";
                    budget-=cost;
                }
                p.z=g.sample(p.x,p.y);
                if(!g.placeable(p,false))return warning("可能穿过海面或建筑");
                if(std::abs(p.z-previous.z)>std::max(1.6,1.05*length/steps))return warning("有较大落差");
                previous=p;
            }
        }
    }
    return {};
}
} // namespace air_maplab::ui
namespace air_maplab::ui {
using Land=std::shared_ptr<const air::Terrain>;
using Draft=std::shared_ptr<Document>;
struct Outcome {
    Land stock;
    Draft next;
    MapLayoutPtr active;
    bool apply=false,changed=true;
    string message,error;
};
using Job=std::function<void(Outcome&)>;
void initialize(Outcome& out,const fs::path& flight,MapLayoutPtr active){
    auto land=std::make_shared<air::Terrain>();
    if(land->load(flight))out.stock=land;
    try{
        out.next=active?edited(active,out.stock):fresh(out.stock);
    }catch(const std::exception& failure){
        if(!active||!out.stock)throw;
        out.next=fresh(out.stock);out.next->note="现有方案无法加载。"+string(failure.what());
    }
    out.changed=false;
}
Draft openDocument(const fs::path& path,Land stock,std::shared_ptr<const Ground> existing){
    const auto type=ext(path);
    if(type==".airmap"){
        auto doc=edited(decodeProject(readLocal(path,projectBytes)),std::move(stock));
        doc->note="已载入完整地图和部署。选择「保存并启用」即可用于训练。";
        return doc;
    }
    ensure(type==".json","请打开 .airmap 完整地图或 .json 个人配置。");
    auto config=decodeJson(readLocal(path,maxJson),maxJson);
    const auto modelId=geometryId(config);
    auto ground=std::move(existing);
    if(modelId=="frost-bay"&&(!ground||ground->custom()))ground=std::make_shared<Ground>(nullptr,std::move(stock));
    ensure(ground&&air_packs::deploymentMatches(ground->modelId,modelId),"此配置属于另一张地图，请先导入对应模型或打开完整 .airmap 文件。");
    auto doc=std::make_shared<Document>(ground);
    doc->plan=parsePlan(config,modelId);
    ground->groundPlan(doc->plan);
    doc->note=ground->modelId==modelId?"已载入个人配置。模型和部署匹配。":
        "已载入旧版航天基地部署。部分围墙位置有变化，保存前请检查路线。";
    return doc;
}
// Both factory documents use the same validation as personal imports. Always
// load a detached draft so the signed resource is never edited in place.
Draft presetDocument(const fs::path& content,int index,Land stock,const fs::path& home={}){
    ensure(index==0||index==1,"没有这张预设地图。");
    ensure(home.empty()||air_packs::ready(home,index+1),"请先安装对应的地图包。");
    const auto path=!home.empty()?air_packs::baseFile(home,index+1):content/"Maps"/(index==0?"Iceland.airmap":"SpaceCenter.airmap");
    std::error_code ec;
    ensure(fs::is_regular_file(path,ec),"预设地图未安装。请在机库按 I 导入对应的地图 ZIP。");
    auto doc=openDocument(path,std::move(stock),nullptr);
    doc->note=index==0?"攀升   /   海岸进近 · 火山高地。可修改部署，再选「保存并启用」。":
                       "航天基地   /   发射区 · 装配厂。可修改部署，再选「保存并启用」。";
    return doc;
}
Draft importDocument(const fs::path& path,Land stock,ImportSettings options){
    ImportSummary summary;
    auto doc=edited(importMesh(path,options,&summary),std::move(stock));
    auto line=[NSString stringWithFormat:@"已导入 %@ × %@，高 %@   ·   %zu 个三角面   ·   %zu 张贴图",
        distance(summary.width),distance(summary.depth),distance(summary.height),summary.faces,doc->ground->mesh->textures.size()];
    if(summary.missing)line=[line stringByAppendingFormat:@"   ·   %zu 项缺失",summary.missing];
    doc->note=utf(line);
    if(doc->ground->fastPreview)doc->note="重叠面过多，俯视图只显示部分表面。可切到 3D 查看完整模型。";
    return doc;
}
void exportDocument(const fs::path& out,const Document& doc,bool complete){
    if(complete){
        ensure(!air_packs::deploymentBase(doc.ground->modelId),"预设地图只导出个人部署，请选择 JSON。");
        ensure(ext(out)==".airmap","完整地图请使用 .airmap 扩展名。");
        atomicSave(out,encodeProject(*doc.publish()));
    }else{
        ensure(ext(out)==".json","个人配置请使用 .json 扩展名。");
        auto p=doc.plan;doc.ground->groundPlan(p);
        atomicSave(out,jsonOf(metadata(p,doc.ground->modelId)));
    }
}
NSArray<UTType*>* allowedFiles(NSArray<NSString*>* names){
    auto types=[NSMutableArray new];
    for(NSString* suffix in names){
        auto type=[UTType typeWithFilenameExtension:suffix conformingToType:UTTypeData];
        if(type)[types addObject:type];
    }
    return types;
}
NSPopUpButton* options(NSView* view,CGFloat y,NSString* label,NSArray<NSString*>* items){
    auto field=[NSTextField labelWithString:label];field.frame=box(0.,y+2.,108.,22.);
    [view addSubview:field];
    auto selector=[[NSPopUpButton alloc]initWithFrame:box(109.,y,236.,26.) pullsDown:NO];
    [selector addItemsWithTitles:items];[view addSubview:selector];return selector;
}
NSString* fileBase(NSString* value){
    auto parts=[value componentsSeparatedByCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"/:\\."]];
    auto clean=trim([parts componentsJoinedByString:@"-"]);
    return clean.length?clean:@"Airshift";
}
bool parseCoordinate(NSString* value,double& v){
    auto scanner=[NSScanner scannerWithString:trim(value)];
    scanner.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    return [scanner scanDouble:&v]&&scanner.isAtEnd&&std::isfinite(v)&&std::abs(v)<=MapLayout::radius;
}
NSTextField* coordinateField(NSView* host,double y,NSString* label,double value){
    auto description=[NSTextField labelWithString:label];
    description.frame=box(0.,y+3.,90.,20.);[host addSubview:description];
    auto number=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%.2f",value]];
    number.frame=box(96.,y,172.,25.);
    number.font=[NSFont monospacedDigitSystemFontOfSize:13. weight:NSFontWeightRegular];
    [host addSubview:number];return number;
}
bool sameValues(const Snapshot& before,Editor& e){
    const auto& a=before.plan;auto& b=e.plan();
    if(e.selected<0)return a.yaw==b.yaw&&a.altitude==b.altitude&&(a.start-b.start).length2()<1.e-12;
    const auto& old=a.routes[e.selected];const auto& now=*e.route();
    return old.yaw==now.yaw&&old.kph==now.kph&&old.respawn==now.respawn&&
           (old.points[e.node]-now.points[e.node]).length2()<1.e-12;
}
} // namespace air_maplab::ui
