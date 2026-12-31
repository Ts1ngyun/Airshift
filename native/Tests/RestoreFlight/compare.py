"""Full Flight.step parity and isolated parameter sensitivity. Run from the workspace root."""
import argparse
import csv
import hashlib
import json
import math
import shutil
import struct
import subprocess
import sys
import zlib
from datetime import datetime
from pathlib import Path

import numpy as np

HERE=Path(__file__).resolve().parent
GAME=HERE.parents[1]
ROOT=GAME.parent
SIM=GAME/'Source/Airshift/Sim'
DATA=GAME/'Content/Flight/curves.dat'
sys.path.insert(0,str(GAME/'Tools'))
from check_core import msvc

FRAMES=('jet','scout','heavy','transport')
EPS=1.e-7

def sha(f):
    with f.open('rb') as stream:
        return hashlib.file_digest(stream,'sha256').hexdigest()

def records(blob):
    magic,n,check=struct.unpack_from('<8sII',blob)
    if magic!=b'ASCF0005' or n!=len(blob)-16 or check!=zlib.adler32(blob[16:]):
        raise ValueError('flight table header or checksum')
    offset=16
    for frame in range(4):
        count,=struct.unpack_from('<I',blob,offset)
        offset+=4
        names=set()
        for _ in range(count):
            size,points=struct.unpack_from('<BB',blob,offset)
            offset+=2
            name=blob[offset:offset+size].decode('ascii')
            if name in names:
                raise ValueError(name)
            names.add(name)
            offset+=size
            values=struct.unpack_from('<%dd'%(5*points if points else 1),blob,offset)
            yield frame,name,points,offset,values
            offset+=len(values)*8
    if offset!=len(blob):
        raise ValueError('flight table length')

def copies(folder):
    dest=folder/'copies'
    dest.mkdir()
    table=DATA.read_bytes()
    changes=[]
    for frame,key,count,offset,values in records(table):
        if key=='vtol':
            continue  # fixed type flag, validated by the loader
        ordinates=list(range(1,len(values),5)) if count else [0]
        for variant in ('scale','slope') if count else ('substeps',) if key=='HighForwardSpeedSubStepCount' else ('scale',):
            blob=bytearray(table)
            for i,num in enumerate(ordinates):
                value=values[num]
                if variant=='slope':
                    updated=value+.01*(i+1)/len(ordinates)
                elif variant=='substeps':
                    # At 120 Hz, ceil(dt*60*3) == ceil(dt*60*3.03).
                    updated=value+2
                elif key=='bAllowJetSpeedUp':
                    updated=1.-value
                elif count:
                    updated=value*1.01
                else:
                    updated=value*1.01 if value else .01
                struct.pack_into('<d',blob,offset+8*num,updated)
            if blob==table:
                continue
            struct.pack_into('<I',blob,12,zlib.adler32(blob[16:]))
            file=f'{len(changes):04}.dat'
            (dest/file).write_bytes(blob)
            changes.append(f'{frame} {key} {variant} {file}')
    (folder/'variations.txt').write_text('\n'.join(changes)+'\n',encoding='ascii')
    print(len(changes),'single-record variations in the scratch directory',flush=True)

