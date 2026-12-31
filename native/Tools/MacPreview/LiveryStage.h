// The studio builds an orthographic view of the real animated exterior.
// Draw through the same mesh, texture and lighting path as the Mac player.
#pragma once
namespace air_livery {
struct Stage {
    double yaw=90,tilt=0,zoom=1;
    Vec3 centre{};
    Quat basis{};
    double span=1.,density=1.;
    NSImage* picture=nil;
    Tex hdr=nil,zbuffer=nil,result=nil,msaa=nil;
    int width=0,height=0,samples=1;
    bool orbit=false;
    void face(int f){
        yaw=axes[f].az;tilt=axes[f].el;orbit=false;
    }
    void turn(double dx,double dy){
        yaw=std::remainder(yaw-dx*.43,360.);
        tilt=clamp(tilt+dy*.43,-90.,90.);
        orbit=true;
    }
    NSPoint project(NSRect view,Vec3 p)const{
        auto v=basis.conj().rotate(p-centre);
        auto k=density*view.size.width/width;
        return NSMakePoint(NSMidX(view)+v.y*k,NSMidY(view)-v.z*k);
    }
    void frame(const Model& model,Motion pose){
        basis=Quat::euler(yaw*rad,tilt*rad,0.);
        const Vec3 forward=basis.forward(),right=basis.right(),up=basis.up();
        Vec3 lo{1.e6,1.e6,1.e6},hi=-lo;
        for(const auto& part:model.parts){
            const auto transform=model.pose(part,pose);
            for(auto v:part.geo.vertices){
                const auto p=transform.point(Vec3{v.x,v.y,v.z});
                const Vec3 q{dot(p,forward),dot(p,right),dot(p,up)};
                lo.x=std::min(lo.x,q.x);lo.y=std::min(lo.y,q.y);lo.z=std::min(lo.z,q.z);
                hi.x=std::max(hi.x,q.x);hi.y=std::max(hi.y,q.y);hi.z=std::max(hi.z,q.z);
            }
        }
        centre=basis.rotate((lo+hi)*.5);
        const auto size=hi-lo;
        span=std::max({size.x,size.y,size.z,1.});
        density=.895*zoom*std::min(width/std::max(.1,size.y),height/std::max(.1,size.z));
    }
    void allocate(Preview& v,int w,int h){
        if(w==width&&h==height)return;
        hdr=v.texture(w,h,colour,false,true);
        result=v.texture(w,h,output,false,true);
        samples=[v.gpu supportsTextureSampleCount:4]?4:[v.gpu supportsTextureSampleCount:2]?2:1;
        auto surface=[&](MTLPixelFormat fmt){
            auto* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
            d.storageMode=MTLStorageModeMemoryless;d.usage=MTLTextureUsageRenderTarget;
            if(samples>1){d.textureType=MTLTextureType2DMultisample;d.sampleCount=samples;}
            return [v.gpu newTextureWithDescriptor:d];
        };
        if(samples>1)msaa=surface(colour);
        zbuffer=surface(depth);
        check(zbuffer&&(samples==1||msaa),"无法分配预览缓冲");
        width=w;height=h;
    }
    // Only one user surface is active while the sheet is open. The previous
    // camera, batch, sampling and installed finish are restored even on error.
    struct Restore {
        Preview& v;
        int k;
        Applied saved;
        int samples;
        Uniforms u;
        Camera c;
        id<MTLCommandBuffer> batch;
        id<MTLRenderCommandEncoder> pass;
        Restore(Preview& video,int slot):v(video),k(slot),saved(v.livery.active[k]),samples(v.samples),
            u(v.u),c(v.c),batch(v.batch),pass(v.pass){}
        ~Restore(){
            v.samples=samples;v.u=u;v.c=c;v.batch=batch;v.pass=pass;
            v.livery.active[k]=saved;
        }
    };
    void draw(Preview& v,int k,const Design& design,int w,int h){
        Restore reset(v,k);
        const auto unit=units[k];
        const auto& model=*v.models.airframe(unit);
        auto pose=showroom::pose(unit);
        // Present the tiltrotor in cruise: both nacelles face forward,
        // matching their authored decal coordinates before any rotation.
        if(unit==Unit::Transport||k>=4)pose.blend=0.;
        allocate(v,w,h);frame(model,pose);
        v.livery.apply(v.gpu,v.models,k,design);
        v.samples=samples;
        v.batch=[v.queue commandBuffer];
        auto* target=[MTLRenderPassDescriptor renderPassDescriptor];
        auto* a=target.colorAttachments[0];
        a.texture=msaa?msaa:hdr;a.loadAction=MTLLoadActionClear;a.clearColor=MTLClearColorMake(0.,0.,0.,0.);
        a.storeAction=msaa?MTLStoreActionMultisampleResolve:MTLStoreActionStore;a.resolveTexture=msaa?hdr:nil;
        auto* b=target.depthAttachment;b.texture=zbuffer;b.loadAction=MTLLoadActionClear;b.clearDepth=0.;
        b.storeAction=MTLStoreActionDontCare;
        const auto distance=span*512.;
        v.c={};v.c.pos=centre-basis.forward()*distance;v.c.rot=basis;
        // Use a normal workshop atmospheric distance. Only the view transform
        // is backed away to obtain parallel orthographic projection.
        v.u={};v.u.eye=vec(centre-basis.forward()*(span*1.65));v.u.forward=vec(basis.forward(),.35);
        v.u.right=vec(basis.right());v.u.up=vec(basis.up());
        v.u.lens=F4{float(2.*density*distance/w),float(2.*density*distance/h),0.f,0.f};
        v.u.flash1.w=-1.f;v.u.anchor=vec({0,0,0},1./span);
        v.pass=[v.batch renderCommandEncoderWithDescriptor:target];
        [v.pass setFragmentBytes:&v.u length:sizeof(v.u) atIndex:0];
        int slot=0;
        for(const char* key:{"Cumulus","Granite","Meadow","Drift","Tide","Asphalt","Slope","SolarMask","AircraftMask"}){
            Tex t=v.maps.contains(key)?v.maps.at(key):v.livery.fallback;
            [v.pass setFragmentTexture:t atIndex:slot++];
        }
        v.body(&model,{},pose,false);
        [v.pass endEncoding];
        target=[MTLRenderPassDescriptor renderPassDescriptor];
        a=target.colorAttachments[0];a.texture=result;a.loadAction=MTLLoadActionDontCare;a.storeAction=MTLStoreActionStore;
        v.pass=[v.batch renderCommandEncoderWithDescriptor:target];
        [v.pass setRenderPipelineState:v.pipeline("finish")];
        [v.pass setFragmentTexture:hdr atIndex:0];
        const std::uint32_t fx=1u|8u|(samples>1?2u:0u);
        [v.pass setFragmentBytes:&fx length:sizeof(fx) atIndex:0];
        [v.pass drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [v.pass endEncoding];
        [v.batch commit];[v.batch waitUntilCompleted];errorIf(v.batch.error);
        auto* bitmap=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:w pixelsHigh:h bitsPerSample:8
            samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w*4 bitsPerPixel:32];
        check(bitmap.bitmapData,"无法读取预览画面");
        [result getBytes:bitmap.bitmapData bytesPerRow:w*4 fromRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0];
        picture=[[NSImage alloc] initWithSize:NSMakeSize(w,h)];
        [picture addRepresentation:bitmap];
    }
};
} // namespace air_livery
