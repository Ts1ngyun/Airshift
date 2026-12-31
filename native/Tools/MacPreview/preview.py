"""Mac-only inspection of Airshift geometry, projection, material equations and Canvas draw commands.
This is not a UE build or an estimate of UE framerate. Only local assets are loaded.
"""
from pathlib import Path
import argparse,os,subprocess as sp,sys,re
here=Path(__file__).resolve().parent
project=here.parents[1]; src=project/'Source/Airshift'; sim=src/'Sim'
fields='Cumulus Granite Meadow Drift Tide Asphalt Slope SolarMask AircraftMask Paint Bump Finish'.split()
values={
    'Eye':'normalize(-i.eye)','Axis':'normalize(i.n)','UV':'i.uv','PositionWS':'i.p*100.0f',
    'CameraWS':'u.cam.xyz*100.0f','Clock':'u.cam.w','Tint':'i.col.rgb','Coverage':'i.col.a',
    'AircraftAnchor':'u.anchor.xyz','AircraftZoom':'u.anchor.w',
    'SparkA':'u.flash0.xyz','SparkB':'u.flash1.xyz','Watts':'float3(u.flash0.w,u.flash1.w,u.cam.w)'}
def convert(s):
    s=re.sub(r'\b(\d*\.\d+(?:[eE][+-]?\d+)?|\d+\.(?:[eE][+-]?\d+)?|\d+[eE][+-]?\d+)(?![\w.])',r'\1f',s)
    s=re.sub(r'(?<![\w.])(\.[0-9]+(?:[eE][+-]?\d+)?|\d+\.)(?![\w.])',r'\1f',s)
    s=s.replace('dot(scale,','dot(scale,').replace('ddx(','dfdx(').replace('ddy(','dfdy(')
    s=s.replace('frac(','fract(').replace('lerp(','mix(')
    return s
def material(name,pins,body,opacity=None,additive=False):
    inputs=list(dict.fromkeys(pins+(opacity[0] if opacity else [])))
    params=''.join(f',texture2d<float> {pin} [[texture({fields.index(pin)})]]' for pin in inputs if pin in fields)
    # Shell and Hull are separate draws. Their three local texture slots
    # can be shared without changing the world or livery bindings.
    if name=='Vapor' and 'Drop936Dust' in inputs:
        params+=',texture2d<float> Drop936Dust [[texture(9)]]'
    if name=='Shell':
        params+=''.join(f',texture2d<float> {k} [[texture({i})]]' for i,k in
                        enumerate(['Drop936Color','Drop936Normal','Drop936MRA'],9) if k in pins)
    local='\n'.join('auto '+k+'='+values[k]+';' for k in inputs if k in values)
    setup=''
    for k in ['Paint','Bump','Finish']:
        if k in inputs:
            params=params.replace('> '+k+' [[','> src'+k+' [[')
            setup+='float3 '+k+'=src'+k+'.sample(linearRepeat,i.uv).rgb;\n'
    if name in ('PracticeCampus','PracticeCampusNormal'):
        setup=setup.replace('linearRepeat','campusRepeat')
    if name in ('Hull','Alloy'):
        params+=',constant Livery& coat [[buffer(1)]],texture2d<float> mark [[texture(12)]],texture2d_array<float> skin [[texture(13)]]'
        setup+='Paint=airshiftMarking(Paint,i,coat,mark,skin);\n'
    # In the editor every custom node returns linear, untonemapped channels.
    code,ret=body.strip().rstrip(';').rsplit('return ',1)
    if name=='PracticeMapped':
        params+=(',uint faceID [[primitive_id]],device const ushort* sections [[buffer(3)]],'
                 'device const SurfaceInk* layers [[buffer(4)]],constant InkBank& bank [[buffer(5)]]')
    if name in ('PracticeStructure','PracticeMapped'):
        # Complementary masks, fixed to output pixels. Both tiers still
        # write real depth, including their silhouettes and cut-outs.
        params+=',constant float2& coverage [[buffer(2)]]'
        code+='''\nif(coverage.x>0.||coverage.y<1.){
            float grainMask=frac(52.982*frac(dot(floor(i.position.xy),float2(.06711056,.00583715))));
            if(grainMask<coverage.x||grainMask>=coverage.y)discard_fragment();
        }\n'''
    alpha='1.0'
    if opacity:
        a,alpha=opacity[1].strip().rstrip(';').rsplit('return ',1)
        code+=a
        if name=="Trees":
            code+="\nif(("+alpha+")<.3333)discard_fragment();\n"
            alpha='1.0'
    return ('fragment float4 p'+name+'(VOut i [[stage_in]],constant Camera& u [[buffer(0)]]'+params+') {\n'+
            local+'\n'+setup+convert(code)+'\nreturn float4('+convert(ret)+','+convert(alpha)+');\n}\n')
