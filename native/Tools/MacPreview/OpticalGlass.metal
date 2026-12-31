
// A small luminance/contrast camera for Airshift's simulated AA optic.
// Its only texture is the same colour image shown behind the instruments.
// No depth, object IDs, actor transforms, UI elements or external surfaces.
inline bool airshiftSkyColour(float3 c){
    // Sky and neutral clouds occupy the blue or near-neutral side of
    // the tone-mapped palette. Keep darker blue patches at high elevation.
    return c.b>=c.g-.025f && c.b>=c.r-.038f &&
           (c.b>.56f || (c.b>.435f && c.b>c.r+.095f));
}
kernel void glassImage(texture2d<float,access::sample> scene [[texture(0)]],
                       device uchar* out [[buffer(0)]],
                       constant float4& info [[buffer(1)]],
                       constant float4& region [[buffer(2)]],
                       uint2 tid [[thread_position_in_grid]]){
    uint side=uint(info.x);
    if(any(tid>=side))return;
    float2 inv=1.f/float2(scene.get_width(),scene.get_height());
    float2 uv=(region.xy+(float2(tid)+.5f-.5f*info.x)*info.y)*inv;
    // Never let a background probe straddle the two colour viewports.
    float2 lo=region.z>0.f?(region.xy-.5f*region.z+.5f)*inv:float2(0.f);
    float2 hi=region.z>0.f?(region.xy+.5f*region.z-.5f)*inv:float2(1.f);
    bool resolved=region.w>0.f;
    constexpr float3 luma={.14f,.52f,.34f};
    float3 radiance=scene.sample(linearClamp,uv).rgb;
    float level=dot(film(radiance),luma);
    uint index=tid.y*side+tid.x;
    if(level>(resolved?.85f:.62f)){out[index]=0;return;}
    // A dark patch needs sky on most sides. A cloud edge is not a valid
    // silhouette. Work in angular units so that the scope can zoom freely.
    float2 d=inv*info.z;
    float a=0.f;float b=1.f;float c=1.f;int clear=0;
    float surround=0.f;
    constexpr float2 circle[8]={{1.,0.},{.707,.707},{0.,1.},{-.707,.707},
                               {-1.,0.},{-.707,-.707},{0.,-1.},{.707,-.707}};
    for(uint i=0;i<8;++i){
        float3 linear=scene.sample(linearClamp,clamp(uv+d*circle[i],lo,hi)).rgb;
        surround+=min(2.f,dot(linear,luma));
        float3 color=film(linear);
        float l=dot(color,luma);
        clear+=int(airshiftSkyColour(color));
        a+=l;c=min(c,max(b,l));b=min(b,l);
    }
    float score=mix(c,a*.125f,.23f)-level;
    if(clear<6){out[index]=0;return;}
    if(level>.62f||score<.096f){
        // A half-covered edge resolves almost as bright as sky after film().
        // Recover it in linear light, but never let it seed a mark by itself.
        // Compare against a 50% blend of the sky and shaded surface. Haze
        // can lift both, so use the nearby dark core on ambiguous edges.
        const float surface=2.f*dot(radiance,luma)-surround*.125f;
        if(!resolved||surface>.17f||score<.018f){out[index]=0;return;}
        if(surface>.075f){
            float core=1.f;
            for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){
                float2 q=clamp(uv+float2(x,y)*inv,lo,hi);
                core=min(core,dot(scene.sample(nearestClamp,q).rgb,luma));
            }
            if(core>.16f||surface>core+.02f){out[index]=0;return;}
        }
        score=.128f;
    }
    // Test a second ring beyond the patch. Signs, vegetation, ramp stripes
    // and textured terrain can also contain very small dark components.
    int sky=0;
    for(uint i=0;i<8;++i){
        float3 color=film(scene.sample(linearClamp,clamp(uv+2.35f*d*circle[i],lo,hi)).rgb);
        sky+=int(airshiftSkyColour(color));
    }
    if(sky<7){out[index]=0;return;}
    // Once acquired, the temporal gate already restricts each component
    // to a small patch. Bright tracer smoke outside this patch should not
    // remove the pilot's existing observation.
    if(info.w>0.f){out[index]=uchar(clamp((score-.021f)*366.f,0.f,255.f));return;}
    // A branch or crag may look like a fuselage, but usually has textured
    // land just below or on the far side. Test a wider strip of background
    // for the fine detail of rock, as distinct from smooth cloud shading.
    int open=0,rough=0;
    for(uint i=0;i<8;++i){
        const float2 span=4.25f*d*circle[i];
        const float2 q=uv+span;
        const float3 ca=film(scene.sample(linearClamp,clamp(q,lo,hi)).rgb);
        const float3 cb=film(scene.sample(linearClamp,clamp(q+.27f*d*circle[(i+1)%8],lo,hi)).rgb);
        open+=int(airshiftSkyColour(ca))+int(airshiftSkyColour(cb));
        rough+=int(abs(dot(ca-cb,float3(.14,.52,.34)))>.039f);
    }
    if(open<15||rough>2){out[index]=0;return;}
    // Look for a gap *under* a new silhouette. Dark treetops and ridge
    // fragments often look isolated until the land below comes into view.
    int floorClear=0;
    for(uint i=0;i<3;++i)for(int j=-1;j<=1;++j){
        const float2 q=uv+d*float2(1.35f*float(j),1.65f+1.6f*i);
        const float3 p=film(scene.sample(linearClamp,clamp(q,lo,hi)).rgb);
        floorClear+=int(airshiftSkyColour(p)&&p.b>.595f);
    }
    out[index]=floorClear>=8?uchar(clamp((score-.021f)*366.f,0.f,255.f)):0;
}