def compare(folder):
    fields=json.loads((folder/'fields.json').read_text('utf8'))
    def load(name):
        return np.fromfile(folder/name,dtype='<f8').reshape(-1,len(fields))
    js,cpp=load('original.bin'),load('native.bin')
    if js.shape!=cpp.shape or not (np.isfinite(js).all() and np.isfinite(cpp).all()):
        raise ValueError('invalid states')
    gap=np.abs(js-cpp)
    out=[]
    start=0
    for line in (folder/'cases.txt').read_text('utf8').splitlines():
        name,frame,count=line.split()[:3]
        end=start+int(count)
        err=gap[start:end]
        bad=np.nonzero(err.max(axis=1)>EPS)[0]
        first=int(bad[0]) if len(bad)>0 else -1
        col=err[first].argmax() if first>=0 else 0
        peak=tuple(int(v) for v in np.unravel_index(err.argmax(),err.shape))
        out.append(dict(case=name,frame=FRAMES[int(frame)],ticks=int(count),passed=int(first<0),
                        first_tick=first+1 if first>=0 else '',first_column=fields[col] if first>=0 else '',
                        js=js[start+first,col] if first>=0 else '',cpp=cpp[start+first,col] if first>=0 else '',
                        max_tick=peak[0]+1,max_column=fields[peak[1]],max_error=err[peak],
                        position_m=np.linalg.norm(err[:,:3],axis=1).max(),
                        velocity_mps=np.linalg.norm(err[:,3:6],axis=1).max(),
                        euler_deg=np.rad2deg(err[:,6:9].max()),**{'error_'+k:v for k,v in zip(fields,err.max(axis=0))}))
        start=end
    if start!=len(js) or len(out)!=168:
        raise ValueError('case count')
    with (folder/'full.csv').open('x',newline='',encoding='utf-8-sig') as stream:
        writer=csv.DictWriter(stream,fieldnames=list(out[0]))
        writer.writeheader()
        writer.writerows(out)
    return dict(cases=len(out),steps=start,fields=len(fields),limit=EPS,failed=[r['case'] for r in out if not r['passed']],
                max_error=float(gap.max()),position_m=max(r['position_m'] for r in out),
                velocity_mps=max(r['velocity_mps'] for r in out),euler_deg=max(r['euler_deg'] for r in out),
                edge_return_ticks=int(js[:,27].sum()),ground_ticks=int(js[:,28].sum()),
                impacts=int(js[:,29].sum()),hot_ticks=int(js[:,20].sum()))

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,default=ROOT/'ASUE/Project')
    parser.add_argument('--project',type=Path,default=ROOT/'runs/airshift-ue-01/base/Project')
    parser.add_argument('--sensitivity',action='store_true')
    parser.add_argument('--output',type=Path)
    a=parser.parse_args()
    now=datetime.now()
    folder=(a.output or GAME/'Saved/Restore'/now.strftime('%Y%m%d')/'full'/now.strftime('%H%M%S-%f')).resolve()
    folder.mkdir(parents=True,exist_ok=False)
    print(folder,flush=True)
    files=[DATA,HERE/'paths.mjs',HERE/'full.cpp',HERE/'compare.py',SIM/'Jet.cpp',SIM/'Jet.h',SIM/'AirMath.h',
           SIM/'JetCamera.inl',SIM/'JetCameraState.h']
    sources={str(f.relative_to(GAME).as_posix()):sha(f) for f in files}
    for tree,pat in [('src','*.js'),('assets/motion','*.json')]:
        primary=sorted((a.source/tree).rglob(pat))
        if not primary:
            raise FileNotFoundError(a.source/tree)
        for f in primary:
            rel=f.relative_to(a.source)
            if sha(f)!=sha(a.project/rel):
                raise ValueError('old source changed '+str(rel))
            sources['Project/'+rel.as_posix()]=sha(f)
    for name in ['package.json','build/three.module.js','build/three.core.js']:
        sources['three/'+name]=sha(a.project/'node_modules/three'/name)
    node=shutil.which('node')
    if not node:
        raise ValueError('Node.js with JSON modules required')
    subprocess.run([node,'--input-type=module','-',folder],cwd=a.project,input=(HERE/'paths.mjs').read_bytes(),check=True)
    env=msvc()
    compiler=Path(env['VCToolsInstallDir'])/'bin/Hostx64/x64/cl.exe'
    exe=folder/'simulation.exe'
    args=[compiler,'/nologo','/O2','/std:c++20','/W4','/WX','/utf-8','/EHsc','/permissive-',
          '/MP2','/I',SIM,HERE/'full.cpp',SIM/'Jet.cpp','/Fe:'+str(exe)]
    with (folder/'build.log').open('xb') as log:
        subprocess.run(args,env=env,cwd=folder,stdout=log,stderr=subprocess.STDOUT,check=True)
    if a.sensitivity:
        copies(folder)
    subprocess.run([exe,folder,DATA]+(['sensitivity'] if a.sensitivity else []),cwd=folder,check=True)
    summary=compare(folder)
    if a.sensitivity:
        with (folder/'influence.csv').open(encoding='utf8',newline='') as stream:
            trials=list(csv.DictReader(stream))
        summary['sensitivity_tests']=len(trials)
        summary['responsive_records']=len({(r['frame'],r['name']) for r in trials if int(r['first_tick'])})
        if len(trials)!=len((folder/'variations.txt').read_text('ascii').splitlines()):
            raise ValueError('partial sensitivity run')
    print(json.dumps(summary,indent=2))
    if any(sources[f.relative_to(GAME).as_posix()]!=sha(f) for f in files):
        raise ValueError('input changed while running')
    generated={f.name:sha(f) for f in folder.iterdir() if f.suffix in ('.csv','.bin','.txt','.json')}
    (folder/'report.json').write_text(json.dumps(dict(summary,inputs=sources,generated=generated),indent=2),encoding='utf-8')
    if summary['failed']:
        raise SystemExit(1)

if __name__=='__main__':
    main()