def generate(folder):
    bodies=[]
    def shader(*args):bodies.append(material(*args))
    path=here.parent/'FrostMaterials.py'
    scope={'shader':shader}
    exec(compile(path.read_text(),str(path),'exec'),scope)
    from MapDetail import emit
    emit(scope,shader)
    # Workshop albedo is sRGB. Reuse the same two sun cascades, dynamic
    # shadows, cloud cover, fog and combat light as the built-in range.
    shader('Practice',scope['world']+['Paint','Tint','Asphalt'],scope['surface']+"""
float3 albedo=Paint*pow(max(Tint.rgb,.001),2.2);
float4 textureRoughness=Texture2DSample(Asphalt,AsphaltSampler,(W.xy+W.z*float2(.63,.18))*.117);
float3 rgb=(key+bounce)*albedo*(.9+.19*(textureRoughness.g-.5));
rgb+=key*.025*pow(saturate(dot(H,N)),22.);
"""+scope['end'])
    # Keep the source albedo and the ground samples in the same world frame.
    # Detail fades optically instead of becoming sharp screen-space noise.
    shader('PracticeGround',scope['world']+['Paint','Tint','Granite','Slope','Asphalt'],scope['surface']+"""
float3 albedo=Paint*pow(max(Tint.rgb,.001),2.2);
float2 coord=W.xy+float2(.41,.72)*W.z;
float4 a=Texture2DSample(Granite,GraniteSampler,coord/54.7);
float4 grit=Texture2DSample(Asphalt,AsphaltSampler,(W.xy+float2(-.49,.61)*W.z)/6.01);
float4 folds=Texture2DSample(Slope,SlopeSampler,(W.xy+float2(.49,-.31)*W.z)/215.1);
float stone=smoothstep(.025,.48,1.-abs(N.z));
float detail=(1.-smoothstep(120.,1150.,D));
float rough=clamp(.96+(.28+stone*.74)*(a.g-.45)+.27*(folds.b-.5),.68,1.32);
float crack=clamp((grit.r-.52)*.30+(grit.b-.5)*.24,-.17,.15);
float3 rgb=(key+bounce)*albedo*lerp(.94,rough+crack*detail,.3+.7*detail);
rgb+=key*.011*pow(saturate(dot(H,N)),19.);
"""+scope['end'])
    shader('PracticeRock',scope['world']+['Paint','Tint','Granite','Asphalt'],scope['surface']+"""
float3 K=abs(N);K=K*K;K/=max(.01,K.x+K.y+K.z);
float3 boulder=Texture2DSample(Granite,GraniteSampler,W.yz/49.0).rgb*K.x+
               Texture2DSample(Granite,GraniteSampler,float2(W.x,-W.z)/51.8+.42).rgb*K.y+
               Texture2DSample(Granite,GraniteSampler,W.xy/59.3).rgb*K.z;
float4 contact=Texture2DSample(Asphalt,AsphaltSampler,(W.xy+float2(.13,.79)*W.z)/5.11);
float fade=1.-smoothstep(130.,850.,D);
float3 layerRock=Texture2DSample(Granite,GraniteSampler,(W.yz+W.x*.09)/7.12).rgb*K.x+
                 Texture2DSample(Granite,GraniteSampler,(W.xz+W.y*.07)/8.75).rgb*K.y+
                 Texture2DSample(Granite,GraniteSampler,W.xy/9.12).rgb*K.z;
float factor=clamp(.91+1.61*(boulder.g-.41)+.36*(contact.r-.49)+fade*.72*(layerRock.g-.50),.39,1.41);
float3 rgb=(key+bounce)*Paint*pow(max(Tint.rgb,.001),2.2)*factor*float3(.95,.99,1.034);
"""+scope['end'])
    shader('PracticeArid',scope['world']+['Granite','Slope'],scope['surface']+"""
float4 strata=Texture2DSample(Granite,GraniteSampler,(W.xy+W.z*float2(.87,.31))/197.);
float4 climate=Texture2DSample(Slope,SlopeSampler,(W.xy+.4*W.z)/770.);
float steep=smoothstep(.07,.44,1.-N.z+.11*(strata.g-.5));
float4 slopeRocks=Texture2DSample(Granite,GraniteSampler,(W.xy*.8+W.z*float2(-.61,.53))/67.);
steep=smoothstep(.045,.58,steep+.37*(slopeRocks.r-.44));
float3 sand=lerp(float3(.50,.36,.216),float3(.177,.112,.079),steep);
sand*=.90+.19*climate.g+.55*(slopeRocks.g-.47);
scatter*=.90;
float3 rgb=sand*(.86+.42*(strata.r-.47)+.22*(climate.b-.52))*(key+bounce);
"""+scope['end'])
    (folder/'Flight.metal').write_text((here/'Scene.metal').read_text()+(here/'SurfaceBank.metal').read_text()+(here/'OpticalGlass.metal').read_text()+'\n'.join(bodies))
    print('Material programs',len(bodies),flush=True)
