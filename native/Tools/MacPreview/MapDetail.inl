// Renderer-owned near and medium representations of shipped range geometry.
// Only activated by the verified model digest. No file path from an imported
// map participates in this lookup. The simulation and the editor keep using
// the same stable training mesh, including when the high option is disabled.
    struct MeshBuffer {
        id<MTLBuffer> vertices=nil,indices=nil,ambient=nil,slots=nil;
        uint32_t count=0;
        void draw(id<MTLRenderCommandEncoder> enc)const{
            [enc setVertexBuffer:vertices offset:0 atIndex:0];
            [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:count indexType:MTLIndexTypeUInt32
                         indexBuffer:indices indexBufferOffset:0];
        }
    };
    struct MapCell {
        Vec3 center{};
        double radius=0;
        MeshBuffer level[2];
        uint8_t band=0;
    };
    struct Atlas {
        id<MTLBuffer> params=nil,table=nil;
        std::vector<Tex> images;
        size_t coverage[2]={};
        uint32_t slots=0;
    };
    struct FineMap {
        Atlas atlas;
        std::vector<MapCell> cells;
        struct ShellCut {uint32_t faces=0;std::vector<uint32_t> hidden;};
        std::map<string,ShellCut> cuts;
        size_t retired=0;
        std::map<string,Tex> paint,normal;
        size_t rendered[2]={},visible[2]={},total[2]={};
        bool active()const{return !cells.empty();}
    } fine;
    struct DataStream {
        std::ifstream in;
        size_t budget=0;
        unsigned records=0;
        DataStream(fs::path path,const char* expected,const std::string& key,unsigned maxRecords):
            in(path,std::ios::binary|std::ios::ate){
            check(in.good()&&in.tellg()>76&&in.tellg()<=960*1024*1024,"missing or oversized "+path.filename().string());
            budget=size_t(in.tellg());in.seekg(0);
            char tag[8],geometry[64];take(tag,8);take(geometry,64);
            check(string(tag,8)==expected&&string(geometry,64)==key,"map detail header");
            records=number();check(records&&records<=maxRecords,"map detail count");
        }
        void take(void* to,size_t n){
            check(n<=budget&&bool(in.read(reinterpret_cast<char*>(to),n)),"short map detail record");
            budget-=n;
        }
        uint32_t number(){uint32_t value;take(&value,sizeof value);return value;}
    };
    Tex blocks(DataStream& src,bool norm){
        // Full native mip chain. sRGB applies only to the colour field.
        auto fmt=norm?MTLPixelFormatBC5_RGUnorm:MTLPixelFormatBC1_RGBA_sRGB;
        auto image=texture(1024,1024,fmt,true);
        std::vector<uint8_t> bytes(norm?1048576:524288);
        for(unsigned level=0;level<11;++level){
            const unsigned side=1024u>>level,n=std::max(1u,side/4);
            const unsigned row=n*(norm?16u:8u);
            src.take(bytes.data(),row*n);
            [image replaceRegion:MTLRegionMake2D(0,0,side,side) mipmapLevel:level
                withBytes:bytes.data() bytesPerRow:row];
        }
        return image;
    }
