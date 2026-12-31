"""Project the exact same offline materials and camera transform to SM5."""
from pathlib import Path
import sys,re
from material import surface_code,mapped
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'MacPreview'))
import preview as v
frame="""
struct Camera{float4 cam,forward,right,up,lens,origin,x,y,z,anchor,eyeOffset,flash0,flash1;};
cbuffer CameraBlock:register(b0){Camera u;};
struct VIn{float3 p:POSITION;float3 n:NORMAL;float2 uv:TEXCOORD0;float4 rgba:COLOR0;};
struct VOut{float4 position:SV_POSITION;float3 p:TEXCOORD0;float3 n:TEXCOORD1;float3 eye:TEXCOORD2;float3 rest:TEXCOORD3;float2 uv:TEXCOORD4;float4 col:COLOR0;};
"""
vertex="""
VOut main(VIn v){
    VOut i;
    i.rest=v.p;
    float3 offset=(u.x.xyz*v.p.x+u.y.xyz*v.p.y+u.z.xyz*v.p.z)*u.origin.w;
    i.p=u.origin.xyz+offset;
    i.eye=u.eyeOffset.xyz+offset;
    i.n=normalize(u.x.xyz*v.n.x+u.y.xyz*v.n.y+u.z.xyz*v.n.z);
    i.col=v.rgba;i.uv=v.uv;
    float k=dot(i.eye,u.forward.xyz);
    i.position=float4(dot(i.eye,u.right.xyz)*u.lens.x+u.lens.z*k,
                      dot(i.eye,u.up.xyz)*u.lens.y+u.lens.w*k,u.forward.w,k);
    return i;
}
"""
screen="struct Q{float4 p:SV_POSITION;float2 uv:TEXCOORD0;};\n"
display="""
Q main(uint id:SV_VertexID){
    float2 p=float2((id<<1)&2,id&2);Q i;
    i.p=float4(p.x*2.f-1.f,1.f-p.y*2.f,0.f,1.f);i.uv=p;return i;
}
"""
samplers="""
SamplerState linearRepeat:register(s0);
SamplerState clouds:register(s1);
SamplerState nearestClamp:register(s2);
SamplerState linearClamp:register(s3);
SamplerState campusRepeat:register(s4);
#define Texture2DSample(t,s,q) t.Sample(linearRepeat,q)
#define Texture2DSampleGrad(t,s,q,x,y) t.SampleGrad(clouds,q,x,y)
#define Texture2DSampleLevel(t,s,q,l) t.SampleLevel(s,q,l)
#define CumulusSampler clouds
#define SolarMaskSampler nearestClamp
#define AircraftMaskSampler linearClamp
"""
sun="""
struct SunVertex{float4 p:SV_POSITION;float elevation:TEXCOORD0;};
"""
sunVert="""
cbuffer Sun:register(b0){float4 tile;};
SunVertex main(float3 p:POSITION){
    float2 plane=(p.xy-p.z*float2(.47,.58)/.67-tile.xy)*(2./tile.z);
    SunVertex s;s.p=float4(plane.x,-plane.y,clamp((p.z+16.)/2048.,0.,.99998),1.);
    s.elevation=p.z;return s;
}
"""
sunFrag="""
float4 main(SunVertex v):SV_TARGET{
    uint z=uint(clamp((v.elevation+16.)*32.+.5,0.,65535.));
    float2 rg=float2(z>>8,z&255u)/255.;return float4(rg,rg);
}
"""
layer="""
Texture2D field:register(t0);Texture2D layer:register(t1);
cbuffer Finish:register(b0){uint aa;float pad0;float2 unit;};
float3 film(float3 rgb){
    float3 c=max(0.,rgb)*.74;
    float3 v=clamp((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14),0.,1.);
    return lerp(12.92*v,1.055*pow(max(v,.00001),1./2.4)-.055,step(.0031308,v));
}
"""
tail="""
float4 main(Q i):SV_TARGET{
    float3 c=spatial(i.uv,aa);
    float4 hud=layer.SampleLevel(linearClamp,i.uv,0);
    return float4(hud.rgb+(1.-hud.a)*film(c),1.);
}
"""
def generate(where):
    where.mkdir(parents=True,exist_ok=True)
    store=lambda name,code:(where/(name+'.hlsl')).write_text(code,encoding='utf-8')
    metal=(v.here/'Scene.metal').read_text()
    post=metal[metal.index('inline float intensity'):metal.index('fragment float4 finish')]
    post=re.sub(r'texture2d<float> field,','',post)
    post=re.sub(r'    float2 unit=.*\n','',post)
    post=post.replace('.sample(','.Sample(').replace('mix(','lerp(').replace('float4(.25f)','float4(.25f,.25f,.25f,.25f)')
    # Markings share the Mac side-projection constants and depth masks.
    coat=metal[metal.index("struct LiveryFace"):metal.index("constexpr sampler decalSampler")]
    coat+="""
cbuffer Markings:register(b1){Livery coat;};
Texture2D mark:register(t12);
Texture2DArray skin:register(t13);
float3 airshiftMarking(float3 original,VOut i){
"""
    coat+=metal[metal.index('    if(coat.state.x'):metal.index('#define Texture2DSample')]
    coat=coat.replace('dfdx(','ddx(').replace('dfdy(','ddy(').replace('mix(','lerp(')
    coat=coat.replace('constant LiveryFace&','LiveryFace').replace('float4(0.f)','float4(0,0,0,0)')
    coat=coat.replace('skin.sample(nearestClamp,surface,uint(layer.info.x),level(0.f))','skin.SampleLevel(nearestClamp,float3(surface,layer.info.x),0.)')
    coat=coat.replace('mark.sample(decalSampler,uv,gradient2d(du,dv))','mark.SampleGrad(linearClamp,uv,du,dv)')
    store('FrameVS',frame+vertex);store('DisplayVS',screen+display)
    store('SunVS',sun+sunVert);store('SunPS',sun+sunFrag)
    store('PresentPS',screen+samplers+layer+post+tail)
    opt=(v.here/'OpticalGlass.metal').read_text()
    opt=opt[opt.index('inline bool airshiftSkyColour'):opt.index('kernel void glassImage')]+"""
cbuffer Observe:register(b1){float4 info;float4 region;};
float main(Q samplePoint):SV_TARGET{
    float2 tid=floor(samplePoint.p.xy);
    float2 inv=unit;
"""+opt[opt.index('    float2 uv='):]
    opt=opt.replace('scene.sample(','field.SampleLevel(')
    opt=opt.replace('uv).rgb','uv,0).rgb').replace('lo,hi)).rgb','lo,hi),0).rgb').replace('nearestClamp,q).rgb','nearestClamp,q,0).rgb')
    opt=opt.replace('constexpr','const').replace('mix(','lerp(').replace('float2(0.f)','float2(0.f,0.f)').replace('float2(1.f)','float2(1.f,1.f)')
    opt=re.sub(r'\blinear\b','lightRGB',opt)
    opt=opt.replace('    uint index=tid.y*side+tid.x;','').replace('out[index]=0;return;','return 0.;')
    opt=opt.replace('uchar(clamp((score-.021f)*366.f,0.f,255.f))','saturate((score-.021f)*366.f/255.f)')
    opt=opt.replace('out[index]=','return ').replace(';return;}',';}')
    store('OpticPS',screen+samplers+layer+opt)
    def shader(name,pins,body,opacity=None,additive=False):
        inputs=list(dict.fromkeys(pins+(opacity[0] if opacity else [])))
        head=frame+samplers
        begin='float4 main(VOut i):SV_TARGET{\n'
        types={'UV':'float2','Clock':'float','Coverage':'float','AircraftZoom':'float'}
        for pin in inputs:
            if pin in v.values:
                begin+=types.get(pin,'float3')+' '+pin+'='+v.values[pin]+';\n'
            elif pin in v.fields:
                texture='src'+pin if pin in ('Paint','Bump','Finish') else pin
                head+=f'Texture2D {texture}:register(t{v.fields.index(pin)});\n'
                if pin!=texture:
                    sampler='campusRepeat' if name.startswith('PracticeCampus') else 'linearRepeat'
                    begin+=f'float3 {pin}={texture}.Sample({sampler},i.uv).rgb;\n'
            elif pin.startswith('Drop936'):
                tex={'Color':9,'Dust':9,'Normal':10,'MRA':11}[pin[7:]]
                head+=f'Texture2D {pin}:register(t{tex});\n'
            else:raise ValueError((name,pin))
        if name in ('Hull','Alloy'):
            head+=coat
            begin+='Paint=airshiftMarking(Paint,i);\n'
        code,ret=body.strip().rstrip(';').rsplit('return ',1)
        if name=='PracticeMapped':
            head+=surface_code(v.here)
            code=mapped(code)
        if name in ('PracticeStructure','PracticeMapped'):
            head+='cbuffer CoverageRange:register(b2){float2 coverage;};\n'
            code+="""
if(coverage.x>0.||coverage.y<1.){
    float grainMask=frac(52.982*frac(dot(floor(i.position.xy),float2(.06711056,.00583715))));
    if(grainMask<coverage.x||grainMask>=coverage.y) discard;
}
"""
        alpha='1.'
        if opacity:
            extra,alpha=opacity[1].strip().rstrip(';').rsplit('return ',1)
            code+=extra
            if name=="Trees":
                code+='\nclip(('+alpha+')-.3333);\n'
                alpha='1.'
        program=head+begin+code+'\nreturn float4('+ret+','+alpha+');\n}\n'
        program=program.replace("discard_fragment();","discard;").replace("dfdx(","ddx(").replace("dfdy(","ddy(")
        program=re.sub(r'\bline\b','edgeLine',program)
        program=re.sub(r'float2\((\.\d+)\)',r'float2(\1,\1)',program)
        store(name,program)
        return ''
    old=v.material;v.material=shader
    try:v.generate(where)
    finally:v.material=old
    (where/'Flight.metal').unlink()
if __name__=='__main__':generate(Path(sys.argv[1]).resolve())