def logic():
    # Only strip the platform-specific pointer query, RHI input clock and
    # sound sink. Menu transitions, key handling, saving and replay come
    # directly from the UE host instead of a second set of key bindings.
    host=(src/'FlightRun.cpp').read_text()
    def part(start,end):
        return host[host.index(start):host.index(end,host.index(start))]
    start=part('bool FAirshiftRun::CommitDraft','void FAirshiftRun::Failure')
    start=start.replace("(!Audit.Enabled||Audit.Flow)&&!Draft.save(Profile)","!Draft.save(Profile)")
    change=part('void FAirshiftRun::Change','    if(Stream&&Mixer')+"""
    Input={};Pilot.detachPad();Hot.clear();if(flush)flush();
}
"""
    nav=part('void FAirshiftRun::ApplyMenu','void FAirshiftRun::ClockStep')
    mouse=part('    float Mx=-1,My=-1;','    if(Page==PageId::Settings&&Menu.capturing)')
    assert mouse in nav
    nav=nav.replace(mouse,'')
    clock=host[host.index('void FAirshiftRun::HandleControls'):]
    clock=clock[:clock.index('                if(Audit.InputTime>0)')]+'                const double FrameEnd=InputClock;\n'+clock[clock.index('                for(int N=0;N<Ticks;++N)'):]
    return 'using PageId=EFlightPage;\n'+start+change+nav+clock

def interface(folder):
    # Compile the actual page code, retaining just a platform adapter for the
    # Unreal type names. Changes to the original HUD automatically propagate.
    run=(src/'FlightRun.h').read_text()
    enums=run[run.index('enum class EFlightPage'):run.index('struct FFlightAudit')]
    head=(src/'HUDPaint.h').read_text()
    head=head[head.index('namespace air_ui'):]
    head=head[:head.index('        const float Points=')]+"""
        return Hud->text(Content,A*S,B*S,Size*S,C,Align,Bold,Shade)/S;
    }
"""+head[head.index('    void Center('):]
    pages=[]
    for name in ['FlightHUD','FlightMenu','FlightHangar']:
        body=(src/(name+'.cpp')).read_text()
        # User-assigned names must stay literal in either language.
        for expr in ('Slot.name','R.Draft.plan(M.group(),M.planSlot).name','P.currentPlan(',
                     'Pilot.currentPlan(','R.Pilot.currentPlan('):
            body=body.replace('FlightString('+expr,'PilotString('+expr)
        pages.append(body[body.index('namespace air_ui'):body.index('} // namespace air_ui')+1])
    stub="""
struct FAirshiftRun {
    air::RangeSession& Game;
    air::Pilot& Pilot;
    air::Camera& Eye;
    FWorld& World;
    air::Pilot Draft;
    air::Settings Menu;
    air::RawInput Input;
    EFlightPage Page=EFlightPage::Fly,MenuFrom=EFlightPage::Fly;
    bool Playing=false,Demonstrate=false;
    double Fraction=1.,FPS=0.;
    int ViewWidth=0,ViewHeight=0,FirstRow=0,RowsVisible=10;
    FString Fault;
    TArray<FHotspot> Hot;
    #include "Host.h"
    FAirshiftRun(air::RangeSession& g,air::Pilot& p,air::Camera& c,FWorld& w):Game(g),Pilot(p),Eye(c),World(w),Draft(p){}
    void Region(double x,double y,double w,double h,EHot key,int arg=0,int row=-1){
        check(w>0&&h>0&&x>=0&&y>=0&&x+w<=ViewWidth+.01&&y+h<=ViewHeight+.01,"invalid hotspot");
        Hot.Add({x,y,w,h,key,arg,row});
    }
};
"""
    stub=stub.replace('    #include "Host.h"',(here/'Host.h').read_text()+run[run.index("    bool Preview()"):run.index("    void Region(")])
    (folder/'Interface.inl').write_text('\n'.join(['#include "Canvas.h"','#define PLATFORM_MAC 1','namespace inspection {',enums,stub,logic(),head,
        *pages,'} // namespace inspection','#undef TEXT','#undef UTF8_TO_TCHAR','#undef PLATFORM_MAC']))

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--build-dir',type=Path,default=project/'Saved/Portable')
    p.add_argument('--out',type=Path,default=project/'Saved/Inspection')
    p.add_argument('cases',nargs='*',default=['jet','seat','climb','roll','low','water'])
    args=p.parse_args()
    folder=args.out.resolve();folder.mkdir(exist_ok=True,parents=True)
    generate(folder)
    interface(folder)
    objects=sorted((args.build_dir/'obj').glob('*.o'))
    if not objects:sys.exit('Run python3 Tools/core_check.py first.')
    exe=folder/'Preview'
    cmd=['clang++','-O2','-mmacosx-version-min=14.0','-std=c++20','-fobjc-arc','-Wall','-Wextra','-Wno-unused-parameter',
         '-I'+str(sim),'-I'+str(src),'-I'+str(here),'-I'+str(folder),here/'Preview.mm',*objects,'-framework','Foundation',
         '-framework','AppKit','-framework','Metal','-framework','MetalKit','-framework','CoreText','-o',exe]
    sources=[*here.glob('*.*'),*src.glob('Flight*'),*src.glob('*.h'),sim/'Showroom.h',*objects]
    if not exe.exists() or any(f.stat().st_mtime>exe.stat().st_mtime for f in sources):sp.run(cmd,check=True)
    sp.run([exe,project/'Content',folder,*args.cases],check=True)
if __name__=='__main__':main()
