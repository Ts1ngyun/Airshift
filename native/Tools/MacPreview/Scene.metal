#include <metal_stdlib>
using namespace metal;
struct Camera{float4 cam,forward,right,up,lens,origin,x,y,z,anchor,eyeOffset,flash0,flash1;};
struct VIn {packed_float3 p,n; packed_float2 uv; uchar4 rgba;};
struct VOut {float4 position [[position]];float3 p,n,eye,rest;float2 uv;float4 col;};
inline VOut baseFrame(uint idx,device const VIn* vertices,constant Camera& u) {
    VIn v=vertices[idx];VOut i;
    i.rest=v.p;
    float3 offset=(u.x.xyz*v.p.x+u.y.xyz*v.p.y+u.z.xyz*v.p.z)*u.origin.w;
    i.p=u.origin.xyz+offset;
    i.eye=u.eyeOffset.xyz+offset;
    i.n=normalize(u.x.xyz*v.n.x+u.y.xyz*v.n.y+u.z.xyz*v.n.z);
    i.col=float4(v.rgba)/255.f;i.uv=v.uv;
    float3 eye=i.eye;
    float k=dot(eye,u.forward.xyz);
    i.position=float4(dot(eye,u.right.xyz)*u.lens.x+u.lens.z*k,
                      dot(eye,u.up.xyz)*u.lens.y+u.lens.w*k,u.forward.w,k);
    return i;
}
vertex VOut frame(uint idx [[vertex_id]],device const VIn* vertices [[buffer(0)]],constant Camera& u [[buffer(1)]]) {
    return baseFrame(idx,vertices,u);
}
vertex VOut mappedFrame(uint idx [[vertex_id]],device const VIn* vertices [[buffer(0)]],constant Camera& u [[buffer(1)]],
                        device const uchar* ambient [[buffer(2)]]){
    VOut i=baseFrame(idx,vertices,u);i.rest.x=float(ambient[idx])/255.f;return i;
}
struct SurfaceInk {
    uint4 base,second,third,extras;
    float4 tint,secondTint,thirdTint,transform,frequency,blend,glow;
};
struct InkBank { array<texture2d<float>,1536> page [[id(0)]]; };
struct ImageCoord{float4 position [[position]]; float2 uv;};
vertex ImageCoord display(uint idx [[vertex_id]]){
    float2 p=float2((idx<<1)&2,idx&2);return {float4(p.x*2.f-1.f,1.f-p.y*2.f,0,1),p};
}
constexpr sampler linearRepeat(coord::normalized,address::repeat,filter::linear,mip_filter::linear,max_anisotropy(4));
constexpr sampler campusRepeat(coord::normalized,address::repeat,filter::linear,mip_filter::linear,max_anisotropy(16));
constexpr sampler clouds(coord::normalized,s_address::repeat,t_address::clamp_to_edge,filter::linear,mip_filter::linear);
constexpr sampler nearestClamp(coord::normalized,address::clamp_to_edge,filter::nearest);
constexpr sampler linearClamp(coord::normalized,address::clamp_to_edge,filter::linear);
// One projection per side, sampled in rest-pose coordinates. Blend before
// Airshift's original metal/paint shading so lights and AO stay attached.
struct LiveryFace {float4 u,v,plane,maskU,maskV,info;};
struct Livery {float4 state;LiveryFace faces[6];};
constexpr sampler decalSampler(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear,max_anisotropy(4));
inline float3 airshiftMarking(float3 original,VOut i,constant Livery& coat,texture2d<float> mark,
                              texture2d_array<float> skin){
    if(coat.state.x<.5f)return original;
    float4 p=float4(i.rest,1.f);
    // Geometric derivatives orient the surface towards the visible side.
    // This rejects the underside of a thin wing and double-sided cab panels
    // even if their source vertex normals were authored inconsistently.
    float3 visible=cross(dfdx(i.rest),dfdy(i.rest));
    float3 n=visible*rsqrt(max(dot(visible,visible),1.e-18f));
    float strongest=max(max(abs(n.x),abs(n.y)),abs(n.z));
    float4 best=float4(0.f);
    float score=.0f;
    // Use smooth clipping at the perimeter, including imported opaque JPEGs.
    for(int k=0;k<int(coat.state.x);++k){
        constant LiveryFace& layer=coat.faces[k];
        float2 uv=float2(dot(p,layer.u),dot(p,layer.v));
        float2 aa=max(fwidth(uv)*.55f,0.000025f);
        float2 fade=smoothstep(-aa,aa,min(uv,1.f-uv));
        float facing=dot(n,normalize(layer.plane.xyz));
        float2 du=dfdx(uv),dv=dfdy(uv);
        if(fade.x*fade.y<.001f||facing<.18f*strongest)continue;
        float2 surface=float2(dot(p,layer.maskU),dot(p,layer.maskV));
        float front=skin.sample(nearestClamp,surface,uint(layer.info.x),level(0.f)).r;
        float diff=front-dot(p,layer.plane);
        if(front==.0f||diff>layer.info.z*2.f)continue;
        float4 ink=mark.sample(decalSampler,uv,gradient2d(du,dv));
        ink.rgb/=max(ink.a,1.f/255.f);
        ink.a*=layer.info.y*fade.x*fade.y*smoothstep(.18f,.54f,facing/max(strongest,.001f))
               *(1.f-smoothstep(layer.info.z,layer.info.z*2.f,diff));
        float priority=ink.a*facing;
        if(priority>score){score=priority;best=ink;}
    }
    // Keep mechanical seams visible even under a white image.
    float base=dot(original,float3(.21f,.715f,.075f));
    float detail=.61f+.46f*smoothstep(.003f,.225f,base);
    return mix(original,best.rgb*detail,best.a);
}
#define Texture2DSample(t,s,q) t.sample(linearRepeat,q)
#define Texture2DSampleGrad(t,s,q,x,y) t.sample(clouds,q,gradient2d(x,y))
#define Texture2DSampleLevel(t,s,q,l) t.sample(s,q,level(l))
#define CumulusSampler clouds
#define SolarMaskSampler nearestClamp
#define AircraftMaskSampler linearClamp
// One spatial pass for the live viewer. No reprojection, exposure history,
// anisotropic screen resize or dependence on previous view orientations.
inline float3 film(float3 linear){
    float3 c=max(0.f,linear)*.74f;
    float3 v=clamp((c*(2.51f*c+.03f))/(c*(2.43f*c+.59f)+.14f),0.f,1.f);
    return select(12.92f*v,1.055f*pow(max(v,0.00001f),float3(1.f/2.4f))-.055f,v>.0031308f);
}
inline float intensity(float3 c){
    float light=max(dot(c,float3(.21f,.72f,.07f)),0.f);return light/(.35f+light);
}
// Bright fragments scatter within this pixel neighbourhood only. A
// smooth threshold avoids a hard halo when the flash is almost out.
inline float3 energy(float3 v){
    float y=max(v.r,max(v.g,v.b));
    return min(7.f,max(v,0.f))*smoothstep(1.24f,3.85f,y);
}
inline float3 spatial(texture2d<float> field,float2 q,uint mode) {
    float2 unit=1.f/float2(field.get_width(),field.get_height());
    float3 c=field.sample(linearClamp,q).rgb;
    if(mode&4u){
        float2 a=unit*float2(1.18f,.68f), b=float2(-a.y*unit.x/unit.y,a.x*unit.y/unit.x);
        float3 tight=energy(field.sample(linearClamp,q+a).rgb)+energy(field.sample(linearClamp,q-a).rgb)
                   +energy(field.sample(linearClamp,q+b).rgb)+energy(field.sample(linearClamp,q-b).rgb);
        float2 d=unit*float2(2.9f,0.f),e=unit*float2(0.f,2.9f);
        float3 loose=energy(field.sample(linearClamp,q+d).rgb)+energy(field.sample(linearClamp,q-d).rgb)
                   +energy(field.sample(linearClamp,q+e).rgb)+energy(field.sample(linearClamp,q-e).rgb);
        c+=.019f*tight+.0085f*loose;
    }
    if(mode&1u){
        float2 x=float2(unit.x,0.f),y=float2(0.f,unit.y);
        float3 a=field.sample(linearClamp,q-x).rgb,b=field.sample(linearClamp,q+x).rgb;
        float3 d=field.sample(linearClamp,q-y).rgb,e=field.sample(linearClamp,q+y).rgb;
        float4 l=float4(intensity(a),intensity(b),intensity(d),intensity(e));
        float low=min(intensity(c),min(min(l.x,l.y),min(l.z,l.w)));
        float high=max(intensity(c),max(max(l.x,l.y),max(l.z,l.w)));
        float contrast=high-low;
        // Recover low-contrast panel seams in the diffuse layer only. The
        // range cap prevents bright outlines on gantries, wires and signs.
        if(mode&16u){
            float local=intensity(c);
            float soft=smoothstep(.006f,.038f,contrast)*(1.f-smoothstep(.10f,.246f,contrast));
            float3 average=(a+b+d+e)*.25f;
            float3 limit=max(.0005f,c*.052f);
            c+=clamp((c-average)*.33f,-limit,limit)*soft*smoothstep(.01f,.12f,local);
        }
        if(contrast>max(.026f,high*.082f)){
            float2 tangent=float2(l.z-l.w,l.y-l.x);
            tangent=unit*tangent/max(.001f,max(abs(tangent.x),abs(tangent.y)));
            float3 edge=.5f*(field.sample(linearClamp,q+tangent*.7f).rgb+field.sample(linearClamp,q-tangent*.7f).rgb);
            float3 avg=(a+b+d+e)*.25f;
            float shift=abs(dot(l,float4(.25f))-intensity(c))/max(.01f,contrast);
            float amount=.37f+.46f*smoothstep(.2f,.72f,shift);
            float3 smooth=mix(edge,avg,.4f);
            if(contrast>.17f){
                float3 diag=field.sample(linearClamp,q+unit*.85f).rgb+field.sample(linearClamp,q-unit*.85f).rgb;
                float2 dx=float2(unit.x,-unit.y);
                diag+=field.sample(linearClamp,q+dx*.85f).rgb+field.sample(linearClamp,q-dx*.85f).rgb;
                smooth=mix(smooth,diag*.25f,.14f);
            }
            c=mix(c,smooth,amount*((mode&2u)?.54f:1.f)*((mode&16u)?.82f:1.f));
        }
    }
    return c;
}
fragment float4 finish(ImageCoord i [[stage_in]],texture2d<float> scene [[texture(0)]],constant uint& aa [[buffer(0)]]){
    float3 c=max(0.f,spatial(scene,i.uv,aa))*.74f;
    float3 mapped=clamp((c*(2.51f*c+.03f))/(c*(2.43f*c+.59f)+.14f),0.f,1.f);
    // Transparent catalogue renders are requested only by the preview baker.
    if((aa&8u)!=0u){
        float coverage=scene.sample(nearestClamp,i.uv).a;
        return float4(clamp(mapped*1.78f,0.f,1.f)*pow(coverage,2.2f),coverage);
    }
    return float4(mapped,1.f);
}
fragment float4 present(ImageCoord i [[stage_in]],texture2d<float> field [[texture(0)]],
                        texture2d<float> layer [[texture(1)]],constant uint& aa [[buffer(0)]]) {
    float2 q=i.uv;
    float3 c=spatial(field,q,aa);
    float4 hud=layer.sample(linearClamp,q);
    return float4(hud.rgb+(1.f-hud.a)*film(c),1.f);
}

// Rebuild the two packed sunlight cascades for an imported workshop model.
// These use the same sun direction, centre, unit and byte order as Frost Bay.
// The previous map's buildings never cast a shadow on a new user runway.
struct SunVertex {float4 position [[position]]; float elevation;};
vertex SunVertex mapSun(uint id [[vertex_id]],device const VIn* v [[buffer(0)]],constant float4& tile [[buffer(1)]]){
    const float3 p=v[id].p;
    float2 plane=(p.xy-p.z*float2(.47f,.58f)/.67f-tile.xy)*(2.f/tile.z);
    float z=clamp((p.z+16.f)/2048.f,0.f,.99998f);
    return {float4(plane.x,-plane.y,z,1.f),p.z};
}
fragment float4 packedSun(SunVertex v [[stage_in]]){
    uint z=uint(clamp((v.elevation+16.f)*32.f+.5f,0.f,65535.f));
    float2 rg=float2(z>>8,z&255u)/255.f;
    return float4(rg,rg);
}
