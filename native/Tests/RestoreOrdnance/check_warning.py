"""Compare native bearings, stereo pan, ring layout, glints and vapour to the ASUE modules."""
import csv
from datetime import datetime
import json
import math
import os
from pathlib import Path
import subprocess
import sys
from collections import Counter

HERE=Path(__file__).resolve().parent
P=HERE.parents[1]
sys.path.insert(0,str(P/'Tools'))
sys.path.insert(0,str(P/'Tests/RestoreInput'))
from compare import sources,sha,msvc
SIM=P/'Source/Airshift/Sim'

def main():
    src=P.parent/'ASUE'
    project=src/'Project'
    if not (project/'node_modules/three/package.json').exists():
        project=P.parent/'runs/airshift-ue-01/base/Project'
    hashes,three=sources(src,project)
    for rel in ('assets/seats213.json',):
        if sha(src/'Project'/rel)!=sha(project/rel):
            raise ValueError('ASUE input mismatch: '+rel)
        hashes['ASUE/Project/'+rel]=sha(project/rel)
    profile=P/'Content/Flight/profile.dat'
    for f in [HERE/'warnings.cpp',HERE/'warnings.mjs',Path(__file__).resolve(),profile,
              *[SIM/name for name in ('Jet.h','WarningView.cpp','WarningView.h','FlightAudio.cpp','Effects.cpp',
                 'Ordnance.cpp','Ordnance.h','AirMath.h','Loadout.h','WeaponFeel.h')]]:
        hashes[f.relative_to(P).as_posix()]=sha(f)
    out=P/'Saved/Restore/20261227/ordnance'/datetime.now().strftime('warning-%H%M%S-%f')
    out.mkdir(parents=True)
    print(out,flush=True)
    subprocess.run(['node','--input-type=module','-',out],cwd=project,
                   input=(HERE/'warnings.mjs').read_bytes(),check=True)
    env=msvc()
    exe=out/'warning.exe'
    env['TEMP']=env['TMP']=str(out)
    with (out/'build.log').open('xb') as log:
        subprocess.run([Path(env['VCToolsInstallDir'])/'bin/Hostx64/x64/cl.exe','/nologo','/std:c++20','/W4','/WX',
                        '/O2','/MP2','/utf-8','/EHsc','/permissive-','/I',SIM,HERE/'warnings.cpp',
                        SIM/'WarningView.cpp',SIM/'Ordnance.cpp','/Fe:'+str(exe)],env=env,cwd=out,
                        stdout=log,stderr=subprocess.STDOUT,check=True)
    subprocess.run([exe,profile],cwd=out,env=env,check=True)
    counts,errors=Counter(),Counter()
    bad=[]
    total=0
    with (out/'original.csv').open() as a,(out/'native.csv').open() as b:
        for n,(js,cpp) in enumerate(zip(csv.reader(a),csv.reader(b),strict=True),1):
            kind=js[0]
            counts[kind]+=1
            if kind!=cpp[0] or len(js)!=len(cpp):
                bad.append([n,kind,'structure',len(js),len(cpp)])
                continue
            for k,(l,r) in enumerate(zip(js[1:],cpp[1:],strict=True),1):
                err=abs(float(l)-float(r))
                errors[kind]=max(err,errors[kind])
                total+=1
                if not math.isfinite(err) or err>1.e-10:
                    bad.append([n,kind,k,l,r])
    result=dict(counts=counts,values=total,max_error=errors,failed=len(bad),examples=bad[:12],three=three,
                inputs=hashes,sha256={f.name:sha(f) for f in out.glob('*') if f.suffix in ('.txt','.csv')})
    (out/'report.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf8')
    print(counts,total,errors,'mismatches:',len(bad),bad[:3])
    if bad or counts!={'R':1200,'G':144,'V':64}:raise SystemExit(1)

if __name__=='__main__':
    main()
