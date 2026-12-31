// Airshift | native regression tests for Frost Bay.
// Arguments (optional): flight directory, report directory.
#include "Terrain.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

namespace {
using namespace air;
namespace fs=std::filesystem;
constexpr double inf=std::numeric_limits<double>::infinity();
constexpr Vec3 up{0,0,1};
std::uint64_t checks=0;
void require(bool test,const char* note) {
    ++checks;
    if(!test) throw std::runtime_error(note);
}
Vec3 position(const Vertex& a) {return {a.x,a.y,a.z};}
Vec3 normal(const Vertex& a) {return {a.nx,a.ny,a.nz};}

// Independently sample the raw rows using barycentric coordinates. Probe
// both halves of each quad and the shared diagonal, including the seabed.
void referenceGround(const Terrain& t,const fs::path& source) {
    std::ifstream in(source,std::ios::binary);
    char id[4];
    int width=0,height=0;
    float spacing=0;
    in.read(id,4);
    in.read(reinterpret_cast<char*>(&width),4);
    in.read(reinterpret_cast<char*>(&height),4);
    in.read(reinterpret_cast<char*>(&spacing),4);
    require(in.good()&&std::memcmp(id,"ASG1",4)==0&&width==391&&height==315&&spacing==8,"reference grid header");
    std::vector<float> raw(width*height*3);
    in.read(reinterpret_cast<char*>(raw.data()),raw.size()*sizeof(float));
    require(in.good(),"reference grid incomplete");
    const int nx=width/2,ny=height/2;
    const auto sample=[&](int i,int j)->double {return raw.at(((j+ny)*width+nx+i)*3);};
    double maximum=0;
    int count=0;
    for(int j=-ny;j<ny;++j) for(int i=-nx;i<nx;++i) {
        for(const auto [u,v]:std::array<std::pair<double,double>,3>{{{.2,.35},{.75,.7},{.5,.5}}}) {
            const auto q=sample(i,j);
            const auto h=u<=v?q+v*(sample(i,j+1)-q)+u*(sample(i+1,j+1)-sample(i,j+1))
                             :q+u*(sample(i+1,j)-q)+v*(sample(i+1,j+1)-sample(i+1,j));
            const double x=(i+u)*spacing,y=(j+v)*spacing;
            maximum=std::max(maximum,std::abs(h-t.ground(x,y)));
            require(std::abs(std::max(0.,h)-t.floor(x,y))<=1.e-8,"seabed or ground height mismatch");
            ++count;
        }
    }
    require(maximum<=1.e-8&&count==367380,"Frost Bay grid diagonal mismatch");
    std::cout<<"Frost Bay 8 m grid: "<<count<<" samples, max error "<<std::scientific<<maximum<<" m\n"<<std::fixed;
}

void fixtures(const Terrain& t,const fs::path& out) {
    require(t.extentX==3000&&t.extentY==2400,"playable extent");
    std::ofstream points(out/"locations.csv");
    points<<"kind,id,x_m,y_m,z_m,floor_m,agl_m\n"<<std::fixed<<std::setprecision(6);
    const auto check=[&](const char* kind,std::size_t id,Vec3 p,double agl) {
        const double h=t.floor(p.x,p.y);
        require(std::abs(p.z-h-agl)<1.e-9&&p.valid(),"fixture elevation");
        require(!t.insideBuilding(p),"fixture inside structure");
        require(std::isinf(t.trace(p,p)),"point in scenery");
        points<<kind<<','<<id<<','<<p.x<<','<<p.y<<','<<p.z<<','<<h<<','<<p.z-h<<'\n';
    };
    require(t.jet.x==-698&&t.rotor.x==-355&&t.duel.x==-2730&&t.opponent.x==2730&&
            t.range.x==-1000&&t.range.y==-190,"spawn axes");
    require(t.jetYaw==0&&t.rotorYaw==0&&t.duelYaw==0&&t.opponentYaw==pi&&t.rangeYaw==0,"spawn headings");
    check("jet",0,t.jet,600);check("range",0,t.range,210);check("rotor",0,t.rotor,400);
    check("duel",0,t.duel,440);check("opponent",0,t.opponent,440);
    require(t.supply.size()==4&&t.aa.size()==14&&t.lasers.size()==18,"fixture counts");
    for(std::size_t i=0;i<t.supply.size();++i) {
        auto p=t.supply[i];check("supply",i,p,350);
        require(t.room(p)>=300.&&t.room(p)<=500.,"station outside return corridor");
        for(double x=-100.;x<=100.;x+=20.)for(double y=-100.;y<=100.;y+=20.)
            require(t.floor(p.x+x,p.y+y)<.1,"station blocked by terrain");
    }
    for(std::size_t i=0;i<t.aa.size();++i) check("aa",i,t.aa[i],4);
    for(std::size_t i=0;i<t.lasers.size();++i) check("laser",i,t.lasers[i],1.55);
    require(t.boards.size()==3&&t.flybys.size()==5&&t.swings.size()==5,"target counts");
    check("calibration",0,t.calibration,2.45);
    for(std::size_t i=0;i<t.boards.size();++i) check("board",i,t.boards[i],2.45);
    for(const auto& set:{&t.aa,&t.lasers,&t.boards}) for(auto p:*set)
        require(t.ground(p.x,p.y)>0.,"station submerged");
    require(std::isinf(t.trace(t.range,t.boards.front())),"practice sight line");
    require(points.good(),"write locations");
    require(t.roads.size()==13&&t.roadWidths.size()==t.roads.size(),"route count");
    std::ofstream roads(out/"routes.csv");
    roads<<"index,role,width_m,points,length_m,blocked_samples\n"<<std::fixed<<std::setprecision(4);
    int total=0;
    for(std::size_t i=0;i<t.roads.size();++i) {
        const auto& path=t.roads[i];
        require(path.size()>1&&t.roadWidths[i]>=8,"path dimensions");
        double distance=0;
        int blocked=0;
        for(std::size_t k=0;k<path.size();++k) {
            const auto p=path[k];
            require(p.valid()&&p.z==t.floor(p.x,p.y),"road off ground");
            ++total;
            if(t.insideBuilding(p+up*2.5,1.1)) ++blocked;
            if(k) {
                const auto a=path[k-1];
                const double length=(p-a).length();
                require(length>0&&length<36,"route discontinuity");
                distance+=length;
                for(double d=0;d<length;d+=.65) {
                    auto q=mix(a,p,d/length);
                    q.z=t.floor(q.x,q.y)+2.5;
                    require(q.z>2.5&&!t.insideBuilding(q,1.1),"obstacle or flooding on through route");
                }
            }
        }
        require(blocked==0,"through road blocked");
        roads<<i<<",through,"<<t.roadWidths[i]<<','<<path.size()<<','<<distance<<','<<blocked<<'\n';
    }
    require(roads.good()&&total==1396,"write routes");
    std::cout<<"5 aircraft, 4 supply, 14 AA, 18 laser, 4 boards, 5 flybys; "<<total<<" road points on 13 routes\n"
             <<"All patrol routes dry, clear for radius 1.1 m at 2.5 m AGL, sampled every 0.65 m\n";
}

void landmarks(const Terrain& t,const fs::path& out) {
    std::ofstream rays(out/"occlusion.csv");
    rays<<"case,x0,y0,z0,x1,y1,z1,distance_m\n"<<std::fixed<<std::setprecision(6);
    const auto trace=[&](const char* tag,Vec3 a,Vec3 b) {
        const double hit=t.trace(a,b);
        require(hit>=0&&(hit<=(b-a).length()+1.e-8||std::isinf(hit)),"invalid hit range");
        rays<<tag<<','<<a.x<<','<<a.y<<','<<a.z<<','<<b.x<<','<<b.y<<','<<b.z<<','<<hit<<'\n';
        return hit;
    };
    const auto exact=[&](const char* tag,Vec3 a,Vec3 b,double truth) {
        const double d=trace(tag,a,b);
        if(std::abs(d-truth)>1.e-8) std::cerr<<tag<<" expected "<<truth<<", got "<<d<<'\n';
        require(std::abs(d-truth)<=1.e-8,"landmark first hit");
    };
    require(t.ground(-760,-635)<0&&t.floor(-760,-635)==0,"sea level");
    exact("water",{-760,-635,300},{-760,-635,-50},300);
    exact("underwater",{-760,-635,-1},{-760,-635,100},0);
    const auto runway=[](double u,double v,double h) {
        const double c=std::cos(8.*rad),s=std::sin(8.*rad);
        return Vec3{225.+c*u-s*v,222.+s*u+c*v,18.+h};
    };
    for(int side:{-1,1}) {
        const double x=715.*side;
        exact("threshold",runway(x,0,130),runway(x,0,-5),130.);
        for(int lateral:{-27,0,27}) {
            const auto a=runway(x,lateral,5.);
            const auto b=runway(x+side*530.,lateral,5.+530.*std::tan(3.*rad));
            require(std::isinf(trace("glidepath",b,a)),"approach obstructed");
        }
    }
    exact("tower",runway(-208,173,20),runway(-208,263,20),43.65);
    exact("inside_tower",runway(-208,223,20),runway(-208,223,20),0);
    const auto edge=runway(-208,216.15,20);
    require(t.insideBuilding(edge,.51)&&!t.insideBuilding(edge,.49),"tower radius");
    exact("closed_bay",runway(90,149,4),runway(90,202,4),17.58);
    require(std::isinf(trace("open_bay",runway(210,149,4),runway(210,227,4))),"open hangar blocked");
    exact("back_wall",runway(210,223,4),runway(210,260,4),25.38);
    require(std::isfinite(trace("roof",runway(210,208,46),runway(210,208,15))),"vaulted roof missing");
    exact("radome",{966,-68,365},{966,-68,280},55.);
    const Vec3 rim{966+16.,-68,293.+6.};
    require(!t.insideBuilding(rim)&&t.insideBuilding(rim,.1),"curved radome silhouette");
    exact("beacon",{99,-765,55},{99,-725,55},13.16);
    exact("rescue_side",{-753,-603,2},{-753,-589,2},10.-1.24*3.6);
    exact("rescue_bow",{-753+1.24*10.5,-603,2},{-753+1.24*10.5,-589,2},10.-1.24*2.35);
    exact("bridge",{728,713.5,71},{728,713.5,11},37.9);
    require(std::isinf(trace("below_span",{679,713.5,13},{778,713.5,13})),"under bridge passage blocked");
    require(std::isfinite(trace("ridge",{430,-781,85},{928,-781,85})),"ridge occlusion");
    require(std::isinf(trace("sky",{-1450,0,750},{1450,0,750})),"clear sky occluded");
    require(std::isinf(trace("above_ridge",{430,-781,430},{928,-781,430})),"ridge overflight");
    require(std::isinf(t.trace({0,inf,0},{1,2,3}))&&t.ground(inf,0)==0,"nonfinite point handling");
    require(rays.good(),"write occlusion");
    std::cout<<"First hits: sea, runway, two glidepaths, tower, hangars, radome, lighthouse, boat, bridge and ridge\n";
}

// Profile the distant field independently of the mesh and fog settings.
// Exposed channels prevent a solid mountain rim around the flying box.
void horizon(const Terrain& t,const fs::path& out) {
    int exposed=0,tall=0,openNorth=0,openSouth=0;
    std::ofstream f(out/"horizon.csv");
    f<<"bearing_deg,peak_m,distance_m\n";
    Vec3 summit{};
    for(int azimuth=-180;azimuth<180;++azimuth) {
        double peak=-100.,at=0.;
        for(int d=2010;d<12700;d+=30) {
            const double x=d*std::cos(azimuth*rad),y=d*std::sin(azimuth*rad);
            const auto z=t.ground(x,y);
            if(z>peak) {peak=z;at=d;}
            if(z>summit.z) summit={x,y,z};
        }
        if(peak<=0.) {
            ++exposed;
            if(std::abs(azimuth)<90) ++openNorth;else ++openSouth;
        }
        if(peak>1000.) ++tall;
        f<<azimuth<<','<<peak<<','<<at<<'\n';
    }
    require(f.good()&&exposed>=28&&openNorth>=8&&openSouth>=8,"no open water channels");
    require(tall>=80&&summit.z>1500&&summit.x>4900,"snow ridge height and setback");
    std::cout<<"360 bearings at 30 m: "<<exposed<<" open, "<<tall<<" above 1 km; highest sample ("
             <<summit.x<<','<<summit.y<<','<<summit.z<<") m\n";
}

// Moller-Trumbore segment test over the rendered float vertex buffers.
// The test never traverses Grid::hit cells, uses terrain interpolation or
// touches the structure tree. Test rays stay outside the landmark sites.
struct Triangle {
    Vec3 p,e1,e2;
    double distance(Vec3 a,Vec3 delta) const {
        const auto s=a-p,h=cross(delta,e2);
        const double det=dot(e1,h);
        if(std::abs(det)<1.e-13) return inf;
        const double u=dot(s,h)/det;
        if(u< -1.e-10||u>1.0000000001) return inf;
        const auto q=cross(s,e1);
        const double v=dot(delta,q)/det;
        if(v< -1.e-10||v+u>1.0000000001) return inf;
        const double t=dot(e2,q)/det;
        return t>=0&&t<=1?t:inf;
    }
};
void compareRendered(const Terrain& t,const std::vector<Surface>& meshes) {
    std::vector<Triangle> tris;
    for(const auto& m:meshes) if(m.texture=="Ground"||m.texture=="Water") {
        for(std::size_t k=0;k<m.indices.size();k+=3) {
            const auto pos=[&](std::size_t i){ return position(m.vertices[m.indices[k+i]]); };
            const auto p=pos(0);
            tris.push_back({p,pos(1)-p,pos(2)-p});
        }
    }
    double peak=0;
    int count=0,hits=0;
    const auto compare=[&](Vec3 a,Vec3 b) {
        double nearest=inf;
        for(const auto& tri:tris) nearest=std::min(nearest,tri.distance(a,b-a));
        const double value=t.trace(a,b);
        require(std::isfinite(nearest)==std::isfinite(value),"mesh and trace visibility differ");
        if(nearest<inf) {
            const auto delta=std::abs(nearest*(b-a).length()-value);
            if(delta>.005) std::cerr<<"Mismatch "<<count<<" start "<<a.x<<","<<a.y<<","<<a.z
                <<" end "<<b.x<<","<<b.y<<","<<b.z<<" physics "<<value<<" geometry "<<nearest*(b-a).length()<<'\n';
            peak=std::max(peak,delta);
            ++hits;
        }
        ++count;
    };
    unsigned seed=6213552;
    const auto rnd=[&](double a,double b) {
        seed=1664525u*seed+1013904223u;
        return mix(a,b,double(seed)/4294967296.);
    };
    for(int i=0;i<96;++i) {
        const bool south=i%2==0;
        const auto x=[&](){return south?rnd(-1548,-1060):rnd(1201,1548);};
        compare({x(),rnd(-1244,1244),rnd(495,795)},{x(),rnd(-1244,1244),rnd(-150,137)});
    }
    for(int i=0;i<32;++i) {
        const double sign=i%2==0?1.:-1.;
        compare({sign*rnd(1650,3710),rnd(-2800,2650),2650},{sign*rnd(1600,3700),rnd(-2500,2670),-300});
    }
    // A segment starting underneath a snow ridge is inside the terrain
    // solid. A ray/triangle surface test alone reports the exit instead.
    const Vec3 buried{6212.1,-2139.,951.};
    require(t.ground(buried.x,buried.y)>buried.z&&t.trace(buried,{2240.66,-1087.5,-300})==0,
            "start inside mountain");
    compare({-1200,1200,500},{-1200,-1200,-80});
    compare({-1320,-1200,500},{-1320,1200,-80});
    compare({-1500,-1092,390},{-1080,-672,-20});
    compare({-1080,-672,390},{-1500,-1092,-20});
    compare({-1260,0,500},{-1260,0,-80});
    for(double x:{-2950.,-2700.,-1820.,1800.,2800.,2980.})
        for(double y:{-2370.,-1150.,40.,1340.,2290.})
            compare({x,y,900.},{x+10.,y+20.,-45.});
    require(hits>=80&&hits<count&&peak<.005,"mesh and collision intersection differ");
    std::cout<<count<<" segments against "<<tris.size()<<" ground/water triangles: "<<hits
             <<" hits, max distance error "<<std::scientific<<peak<<" m\n"<<std::fixed;
}

void checkMeshes(const Terrain& t,const fs::path& out) {
    std::ofstream csv(out/"meshes.csv");
    csv<<"quality,material,batches,vertices,triangles,raw_bytes\n";
    std::size_t previous=0;
    for(int quality=0;quality<=2;++quality) {
        const auto start=std::chrono::steady_clock::now();
        const auto meshes=t.build(quality);
        const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::map<std::string,std::array<std::size_t,3>> counts;
        std::set<std::string> names;
        double outer=0,high=0,deep=0;
        std::size_t triangles=0,nearSea=0,offshore=0;
        std::array<std::size_t,4> cover{};
        for(const auto& m:meshes) {
            require(names.insert(m.name).second,"duplicate tile name");
            require(!m.vertices.empty()&&!m.indices.empty()&&m.indices.size()%3==0,"empty or incomplete mesh");
            auto& n=counts[m.texture];
            ++n[0];n[1]+=m.vertices.size();n[2]+=m.indices.size()/3;
            triangles+=m.indices.size()/3;
            for(const auto& v:m.vertices) {
                require(position(v).valid()&&normal(v).valid()&&std::isfinite(v.u)&&std::isfinite(v.v),"nonfinite vertex");
                require(std::abs(normal(v).length2()-1)<1.e-5,"normal length");
                if(m.texture=="Ground"||m.texture=="Cliff") {
                    unsigned sum=0;
                    for(int lane=0;lane<4;++lane) {
                        const auto w=(v.color>>(8*lane))&255;
                        sum+=w;
                        if(w>=142) ++cover[lane];
                    }
                    require(sum==255&&v.u>=0&&v.u<=1&&v.v>=0&&v.v<=1,"cover weights, AO and variation");
                } else if(m.texture!="Water") require((v.color>>24)==255,"opaque alpha");
                if(m.texture=="Ground") {
                    require(std::abs(v.z-t.ground(v.x,v.y))<=.003,"rendered elevation disagrees");
                    outer=std::max(outer,std::abs(double(v.x)));
                    high=std::max(high,double(v.z));
                    deep=std::min(deep,double(v.z));
                } else if(m.texture=="Water") {
                    require(v.z==0&&v.x==v.u&&v.y==v.v,"sea geometry");
                    const auto a=(v.color>>24)/255.;
                    require(std::abs(a-sat(1.+t.ground(v.x,v.y)/12.))<.0025,"sea shallowness");
                    if(a>.2&&a<.98) ++nearSea;
                    if(a==0) ++offshore;
                } else if(m.texture=="Runway") {
                    require(v.u>=-1.e-5&&v.u<=1.00001&&v.v>=0,"tarmac coordinates");
                    require(v.z>=18.f&&v.z<=18.31f&&std::abs(t.ground(v.x,v.y)-18)<.001,"airport cut");
                } else if(m.texture=="Road") {
                    require(v.u>=-1.e-5&&v.u<=1.00001&&v.v>=0,"road coordinates");
                    const double clearance=v.z-t.ground(v.x,v.y);
                    require(clearance>.1&&clearance<.32,"road draping");
                }
            }
            for(std::size_t k=0;k<m.indices.size();k+=3) {
                const auto& a=m.vertices.at(m.indices[k]);
                const auto& b=m.vertices.at(m.indices[k+1]);
                const auto& c=m.vertices.at(m.indices[k+2]);
                const auto nFace=cross(position(b)-position(a),position(c)-position(a));
                require(nFace.length2()>1.e-14,"degenerate triangle");
                require(dot(nFace,normal(a))>0&&dot(nFace,normal(b))>0&&dot(nFace,normal(c))>0,"inverted corner normal");
            }
        }
        require(outer>12000&&high>1500&&deep< -4,"scenery extent");
        require(nearSea>2800&&offshore>7200,"coastal depth variation");
        for(const auto total:cover) require(total>240,"missing material coverage");
        require(quality!=0||(triangles>=750000&&triangles<=950000),"low detail geometry budget");
        require(triangles>previous,"quality does not add detail");
        previous=triangles;
        for(const char* key:{"Ground","Water","Scenery","Trees","Road","Runway","Cliff","Metal"}) require(counts.contains(key),"material missing");
        require(counts.size()==8,"unrecognised material");
        for(const auto& [name,n]:counts) {
            csv<<quality<<','<<name<<','<<n[0]<<','<<n[1]<<','<<n[2]<<','
               <<n[1]*sizeof(Vertex)+3*n[2]*sizeof(std::uint32_t)<<'\n';
        }
        std::cout<<"Q"<<quality<<": "<<meshes.size()<<" batches, "<<triangles<<" triangles, CPU generation "<<ms<<" ms\n";
        if(quality==0) {
            compareRendered(t,meshes);
            const auto again=t.build(-1);
            require(again.size()==meshes.size(),"unstable batch count");
            for(std::size_t k=0;k<meshes.size();++k) {
                const auto& a=meshes[k];const auto& b=again[k];
                require(a.name==b.name&&a.texture==b.texture&&a.indices==b.indices&&a.vertices.size()==b.vertices.size()&&
                    std::memcmp(a.vertices.data(),b.vertices.data(),sizeof(Vertex)*a.vertices.size())==0,"nonrepeatable geometry");
            }
        }
    }
    require(csv.good(),"write mesh report");
}
} // namespace

int main(int argc,char** argv) {
    try {
        const fs::path src=argc>1?argv[1]:"AirshiftUE/Content/Flight";
        const fs::path out=argc>2?argv[2]:"AirshiftUE/Reports/terrain";
        fs::create_directories(out);
        std::cout<<std::fixed<<std::setprecision(6);
        Terrain t;
        require(!t.loaded()&&t.build().empty()&&std::isinf(t.trace({},{1,0,0})),"unloaded scene");
        require(t.load(src)&&t.loaded(),"load range");
        const auto point=t.jet;
        require(!t.load(src/"missing")&&t.loaded()&&(t.jet-point).length()==0,"failed load replaced map");
        referenceGround(t,src/"coast.grid");
        fixtures(t,out);
        landmarks(t,out);
        horizon(t,out);
        checkMeshes(t,out);
        std::cout<<"PASS Terrain (C++20 core, no renderer): "<<checks<<" assertion evaluations\n";
    } catch(const std::exception& e) {
        std::cerr<<"FAIL Terrain: "<<e.what()<<'\n';
        return 1;
    }
    return 0;
}