#include "SurfaceBank.inl"
    void readDetail(const MapLayout& m){
        const auto id=detailSet(m);
        if(!game.opt.highMaps||id.empty())return;
        fs::path mapsRoot=content/"Flight"/"Maps";
        const int slot=air_packs::identify(id);
        if(!mapHome.empty()&&air_packs::ready(mapHome,slot)){
            const auto parts=air_packs::directory(mapHome,slot);
            std::error_code ec;
            const bool bundledUpgrade=slot==2&&parts==air_packs::folderFor(mapHome,air_packs::previousCampus)
                &&fs::file_size(mapsRoot/"SpaceCenter.hdtex",ec)==air_packs::catalog[1].parts[4].size&&!ec;
            if(!bundledUpgrade)mapsRoot=parts;
        }
#ifdef AIRSHIFT_MAP_CHECK
        if(auto custom=std::getenv("AIRSHIFT_TEST_MAPS"))mapsRoot=custom;
#endif
        try{
            DataStream src(mapsRoot/(string(id)+".hdmesh"),"ASMMESH1",m.geometryKey,1024);
            fine.cells.resize(src.records);
            for(auto& region:fine.cells){
                float sphere[4];src.take(sphere,sizeof sphere);
                region.center={sphere[0],sphere[1],sphere[2]};region.radius=sphere[3];
                check(region.center.length()<=20000.&&region.radius>=0.&&region.radius<5000.,"bad cell bounds");
                for(int i=0;i<2;++i){
                    auto& piece=region.level[i];
                    const uint32_t n=src.number();piece.count=src.number();
                    check(n>0&&n<=5000000&&piece.count>0&&piece.count%3==0&&piece.count<=15000000,"invalid detail tile");
                    size_t bytes=n*sizeof(Vertex),len=piece.count*sizeof(uint32_t);
                    check(len+bytes<=src.budget,"wrong tile length");
                    piece.vertices=[gpu newBufferWithLength:bytes options:MTLResourceStorageModeShared];
                    piece.indices=[gpu newBufferWithLength:len options:MTLResourceStorageModeShared];
                    check(piece.vertices&&piece.indices,"detail buffer allocation");
                    src.take(piece.vertices.contents,bytes);src.take(piece.indices.contents,len);
                    auto* index=static_cast<uint32_t*>(piece.indices.contents);
                    check(*std::max_element(index,index+piece.count)<n,"bad geometry reference");
                    fine.total[i]+=piece.count/3;
                }
            }
            // An optional table is baked with this specific geometry digest.
            // Keep the edited level and collision data immutable.
            if(src.budget){
                char sig[8];src.take(sig,8);
                auto total=src.number();
                check(id=="SpaceCenter"&&string(sig,8)=="ASMASK01"&&total&&total<=128,"map shell header");
                for(unsigned n=0;n<total;++n){
                    char key[65]{};src.take(key,64);
                    const auto count=src.number(),trim=src.number();
                    check(string(key).starts_with("World.HLOD0")&&!fine.cuts.contains(key)
                          &&count<=1500000&&trim&&trim<=count&&trim<=src.budget/4,"map shell count");
                    auto& cut=fine.cuts[key];
                    cut.faces=count;cut.hidden.resize(trim);src.take(cut.hidden.data(),trim*4);
                    check(cut.hidden.back()<count&&
                        std::adjacent_find(cut.hidden.begin(),cut.hidden.end(),std::greater_equal<uint32_t>{})==cut.hidden.end(),
                        "map shell index");
                }
                for(const auto& [key,cut]:fine.cuts){
                    auto piece=std::find_if(world.begin(),world.end(),[&](const Surface& m){return m.name==key;});
                    check(piece!=world.end()&&piece->indices.size()==3*cut.faces,"map shell mismatch");
                }
            }
            if(src.budget){
                char sig[8];src.take(sig,8);
                check(id=="SpaceCenter"&&string(sig,8)=="ASBAND01"&&src.number()==src.records,"map distance bands");
                for(auto& cell:fine.cells){src.take(&cell.band,1);check(cell.band<=3,"bad band");}
            }
            check(!src.budget,"detail end");
        }catch(const std::exception& e){
            fine={};std::cerr<<"Base map kept: "<<e.what()<<'\n';return;
        }
        if(!gpu.supportsBCTextureCompression)return;
        try{
            DataStream hdr(mapsRoot/(string(id)+".hdtex"),"ASMTEX01",m.geometryKey,192);
            for(unsigned i=0;i<hdr.records;++i){
                char key[65]{};hdr.take(key,64);
                const auto normal=hdr.number();
                check(string(key).starts_with("World.HLOD0")&&normal<=1&&!fine.paint.contains(key),"detail texture record");
                fine.paint[key]=blocks(hdr,false);
                if(normal)fine.normal[key]=blocks(hdr,true);
            }
            if(hdr.budget&&id=="SpaceCenter"){
                try{bindSurfaces(hdr);}
                catch(const std::exception& e){
                    for(auto& c:fine.cells)for(auto& m:c.level){m.slots=nil;m.ambient=nil;}
                    fine.atlas={};std::cerr<<"Keeping base surfaces: "<<e.what()<<'\n';
                }
            }else check(!hdr.budget,"texture end");
        }catch(const std::exception& e){
            fine.paint.clear();fine.normal.clear();std::cerr<<"Base map texture kept: "<<e.what()<<'\n';
        }
    }
    // The four gantries have a complete set of near meshes. A baked distant
    // shell covers the service cage, pipes and handrails. Retire only its
    // upper faces, retaining the platform, seawall and the shared collision.
    void clearCoveredShells(Surface& s){
        if(!s.name.starts_with("World."))return;
        if(auto it=fine.cuts.find(s.name);it!=fine.cuts.end()){
            const auto& faces=it->second.hidden;
            size_t dst=0,next=0;
            for(size_t tri=0;tri<s.indices.size()/3;++tri){
                if(next<faces.size()&&tri==faces[next]){++next;continue;}
                for(size_t k=0;k<3;++k)s.indices[dst++]=s.indices[tri*3+k];
            }
            fine.retired+=next;
            s.indices.resize(dst);
        }
        constexpr Vec3 gantry[]={{-144.20,306.90,0.},{-425.,587.70,0.},
                                   {-670.1,832.70,0.},{-915.40,1078.,0.}};
        size_t out=0;
        for(size_t i=0;i+2<s.indices.size();i+=3){
            const auto& v0=s.vertices[s.indices[i]];
            const auto& v1=s.vertices[s.indices[i+1]];
            const auto& v2=s.vertices[s.indices[i+2]];
            bool skip=false;
            if(std::min({v0.z,v1.z,v2.z})>109.85f || std::max({v0.z,v1.z,v2.z})>127.f){
                const auto x=(v0.x+v1.x+v2.x)/3.,y=(v0.y+v1.y+v2.y)/3.;
                for(auto p:gantry)if((x-p.x)*(x-p.x)+(y-p.y)*(y-p.y)<28.5*28.5){
                    skip=true;break;
                }
            }
            if(!skip)for(int j=0;j<3;++j)s.indices[out++]=s.indices[i+j];
        }
        s.indices.resize(out);
    }
    void renderCells(){
        if(!fine.active())return;
        const bool painted=fine.atlas.slots>0;
        auto program=pipeline(painted?"PracticeMapped":"PracticeStructure");
        [pass setRenderPipelineState:program];[pass setDepthStencilState:zWrite];
        u.eyeOffset=vec(-c.pos);u.origin={0,0,0,1};u.x={1,0,0,0};u.y={0,1,0,0};u.z={0,0,1,0};
        [pass setVertexBytes:&u length:sizeof(u) atIndex:1];
        if(painted)declareSurfaces();
        const double tx=(1.+std::abs(u.lens.z))/u.lens.x,ty=(1.+std::abs(u.lens.w))/u.lens.y;
        const double sx=std::hypot(1.,tx),sy=std::hypot(1.,ty);
        const auto forward=c.rot.forward(),right=c.rot.right(),up=c.rot.up();
        fine.rendered[0]=fine.rendered[1]=fine.visible[0]=fine.visible[1]=0;
        for(const auto& cell:fine.cells){
            const Vec3 v=cell.center-c.pos;
            const double z=dot(v,forward),radius=cell.radius;
            if(z< -radius||std::abs(dot(v,right))>z*tx+sx*radius||std::abs(dot(v,up))>z*ty+sy*radius)continue;
            const double range=(v.length()-radius)*std::min(1.,2./u.lens.y);
            // A wide transition hides the cell swaps in a high-speed pass.
            // The far gantries have no low shell after clearCoveredShells().
            constexpr double start[]={740.,366.,162.,67.},end[]={900.,507.,268.,122.};
            const float mixLevel=float(smooth(start[cell.band],end[cell.band],range));
            const float farEnd=cell.band==3?1.f-float(smooth(365.,502.,range)):aridRange?1.f:1.f-float(smooth(1760.,1980.,range));
            const auto layer=[&](int band,float first,float last){
                if(first>=last)return;
                const float coverage[]={first,last};
                [pass setFragmentBytes:coverage length:sizeof(coverage) atIndex:2];
                const auto& mesh=cell.level[band];
                if(painted){
                    [pass setVertexBuffer:mesh.ambient offset:0 atIndex:2];
                    [pass setFragmentBuffer:mesh.slots offset:0 atIndex:3];
                }
                mesh.draw(pass);
                fine.visible[band]++;fine.rendered[band]+=mesh.count/3;
            };
            layer(0,0.f,std::min(1.f-mixLevel,farEnd));
            layer(1,1.f-mixLevel,farEnd);
        }
    }
