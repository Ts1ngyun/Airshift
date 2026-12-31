// Local personal map + paint editors. JavaScript sends deployment data, never
// paths, filenames or binary models. All file access starts with a native picker.
#pragma once
#include "Paint.h"
#include "Dialogs.h"
#include "ModelIO.h"
#include <wincrypt.h>
#include <future>
namespace air_studio {
using Json=air_deck::Json;
using air_packs::require;
using air_deck::integer;
using air_deck::real;
using air_deck::text;
using air_deck::yes;
namespace doc=air_packs::doc;
inline string base64(const unsigned char* buffer,size_t bytes){
    require(bytes>0&&bytes<=8*air_packs::M,"地图缩略图大小无效。");
    DWORD n=0;constexpr auto flags=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF;
    require(CryptBinaryToStringA(buffer,DWORD(bytes),flags,nullptr,&n)&&n,"生成地图缩略图失败。");
    string out(n,0);
    require(CryptBinaryToStringA(buffer,DWORD(bytes),flags,out.data(),&n),"转换地图数据失败。");
    out.resize(n);if(!out.empty()&&out.back()==0)out.pop_back();
    return out;
}
struct Result {
    MapLayoutPtr layout;
    std::shared_ptr<Terrain> terrain;
    Json value;
    bool saved=false;
};
inline Result openMap(Terrain land,MapLayoutPtr base,fs::path file,const string& kind,air_model::ImportSettings options){
    constexpr int dim=640;
    air_model::ImportSummary summary;
    bool newModel=kind=="model";
    if(newModel)base=air_model::importMesh(file,options,summary);
    else if(kind=="draft"||kind=="project")base=doc::read(file);
    else if(kind=="plan")base=doc::overlay(base,file);
    if(!base){
        auto m=std::make_shared<MapLayout>();m->name="霜湾训练场";m->geometryKey="frost-bay";base=m;
    }
    auto view=std::make_unique<RangeSession>();
    view->terrain=std::move(land);view->terrain.setExercise(0,base);
    auto pixels=view->mapImage(dim);
    require(pixels.size()==size_t(dim)*dim,"无法生成战术地图。");
    const auto& t=view->terrain;
    auto plan=doc::metadata(*base);
    if(newModel)plan["player"]["ground"][2]=air::clamp(t.floor(base->start.x,base->start.y),0.,2000.);
    size_t tris=0;for(auto& g:base->meshes)tris+=g.indices.size()/3;
    Json v={{"plan",std::move(plan)},{"dim",dim},{"north",t.extentX},{"east",t.extentY},
        {"faces",tris},{"images",base->textures.size()},{"missing",summary.missing},
        {"preset",air_packs::deploymentBase(base->geometryKey)},{"atlas",base64(reinterpret_cast<unsigned char*>(pixels.data()),pixels.size()*4)}};
    return {base,std::make_shared<Terrain>(std::move(view->terrain)),std::move(v)};
}
struct Studio {
    enum class State {Closed,Paint,Map};
    State state=State::Closed;
    int vehicle=-1;
    air_livery::Applied before;
    MapLayoutPtr base;
    std::shared_ptr<Terrain> land;
    std::future<Result> job;
    Json query;
    bool active()const{return state!=State::Closed;}
    bool busy()const{return job.valid();}
    bool finished()const{return busy()&&job.wait_for(std::chrono::milliseconds(0))==std::future_status::ready;}
    void restore(Preview& v){
        if(vehicle>=0)v.livery.active[vehicle]=std::move(before);
        vehicle=-1;v.studioBody=-1;
    }
    void reset(Preview& v){
        restore(v);land.reset();base.reset();state=State::Closed;
    }
    Json describePaint(Preview& v)const{
        const auto& d=v.livery.active[vehicle].design;
        Json layers=Json::array(),bodies=Json::array();
        for(auto& l:d.layer)layers.push_back({{"dx",l.dx},{"dy",l.dy},{"size",l.size},{"angle",l.angle},
            {"opacity",l.opacity},{"uFlip",l.uFlip},{"vFlip",l.vFlip},{"active",l.active}});
        for(int k=0;k<air_livery::fleet;++k)bodies.push_back(string(air_livery::names[k])+" · "+air_livery::titles[k]);
        return {{"body",vehicle},{"bodies",bodies},{"hasImage",bool(d.art)},{"link",d.link},
                {"layers",layers},{"face",v.studioFace},{"damaged",v.livery.issue[vehicle]}};
    }
    Json select(Preview& v,int index){
        restore(v);state=State::Paint;vehicle=index;before=v.livery.active[vehicle];
        v.studioBody=index;v.studioFace=0;v.studioScale=1.;return describePaint(v);
    }
    Json paint(Host& r,Preview& v,const Json& a,const string& op){
        if(op=="body")return select(v,integer(a,"body",0,air_livery::fleet-1));
        if(op=="view"){
            auto l=real(a,"l",0.,1.),rt=real(a,"r",0.,1.),t=real(a,"t",0.,1.),b=real(a,"b",0.,1.);
            require(rt-l>.05&&b-t>.05,"请放大机库窗口。");
            v.studioLeft=l;v.studioRight=rt;v.studioTop=t;v.studioBottom=b;
            v.studioScale=real(a,"scale",.55,2.8);return {{"ok",true}};
        }
        auto d=v.livery.active[vehicle].design;
        if(op=="image"){
            auto files=pickFiles(L"图片（PNG 或 JPEG）\0*.png;*.jpg;*.jpeg\0");
            if(files.empty())return {{"cancelled",true}};
            auto blob=doc::bytes(files[0],air_model::imageBytes);
            auto img=air_model::decodeTexture(blob,16*air_packs::M,2048,false);
            auto p=air_livery::cleanPNG({img.width,img.height,std::move(img.rgba)});
            d.art=air_livery::picture(v,std::move(p));d.layer[v.studioFace].active=true;d.sync(v.studioFace);
        }else if(op=="revert")d=before.design;
        else if(op=="clear")d={};
        else if(op=="edit"||op=="save"){
            int face=integer(a,"face",0,5);
            d.link=yes(a,"link");
            auto& rows=a.at("layers");
            require(rows.is_array()&&rows.size()==6,"涂装需要六个面。");
            for(int k=0;k<6;++k){
                auto& s=rows.at(k);d.layer[k]={real(s,"dx",-1.25,1.25),real(s,"dy",-1.25,1.25),
                    real(s,"size",.025,3.),real(s,"angle",-180.,180.),real(s,"opacity",0.,1.),
                    yes(s,"uFlip"),yes(s,"vFlip"),yes(s,"active")};
            }
            v.studioFace=face;
            if(op=="save"){
                require(!d.art||d.painted(),"至少启用一个面，或选择恢复原厂涂装。");
                air_livery::save(v,r.Home,vehicle,d);
                before=v.livery.active[vehicle];return {{"saved",true}};
            }
        }else require(false,"未知的涂装命令。");
        v.livery.apply(v.gpu.Get(),v.models,vehicle,std::move(d));
        return op=="edit"?Json{{"ok",true}}:describePaint(v);
    }
    Json startMap(Host& r,const Json& a,const string& op){
        if(op=="height"){
            require(bool(land),"请等待地图准备好。");
            double n=real(a,"n",-10000.,10000.),e=real(a,"e",-10000.,10000.);
            return {{"height",air::clamp(land->floor(n,e),0.,2000.)}};
        }
        if(op=="save"||op=="export"){
            require(bool(base),"请先打开地图。");
            auto plan=a.at("plan");
            fs::path output;
            if(op=="export"){
                output=newFile("Airshift-Deployment.json","json");
                if(output.empty())return {{"cancelled",true}};
            }
            job=std::async(std::launch::async,[source=base,plan=std::move(plan),home=r.Home,output,op](){
                Result result;
                if(op=="export"){
                    // Deployment metadata alone, including for preset maps.
                    MapLayout m;m.geometryKey=source->geometryKey;doc::plan(m,plan);
                    auto content=doc::metadata(m).dump(2)+"\n";
                    require(!fs::exists(output),"请更换文件名。");
                    auto file=CreateFileW(output.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
                    require(file!=INVALID_HANDLE_VALUE,"导出失败，请换一个可写目录。");
                    DWORD written=0;bool ok=WriteFile(file,content.data(),DWORD(content.size()),&written,nullptr)&&written==content.size();
                    CloseHandle(file);
                    if(!ok){DeleteFileW(output.c_str());throw std::runtime_error("导出失败，请检查剩余空间。");}
                    result.value={{"exported",true}};
                }else{
                    auto next=air_model::update(source,plan);
                    result.layout=air_model::saveProject(home,*next);result.saved=true;result.value={{"saved",true}};
                }
                return result;
            });
            return nullptr;
        }
        fs::path file;
        auto source=r.PersonalMap;
        air_model::ImportSettings options;
        if(op=="model"||op=="plan"||op=="project"){
            const auto files=pickFiles(op=="model"?L"静态模型\0*.fbx;*.obj;*.glb;*.gltf\0":
                op=="project"?L"个人地图\0*.airmap\0":L"部署文件\0*.json\0");
            if(files.empty())return {{"cancelled",true}};
            file=files.front();
            if(op=="model")options={integer(a,"unit",0,3),integer(a,"axis",0,2),integer(a,"turns",0,3),yes(a,"mirror")};
            if(op=="plan")source=base;
        }else if(op=="draft")file=r.Home/"MapLab"/"project.airmap";
        else if(op=="empty")source.reset();
        else require(op=="active","无法识别地图操作。");
        job=std::async(std::launch::async,[seed=r.Game.terrain,source,file,op,options,home=r.Home]()mutable{
            auto init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            struct Scope {bool stop;~Scope(){if(stop)CoUninitialize();}} scope{SUCCEEDED(init)};
            auto result=openMap(std::move(seed),source,file,op,options);
            auto id=air_packs::deploymentBase(result.layout->geometryKey);
            require(!id||air_packs::ready(home,id),"请先在工坊安装这张预设地图。");
            return result;
        });
        return nullptr;
    }
    Json finish(Host& r){
        auto result=job.get();
        if(result.saved){
            r.PersonalMap=std::move(result.layout);r.MapSlot=3;air_packs::refresh(r);
            r.Pick(air_deck::Choice::Course,2);r.SelectionAt=r.UISeconds;r.SaveProfile();
        }else if(result.layout){
            base=std::move(result.layout);land=std::move(result.terrain);
            result.value["draft"]=r.HasDraft;
        }
        return std::move(result.value);
    }
    Json run(Host& r,Preview& v,const Json& a){
        require(!busy(),"请等待地图处理完毕。");
        const auto op=text(a,"op",24);
        if(op=="close"){reset(v);return {{"closed",true}};}
        if(op=="begin"){
            require(!active(),"请先关闭当前编辑器。");
            if(text(a,"kind",12)=="paint")return select(v,r.Pilot.opt.course==Training::defence?4:
                std::max(0,air_livery::index(v.game.craft())));
            state=State::Map;return startMap(r,a,"active");
        }
        if(state==State::Paint)return paint(r,v,a,op);
        require(state==State::Map,"请从机库打开编辑器。");
        return startMap(r,a,op);
    }
};
} // namespace air_studio
