"""Build and run the standalone C++20 flight tests on macOS or Linux.
No editor or engine required. Use Tools/check_core.py with MSVC on Windows.
"""
from __future__ import annotations
import sys, os, subprocess as sp, collections, shlex, argparse, json, hashlib, concurrent.futures
from pathlib import Path
p=Path(__file__).resolve().parents[1]
s=p/'Source/Airshift/Sim'; t=p/'Tests'; data=p/'Content/Flight'
def digest(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def run(cmd,where,log):
    with log.open('w') as fp:
        proc=sp.run(list(map(str,cmd)),stdout=fp,stderr=sp.STDOUT,cwd=where)
    if proc.returncode:
        raise RuntimeError(log.name+' exit '+str(proc.returncode)+'\n'+log.read_text(errors='replace')[-1550:])
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--build-dir',type=Path,default=p/'Saved/Portable')
    parser.add_argument('--jobs',type=int,default=4)
    parser.add_argument('--only',nargs='+',default=[])
    parser.add_argument('--clean-build',action='store_true')
    parser.add_argument('--san',action='store_true')
    args=parser.parse_args()
    jobs=args.build_dir.resolve()
    jobs.mkdir(exist_ok=True,parents=True)
    b=jobs/'obj';b.mkdir(exist_ok=True)
    exe=jobs/'bin';exe.mkdir(exist_ok=True)
    if not args.only or any(k in args.only for k in ('Presentation','Chase','Jet')):
        run([sys.executable,'-B',p/'Tools/Calibration/scout_seat.py'],p,jobs/'ScoutSeat.log')
    if not args.only or any(k in args.only for k in ('Presentation','Chase','Jet')):
        run([sys.executable,'-B',p/'Tools/Calibration/transport_hatch.py'],p,jobs/'TransportHatch.log')
    if not args.only or any(k in args.only for k in ('Optical','Chase','CurveUse','JetEnergy','Jet')):
        run([sys.executable,'-B',p/'Tools/Calibration/camera_sources.py','--out',jobs/'CameraFields.csv'],p,jobs/'CameraFields.log')
    if not args.only or any(k in args.only for k in ('JetEnergy','CurveUse')):
        run([sys.executable,'-B',p/'Tools/Calibration/jet_energy.py'],p,jobs/'JetFields.log')
    if not args.only or any(k in args.only for k in ('Collective','CurveUse','JetEnergy')):
        run([sys.executable,'-B',p/'Tools/Calibration/rotor_sources.py','--out',jobs/'RotorFields.csv'],p,jobs/'RotorFields.log')
    if not args.only or 'Collective' in args.only:
        run([sys.executable,'-B',p/'Tools/Calibration/collective_fields.py','--out',jobs/'CollectiveFields.csv'],p,jobs/'CollectiveFields.log')
    if not args.only or 'Ranges' in args.only:
        run([sys.executable,'-B',p/'Tools/Calibration/range_fields.py'],p,jobs/'RangeFields.log')
    if not args.only or any(k in args.only for k in ('Ranges','Pursuit','Ordnance','FlightCurves')):
        run([sys.executable,'-B',p/'Tools/Calibration/tracking_fields.py'],p,jobs/'TrackingFields.log')
    if not args.only or 'Launch' in args.only:
        run([sys.executable,'-B',p/'Tools/Calibration/launch_fields.py'],p,jobs/'LaunchFields.log')
    if not args.only or any(k in args.only for k in ('Launch','Effects')):
        run([sys.executable,'-B',p/'Tools/Calibration/round_meshes.py'],p,jobs/'RoundMeshes.log')
    if not args.only or any(k in args.only for k in ('Drills','Gunner','Hangar','Ordnance')):
        run([sys.executable,'-B',p/'Tools/Calibration/drill_fields.py'],p,jobs/'DrillFields.log')
        run([sys.executable,'-B',p/'Tools/Calibration/drive_fields.py'],p,jobs/'DriveFields.log')
    compiler=os.environ.get('CXX','clang++')
    flags=[compiler,'-std=c++20','-O2','-Wall','-Wextra','-Wno-unused-parameter','-I',str(s)]
    if sys.platform=='darwin':flags.append('-mmacosx-version-min=14.0')
    if args.san:flags.extend(['-g','-O1','-fsanitize=address,undefined','-fno-omit-frame-pointer'])
    headers=sorted([*s.glob('*.h'),*s.glob('*.inl')])
    support=sorted(t.glob('*.h'))
    def build(obj):
        src,target,links=obj
        key=target.with_suffix(target.suffix+'.key')
        extra=[p/'Tools/MacPreview/ProfileImport.h'] if src.name=='TestProfileImport.cpp' else []
        fp=hashlib.sha256((str(flags)+''.join(digest(f) for f in [src,*links,*headers,*extra,*(support if src.parent==t else [])])).encode()).hexdigest()
        if target.exists() and key.exists() and key.read_text()==fp and not args.clean_build:return
        if target.suffix=='.o':opts=['-c']
        elif target.name=='TestCurveUse':opts=['-DAIRSHIFT_LOOKUP_TEST=1']
        else:opts=[]
        run([*flags,*opts,src,*links,'-o',target],p,b/(target.name+'.log'))
        key.write_text(fp)
    sources=sorted(s.glob('*.cpp'))
    objects=[b/(f.stem+'.o') for f in sources]
    tests={f.stem[4:]:f for f in sorted(t.glob('Test*.cpp'))}
    names=args.only or list(tests)
    assert set(names).issubset(tests) and names
    print('Compiling',compiler,p,flush=True)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(build,[(f,obj,[]) for f,obj in zip(sources,objects)]))
        list(pool.map(build,[(tests[k],exe/('Test'+k),objects if k!='CurveUse' else [s/'Jet.cpp']) for k in names]))
    passed={}
    def check(k):
        dest=jobs/k
        if dest.exists():
            # Recording and geometry tests refuse to write over a previous capture.
            index=1
            while (jobs/(k+'-'+str(index))).exists():index+=1
            dest=jobs/(k+'-'+str(index))
        if k=='Settings':dest.mkdir()
        if k=='RotorReplay':
            import rotor_observations
            (jobs/'rotor.tsv').write_bytes(rotor_observations.prepare()[0])
        params={'Jet':[data/'curves.dat',p/'Reports/jet/replay.tsv',dest],
                'RotorReplay':[data/'curves.dat',jobs/'rotor.tsv',dest],
                'Settings':[data,dest/'temp.cfg'],'Ordnance':[data/'ordnance.dat',dest]}.get(k,[data,dest])
        log=jobs/(k+'.log')
        try:
            run([exe/('Test'+k),*params],jobs,log)
            if k=='Ranges':
                run([sys.executable,'-B',p/'Tools/Calibration/range_fields.py','--flights',dest/'actual-paths.csv'],jobs,jobs/'RangeFields-Flight.log')
            if k=='Audio':
                run([sys.executable,'-B',p/'Tools/audio.py','--measure',dest],jobs,jobs/'Audio-PCM.log')
        except RuntimeError as e:print(e,flush=True);return False
        print('PASS',k,flush=True)
        return True
    with concurrent.futures.ThreadPoolExecutor(min(3,args.jobs)) as pool:
        passed=dict(zip(names,pool.map(check,names)))
    (jobs/'status.json').write_text(json.dumps(passed,indent=2)+'\n')
    print('PASS',sum(passed.values()),'of',len(passed),'portable test programs')
    return 0 if all(passed.values()) else 1
if __name__=='__main__':sys.exit(main())
