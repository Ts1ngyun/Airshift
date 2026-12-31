// AIRSHIFT native Windows renderer. Common geometry, cockpit placement and FX
// come from the platform-neutral scene in the desktop player.
#pragma once
#include "Platform.h"
#include "Interface.inl"
#include "WinLivery.inl"
#include "../MacPreview/DeckFraming.h"
#include "../Workshop/Seal.h"
using Host=inspection::FAirshiftRun;
using Page=inspection::EFlightPage;
struct Uniforms {F4 eye,forward,right,up,lens,origin,x,y,z,anchor,eyeOffset,flash0,flash1;};
static_assert(sizeof(Uniforms)==13*16);
struct Preview {
    DeckFraming deckFrame;
    int studioBody=-1,studioFace=0;
    double studioLeft=0.,studioRight=.7,studioTop=.1,studioBottom=.9,studioScale=1.;
    void inspectPaint(double aspect){
        const auto& plane=livery.shape.at(studioBody);
        const auto axis=air_livery::axes[studioFace];
        const double width=std::max(.08,(studioRight-studioLeft)*aspect);
        const double height=std::max(.08,studioBottom-studioTop);
        const double dist=std::max(12.,plane.extent.length()*3.2);
        const double span=std::max(plane.width(studioFace)/width,plane.height(studioFace)/height);
        c.pilot=false;c.bodyRot={};c.bodyPos=Vec3{0.,0.,550.}-plane.center;
        c.rot=Quat::euler(axis.az*rad,axis.el*rad,0.);
        c.pos=c.bodyPos+plane.center+axis.facing*dist;
        c.vfov=2.*std::atan(.62*span/(dist*studioScale))/rad;
        c.offsetX=aspect*((studioLeft+studioRight)*.5-.5);
        c.offsetY=.5-(studioTop+studioBottom)*.5;
    }
    Pilot pilot;
    RangeSession game;
    FlightModels models;
    air_livery::Bank livery;
    AirShadow mask;
    air::showroom::Scene hall;
    std::vector<Surface> world;
    fs::path content,folder,mapHome;
    inspection::AAirshiftHUD hud;
    inspection::FWorld viewer;
    Camera c;
    Uniforms u{};
    int w=0,h=0,samples=1,requestedSamples=0;
    Com<ID3D11Device> gpu;
    Com<ID3D11DeviceContext> ctx;
    Com<IDXGISwapChain> swap;
    Com<ID3D11InputLayout> layout,solarLayout;
    Com<ID3D11VertexShader> frameVS,displayVS,sunVS;
    Com<ID3D11DepthStencilState> zWrite,zRead,noZ;
    Com<ID3D11RasterizerState> raster;
    Com<ID3D11BlendState> glass,fire,solarBlend[2];
    Com<ID3D11SamplerState> sampler[5];
    Com<ID3D11RenderTargetView> back,target;
    Com<ID3D11DepthStencilView> z;
    using Target=Com<ID3D11Texture2D>;
    Target sceneTexture,edges,layer;
    Tex hdr,overlay,personalSun;
    std::map<string,Com<ID3D11PixelShader>,std::less<>> programs;
    std::map<string,Tex,std::less<>> maps,userTextures;
    std::array<Buffer,4> uniformBuffers;
    bool aridRange=false;
    static constexpr DXGI_FORMAT color=DXGI_FORMAT_R16G16B16A16_FLOAT;
    static constexpr DXGI_FORMAT screen=DXGI_FORMAT_B8G8R8A8_UNORM;
    static constexpr DXGI_FORMAT srgb=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    struct Mesh {Buffer vb,ib;UINT count=0;};
    std::map<const Surface*,Mesh> buffers;
    std::vector<unsigned char> binary(const string& name){
        auto bytes=air_packs::doc::bytes(folder/"Shaders"/(name+".cso"),4*1024*1024);
        check(bytes.size()>32&&!memcmp(bytes.data(),"DXBC",4),"缺少着色器 "+name);return bytes;
    }
    void shaders(){
        auto vs=[this](auto& dest,const string& name){
            auto b=binary(name);dx(gpu->CreateVertexShader(b.data(),b.size(),nullptr,&dest),name);
            return b;
        };
        auto b=vs(frameVS,"FrameVS");vs(displayVS,"DisplayVS");auto solar=vs(sunVS,"SunVS");
        const D3D11_INPUT_ELEMENT_DESC fmt[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,32,D3D11_INPUT_PER_VERTEX_DATA,0}};
        dx(gpu->CreateInputLayout(fmt,4,b.data(),b.size(),&layout),"顶点布局");
        dx(gpu->CreateInputLayout(fmt,1,solar.data(),solar.size(),&solarLayout),"阴影顶点布局");
        for(const char* name:{"Showroom","Sky","Ground","Cliff","Water","Road","Runway","Trees","Scenery","Metal",
                "Practice","PracticeGround","PracticeRock","PracticeArid","PracticeNormal","PracticeCampus","PracticeCampusNormal",
                "PracticeStructure","PracticeMapped","Hull","Alloy","Glass","Screen","Shell","Flame","Vapor","Gauge","PresentPS","SunPS","OpticPS"}){
            auto data=binary(name);
            dx(gpu->CreatePixelShader(data.data(),data.size(),nullptr,&programs[name]),string("像素着色器 ")+name);
        }
    }
    void states(){
        D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;
        r.DepthClipEnable=TRUE;r.MultisampleEnable=TRUE;
        dx(gpu->CreateRasterizerState(&r,&raster),"光栅");
        D3D11_DEPTH_STENCIL_DESC ds{};
        ds.DepthFunc=D3D11_COMPARISON_GREATER_EQUAL;ds.DepthEnable=TRUE;
        ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;
        dx(gpu->CreateDepthStencilState(&ds,&zWrite),"深度");
        ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
        dx(gpu->CreateDepthStencilState(&ds,&zRead),"半透明深度");
        ds.DepthEnable=FALSE;dx(gpu->CreateDepthStencilState(&ds,&noZ),"屏幕深度");
        D3D11_BLEND_DESC mix{};auto& a=mix.RenderTarget[0];
        a.BlendEnable=TRUE;a.BlendOp=a.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        a.SrcBlend=D3D11_BLEND_SRC_ALPHA;a.SrcBlendAlpha=D3D11_BLEND_ONE;
        a.DestBlend=a.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;a.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        dx(gpu->CreateBlendState(&mix,&glass),"玻璃混合");
        a.DestBlend=D3D11_BLEND_ONE;dx(gpu->CreateBlendState(&mix,&fire),"尾焰混合");a.BlendEnable=FALSE;
        for(unsigned k=0;k<2;k++){
            a.RenderTargetWriteMask=k?12:3;
            dx(gpu->CreateBlendState(&mix,&solarBlend[k]),"阴影通道");
        }
        for(unsigned i=0;i<5;++i){
            D3D11_SAMPLER_DESC desc{};
            desc.AddressU=desc.AddressV=desc.AddressW=(i==2||i==3)?D3D11_TEXTURE_ADDRESS_CLAMP:D3D11_TEXTURE_ADDRESS_WRAP;
            desc.ComparisonFunc=D3D11_COMPARISON_NEVER;
            desc.Filter=i==2?D3D11_FILTER_MIN_MAG_MIP_POINT:i==4?D3D11_FILTER_ANISOTROPIC:D3D11_FILTER_MIN_MAG_MIP_LINEAR;
            desc.MaxAnisotropy=i==4?8:1;desc.MaxLOD=D3D11_FLOAT32_MAX;
            dx(gpu->CreateSamplerState(&desc,&sampler[i]),"纹理采样");
            ctx->PSSetSamplers(i,1,sampler[i].GetAddressOf());
        }
        std::array<UINT,4> sizes={sizeof(Uniforms),sizeof(air_livery::Uniform),sizeof(F4),176};
        for(unsigned k=0;k<sizes.size();k++){
            D3D11_BUFFER_DESC d{};d.Usage=D3D11_USAGE_DYNAMIC;d.ByteWidth=sizes[k];d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
            dx(gpu->CreateBuffer(&d,nullptr,&uniformBuffers[k]),"常量缓冲");
            ctx->PSSetConstantBuffers(k,1,uniformBuffers[k].GetAddressOf());
        }
        ctx->VSSetConstantBuffers(0,1,uniformBuffers[0].GetAddressOf());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->RSSetState(raster.Get());
    }
    template<class T> void constants(UINT slot,const T& value){
        D3D11_MAPPED_SUBRESOURCE ptr{};
        dx(ctx->Map(uniformBuffers.at(slot).Get(),0,D3D11_MAP_WRITE_DISCARD,0,&ptr),"更新材质");
        memcpy(ptr.pData,&value,sizeof(value));ctx->Unmap(uniformBuffers[slot].Get(),0);
    }
    void init(){
        DXGI_SWAP_CHAIN_DESC sc{};sc.BufferCount=2;sc.BufferDesc.Format=screen;
        sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sc.SampleDesc.Count=1;
        sc.OutputWindow=mainWindow;sc.Windowed=TRUE;sc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        const D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
        auto make=[&]{return D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,&level,1,D3D11_SDK_VERSION,&sc,
            swap.ReleaseAndGetAddressOf(),gpu.ReleaseAndGetAddressOf(),nullptr,ctx.ReleaseAndGetAddressOf());};
        if(FAILED(make())){sc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;dx(make(),"需要支持 Direct3D 11 的显卡和显卡驱动");}
        Com<IDXGIFactory> factory;
        if(SUCCEEDED(swap->GetParent(IID_PPV_ARGS(&factory))))factory->MakeWindowAssociation(mainWindow,DXGI_MWA_NO_ALT_ENTER);
        states();shaders();hud.start();
        air_seal::setup();air_seal::loadFlight(content/"Flight");
