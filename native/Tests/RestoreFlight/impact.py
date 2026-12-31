"""Verify camera212.js damage motion separately from the rigid display policy."""
from compare import GAME,ROOT,SIM,HERE,sha,msvc
from datetime import datetime
from pathlib import Path
import argparse
import csv
import json
import numpy as np
import subprocess

SCRIPT="""
import {hitMotion} from './src/camera212.js'
import {PerspectiveCamera,Vector3} from 'three'
const opt={data210:true,data212:true,shake:true};
const axes=[new Vector3(0,0,-1),new Vector3(1,0,0),new Vector3(0,1,0)];
const map=p=>[-p.z,p.x,p.y];
for(const pilot of [false,true])for(const hitAt of [0,.1,6.235,44,139.991,270])
for(let tick=-1;tick<=65;tick++){
 const camera=new PerspectiveCamera();
 hitMotion({opt,pilot,hitAt,time:hitAt+tick*(1/120)},camera);
 console.log([+pilot,hitAt,tick,...map(camera.position),...axes.flatMap(v=>map(v.clone().applyQuaternion(camera.quaternion)))].join(','));
}
"""

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--source',type=Path,default=ROOT/'ASUE/Project')
    parser.add_argument('--project',type=Path,default=ROOT/'runs/airshift-ue-01/base/Project')
    parser.add_argument('--output',type=Path)
    opt=parser.parse_args()
    now=datetime.now()
    out=(opt.output or GAME/'Saved/Restore'/now.strftime('%Y%m%d')/'impacts'/now.strftime('%H%M%S-%f')).resolve()
    out.mkdir(parents=True,exist_ok=False)
    print(out,flush=True)
    inputs={}
    for rel in ['src/camera212.js','src/client212.js','assets/motion/client212.json']:
        if sha(opt.source/rel)!=sha(opt.project/rel):
            raise ValueError('mismatched JS reference '+rel)
        inputs[rel]=sha(opt.source/rel)
    data=GAME/'Content/Flight'
    for f in [HERE/'impact.py',HERE/'impact.cpp',SIM/'ImpactView.cpp',SIM/'ImpactView.h',SIM/'Jet.cpp',
              SIM/'JetCamera.inl',SIM/'Jet.h',SIM/'JetCameraState.h',SIM/'AirMath.h',data/'profile.dat',data/'curves.dat']:
        inputs[f.relative_to(GAME).as_posix()]=sha(f)
    with (out/'original.csv').open('xb') as stream:
        subprocess.run(['node','--input-type=module','-'],cwd=opt.project,input=SCRIPT.encode(),stdout=stream,check=True)
    env=msvc()
    exe=out/'verify.exe'
    with (out/'build.log').open('xb') as log:
        subprocess.run([Path(env['VCToolsInstallDir'])/'bin/Hostx64/x64/cl.exe','/nologo','/std:c++20','/W4','/WX',
                        '/O2','/MP2','/utf-8','/EHsc','/permissive-','/I',SIM,HERE/'impact.cpp',SIM/'Jet.cpp',
                        SIM/'ImpactView.cpp','/Fe:'+str(exe)],env=env,cwd=out,stdout=log,stderr=subprocess.STDOUT,check=True)
    subprocess.run([exe,data,out],cwd=out,check=True)
    js,cpp=(np.loadtxt(out/f,delimiter=',') for f in ['original.csv','native.csv'])
    if js.shape!=(804,15) or js.shape!=cpp.shape or not np.isfinite(cpp).all():
        raise ValueError('invalid traces')
    with (out/'stabilized.csv').open(encoding='utf-8') as f:
        rows=list(csv.DictReader(f))
    result=dict(rows=len(js),error_xyz=float(np.abs(js[:,3:6]-cpp[:,3:6]).max()),
                error_axes=float(np.abs(js[:,6:]-cpp[:,6:]).max()),display_cases=len(rows),
                display_samples=sum(int(r['samples']) for r in rows),
                max_pixels_1080=max(float(r['peak_pixels']) for r in rows),
                max_rig_shift=max(float(r['rig_error']) for r in rows),
                max_aim_shift=max(float(r['aim_error']) for r in rows),
                max_auto_fov=max(float(r['vfov_error']) for r in rows))
    print(result)
    (out/'report.json').write_text(json.dumps(dict(result,inputs=inputs),indent=2),encoding='utf8')
    if not np.allclose(js,cpp,rtol=0,atol=1.e-10) or len(rows)!=64:
        raise SystemExit(1)

if __name__=='__main__':
    main()
