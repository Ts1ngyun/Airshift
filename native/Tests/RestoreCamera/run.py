"""Check old Airshift 2.1.3 camera math and the current portable motion tests.

Use Python 3.12, Node 24 with a local Project copy and Three 0.187.0, and
MSVC 14.50. No installation, network access, UE launch or ASUE writes.
"""
import argparse
from collections import defaultdict
import csv
import datetime
import hashlib
import json
import math
from pathlib import Path
import subprocess
import sys

here=Path(__file__).resolve().parent
p=here.parents[1]
root=p.parent
src=p/'Source/Airshift/Sim'
data=p/'Content/Flight'
test=p/'Tests'
cases=test/'LegacyFlight/scenarios.json'
sys.path.insert(0,str(p/'Tools'))
from check_core import msvc

def sha(file):
    with file.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def compile_and_run(folder,opt):
    curves=opt.curves.resolve()
    original=opt.source.resolve()
    base=opt.project.resolve()
    if sha(cases)!='2820851650cc3512edb51c0aedcae416e28a2a6dcfdef559f8ae3b99021ea02b':
        raise ValueError('The original 65-case control fixture changed')
    files=[src/'Jet.cpp',src/'Jet.h',src/'AirMath.h',src/'JetCamera.inl',src/'JetCameraState.h',
           src/'Ordnance.cpp',src/'Ordnance.h',src/'WeaponFeel.h',here/'legacy.mjs',here/'compare.cpp',here/'run.py',cases,
           base/'node_modules/three/package.json',base/'node_modules/three/build/three.module.js',
           base/'node_modules/three/build/three.core.js',curves]
    for tree,pattern in [('src','*.js'),('assets/motion','*.json')]:
        originals=sorted((original/tree).rglob(pattern))
        if not originals:raise FileNotFoundError(original/tree)
        for file in originals:
            other=base/file.relative_to(original)
            if sha(file)!=sha(other):raise ValueError('ASUE source mismatch: '+str(file))
            files.append(file)
    env=msvc()
    cl=Path(env['VCToolsInstallDir'])/'bin/Hostx64/x64/cl.exe'
    build=folder/'build'
    build.mkdir()
    if not opt.quick:
        files.extend([src/'FlightModels.cpp',src/'FlightModels.h',test/'TestMotion.cpp',
                      test/'TestMotionClearance.cpp',here/'envelope.cpp'])
        for name in ('jet','Viewer_scout','Viewer_heavy','Viewer_transport'):
            files.append(data/'Models'/(name+'.asmesh'))
        if opt.history:
            files.append(here/'history.mjs')
            for job in ('20261226-184934-209-Win64-flight','20261226-184944-192-Win64-flight',
                        '20261226-185507-464-Win64-flight','20261226-184959-634-Win64-loop',
                        '20261226-185006-126-Win64-loop'):
                files.append(p/'Saved/Jobs'/job/'User/Saved/Jobs'/job/'evidence/frames.csv')
    manifest={'compiler':str(cl),'version':env['VCToolsVersion'],
              'node':subprocess.check_output(['node','--version']).decode().strip(),
              'files':{str(f.relative_to(root) if f.is_relative_to(root) else f):sha(f) for f in files}}
    def record():
        (folder/'manifest.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False),encoding='utf8')
    record()
    def run(args,log='build.log'):
        with (folder/log).open('ab') as out:
            result=subprocess.run([str(z) for z in args],env=env,stdout=out,stderr=subprocess.STDOUT,cwd=build)
        if result.returncode:
            print((folder/log).read_text('utf8',errors='replace')[-2400:])
            raise SystemExit(result.returncode)
    flags=[cl,'/nologo','/std:c++20','/permissive-','/utf-8','/O2','/W4','/WX','/EHsc','/I',src]
    # Separate streams for source observations and input events. Node reads
    # only the local package. Python owns both output files in the new run.
    with (folder/'legacy.csv').open('wb') as out,(folder/'inputs.csv').open('wb') as ins:
        result=subprocess.run(['node','--input-type=module','-',cases],input=(here/'legacy.mjs').read_bytes(),cwd=base,
                              stdout=out,stderr=ins)
    if result.returncode:
        print((folder/'inputs.csv').read_text('utf8',errors='replace')[-1800:])
        raise SystemExit(result.returncode)
    manifest['fixtures']={n:sha(folder/n) for n in ('legacy.csv','inputs.csv')}
    record()
    run([*flags,here/'compare.cpp',src/'Jet.cpp',src/'Ordnance.cpp','/Fe:probe.exe'])
    run([build/'probe.exe',curves,folder/'inputs.csv',folder/'native.csv'],'probe.log')
    ok=compare(folder/'legacy.csv',folder/'native.csv',folder)
    if not opt.quick:
        run([*flags,'/c',src/'FlightModels.cpp'])
        for target in ('TestMotion','envelope','TestMotionClearance'):
            source=(here if target=='envelope' else test)/(target+'.cpp')
            print('Running',target,flush=True)
            run([*flags,source,'Jet.obj','FlightModels.obj','Ordnance.obj','/Fe:'+target+'.exe'])
            if target=='TestMotion':
                opts=[folder/target,p/'Saved/Jobs' if opt.history else '-','verify',curves]
            elif target=='envelope':
                opts=[curves,folder/'envelope.csv']
            else:
                opts=[folder/target,curves]
            run([build/(target+'.exe'),data,*opts],target+'.log')
            print((folder/(target+'.log')).read_text('utf8')[-350:],flush=True)
            if target=='TestMotion' and opt.history:
                with (folder/'history-js.csv').open('wb') as out:
                    subprocess.run(['node','--input-type=module','-'],input=(here/'history.mjs').read_bytes(),
                                   cwd=base,stdout=out,check=True)
                compare_history(folder)
    if not ok:raise SystemExit(1)
    manifest['passed']=True
    record()

def compare_history(folder):
    with (folder/'history-js.csv').open() as f:
        reference={(r['loop'],int(r['tick'])):r for r in csv.DictReader(f)}
    reports=defaultdict(lambda:defaultdict(float))
    counts=defaultdict(int)
    with (folder/'TestMotion/flight-samples.csv').open() as f:
        for state in csv.DictReader(f):
            job=state['job']
            counts[job]+=1
            if int(state['tick'])!=counts[job]:raise ValueError('missing history tick')
            expected=reference[state['loop'],counts[job]]
            for label,prefix in [('position','p'),('velocity','v'),('nose','n'),('up','u'),
                                 ('origin','a'),('direction','d'),('sight','s')]:
                error=math.hypot(*(float(state[prefix+axis])-float(expected[prefix+axis])
                                   for axis in ('xy' if label=='sight' else 'xyz')))
                if not math.isfinite(error):raise ValueError('invalid history vector')
                reports[job][label]=max(reports[job][label],error)
    if len(counts)!=5 or sum(counts.values())!=4968:raise ValueError('incomplete history')
    with (folder/'history-errors.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=['job','ticks','position','velocity','nose','up','origin','direction','sight'])
        writer.writeheader()
        writer.writerows({'job':k,'ticks':counts[k],**v} for k,v in reports.items())
    for job,record in reports.items():
        for label,error in record.items():
            if error>(1e-7 if label in ('position','velocity','origin') else 1e-9):
                raise ValueError((job,label,error))
    print('Win64 control histories matched original ASUE across',sum(counts.values()),'ticks',flush=True)

def compare(js,native,folder):
    stats=defaultdict(lambda:defaultdict(float))
    mismatches=[]
    dynamic=[]
    vectors=['pos','vel','nose','up','aim','dir','axis','muzzle','fire','wire','headNose','headUp','cabin','cabinNose','cabinUp']
    scalars=['pilot','rear','zoom','free','boost','vertical','blend','headYaw','headPitch','sightX','sightY']
    seen=set()
    counts=defaultdict(int)
    with js.open() as a,native.open() as b:
        for left,right in zip(csv.DictReader(a),csv.DictReader(b),strict=True):
            key=left.pop('id')
            assert key==right.pop('id') and left['tick']==right['tick']
            x,y=[{key:float(value) for key,value in row.items()} for row in (left,right)]
            assert all(math.isfinite(v) for v in (*x.values(),*y.values()))
            counts[key]+=1
            differences={n:abs(x[n]-y[n]) for n in scalars}
            for n in vectors:
                if n in ('headNose','headUp') and x['rear']:continue
                differences[n]=math.hypot(*(x[n+c]-y[n+c] for c in 'XYZ'))
            if not (x['rear'] or x['headPitch'] or x['headYaw']):
                differences['screen_px']=math.hypot(y['px']-960-1080*x['sightX'],y['py']-540+1080*x['sightY'])
                if not y['visible']: raise ValueError((key,x['tick'],'hidden'))
            # Outside the jet, the material lens must also match the
            # original one. Rear view uses the chosen base FOV on every type.
            if x['rear'] or not key.startswith(('J','jet-')):
                differences['optical_deg']=abs(x['vfov']-y['vfov'])
            if x['rear']:
                differences['reverseAxis']=math.hypot(y['headNoseX']+1,y['headNoseY'],y['headNoseZ'])
            for k,v in differences.items():
                stats[key][k]=max(stats[key][k],v)
                limit=1e-6 if k=='screen_px' else 1e-7 if k in ('pos','aim','vel','muzzle') else 1e-9
                if v>limit and (key,k) not in seen:
                    seen.add((key,k))
                    mismatches.append(dict(id=key,tick=int(x['tick']),field=k,error=v,limit=limit))
            # Visual lens, eye, and rear geometry are intentionally independent.
            phase='rear' if x['rear'] else 'pilot' if x['pilot'] else 'chase'
            if x['zoom']>0:phase+='_zoom'
            dynamic.append((key,phase,x['vfov'],y['vfov'],x['radius'],y['radius']))
    def report(name,items,headers):
        with (folder/name).open('w',newline='',encoding='utf8') as f:
            stream=csv.DictWriter(f,fieldnames=headers)
            stream.writeheader()
            stream.writerows(items)
    columns=['id','ticks',*scalars,*vectors,'screen_px','reverseAxis','optical_deg']
    report('errors.csv',[{'id':key,'ticks':counts[key],**values} for key,values in stats.items()],columns)
    report('failures.csv',mismatches,['id','tick','field','error','limit'])
    byview=defaultdict(list)
    for key,phase,*v in dynamic:byview[key,phase].append(v)
    labels=['js_vfov','ue_vfov','js_radius','ue_radius']
    visual=[]
    for (key,phase),entries in byview.items():
        v=dict(id=key,phase=phase,count=len(entries))
        for label,record in zip(labels,zip(*entries)):
            v[label+'_min']=min(record)
            v[label+'_max']=max(record)
        visual.append(v)
    report('views.csv',visual,visual[0].keys())
    print('cases',len(counts),'ticks',sum(counts.values()),'failed groups',len(mismatches))
    summary={'cases':len(counts),'ticks':sum(counts.values()),'failed_groups':len(mismatches),
             'maximum':{k:max(row.get(k,0) for row in stats.values()) for k in columns[2:]}}
    if len(counts)!=117 or sum(counts.values())!=64374:raise ValueError('Unexpected case count')
    (folder/'summary.json').write_text(json.dumps(summary,indent=2),encoding='utf8')
    print({k:'%.4g'%v for k,v in summary['maximum'].items()},flush=True)
    if mismatches:print(mismatches[:5])
    return not mismatches

if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    args.add_argument('--curves',type=Path,default=data/'curves.dat')
    args.add_argument('--source',type=Path,default=root/'ASUE/Project',help='original read-only Project directory')
    args.add_argument('--project',type=Path,default=root/'runs/airshift-ue-01/base/Project',
                      help='unchanged 2.1.3 Project copy with local node_modules/three')
    args.add_argument('--quick',action='store_true',help='only the 117 JS/C++ comparisons')
    args.add_argument('--history',action='store_true',help='also check the historical Win64 recordings in Saved/Jobs')
    options=args.parse_args()
    dest=p/'Saved/Restore/20261227/camera'/('verify-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f'))
    dest.mkdir(parents=True)
    print('Output',dest,flush=True)
    compile_and_run(dest,options)
