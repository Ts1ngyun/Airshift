"""Build each flight regression against a single set of fresh MSVC objects."""
import argparse
from datetime import datetime
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

P = Path(__file__).resolve().parents[1]
SRC, TEST = P/"Source/Airshift/Sim", P/"Tests"
DATA = P/"Content/Flight"

def msvc():
    locate = Path(os.environ['ProgramFiles(x86)'])/"Microsoft Visual Studio/Installer/vswhere.exe"
    out = subprocess.check_output([locate, "-latest", "-products", "*", "-property", "installationPath", "-utf8"])
    tool = Path(out.decode("utf-8-sig").strip())/"VC/Auxiliary/Build/vcvars64.bat"
    if not tool.exists():
        raise RuntimeError("Install Visual Studio with MSVC x64 14.50")
    result = subprocess.run(f'cmd.exe /d /u /c "call "{tool}" -vcvars_ver=14.50 >nul && set"', check=True,
                            capture_output=True, encoding='utf-16-le')
    return dict(pair.split("=",1) for pair in result.stdout.splitlines() if "=" in pair and not pair.startswith("="))

def sha(p):
    with p.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--run", default=datetime.now().strftime("%Y%m%d-%H%M%S-%f"))
    cli.add_argument("--only", nargs="+", default=[], help="e.g. Jet Session Audio")
    opts=cli.parse_args()
    if not opts.run.replace("-","").replace("_","").isalnum():
        cli.error("Choose a new simple run name")
    jobs=P/"Saved/Core"/opts.run
    jobs.mkdir(parents=True)
    env=msvc()
    build=jobs/"Build"
    build.mkdir()
    visual=next(x for x in (Path(env["VCToolsInstallDir"])/"bin/Hostx64/x64").glob("cl.exe"))
    inputs=[P/"Tools/MacPreview/ProfileImport.h",*SRC.glob("*.cpp"),*SRC.glob("*.h"),*SRC.glob("*.inl"),*TEST.glob("*.cpp"),*TEST.glob("*.h"),*DATA.rglob("*"),P/"Reports/jet/replay.tsv"]
    report={"compiler":str(visual), "msvc":env["VCToolsVersion"],
            "inputs":{x.relative_to(P).as_posix():sha(x) for x in sorted(inputs) if x.is_file()},"tests":{}}
    def check_snapshot():
        # A header changed between compiling the static objects and their
        # callers can change the ABI. Refuse to run or certify a mixed build.
        for path,expected in report["inputs"].items():
            if sha(P/path)!=expected:
                raise RuntimeError(f"Input changed during the test build: {path}. Use a fresh run.")
    def run(args,log):
        start=time.monotonic()
        with log.open("ab") as f:
            result=subprocess.run(list(map(str,args)),env=env,cwd=build,stdout=f,stderr=subprocess.STDOUT)
        if result.returncode!=0:
            print(log.read_text(encoding="utf-8",errors="replace")[-3600:])
            raise RuntimeError(f"{log.name}, child returned {result.returncode}")
        return time.monotonic()-start
    flags=[visual,"/nologo","/std:c++20","/W4","/WX","/O2","/EHsc","/permissive-","/utf-8","/I",SRC]
    print(f"Compiler {visual}\nOutput {jobs}",flush=True)
    if not opts.only or any(k in opts.only for k in ('Presentation','Chase','Jet')):
        run([sys.executable,"-B",P/"Tools/Calibration/scout_seat.py"],jobs/"ScoutSeat.log")
    if not opts.only or 'Ranges' in opts.only:
        run([sys.executable,"-B",P/"Tools/Calibration/range_fields.py"],jobs/"RangeFields.log")
    if not opts.only or 'Launch' in opts.only:
        run([sys.executable,"-B",P/"Tools/Calibration/launch_fields.py"],jobs/"LaunchFields.log")
    if not opts.only or any(k in opts.only for k in ("Launch","Effects")):
        run([sys.executable,"-B",P/"Tools/Calibration/round_meshes.py"],jobs/"RoundMeshes.log")
    sources=sorted(SRC.glob("*.cpp"))
    run([*flags,"/c",*sources],jobs/"build.log")
    objects=[build/s.with_suffix(".obj").name for s in sources]
    names={x.stem[4:] for x in TEST.glob("Test*.cpp")}
    if set(opts.only)-names:
        cli.error("Unknown case")
    for name in sorted(opts.only or names):
        print("Check",name,flush=True)
        binary=build/("Test"+name+".exe")
        if name=="CurveUse":
            # Never link the instrumented Jet with the normal test binaries.
            traced=build/"CurveUse"
            traced.mkdir()
            run([*flags,"/DAIRSHIFT_LOOKUP_TEST=1",TEST/"TestCurveUse.cpp",SRC/"Jet.cpp",
                 "/Fo:"+str(traced)+"\\","/Fe:"+str(binary)],jobs/"build.log")
        else:
            run([*flags,TEST/("Test"+name+".cpp"),*objects,"/Fe:"+str(binary)],jobs/"build.log")
        results=jobs/name
        if name=="RotorReplay":
            run([sys.executable,"-X","utf8",P/"Tools/rotor_observations.py","--output",jobs/"rotor.tsv"],jobs/"build.log")
        params={"Jet":[DATA/"curves.dat",P/"Reports/jet/replay.tsv",results],
                "RotorReplay":[DATA/"curves.dat",jobs/"rotor.tsv",results],
                "Settings":[DATA,jobs/"temp.cfg"],"Ordnance":[DATA/"ordnance.dat",results]}.get(name,[DATA,results])
        log=jobs/(name+".log")
        check_snapshot()
        duration=run([binary,*params],log)
        check_snapshot()
        if name=="Ranges":
            run([sys.executable,"-B",P/"Tools/Calibration/range_fields.py","--flights",results/"actual-paths.csv"],jobs/"RangeFields-Flight.log")
        if name=="Audio":
            run([sys.executable,"-X","utf8",P/"Tools/audio.py","--measure",results],log)
        summary=log.read_text(encoding="utf8",errors="replace").strip().splitlines()
        print("\n".join(summary[-2:]),flush=True)
        report["tests"][name]={"exe_sha256":sha(binary),"log_sha256":sha(log),"seconds":duration,"exit":0,
                                "summary":summary[-1:]}
        (jobs/"checks.json").write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding="utf8")
    print("PASS",len(report["tests"]),"complete programs.",jobs/"checks.json")

if __name__=="__main__":
    main()
