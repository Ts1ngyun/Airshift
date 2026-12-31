// Only our own pre-HUD HDR colour buffer is visible to this effect. Never
// read the desktop, depth, actor IDs, AI paths or the post-composite reticle.
    struct Sample {
        Target staging;air::GlassView lens{};
        int side=0;bool cockpit=false;
    };
    std::array<Sample,3> exposures{};
    air::OpticalSight sight;
    double sent=-1;
    bool wasCockpit=false;
    unsigned next=0,busy=0;
    int glassSize=0;
    Target mono;Com<ID3D11RenderTargetView> monoTarget;
    bool observing()const{
        return game.drill.aa()&&!game.opt.legacyFlight&&game.drill.leadMode==1&&
               (game.selected()==air::Weapon::AA30||game.selected()==air::Weapon::AA20);
    }
    void resetOptic(){
        if(sent<0&&busy==0)return;
        sent=-1.;next=busy=0;sight.clear();
    }
    void observe(){
        const double now=game.ord.time;
        if(!observing()){resetOptic();return;}
        if(now<sent-.001||c.pilot!=wasCockpit)resetOptic();
        while(busy){
            auto& sample=exposures[next];
            D3D11_MAPPED_SUBRESOURCE data{};
            HRESULT ok=ctx->Map(sample.staging.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&data);
            if(ok==DXGI_ERROR_WAS_STILL_DRAWING)break;
            if(SUCCEEDED(ok)){
                const int n=sample.side;
                std::vector<uint8_t> bytes(size_t(n)*n);
                auto* p=static_cast<const uint8_t*>(data.pData);
                for(int y=0;y<n;y++)memcpy(bytes.data()+y*n,p+size_t(y)*data.RowPitch,n);
                ctx->Unmap(sample.staging.Get(),0);
                if(sample.cockpit==c.pilot&&now-sample.lens.time<.15)sight.ingest(sample.lens,bytes);
            }
            next=(next+1)%exposures.size();--busy;
        }
        game.drill.visual(sight,c,game.jet,game.ord.spec(game.selected()),now);
    }
    // Wide-angle views need more samples per silhouette than a downscaled
    // framebuffer contains. Draw the same colour scene through a clipped
    // D3D11 viewport. No object positions, IDs or depth are read by the
    // tracking routine. Only the viewport changes, never the simulation.
    static constexpr double tileFocal=1800.;
    struct OpticalTile {
        int side=0,ms=0;
        Target resolved,edges;
        Tex image;
        Com<ID3D11RenderTargetView> colour;
        Com<ID3D11DepthStencilView> depth;
    } tile;
    bool tileUnavailable=false;
    int prepareOptic(double fraction){
        if(!observing()||busy==exposures.size()||tileUnavailable)return 0;
        const double now=std::max(0.,game.ord.time+(fraction-1.)*dt);
        const double native=.5*h/std::tan(.5*c.vfov*air::rad);
        if(now-sent<1./30.-.0001||native>=1450.||native<=0.)return 0;
        const int side=std::min(768,std::min(w,h)/8*8);
        if(side<48)return 0;
        const double scale=tileFocal/native;
        const double left=.5*side-(.5*w+c.sightX*h)*scale;
        const double top=.5*side-(.5-c.sightY)*h*scale;
        if(std::max(w*scale,h*scale)>32767.||std::max(std::abs(left),std::abs(top))>32767.)return 0;
        if(tile.side!=side||tile.ms!=samples){
            tile={};
            try{
                tile.resolved=texture(side,side,color,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE);
                tile.image=view(tile.resolved);tile.ms=samples;tile.side=side;
                if(samples>1)tile.edges=texture(side,side,color,D3D11_BIND_RENDER_TARGET,samples);
                auto depth=texture(side,side,DXGI_FORMAT_D32_FLOAT,D3D11_BIND_DEPTH_STENCIL,samples);
                dx(gpu->CreateRenderTargetView(samples>1?tile.edges.Get():tile.resolved.Get(),nullptr,&tile.colour),"光学画面");
                dx(gpu->CreateDepthStencilView(depth.Get(),nullptr,&tile.depth),"光学景深");
            }catch(const std::runtime_error&){tile={};tileUnavailable=true;return 0;}
        }
        const D3D11_VIEWPORT crop={float(left),float(top),float(w*scale),float(h*scale),0.,1.};
        ctx->RSSetViewports(1,&crop);
        ctx->OMSetRenderTargets(1,tile.colour.GetAddressOf(),tile.depth.Get());
        constexpr float clear[4]={.12f,.12f,.12f,1.f};
        ctx->ClearRenderTargetView(tile.colour.Get(),clear);
        ctx->ClearDepthStencilView(tile.depth.Get(),D3D11_CLEAR_DEPTH,0,0);
        scene(false,fraction);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        if(samples>1)ctx->ResolveSubresource(tile.resolved.Get(),0,tile.edges.Get(),0,color);
        viewport(w,h);
        return side;
    }
    void recordOptic(double fraction,int detail){
        if(!observing()||busy==exposures.size())return;
        const double now=std::max(0.,game.ord.time+(fraction-1.)*dt);
        if(now-sent<1./30.-.0001)return;
        const double native=.5*h/std::tan(.5*c.vfov*rad);
        const double f=detail?tileFocal:native;
        const double crop=detail?double(detail):std::min(w,h)*(.61+.39*smooth(1.8,3.05,f/h));
        const double scale=std::max(1.,crop/1840.);
        const int n=std::min(1840,int(crop/scale)/8*8);if(n<48)return;
        if(glassSize!=n){
            mono=texture(n,n,DXGI_FORMAT_R8_UNORM,D3D11_BIND_RENDER_TARGET);
            dx(gpu->CreateRenderTargetView(mono.Get(),nullptr,monoTarget.ReleaseAndGetAddressOf()),"防空车光学视场");
            glassSize=n;
        }
        auto& sample=exposures[(next+busy)%exposures.size()];
        if(sample.side!=n){
            D3D11_TEXTURE2D_DESC d{};mono->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;
            d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            dx(gpu->CreateTexture2D(&d,nullptr,sample.staging.ReleaseAndGetAddressOf()),"光学采样");
            sample.side=n;
        }
        const double span=h*f/(native*scale);
        const double dxEye=c.offsetX-(detail?c.sightX:0.);
        const double dyEye=c.offsetY-(detail?c.sightY:0.);
        sample.lens={c.pos,c.rot,now,f/scale,n*.5+dxEye*span,n*.5-dyEye*span,n,n};
        sample.lens.boreOffsetY=(c.offsetY-c.sightY)*span;
        sample.cockpit=wasCockpit=c.pilot;
        if(detail){
            bindTexture(0,tile.image);
            struct ImageSize {uint32_t flags;float pad,x,y;};
            constants(0,ImageSize{0,0,1.f/detail,1.f/detail});
        }
        struct Optic {F4 info,region;};
        constants(1,Optic{{float(n),float(scale),float(std::max(6.,f*.009)),sight.active(now)?1.f:0.f},
                          {(detail?detail:w)*.5f,(detail?detail:h)*.5f,float(detail),samples>1||scale>1.?1.f:0.f}});
        viewport(n,n);ctx->OMSetRenderTargets(1,monoTarget.GetAddressOf(),nullptr);
        ctx->PSSetShader(programs.at("OpticPS").Get(),nullptr,0);ctx->Draw(3,0);
        ctx->OMSetRenderTargets(1,back.GetAddressOf(),nullptr);viewport(w,h);
        ctx->CopyResource(sample.staging.Get(),mono.Get());sent=now;++busy;
    }
