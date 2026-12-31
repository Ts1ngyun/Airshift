#!/usr/bin/env python3
"""Build and exercise MapLab separately from the game, in a fresh directory."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

here=Path(__file__).resolve().parent
module=here.parent
project=here.parents[3]
sim=project/"Source"/"Airshift"/"Sim"
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--packs",type=Path,help="Optional directory containing the two verified offline ZIP fixtures")
parser.add_argument("--output",type=Path,help="New folder to retain screenshots and a portable example")
parser.add_argument("--sanitize",action="store_true",help="Enable AddressSanitizer and UndefinedBehaviorSanitizer")
parser.add_argument("--blender",type=Path,default=Path("/Applications/Blender.app/Contents/MacOS/Blender"),
                    help="Blender executable, used only to generate a fresh FBX fixture")
args=parser.parse_args()
if not args.blender.is_file():
    parser.error("The FBX fixture needs Blender. Set --blender to its executable.")
with tempfile.TemporaryDirectory(prefix="airshift-map-check-") as tmp:
    work=Path(tmp)
    review=args.output.resolve() if args.output else work/"review"
    review.mkdir(parents=True,exist_ok=False)
    logs=[]
    def run(cmd,label):
        env=dict(os.environ,PYTHONDONTWRITEBYTECODE="1",UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1",
                 ASAN_OPTIONS="halt_on_error=1")
        print(label,flush=True)
        result=subprocess.run(cmd,cwd=work,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        if result.stdout:
            print(result.stdout,end="")
            logs.append(result.stdout)
        result.check_returncode()
    run([sys.executable,"-B",here/"Fixtures.py",work/"fixtures"],"Prepare OBJ and glTF fixtures")
    run([args.blender.resolve(),"--background","--factory-startup","--disable-autoexec","--python-exit-code","1",
         "--python",here/"CreateFBX.py","--",work/"fixtures"],"Generate static FBX")
    run([sys.executable,"-B",here/"Sample.py",work/"runway"],"Generate an original textured practice range")
    common=["clang++","-O1","-std=c++20","-mmacosx-version-min=14.0","-I"+str(sim),"-I"+str(module)]
    if args.sanitize:
        common+=["-gline-tables-only","-fsanitize=address,undefined","-fno-omit-frame-pointer"]
    objects=[]
    for src in (sim/"Terrain.cpp",sim/"MapLayout.cpp",module/"ModelFormats.cpp"):
        target=work/(src.stem+".o")
        run([*common,"-c",src,"-o",target],"Compile "+src.name)
        objects.append(target)
    frameworks=[]
    for fw in "AppKit Foundation ImageIO SceneKit UniformTypeIdentifiers QuartzCore".split():
        frameworks+=["-framework",fw]
    run([*common,"-Wall","-Wextra","-Werror","-Wno-unused-parameter","-Wno-deprecated-declarations","-fobjc-arc",
         here/"Inspect.mm",*objects,*frameworks,"-lz","-o",work/"inspect"],"Link the independent test harness")
    packs=args.packs.resolve() if args.packs else work/"packs"
    if not args.packs:
        run([sys.executable,"-B",project/"Tools/Desktop/map_packs.py","--check","--out",packs],"Prepare both map ZIPs")
    group=[next(packs.glob("Airshift-地图-"+title+"-*.zip")) for title in ("攀升","航天基地")]
    run([work/"inspect",work/"fixtures",work/"runway"/"霁岚机场.obj",work/"test-home",review,
         project/"Content"/"Flight",*group],"Validate import, runtime and native editor")
    (review/"check.txt").write_text(logs[-1],encoding="utf-8")
    if args.output:
        print("Saved verification artifacts in",review)
