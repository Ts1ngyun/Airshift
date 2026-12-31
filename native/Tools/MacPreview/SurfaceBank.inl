// Optional surface table for the exact, catalogued SpaceCenter grid.
// Single-pass tier-2 Metal binding, no new draw call per material. The
// previous HLOD textures and mesh shading remain valid without this section.
    Tex readSurfacePage(DataStream& stream){
        const auto w=stream.number(),h=stream.number(),count=stream.number();
        const auto kind=stream.number(),srgb=stream.number();
        check(w&&w<=4096&&h&&h<=4096&&count&&count<=13&&srgb<=1&&
            (1u<<(count-1))<=std::max(w,h),"material dimensions");
        MTLPixelFormat fmt=MTLPixelFormatInvalid;
        switch(kind){
            case 1:fmt=srgb?MTLPixelFormatBC1_RGBA_sRGB:MTLPixelFormatBC1_RGBA;break;
            case 2:fmt=srgb?MTLPixelFormatBC3_RGBA_sRGB:MTLPixelFormatBC3_RGBA;break;
            case 3:if(!srgb)fmt=MTLPixelFormatBC5_RGUnorm;break;
            case 4:fmt=srgb?MTLPixelFormatBC7_RGBAUnorm_sRGB:MTLPixelFormatBC7_RGBAUnorm;break;
            case 5:fmt=srgb?MTLPixelFormatBGRA8Unorm_sRGB:MTLPixelFormatBGRA8Unorm;break;
        }
        check(fmt!=MTLPixelFormatInvalid&&(kind==5||(!(w%4)&&!(h%4))),"material GPU format");
        const auto unit=kind==5?1u:4u,stride=kind==1?8u:kind==5?4u:16u;
        auto* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:count>1];
        d.storageMode=MTLStorageModeShared;d.usage=MTLTextureUsageShaderRead;d.mipmapLevelCount=count;
        std::vector<uint8_t> bytes;
        Tex page=nil;
        for(unsigned i=0;i<count;++i){
            const auto x=std::max(1u,w>>i),y=std::max(1u,h>>i);
            const auto row=((x+unit-1)/unit)*stride,n=((y+unit-1)/unit)*row;
            check(n==stream.number()&&n<=stream.budget,"material mip offset");
            if(!i){page=[gpu newTextureWithDescriptor:d];check(page!=nil,"material texture allocation");}
            bytes.resize(n);stream.take(bytes.data(),n);
            [page replaceRegion:MTLRegionMake2D(0,0,x,y) mipmapLevel:i withBytes:bytes.data() bytesPerRow:row];
        }
        return page;
    }
    void bindSurfaces(DataStream& stream){
        char mark[8],digest[64];stream.take(mark,8);stream.take(digest,64);
        const auto images=stream.number(),records=stream.number(),tiers=stream.number();
        check(string(mark,8)=="ASMFAB01"&&string(digest,64)==air_packs::catalog[1].parts[3].sha&&
              images>0&&images<1536&&records>0&&records<=2047&&tiers==fine.cells.size()*2,"material identity");
        if(gpu.argumentBuffersSupport!=MTLArgumentBuffersTier2)return;
        auto fn=[lib newFunctionWithName:@"pPracticeMapped"];
        check(fn!=nil,"mapped surface shader");
        auto encoder=[fn newArgumentEncoderWithBufferIndex:5];
        check(encoder&&encoder.encodedLength,"surface arguments");
        Atlas ink;
        ink.table=[gpu newBufferWithLength:encoder.encodedLength options:MTLResourceStorageModeShared];
        check(ink.table!=nil,"surface table allocation");
        [encoder setArgumentBuffer:ink.table offset:0];
        ink.images.reserve(images+1);
        ink.images.push_back(pixels(1,1,{0xffffffffu}));
        [encoder setTexture:ink.images[0] atIndex:0];
        for(unsigned i=1;i<=images;++i)@autoreleasepool{
            Tex page=readSurfacePage(stream);
            ink.images.push_back(page);[encoder setTexture:page atIndex:i];
        }
        for(unsigned i=images+1;i<1536;++i)[encoder setTexture:ink.images[0] atIndex:i];
        struct Channels {uint32_t refs[15];uint32_t flags;float values[28];};
        static_assert(sizeof(Channels)==176);
        const size_t len=(records+1)*sizeof(Channels);
        ink.params=[gpu newBufferWithLength:len options:MTLResourceStorageModeShared];
        check(ink.params!=nil,"surface constants");
        auto rows=static_cast<Channels*>(ink.params.contents);
        rows[0]={};stream.take(rows+1,records*sizeof(Channels));ink.slots=records;
        for(unsigned i=1;i<=records;++i){
            auto& row=rows[i];
            check(row.refs[0]>0&&row.flags<16,"surface flags");
            for(auto t:row.refs)check(t<=images,"surface page reference");
            for(auto f:row.values)check(std::isfinite(f)&&std::abs(f)<65536.f,"surface coefficient");
        }
        for(auto& cell:fine.cells)for(int level=0;level<2;++level){
            auto& piece=cell.level[level];const unsigned count=piece.count/3;
            const auto runs=stream.number(),verts=stream.number();
            check(verts*sizeof(Vertex)==piece.vertices.length&&runs>0&&runs<=count&&
                  size_t(runs)*8+verts<=stream.budget,"material section bounds");
            piece.ambient=[gpu newBufferWithLength:verts options:MTLResourceStorageModeShared];
            piece.slots=[gpu newBufferWithLength:count*2 options:MTLResourceStorageModeShared];
            check(piece.ambient&&piece.slots,"material section allocation");
            stream.take(piece.ambient.contents,verts);
            auto index=static_cast<uint16_t*>(piece.slots.contents);
            uint32_t at=0;
            for(uint32_t k=0;k<runs;++k){
                const auto n=stream.number(),slot=stream.number();
                check(n&&n<=count-at&&slot<=records,"material triangle interval");
                std::fill_n(index+at,n,uint16_t(slot));at+=n;
                if(slot)ink.coverage[level]+=n;
            }
            check(at==count,"surface triangle count");
        }
        check(!stream.budget,"extra texture bytes");
        fine.atlas=std::move(ink);
    }
    void declareSurfaces(){
        const auto& ink=fine.atlas;
        [pass setFragmentBuffer:ink.params offset:0 atIndex:4];
        [pass setFragmentBuffer:ink.table offset:0 atIndex:5];
        // The command buffer retains each referenced page until GPU completion.
        __unsafe_unretained id<MTLResource> pages[128];
        for(size_t first=0;first<ink.images.size();first+=128){
            const size_t n=std::min(size_t(128),ink.images.size()-first);
            for(size_t j=0;j<n;++j)pages[j]=ink.images[first+j];
            [pass useResources:pages count:n usage:MTLResourceUsageRead stages:MTLRenderStageFragment];
        }
    }
