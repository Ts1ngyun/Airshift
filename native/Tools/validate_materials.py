"""Compile Airshift custom expression bodies as stand-alone HLSL fragments.

Requires glslangValidator with HLSL enabled. This checks input names, shader syntax
and types, independently of the UE editor material graph wiring and cook.
"""
from pathlib import Path
import argparse,subprocess,shutil,tempfile
ROOT=Path(__file__).resolve().parent
FIELDS=set('Cumulus Granite Meadow Drift Tide Asphalt Slope SolarMask AircraftMask Drop936Color Drop936Normal Drop936MRA Drop936Dust'.split())
TYPES=dict.fromkeys('Eye Axis PositionWS CameraWS SparkA SparkB Watts Tint AircraftAnchor Paint Bump Finish'.split(),'float3')
TYPES.update(UV='float2',Clock='float',Coverage='float',AircraftZoom='float')
EXPECTED=set('Sky Ground Cliff Water Runway Road Scenery Metal Trees Hull Alloy Screen Glass Flame Vapor Shell Gauge Showroom'.split())
PREAMBLE="""#define Texture2DSample(t,s,u) t.Sample(s,u)
#define Texture2DSampleLevel(t,s,u,l) t.SampleLevel(s,u,l)
#define Texture2DSampleGrad(t,s,u,x,y) t.SampleGrad(s,u,x,y)
"""
def wrap(pins,source,alpha):
    assert len(set(pins))==len(pins), 'duplicate pin'
    body=[PREAMBLE]
    constants=[]
    for pin in pins:
        if pin in FIELDS:
            body.append('Texture2D '+pin+'; SamplerState '+pin+'Sampler;')
        else:
            constants.append(TYPES[pin]+' '+pin+';')
    if constants:
        body.append('cbuffer Frame { '+' '.join(constants)+' };')
    body.append(('float' if alpha else 'float3') + ' evaluate() {\n'+source+'\n}')
    result='float4(0.,0.,0.,evaluate())' if alpha else 'float4(evaluate(),1.)'
    body.append('float4 main(float4 pixel: SV_Position) : SV_Target {return '+result+';}')
    return '\n'.join(body)
def check(tool,folder):
    graphs=set(); programs=[]
    def shader(name,pins,code,opacity=None,additive=False):
        assert name not in graphs
        graphs.add(name)
        programs.append((name,wrap(pins,code,False)))
        if opacity: programs.append((name+'Opacity',wrap(*opacity,True)))
    source=ROOT/'FrostMaterials.py'
    exec(compile(source.read_text(encoding='utf8'),str(source),'exec'),{'shader':shader})
    assert graphs==EXPECTED and len(programs)==len(EXPECTED)+4
    assert {name for name,_ in programs if name.endswith("Opacity")}=={"GlassOpacity","FlameOpacity","VaporOpacity","TreesOpacity"}
    bad=0
    for name,code in programs:
        p=folder/(name+'.frag.hlsl')
        p.write_text(code,encoding='utf8')
        dest=p.with_suffix('.spv')
        proc=subprocess.run([tool,'-D','--auto-map-bindings','--auto-map-locations','-S','frag','-e','main',
                             '-V','-Od','-o',str(dest),str(p)],capture_output=True,text=True)
        if proc.returncode or not dest.is_file() or dest.read_bytes()[:4]!=b'\x03\x02\x23\x07':
            print('FAIL',name,proc.stdout,proc.stderr); bad+=1
        else:print('PASS',name)
    print(len(graphs),'graphs,',len(programs)-bad,'of',len(programs),'standalone HLSL fragments compiled')
    return int(bad>0)
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--validator',default=shutil.which('glslangValidator') or shutil.which('glslang'))
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    if not args.validator:parser.error('set --validator to the path to glslangValidator')
    print(subprocess.check_output([args.validator,'--version'],text=True).splitlines()[0])
    if args.output:
        args.output.mkdir(parents=True,exist_ok=True)
        return check(args.validator,args.output)
    with tempfile.TemporaryDirectory() as folder:
        return check(args.validator,Path(folder))
if __name__=='__main__':raise SystemExit(main())
