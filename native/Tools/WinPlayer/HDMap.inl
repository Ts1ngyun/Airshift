// Same HLOD, BCn pages, AO and two static sun maps as the Metal renderer.
// A D3D11 draw has at most 15 local texture bindings, so sort indices once
// within each already-culled cell rather than rebinding per triangle.
    struct Channels {uint32_t refs[15],flags;float values[28];};
    static_assert(sizeof(Channels)==176);
    struct Section {UINT first,count,slot;};
    struct MeshBuffer {
        UINT count=0;
        std::vector<Vertex> v;
        std::vector<uint32_t> i;
        std::vector<Section> draws;
        Mesh gpuData;
    };
#include "WinGrid.inl"
    Tex readPage(DataStream& s,UINT w,UINT h,UINT levels,UINT kind,bool isSRGB,bool sized){
        check(w&&h&&w<=4096&&h<=4096&&levels&&levels<=13&&(1u<<(levels-1))<=std::max(w,h)&&
            (kind==5||(!(w%4)&&!(h%4))),"地图贴图尺寸");
        DXGI_FORMAT f{};
        switch(kind){
            case 1:f=isSRGB?DXGI_FORMAT_BC1_UNORM_SRGB:DXGI_FORMAT_BC1_UNORM;break;
            case 2:f=isSRGB?DXGI_FORMAT_BC3_UNORM_SRGB:DXGI_FORMAT_BC3_UNORM;break;
            case 3:check(!isSRGB,"法线格式");f=DXGI_FORMAT_BC5_UNORM;break;
            case 4:f=isSRGB?DXGI_FORMAT_BC7_UNORM_SRGB:DXGI_FORMAT_BC7_UNORM;break;
            case 5:f=isSRGB?DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:DXGI_FORMAT_B8G8R8A8_UNORM;break;
            default:throw std::runtime_error("地图贴图编码不受支持");
        }
        const auto block=kind==5?1u:4u,stride=kind==1?8u:kind==5?4u:16u;
        auto image=texture(w,h,f,D3D11_BIND_SHADER_RESOURCE,1,levels);
        std::vector<uint8_t> data;
        for(UINT k=0;k<levels;k++){
            auto x=std::max(1u,w>>k),y=std::max(1u,h>>k);
            UINT row=((x+block-1)/block)*stride,n=((y+block-1)/block)*row;
            check((!sized||n==s.number())&&n<=s.budget,"地图贴图长度");
            data.resize(n);s.take(data.data(),n);
            ctx->UpdateSubresource(image.Get(),k,nullptr,data.data(),row,0);
        }
        return view(image);
    }
    Tex blocks(DataStream& src,bool norm){return readPage(src,1024,1024,11,norm?3:1,!norm,false);}
    void bindSurfaces(DataStream& s){
        char tag[8],stamp[64];s.take(tag,8);s.take(stamp,64);
        auto pages=s.number(),records=s.number(),tiers=s.number();
        check(string(tag,8)=="ASMFAB01"&&string(stamp,64)==air_packs::catalog[1].parts[3].sha&&pages&&pages<1536&&
            records&&records<=2047&&tiers==fine.cells.size()*2,"地图材质与网格不匹配");
        Atlas atlas;
        atlas.images.reserve(pages+1);
        atlas.images.push_back(pixels(1,1,{0xffffffffu}));
        for(UINT k=0;k<pages;k++){
            UINT w=s.number(),h=s.number(),levels=s.number(),kind=s.number(),rgb=s.number();
            check(rgb<2,"地图色域");
            atlas.images.push_back(readPage(s,w,h,levels,kind,rgb,true));
        }
        atlas.rows.resize(records+1);atlas.slots=records;
        s.take(atlas.rows.data()+1,records*sizeof(Channels));
        for(UINT k=1;k<=records;k++){
            auto& v=atlas.rows[k];
            check(v.refs[0]&&v.flags<16,"地图材质通道");
            for(auto t:v.refs)check(t<=pages,"地图纹理索引");
            for(float f:v.values)check(std::isfinite(f)&&std::abs(f)<65536.f,"地图材质参数");
        }
        for(auto& cell:fine.cells)for(auto& mesh:cell.level){
            const UINT runs=s.number(),verts=s.number(),count=mesh.count/3;
            check(verts==mesh.v.size()&&runs&&runs<=count&&size_t(runs)*8+verts<=s.budget,"地图分段边界");
            std::vector<uint8_t> ao(verts);s.take(ao.data(),verts);
            for(size_t n=0;n<verts;++n)mesh.v[n].color=(mesh.v[n].color&0x00ffffffu)|(uint32_t(ao[n])<<24);
            std::vector<Section> split;
            UINT at=0;
            for(UINT k=0;k<runs;++k){
                UINT n=s.number(),id=s.number();
                check(n&&n<=count-at&&id<=records,"地图分段索引");
                split.push_back({3*at,3*n,id});at+=n;
            }
            check(at==count,"地图三角面计数");
            std::stable_sort(split.begin(),split.end(),[](const Section& a,const Section& b){return a.slot<b.slot;});
            std::vector<uint32_t> ordered;ordered.reserve(mesh.i.size());
            for(const auto& r:split){
                if(mesh.draws.empty()||mesh.draws.back().slot!=r.slot)
                    mesh.draws.push_back({UINT(ordered.size()),0,r.slot});
                mesh.draws.back().count+=r.count;
                ordered.insert(ordered.end(),mesh.i.begin()+r.first,mesh.i.begin()+r.first+r.count);
            }
            mesh.i.swap(ordered);
        }
        check(!s.budget,"地图贴图尾部");
        fine.atlas=std::move(atlas);
    }
    void uploadCell(MeshBuffer& cell){
        cell.gpuData=upload(cell.v,cell.i);
        cell.v={};cell.v.shrink_to_fit();cell.i={};cell.i.shrink_to_fit();
    }
    void drawCell(const MeshBuffer& cell,bool painted){
        setMesh(cell.gpuData);
        if(!painted){ctx->DrawIndexed(cell.count,0,0);return;}
        for(const auto& draw:cell.draws){
            const auto& p=fine.atlas.rows.at(draw.slot);
            ID3D11ShaderResourceView* views[15]{};
            for(size_t i=0;i<15;++i)views[i]=fine.atlas.images[p.refs[i]].Get();
            ctx->PSSetShaderResources(16,15,views);constants(3,p);
            ctx->DrawIndexed(draw.count,draw.first,0);
        }
    }
    void bakeShadow(){
        constexpr UINT n=4096;
        auto t=texture(n,n,DXGI_FORMAT_R8G8B8A8_UNORM,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
        auto d=texture(n,n,DXGI_FORMAT_D32_FLOAT,D3D11_BIND_DEPTH_STENCIL);
        Com<ID3D11DepthStencilView> dz;Com<ID3D11RenderTargetView> dest;
        dx(gpu->CreateRenderTargetView(t.Get(),nullptr,&dest),"地图遮挡");
        dx(gpu->CreateDepthStencilView(d.Get(),nullptr,&dz),"地图深度");
        ctx->OMSetRenderTargets(1,dest.GetAddressOf(),dz.Get());
        const float blank[4]{};ctx->ClearRenderTargetView(dest.Get(),blank);
        viewport(n,n);ctx->IASetInputLayout(solarLayout.Get());ctx->VSSetShader(sunVS.Get(),nullptr,0);
        ctx->PSSetShader(programs.at("SunPS").Get(),nullptr,0);ctx->OMSetDepthStencilState(zWrite.Get(),0);
        for(int k=0;k<2;k++){
            ctx->ClearDepthStencilView(dz.Get(),D3D11_CLEAR_DEPTH,0,0);
            ctx->OMSetBlendState(solarBlend[k].Get(),nullptr,~0u);
            constants(0,k?F4{180,294,1664,0}:F4{0,0,7680,0});
            for(auto& m:world)if(!m.indices.empty()&&m.texture.starts_with("MapLab_")&&m.texture!="MapLab_Base"){
                setMesh(surface(m));ctx->DrawIndexed(UINT(m.indices.size()),0,0);
            }
            for(auto& cell:fine.cells){setMesh(cell.level[0].gpuData);ctx->DrawIndexed(cell.level[0].count,0,0);}
        }
        ctx->OMSetRenderTargets(0,nullptr,nullptr);personalSun=view(t);
    }
#include "WinMapSync.inl"