#include "WinLoad.inl"
    }
    Target texture(UINT x,UINT y,DXGI_FORMAT format,UINT flags,UINT ms=1,UINT mips=1){
        D3D11_TEXTURE2D_DESC d{};d.Width=x;d.Height=y;d.MipLevels=mips;d.ArraySize=1;d.Format=format;d.SampleDesc.Count=ms;
        d.BindFlags=flags;if(!mips)d.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
        Target t;dx(gpu->CreateTexture2D(&d,nullptr,&t),"显存不足或纹理格式不受支持");return t;
    }
    Tex view(const Target& t){
        Tex v;dx(gpu->CreateShaderResourceView(t.Get(),nullptr,&v),"纹理视图");return v;
    }
    Tex rgba(UINT x,UINT y,const void* data,DXGI_FORMAT format=srgb,bool mip=true){
        auto t=texture(x,y,format,D3D11_BIND_SHADER_RESOURCE|(mip?D3D11_BIND_RENDER_TARGET:0),1,mip?0:1);
        ctx->UpdateSubresource(t.Get(),0,nullptr,data,x*4,0);auto v=view(t);
        if(mip)ctx->GenerateMips(v.Get());return v;
    }
    Tex pixels(UINT x,UINT y,const std::vector<std::uint32_t>& data,bool linear=false){
        check(data.size()==size_t(x)*y,"像素尺寸");
        return rgba(x,y,data.data(),linear?DXGI_FORMAT_R8G8B8A8_UNORM:srgb,false);
    }
    const Tex& get(const string& name){
        if(auto i=maps.find(name);i!=maps.end())return i->second;
        Image data;data.read(content/"Flight"/"Textures"/(name+".png"));
        const bool linear=name.starts_with("Finish")||name=="Drop936Normal"||name=="Drop936MRA"||name=="Drop936Dust";
        return maps[name]=rgba(data.w,data.h,data.bytes.data(),linear?DXGI_FORMAT_R8G8B8A8_UNORM:srgb);
    }
    void bindTexture(UINT slot,const Tex& t){ctx->PSSetShaderResources(slot,1,t.GetAddressOf());}
    void unbind(){
        ID3D11ShaderResourceView* blank[31]{};ctx->PSSetShaderResources(0,31,blank);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
    }
    void size(int x,int y){
        const int q=!pilot.fxaa||!game.opt.quality?1:game.opt.quality==1?2:4;
        if(x==w&&y==h&&q==requestedSamples&&back)return;
        unbind();back.Reset();target.Reset();z.Reset();hdr.Reset();edges.Reset();sceneTexture.Reset();layer.Reset();overlay.Reset();
        dx(swap->ResizeBuffers(0,UINT(x),UINT(y),DXGI_FORMAT_UNKNOWN,0),"调整窗口");
        Target b;dx(swap->GetBuffer(0,IID_PPV_ARGS(&b)),"帧缓冲");
        dx(gpu->CreateRenderTargetView(b.Get(),nullptr,&back),"帧目标");
        w=x;h=y;requestedSamples=q;samples=q;tile={};tileUnavailable=false;
        while(samples>1){
            UINT col=0,depth=0;
            gpu->CheckMultisampleQualityLevels(color,samples,&col);
            gpu->CheckMultisampleQualityLevels(DXGI_FORMAT_D32_FLOAT,samples,&depth);
            if(col&&depth)break;samples/=2;
        }
        sceneTexture=texture(w,h,color,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);hdr=view(sceneTexture);
        if(samples>1)edges=texture(w,h,color,D3D11_BIND_RENDER_TARGET,samples);
        dx(gpu->CreateRenderTargetView(samples>1?edges.Get():sceneTexture.Get(),nullptr,&target),"HDR 缓冲");
        auto depth=texture(w,h,DXGI_FORMAT_D32_FLOAT,D3D11_BIND_DEPTH_STENCIL,samples);
        dx(gpu->CreateDepthStencilView(depth.Get(),nullptr,&z),"深度缓冲");
        layer=texture(w,h,screen,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);overlay=view(layer);
        hud.set(layer.Get(),w,h);
    }
    template<class V> Buffer makeBuffer(const std::vector<V>& values,UINT bind){
        check(!values.empty()&&values.size()<=UINT32_MAX/sizeof(V),"无效的模型缓冲");
        D3D11_BUFFER_DESC desc{};desc.ByteWidth=UINT(values.size()*sizeof(V));
        desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=bind;
        D3D11_SUBRESOURCE_DATA data{values.data(),0,0};Buffer buffer;
        dx(gpu->CreateBuffer(&desc,&data,&buffer),"模型显存分配");return buffer;
    }
    Mesh upload(const std::vector<Vertex>& v,const std::vector<uint32_t>& i){
        return {makeBuffer(v,D3D11_BIND_VERTEX_BUFFER),makeBuffer(i,D3D11_BIND_INDEX_BUFFER),UINT(i.size())};
    }
    void setMesh(const Mesh& m){
        const UINT stride=sizeof(Vertex),offset=0;
        ctx->IASetVertexBuffers(0,1,m.vb.GetAddressOf(),&stride,&offset);
        ctx->IASetIndexBuffer(m.ib.Get(),DXGI_FORMAT_R32_UINT,0);
    }
    const Mesh& surface(const Surface& m){
        auto [it,created]=buffers.try_emplace(&m);
        if(created)it->second=upload(m.vertices,m.indices);return it->second;
    }
    void use(const string& label){
        auto i=programs.find(label);
        check(i!=programs.end(),"缺少材质 "+label);
        const bool alpha=label=="Glass"||label=="Flame"||label=="Vapor";
        ctx->PSSetShader(i->second.Get(),nullptr,0);
        ctx->OMSetDepthStencilState(alpha?zRead.Get():zWrite.Get(),0);
        ctx->OMSetBlendState(!alpha?nullptr:label=="Flame"?fire.Get():glass.Get(),nullptr,~0u);
        constants(0,u);
    }
    void render(const Surface& m,const Transform& root={},bool transient=false,int decal=-1){
        if(m.indices.empty()||m.vertices.empty())return;
        string label=m.texture;
        if(label=="Shell"){
            bindTexture(9,get("Drop936Color"));bindTexture(10,get("Drop936Normal"));bindTexture(11,get("Drop936MRA"));
        }else if(label=="Vapor")bindTexture(9,get("Drop936Dust"));
        else if(label=="MapLab_Base")label=aridRange?"PracticeArid":"Ground";
        else if(label.starts_with("MapLab_")){
            auto i=userTextures.find(label);if(i==userTextures.end())return;
            bindTexture(9,i->second);
            const bool campus=aridRange&&fine.active()&&m.name.starts_with("World.HLOD0");
            if(auto j=fine.normal.find(m.name);j!=fine.normal.end()){
                bindTexture(10,j->second);label=campus?"PracticeCampusNormal":"PracticeNormal";
            }else label=campus?"PracticeCampus":m.name=="Airshift.Landscape.v1"?"PracticeGround":
               (m.name=="RockClad"||m.name=="Airshift.Rock.v1")?"PracticeRock":"Practice";
        }else if(!programs.contains(label)){
            if(label=="Panel"){label="Screen";bindTexture(9,maps.at("Panel"));}
            else{
                const bool alloy=label=="F35N_0"||label=="F35N_2";
                bindTexture(9,get(label));
                if(alloy){
                    string base=label=="F35N_0"?"Finish0_":"Finish2_";
                    bindTexture(10,get(base+"normal"));bindTexture(11,get(base+"specular"));
                }
                label=alloy?"Alloy":"Hull";
                if(decal>=0&&livery.active[decal].uniform.state.x>0&&livery.shape[decal].depth){
                    const auto& item=livery.active[decal];
                    constants(1,item.uniform);bindTexture(12,item.design.art->pixels);bindTexture(13,livery.shape[decal].depth);
                }else constants(1,air_livery::Uniform{});
            }
        }
        u.eyeOffset=vec(root.pos-c.pos);u.origin=vec(root.pos,root.scale);
        u.x=vec(root.rot.forward());u.y=vec(root.rot.right());u.z=vec(root.rot.up());
        use(label);
        if(transient){auto mesh=upload(m.vertices,m.indices);setMesh(mesh);}
        else setMesh(surface(m));
        ctx->DrawIndexed(UINT(m.indices.size()),0,0);
    }
    void viewport(int x,int y){
        D3D11_VIEWPORT v={0,0,float(x),float(y),0,1};ctx->RSSetViewports(1,&v);
    }
