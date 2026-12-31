"""Build the native x86_64 D3D11 desktop player from the shared Airshift simulation.
Requires Python 3.10+ and LLVM-MinGW.  See README.md for the shader compiler step."""
from pathlib import Path
import os, sys, subprocess as sp, concurrent.futures as futures, argparse,shutil
here=Path(__file__).resolve().parent
project=here.parents[1]
sim=project/'Source/Airshift/Sim'
desktop=here.parent/'Desktop'
zlib=desktop/'Vendor/zlib'
triple='x86_64-w64-mingw32-'
def compile_objects(folder,jobs=4):
    folder.mkdir(parents=True,exist_ok=True)
    common=['-O2','-DNOMINMAX','-DUNICODE','-D_UNICODE','-I'+str(sim),'-I'+str(sim.parent),'-I'+str(zlib)]
    def build(source):
        output=folder/(source.name+'.o')
        cpp=source.suffix=='.cpp'
        deps=[source,Path(__file__),*source.parent.glob('*.h'),*source.parent.glob('*.inl')]
        if output.exists() and output.stat().st_mtime>max(p.stat().st_mtime for p in deps):return output
        print(source.name,flush=True)
        sp.run([triple+('clang++' if cpp else 'clang'),'-std=c++20' if cpp else '-std=c11',*common,'-c',source,'-o',output],check=True)
        return output
    with futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        return list(ex.map(build,[*sorted(sim.glob('*.cpp')),*sorted(zlib.glob('*.c'))]))
if __name__=='__main__':
    a=argparse.ArgumentParser()
    a.add_argument('--out',type=Path,default=project/'Saved/Win64')
    a.add_argument('--jobs',type=int,default=4)
    a.add_argument('--objects',action='store_true')
    args=a.parse_args()
    folder=args.out.resolve()
    objects=compile_objects(folder/'obj',args.jobs)
    print(len(objects),'objects compiled')
