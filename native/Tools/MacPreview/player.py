"""Build the Apple Silicon play-test application. No UE tools or network required.
Requires Tools/Workshop/requirements.txt and a private build directory. See Tools/Workshop/README.md.
"""
from pathlib import Path
import sys,os,shutil,subprocess as sp,plistlib,time,argparse
import preview as v
import tempfile
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--build-dir',type=Path,default=v.project/'Saved/Portable')
    parser.add_argument('--out',type=Path,default=v.project/'Saved/Player')
    parser.add_argument('--test',action='store_true')
    parser.add_argument('--private-dir',type=Path,required=True,help='Local release keys outside the repository')
    parser.add_argument('--packs',type=Path,help='Directory containing the two release map ZIPs for --test')
    args=parser.parse_args()
    folder=args.out.resolve();folder.mkdir(parents=True,exist_ok=True)
    build=args.build_dir.resolve();objects=sorted((build/'obj').glob('*.o'))
    if not objects:sys.exit("Run Tools/core_check.py first")
    v.generate(folder);v.interface(folder)
    app=folder/'Airshift.app';contents=app/'Contents';resources=contents/'Resources'
    exe=contents/'MacOS/Airshift';exe.parent.mkdir(parents=True,exist_ok=True)
    resources.mkdir(exist_ok=True)
    workshop=v.here.parent/'Workshop'
    def seal(mode,path):
        sp.run([sys.executable,'-B',workshop/'release.py',mode,'--private-dir',args.private_dir,'--output',path],check=True)
    cmd=['clang++' ,'-O2','-mmacosx-version-min=14.0','-std=c++20','-fobjc-arc','-Wall','-Wextra','-Wno-unused-parameter',
         '-Wno-deprecated-declarations','-I'+str(v.sim),'-I'+str(v.src),'-I'+str(v.here),'-I'+str(folder),
         v.here/'Player.mm',v.here/'MapLab/MapLab.mm',v.here/'MapLab/ModelFormats.cpp',workshop/'Transport.mm',workshop/'Paint.mm',workshop/'Apple.mm',*objects]
    if os.environ.get("AIRSHIFT_DECK_QA")=="1":
        cmd+=['-DAIRSHIFT_DECK_QA=1']
    for fw in 'Foundation AppKit WebKit CryptoKit CoreGraphics Metal MetalKit CoreText QuartzCore AudioToolbox GameController AVFoundation CoreMedia CoreVideo ImageIO UniformTypeIdentifiers SceneKit'.split():
        cmd+=['-framework',fw]
    sdk=Path(sp.check_output(['xcrun','--show-sdk-path'],text=True).strip())
    swiftc=Path(sp.check_output(['xcrun','--find','swiftc'],text=True).strip())
    with tempfile.TemporaryDirectory(prefix='Airshift-build-') as t:
        temp=Path(t)
        seal('header',temp/'AirshiftKeys.h')
        sp.run([swiftc,'-sdk',sdk,'-O','-target','arm64-apple-macosx14.0','-parse-as-library','-emit-object',
                workshop/'Seal.swift','-o',temp/'Seal.o'],check=True)
        sp.run([*cmd,'-I'+str(temp),temp/'Seal.o','-L'+str(sdk/'usr/lib/swift'),
                '-L'+str(swiftc.parent.parent/'lib/swift/macosx'),'-lz','-o',exe],check=True)
    info={'CFBundleExecutable':'Airshift','CFBundleIdentifier':'io.ts1ngyun.airshift.metal.v0216',
        'CFBundleName':'Airshift','CFBundleDisplayName':'Airshift','CFBundlePackageType':'APPL',
        'CFBundleShortVersionString':'0.2.16','CFBundleVersion':'21601','NSHighResolutionCapable':True,
        'NSPrincipalClass':'NSApplication','LSMinimumSystemVersion':'14.0','CFBundleDevelopmentRegion':'zh_CN',
        'NSHumanReadableCopyright':'Airshift original code © Ts1ngyun and contributors. Data subject to separate notices.'}
    if (v.project/'Build/Mac/Resources/Airshift.icns').exists():
        shutil.copy2(v.project/'Build/Mac/Resources/Airshift.icns',resources/'Airshift.icns');info['CFBundleIconFile']='Airshift.icns'
    (contents/'Info.plist').write_bytes(plistlib.dumps(info))
    shutil.copyfile(folder/'Flight.metal',resources/'Flight.metal')
    def copy(src,target):
        if target.exists() and src.stat().st_mtime_ns==target.stat().st_mtime_ns and target.stat().st_size==src.stat().st_size:return
        target.parent.mkdir(exist_ok=True,parents=True);shutil.copy2(src,target)
    # The old cockpit reference files are preserved in the source archive only.
    legacy={v.project/'Content/Flight/panel.dat',*(v.project/'Content/Flight/Textures').glob('Panel_*.png')}
    legacy.update(v.project/'Content/Flight'/n for n in ('curves.dat','ordnance.dat','keys.dat','profile.dat'))
    for source in legacy:
        stale=resources/source.relative_to(v.project)
        if not stale.exists() and not stale.is_symlink():continue
        if stale.is_file() and not stale.is_symlink() and stale.resolve().is_relative_to(app.resolve()) and stale.read_bytes()==source.read_bytes():
            stale.unlink()
        else:sys.exit('Unknown file in existing build. Use an empty output directory.')
    if (resources/'Content/Flight/Maps').exists():sys.exit("Use an empty build directory. Maps are separate downloads.")
    for category in ['Content/Flight','Content/HDInputs','LICENSES','LICENSE','Play-0216.txt','DISCLAIMER.md','NOTICE.md','assets/THREE-LICENSE.txt']:
        src=v.project/category
        if not src.exists():sys.exit('Missing required distribution file '+str(src))
        if src.is_file():copy(src,resources/category);continue
        for path in src.rglob('*'):
            if not path.is_file() or path.name.startswith('.'):continue
            if path in legacy or path.is_relative_to(v.project/'Content/Flight/Maps'):continue
            if path.name=='LLVM-minGW-LICENSE.txt':continue
            if category=='Content/HDInputs' and path.name not in {k+'.tga' for k in v.fields[:8]}:continue
            copy(path,resources/path.relative_to(v.project))
    # Only static local resources. Never ship the standalone prototype or test fixtures.
    deck=v.here/'Deck'
    for name in ['index.html','zh-cat.json','assets/wordmark.svg',
                 'src/app.js','src/controls.js','src/dom.js','src/hangar.js','src/store.js',
                 'src/workshop.js','src/deck.css','src/styles.css','src/tokens.css']:
        copy(deck/name,resources/'Deck'/name)
    # Existing licensed thumbnails are a build input, never a second set of
    # artwork in the source distribution.
    for i in range(21):
        thumb='Deck%02d.png'%i
        copy(v.project/'Content/Flight/Textures'/thumb,resources/'Deck/assets/project'/thumb)
    # These two in-game renders are thumbnails, not maps or installable presets.
    for thumb in ('Iceland.png', 'SpaceCenter.png'):
        copy(v.project/'Build/Mac/Resources/DeckViews'/thumb,resources/'Deck/assets'/thumb)
    if (resources/'Deck/verify.js').exists() and os.environ.get("AIRSHIFT_DECK_QA")!="1":
        sys.exit("Test scripts in this bundle. Use a fresh output directory.")
    copy(v.project/'Workshop/catalog.json',resources/'WorkshopCatalog.json')
    seal('tables',resources/'Content/Flight/Flight.asdata')
    copy(workshop/'README.md',resources/'Workshop.md')
    copy(v.here/'MapLab/Vendor/ufbx-LICENSE.txt' ,resources/'LICENSES/ufbx-LICENSE.txt')
    sp.run(['xattr','-cr',app],check=True)
    sp.run(['codesign','--force','--sign','-','--timestamp=none',app],check=True)
    sp.run(['codesign','--verify','--deep','--strict',app],check=True)
    print(app,flush=True)
    if args.test:
        report=folder/('Exercise-'+str(time.time_ns()))
        if not args.packs:sys.exit('Provide --packs pointing at the two release ZIPs to test map import.')
        sp.run([exe,'--exercise',report,v.project/'Examples/地图/霁岚机场.airmap',args.packs.resolve()],timeout=300,check=True)
        if not (report/'MacPlay.txt').is_file():sys.exit('Mac play test stopped before the last interactive frame')
        print((report/'MacPlay.txt').read_text(),flush=True)
if __name__=='__main__':main()