#include "HDMap.inl"
#include "WinScene.inl"
#include "Optic.inl"
    void draw(bool hangar,double fraction,bool vsync,bool flying){
        viewport(w,h);ctx->OMSetRenderTargets(1,target.GetAddressOf(),z.Get());
        const float dark[]={.12f,.12f,.12f,1.f};
        ctx->ClearRenderTargetView(target.Get(),dark);
        ctx->ClearDepthStencilView(z.Get(),D3D11_CLEAR_DEPTH,0,0);
        ctx->IASetInputLayout(layout.Get());ctx->VSSetShader(frameVS.Get(),nullptr,0);
        scene(hangar,fraction);
        const int detail=flying?prepareOptic(fraction):0;
        ctx->OMSetRenderTargets(1,back.GetAddressOf(),nullptr);
        if(samples>1)ctx->ResolveSubresource(sceneTexture.Get(),0,edges.Get(),0,color);
        ctx->OMSetDepthStencilState(noZ.Get(),0);ctx->OMSetBlendState(nullptr,nullptr,~0u);
        ctx->IASetInputLayout(nullptr);ctx->VSSetShader(displayVS.Get(),nullptr,0);
        ctx->PSSetShader(programs.at("PresentPS").Get(),nullptr,0);
        bindTexture(0,hdr);bindTexture(1,overlay);
        const uint32_t aa=(pilot.fxaa?1u:0u)|(samples>1?2u:0u)|(game.opt.effects?4u:0u)|((fine.active()&&!hangar)?16u:0u);
        struct Finish {uint32_t aa;float pad,x,y;};
        constants(0,Finish{aa,0,1.f/w,1.f/h});
        ctx->Draw(3,0);
        if(flying)recordOptic(fraction,detail);
        unbind();
        auto result=swap->Present(vsync?1:0,0);
        if(result==DXGI_STATUS_OCCLUDED)Sleep(60);
        if(FAILED(result)){
            dx(gpu->GetDeviceRemovedReason(),"显卡设备丢失");dx(result,"提交画面");
        }
    }
};
