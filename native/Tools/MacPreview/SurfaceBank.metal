// Airshift close surfaces. Reconstruct the contribution of the supplied
// material instances in the range's existing linear-light scene. Alpha,
// normal and packed data are linear. Colour pages are sRGB in the GPU.
struct SurfaceSample {
    float3 paint,glow;
    float2 bump;
    float rough,metal,occlusion,glass,opacity;
};
inline float4 surfacePage(constant InkBank& bank,uint ref,float2 coord,
                          float2 gx,float2 gy,float mult){
    return bank.page[ref].sample(campusRepeat,coord*mult,gradient2d(gx*mult,gy*mult));
}
inline SurfaceSample getSurface(constant InkBank& bank,device const SurfaceInk& entry,
                                float2 uv,float2 dx,float2 dy,float range,float ambient){
    float2 sc=entry.transform.xy;
    if(abs(sc.x)<.001f||abs(sc.y)<.001f)sc=float2(1.f);
    float2 coord=uv*sc+entry.transform.zw;
    float2 gx=dx*sc,gy=dy*sc;
    uint flags=entry.extras.w;
    bool nr=(flags&1u)!=0;
    bool glass=(flags&2u)!=0;
    float4 f=clamp(entry.frequency,.01f,128.f);
    float4 base=surfacePage(bank,entry.base.x,coord,gx,gy,f.x);
    float4 n=entry.base.y?surfacePage(bank,entry.base.y,coord,gx,gy,f.x):float4(.5f,.5f,.61f,0.f);
    float4 pack=entry.base.z?surfacePage(bank,entry.base.z,coord,gx,gy,f.x):
                       nr?float4(n.w,n.z,base.a,1.f):float4(.04f,.63f,1.f,1.f);
    float3 paint=base.rgb*entry.tint.rgb;
    float2 slope=n.xy*2.f-1.f;
    float3 packed=pack.rgb;
    if(entry.second.w){
        const float4 mask=surfacePage(bank,entry.second.w,coord,gx,gy,1.f);
        if(entry.second.x){
            // A blend mask was authored separately from the tiled finishes.
            float factor=saturate(mask.g);
            float top=entry.third.x?saturate(mask.b):0.f;
            float4 extra=surfacePage(bank,entry.second.x,coord,gx,gy,f.y);
            float4 b=entry.second.y?surfacePage(bank,entry.second.y,coord,gx,gy,f.y):n;
            float3 packed2=entry.second.z?surfacePage(bank,entry.second.z,coord,gx,gy,f.y).rgb:packed;
            float hardness=clamp(entry.blend.w,.06f,.92f);
            float mixEdge=saturate(factor+(extra.a-base.a)*.48f*hardness*factor*(1.f-factor));
            paint=mix(paint,extra.rgb*entry.secondTint.rgb,mixEdge);
            packed=mix(packed,packed2,mixEdge);
            slope=mix(slope,b.xy*2.f-1.f,mixEdge);
            if(entry.third.x){
                float3 last=surfacePage(bank,entry.third.x,coord,gx,gy,f.z).rgb;
                paint=mix(paint,last*entry.thirdTint.rgb,top);
                if(entry.third.y)slope=mix(slope,surfacePage(bank,entry.third.y,coord,gx,gy,f.z).xy*2.f-1.f,top);
                if(entry.third.z)packed=mix(packed,surfacePage(bank,entry.third.z,coord,gx,gy,f.z).rgb,top);
            }
        }else{
            paint=mix(paint,paint*entry.secondTint.rgb,saturate(mask.r));
            packed.y=mix(packed.y,entry.secondTint.w,saturate(mask.r)*.75f);
        }
    }
    if(entry.base.w&&range<390.f){
        float2 detail=surfacePage(bank,entry.base.w,coord,gx,gy,f.w).xy*2.f-1.f;
        slope+=detail*clamp(entry.blend.y,0.f,.72f)*(1.f-smoothstep(120.f,390.f,range));
    }
    if(entry.extras.x){
        float3 over=surfacePage(bank,entry.extras.x,coord,gx,gy,1.f).rgb;
        float fade=saturate(entry.blend.x);
        paint*=mix(float3(1.f),clamp(over*2.5f+.35f,.39f,1.38f),fade);
        packed.y+=fade*(over.g-.29f)*entry.blend.z;
    }
    if(entry.extras.y){
        float3 mac=surfacePage(bank,entry.extras.y,coord,gx,gy,1.f).rgb;
        packed.x=mac.x;packed.z=mac.y;
    }
    if(entry.extras.z)slope+=.58f*(surfacePage(bank,entry.extras.z,coord,gx,gy,1.f).xy*2.f-1.f);
    SurfaceSample s;
    s.bump=slope*rsqrt(max(1.02f,dot(slope,slope)*1.07f));
    s.paint=clamp(paint,.002f,1.25f);
    s.rough=clamp(packed.y,.18f,.96f);
    s.metal=saturate(packed.x);
    s.occlusion=(.41f+.59f*saturate(packed.z))*ambient*mix(.61f,1.f,ambient);
    s.glow=float3(0.f);
    if(entry.third.w){
        float3 emissive=surfacePage(bank,entry.third.w,coord,gx,gy,1.f).rgb;
        s.glow=clamp(emissive*entry.glow.rgb*entry.glow.w,0.f,2.f);
    }
    s.glass=glass?1.f:0.f;
    s.opacity=(flags&8u)?pack.a:(flags&4u)?base.a:1.f;
    return s;
}
