"""Build a Win64 executable, using only the host OS for orchestration."""
import argparse,subprocess as sp,concurrent.futures as futures,shutil,os
from pathlib import Path
import build,generate,web_ids
here=Path(__file__).resolve().parent
root=here.parents[1]
prefix=build.triple
libraries='ole32 oleaut32 uuid winhttp windowscodecs winmm comctl32 comdlg32 shell32 shlwapi xinput9_1_0 d3d11 dxgi d2d1 dwrite bcrypt crypt32 advapi32 user32 gdi32'.split()
def run(*args):
    sp.run(list(map(str,args)),cwd=root,check=True)
def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--out',type=Path,required=True,help='private build folder with locally generated AirshiftKeys.h')
    cli.add_argument('--webview',type=Path,required=True,help='WebView2 NuGet build/native directory')
    cli.add_argument('--sodium',type=Path,required=True,help='libsodium win64 directory')
    cli.add_argument('--jobs',type=int,default=4)
    cli.add_argument('--clean-objects',action='store_true')
    a=cli.parse_args()
    folder=a.out.resolve();folder.mkdir(parents=True,exist_ok=True)
    web=a.webview.resolve();sodium=a.sodium.resolve()
    for p in (folder/'AirshiftKeys.h',web/'include/WebView2.h',web/'x64/WebView2Loader.dll',sodium/'lib/libsodium.a'):
        if not p.is_file():cli.error('missing '+p.name)
    generate.generate(folder);web_ids.emit(web,folder)
    obj=folder/'obj'
    if a.clean_objects and obj.exists():
        # Only remove known outputs. Other files in the build folder are private.
        for p in [*build.sim.glob('*.cpp'),*build.zlib.glob('*.c')]:
            (obj/(p.name+'.o')).unlink(missing_ok=True)
    core=build.compile_objects(obj,a.jobs)
    flags=['-std=c++20','-O2','-DNDEBUG','-DNOMINMAX','-DUNICODE','-D_UNICODE','-DSODIUM_STATIC']
    flags+=['-I'+str(p) for p in (here,folder,build.sim.parent,build.sim,build.zlib,web/'include',sodium/'include')]
    res=folder/'air.rc.o'
    run(prefix+'windres','-I'+str(here),'-I'+str(root/'Build/Windows'),here/'Resources.rc','-O','coff','-o',res)
    def compile(source):
        print('compiling',source.name,flush=True)
        out=folder/(source.stem+'.o')
        run(prefix+'clang++',*flags,'-c',source,'-o',out)
        return out
    units=[here/'Player.cpp',here/'Services.cpp',here.parent/'MacPreview/MapLab/ModelFormats.cpp']
    with futures.ThreadPoolExecutor(max_workers=a.jobs) as workers:host=list(workers.map(compile,units))
    dest=folder/'Airshift.exe'
    run(prefix+'clang++','-static','-s','-mwindows','-municode','-Wl,--stack,16777216',
        '-Wl,--nxcompat,--dynamicbase,--high-entropy-va','-o',dest,*host,res,*core,
        sodium/'lib/libsodium.a',*['-l'+lib for lib in libraries])
    print('Linked',dest.name,dest.stat().st_size,'bytes',len(core),'simulation/codec objects')
if __name__=='__main__':main()
