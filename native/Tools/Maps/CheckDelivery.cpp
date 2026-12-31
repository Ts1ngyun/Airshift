// Verify the optional near and medium visual layers separately. Only the
// measurement tool loads visual geometry into its own collision test BVHs.
#include "IcelandFixture.h"
#include "DeliveryRig.h"
#include "RangeSession.h"
#include "Hangar.h"
#include <array>
#include <stdexcept>
using namespace air;
namespace fs=std::filesystem;
void ensure(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
Vec3 point(const Vertex& v){return {v.x,v.y,v.z};}
bool nearPad(Vec3 pad,Vec3 a,Vec3 b,Vec3 c){
    return std::max({a.z,b.z,c.z})>pad.z-.15&&
        std::max({a.x,b.x,c.x})>=pad.x-25&&std::min({a.x,b.x,c.x})<=pad.x+25&&
        std::max({a.y,b.y,c.y})>=pad.y-25&&std::min({a.y,b.y,c.y})<=pad.y+25;
}
int main(int argc,char** argv)try{
    ensure(argc>=2,"expect Content/Flight [--dense]");
    const fs::path root=argv[1];const bool dense=argc>2&&std::string_view(argv[2])=="--dense";
    auto map=ice::fixture(root/"Maps/Iceland.airmap");
    auto g=std::make_unique<RangeSession>();std::string error;
    Pilot pilot;ensure(pilot.load(root,{})&&g->load(root,error),"sim load");
    hangar::firstFlight(pilot.opt);
    auto opt=pilot.opt;opt.course=Training::delivery;opt.training.iceland=true;
    opt.training.manual=false;opt.setAircraft(2);
    std::array<Vec3,3> pads{};
    for(int i=0;i<3;i++){
        opt.training.location=i;g->reset(opt,map);pads[i]=g->drill.pad;
    }
    std::array<std::shared_ptr<MapLayout>,2> layer={std::make_shared<MapLayout>(),std::make_shared<MapLayout>()};
    std::ifstream f(root/"Maps/Iceland.hdmesh",std::ios::binary);
    f.exceptions(std::ios::failbit|std::ios::badbit);
    auto read=[&](void* p,size_t n){f.read(reinterpret_cast<char*>(p),n);};
    auto word=[&](){uint32_t t;read(&t,4);return t;};
    char header[72];read(header,72);MapLayout identity;identity.geometryKey.assign(header+8,64);
    ensure(std::string(header,8)=="ASMMESH1"&&detailSet(identity)=="Iceland","wrong layer");
    auto cells=word();ensure(cells>0&&cells<128,"cell count");
    for(unsigned i=0;i<cells;i++){
        float extent[4];read(extent,16);
        for(int t=0;t<2;t++){
            auto nv=word(),ni=word();
            ensure(nv&&nv<5000000&&ni&&ni%3==0&&ni<15000000,"invalid cell");
            std::vector<Vertex> v(nv);std::vector<uint32_t> ix(ni);
            read(v.data(),nv*sizeof(Vertex));read(ix.data(),ni*4);
            Surface s;
            for(size_t j=0;j<ni;j+=3){
                auto a=point(v.at(ix[j])),b=point(v.at(ix[j+1])),c=point(v.at(ix[j+2]));
                for(auto p:pads)if(nearPad(p,a,b,c)){
                    for(int k=0;k<3;k++){s.indices.push_back(s.vertices.size());s.vertices.push_back(v[ix[j+k]]);}
                    break;
                }
            }
            if(!s.indices.empty())layer[t]->meshes.push_back(std::move(s));
        }
    }
    std::array<Terrain,2> test;
    for(int t=0;t<2;t++){
        ensure(!layer[t]->meshes.empty()&&test[t].load(root),"test mesh empty");
        test[t].setExercise(4,layer[t]);
        for(auto pad:pads)ensure(!test[t].sweep(pad+Vec3{0,0,300.},pad+Vec3{0,0,.1},.065),
                              "detail blocks a vertical shot");
    }
    FlightModels models;ensure(models.load(root,error),"missing vehicles");
    for(int i=0;i<3;i++){
        size_t checked=0,visual=0,frames=0,arrived=0;
        double gap[2]={1.e8,1.e8};
        auto sample=[&](Vec3 p){
            ++checked;
            for(int t=0;t<2;t++){
                const double h=test[t].floor(p.x,p.y);
                if(h>.0){++visual;gap[t]=std::min(gap[t],p.z-h);}
            }
        };
        for(int j=0;j<Training::count;j++){
            opt.training.location=i;opt.training.airdrop=j;g->reset(opt,map);
            for(int k=0;k<1741;k++){
                g->step({});
                const auto& state=g->drill;
                if(!state.released||g->traffic.targets.empty())continue;
                const auto& carrier=g->traffic.targets.front();
                if((dense||k%20==0)&&!state.landed){
                    Surface rig,jets;
                    drawDelivery(rig,jets,carrier.pos,carrier.rot,carrier.kind,state.cargoTime,state.canopy,state.braking);
                    for(auto& v:rig.vertices)sample(point(v));
                    for(auto& v:jets.vertices)sample(point(v));
                    ++frames;
                }
                if(state.landed){
                    ++arrived;
                    const auto* frame=models.airframe(carrier.kind);
                    for(auto& part:frame->parts){
                        const auto pose=frame->pose(part,{});
                        for(const auto& v:part.geo.vertices)sample(carrier.pos+carrier.rot.rotate(pose.point(point(v))));
                    }
                    break;
                }
            }
        }
        std::cout<<"site "<<i<<" "<<frames<<" rig frames, "<<checked<<" vertex samples, "<<visual
            <<" over detail, LOD 0/1 minimum vertical gaps (m): "
            <<(gap[0]>1.e7?"clear":std::to_string(gap[0]))<<", "
            <<(gap[1]>1.e7?"clear":std::to_string(gap[1]))<<std::endl;
        ensure(arrived==6&&frames==(dense?8280:414)&&gap[0]>=-.001&&gap[1]>=-.001,"visual tier regression");
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
