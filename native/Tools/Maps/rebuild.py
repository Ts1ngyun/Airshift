"""Rebuild the two local training maps using already readable level and mesh exports.
All new files go to a fresh output directory. A player's copy needs no Python or editor.
"""
from pathlib import Path
import argparse,os,sys,subprocess as sp,hashlib,shutil,json
base=Path(__file__).resolve().parent

def check(directory,manifest):
    mismatch=[]
    for name,expected in json.loads(manifest.read_text()).items():
        path=directory/name
        with path.open('rb')as f:actual=hashlib.file_digest(f,'sha256').hexdigest()
        if actual!=expected:mismatch.append((name,expected,actual))
        else:print('OK',name,flush=True)
    if mismatch:raise ValueError('Non-identical rebuild: '+repr(mismatch))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('scenes',type=Path,help='Parent containing iceland, iceland2, spacecenter, spacecenter2, spacecenterHD and (for 0.2.10 verification) spacecenterTextures')
    p.add_argument('output',type=Path,help='A new directory for diagnostic reports and Baked/')
    p.add_argument('--cxx',default=os.environ.get('CXX','clang++'))
    p.add_argument('--workers',type=int,default=6)
    p.add_argument('--verify',action='store_true',help='Verify the result against the packaged Mac build')
    a=p.parse_args()
    if sys.version_info<(3,11)or not __debug__:p.error('Use Python 3.11+ with assertions enabled.')
    if not shutil.which(a.cxx):p.error('Install a C++20 compiler or specify --cxx.')
    scenes=a.scenes.resolve()
    for key in ('iceland','spacecenter','iceland2','spacecenter2','spacecenterHD'):
        if not (scenes/key/'Content').is_dir():p.error(f'missing {key}/Content')
    if a.verify and not (scenes/'spacecenterTextures/Content').is_dir():
        p.error('0.2.10 verification requires spacecenterTextures/Content. Omit --verify for the geometry-only fallback.')
    check(base/'maps',base/'maps.sha256.json')
    work=a.output.resolve()
    work.mkdir(exist_ok=False,parents=True)
    env=dict(os.environ,AIRSHIFT_SCENES=str(scenes),AIRSHIFT_OUTPUT=str(work),PYTHONUTF8='1')
    def run(*args):sp.run(args,cwd=base,env=env,check=True)
    for script in ('collect.py','Static.py','District.py','Ready.py','Detail.py'):
        run(sys.executable,'-B',base/script)
    tool=work/('Occlusion.exe' if os.name=='nt' else 'Occlusion')
    run(a.cxx,'-O3','-std=c++20','-pthread',base/'Occlusion.cpp','-o',tool)
    for key in ('Iceland','SpaceCenter'):
        result=work/'Baked'/(key+'.hdmesh')
        raw=work/(key+'.raw')
        result.replace(raw)
        run(tool,raw,result,str(a.workers))
        if result.stat().st_size!=raw.stat().st_size:raise ValueError('incomplete visibility pass')
        if key!='SpaceCenter' or not (scenes/'spacecenterTextures/Content').is_dir():raw.unlink()
    mask=work/('ShellCheck.exe' if os.name=='nt' else 'ShellCheck')
    run(a.cxx,'-O3','-std=c++20','-pthread',base/'ShellCheck.cpp','-o',mask)
    run(sys.executable,'-B',base/'Campus.py',mask)
    if (scenes/'spacecenterTextures/Content').is_dir():
        run(sys.executable,'-B',base/'StreamingTexture.py')
        run(sys.executable,'-B',base/'SurfaceMaterials.py')
        (work/'SpaceCenter.raw').unlink()
    run(sys.executable,'-B',base/'CheckExits.py')
    if a.verify:check(work/'Baked',base.parents[1]/'Reports/Maps/packaged.sha256.json')
    print('Map output',work/'Baked')
if __name__=='__main__':main()
