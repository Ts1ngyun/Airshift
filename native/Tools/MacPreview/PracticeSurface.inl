// Methods of Preview. Imported buffers and textures exist only for the
// selected map. They are never looked up by paths in the built-in library.
    std::map<string,Tex> userTextures;
    Tex personalSun=nil;
    bool aridRange=false;
    void uploadSurface(const Surface& m,const Surface* key){
        auto v=[gpu newBufferWithBytes:m.vertices.data() length:sizeof(Vertex)*m.vertices.size() options:MTLResourceStorageModeShared];
        auto i=[gpu newBufferWithBytes:m.indices.data() length:sizeof(std::uint32_t)*m.indices.size() options:MTLResourceStorageModeShared];
        check(v&&i,"map buffer allocation");
        buffers[key]={v,i};
    }
    void syncMap(){
        userTextures.clear();aridRange=false;fine={};
        personalSun=nil;
        if(!game.terrain.imported())return;
        const auto layout=game.terrain.personal();
        readDetail(*layout);
        if(fine.active()){
            // Remove only the low-detail components present in the near/medium
            // set. Keep merged meshes as coverage for uncovered buildings.
            const bool hasGantries=detailSet(*layout)=="SpaceCenter";
            for(auto& m:world){
                if(hasGantries)clearCoveredShells(m);
                if(m.name=="Structures"){m.indices.clear();m.vertices.clear();}
                if(m.name=="RockClad"&&m.indices.size()==48582u*3){
                    // Retain 10 cliff proxies. The last two surfaces are
                    // the old 28,885 cave floor faces, now in the high set.
                    m.indices.resize((48582u-28885u)*3);
                }
                if(auto p=fine.paint.find(m.name);p!=fine.paint.end())userTextures[m.texture]=p->second;
            }
        }
        auto cmd=[queue commandBuffer];auto blit=[cmd blitCommandEncoder];
        userTextures["MapLab_Color"]=pixels(1,1,{0xffffffffu});
        userTextures["MapLab_Base"]=userTextures["MapLab_Color"];
        for(auto& map:layout->textures){
            if(userTextures.contains(map.name))continue;
            if(air::tacticalHalf(map.name)>0.){
                aridRange=map.name=="MapLab_Chart_SpaceCenter_v1";continue;
            }
            auto tex=texture(map.width,map.height,output,true);
            [tex replaceRegion:MTLRegionMake2D(0,0,map.width,map.height) mipmapLevel:0 withBytes:map.rgba.data() bytesPerRow:map.width*4];
            [blit generateMipmapsForTexture:tex];userTextures[map.name]=tex;
        }
        [blit endEncoding];
        // Both the vehicle and map shaders sample the same occluders.
        constexpr int size=4096;
        personalSun=texture(size,size,MTLPixelFormatRGBA8Unorm,false,true);
        auto* z=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:depth width:size height:size mipmapped:NO];
        z.storageMode=MTLStorageModePrivate;z.usage=MTLTextureUsageRenderTarget;
        auto sunDepth=[gpu newTextureWithDescriptor:z];
        check(sunDepth!=nil,"map depth allocation");
        for(auto& m:world)if(!m.indices.empty()&&m.texture.starts_with("MapLab_")&&m.texture!="MapLab_Base")uploadSurface(m,&m);
        for(int k=0;k<2;++k){
            auto* desc=[MTLRenderPipelineDescriptor new];
            desc.vertexFunction=[lib newFunctionWithName:@"mapSun"];
            desc.fragmentFunction=[lib newFunctionWithName:@"packedSun"];
            desc.colorAttachments[0].pixelFormat=MTLPixelFormatRGBA8Unorm;
            desc.colorAttachments[0].writeMask=k?MTLColorWriteMaskBlue|MTLColorWriteMaskAlpha:MTLColorWriteMaskRed|MTLColorWriteMaskGreen;
            desc.depthAttachmentPixelFormat=depth;
            NSError* e=nil;
            auto shader=[gpu newRenderPipelineStateWithDescriptor:desc error:&e];errorIf(e);
            auto* target=[MTLRenderPassDescriptor renderPassDescriptor];
            auto* a=target.colorAttachments[0];
            a.texture=personalSun;a.clearColor=MTLClearColorMake(0,0,0,0);
            a.loadAction=k?MTLLoadActionLoad:MTLLoadActionClear;a.storeAction=MTLStoreActionStore;
            auto* b=target.depthAttachment;b.texture=sunDepth;b.loadAction=MTLLoadActionClear;b.clearDepth=0;b.storeAction=MTLStoreActionDontCare;
            auto enc=[cmd renderCommandEncoderWithDescriptor:target];
            [enc setRenderPipelineState:shader];[enc setDepthStencilState:zWrite];
            const F4 tile=k?F4{180.f,294.f,1664.f,0}:F4{0,0,7680.f,0};
            [enc setVertexBytes:&tile length:sizeof(tile) atIndex:1];
            for(auto& m:world)if(!m.indices.empty()&&m.texture.starts_with("MapLab_")&&m.texture!="MapLab_Base"){
                auto& pair=buffers.at(&m);
                [enc setVertexBuffer:pair.first offset:0 atIndex:0];
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:m.indices.size() indexType:MTLIndexTypeUInt32
                             indexBuffer:pair.second indexBufferOffset:0];
            }
            for(const auto& cell:fine.cells)cell.level[0].draw(enc);
            [enc endEncoding];
        }
        [cmd commit];[cmd waitUntilCompleted];errorIf(cmd.error);
    }
