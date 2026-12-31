"""Mac · check the native workshop editor or deployment in a new isolated test directory only."""
from pathlib import Path
import argparse, os, subprocess as sp, sys
import preview as v

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--build-dir',type=Path,default=v.project/'Saved/Portable')
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--san',action='store_true')
    parser.add_argument('--map',action='store_true',help='Run the textured field, movement and replay test')
    parser.add_argument('--presets',action='store_true',help='Check the two embedded maps and deployment in Metal')
    parser.add_argument('--optics',action='store_true',help='Check AA exercise on isolated Metal frames')
    parser.add_argument('--coach',action='store_true',help='Measure demo and mixed duel in the native player')
    args=parser.parse_args()
    if args.presets or args.optics or args.coach:args.map=True
    test='VerifyMapFlight' if args.map else 'VerifyLivery'
    base=args.out.resolve()
    objects=sorted((args.build_dir.resolve()/'obj').glob('*.o'))
    if not objects:sys.exit('Run Tools/core_check.py first.')
    if base.exists():sys.exit('Choose a fresh --out directory. Existing results are never replaced.')
    base.mkdir(parents=True)
    (base/'profile').mkdir()
    v.generate(base)
    v.interface(base)
    cmd=['clang++','-std=c++20','-mmacosx-version-min=14.0','-fobjc-arc','-Wall','-Wextra',
         '-Wno-unused-parameter','-Wno-deprecated-declarations','-I'+str(v.sim),'-I'+str(v.src),
         '-I'+str(v.here),'-I'+str(base),'-O1',str(v.here/(test+'.mm')),v.here/'MapLab/MapLab.mm',v.here/'MapLab/ModelFormats.cpp',*objects]
    if args.san:cmd.extend(['-fno-omit-frame-pointer','-fsanitize=address,undefined'])
    for fw in 'Foundation AppKit Metal MetalKit CoreText QuartzCore AudioToolbox GameController AVFoundation CoreMedia CoreVideo ImageIO UniformTypeIdentifiers SceneKit'.split():
        cmd.extend(['-framework',fw])
    exe=base/test
    sp.run([*cmd,'-lz','-o',exe],check=True)
    env=os.environ.copy()
    if args.san:env.update(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1')
    env['MTL_DEBUG_LAYER']='1'
    extra=[v.project/'Examples/地图/霁岚机场.airmap'] if args.map else []
    if args.presets:extra=['--presets']
    if args.optics:extra=['--optics']
    if args.coach:extra=['--coach']
    sp.run([exe,v.project/'Content',base,*extra],check=True,env=env,timeout=300 if args.presets else 150)

if __name__=='__main__':main()
