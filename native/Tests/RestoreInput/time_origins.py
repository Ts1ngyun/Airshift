"""Replay the same integration plan at distinct browser time origins, including a real native replay each time.
Only the test stimulus is shifted. The original JS and the normal C++ binaries are left unchanged.
"""
import argparse
import json
from datetime import datetime
from pathlib import Path
import subprocess
from compare import P, FLIGHT, SIM, HERE, sources, sha, dump, trajectories, msvc

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--asue',type=Path,default=P.parent/'ASUE')
    ap.add_argument('--project',type=Path,default=P.parent/'runs/airshift-ue-01/base/Project')
    args=ap.parse_args()
    inputs,three=sources(args.asue.resolve(),args.project.resolve())
    now=datetime.now()
    folder=P/'Saved/Restore'/now.strftime('%Y%m%d')/'input'/now.strftime('origins-%H%M%S-%f')
    folder.mkdir(parents=True)
    print(folder,flush=True)
    env=msvc()
    env["TEMP"]=env["TMP"]=str(folder)
    cc=Path(env['VCToolsInstallDir'])/'bin/Hostx64/x64/cl.exe'
    exe=folder/'InputFlight.exe'
    subprocess.run([cc,'/nologo','/std:c++20','/W4','/WX','/O2','/EHsc','/permissive-','/utf-8','/I',SIM,
                    SIM/'Controls.cpp',SIM/'Settings.cpp',SIM/'Jet.cpp',HERE/'InputFlight.cpp','/Fe:'+str(exe)],
                   cwd=folder,env=env,check=True)
    src=(HERE/'InputFlight.mjs').read_text(encoding='utf8')
    anchor='const start=10000+i*1000/30'
    assert src.count(anchor)==1
    summary=[]
    for epoch in (1000,5000,10000,30000,60000,120000,300000,600000):
        path=folder/str(epoch)
        path.mkdir()
        script=path/'stimulus.mjs'
        script.write_text(src.replace(anchor,f'const start={epoch}+i*1000/30'),encoding='utf8',newline='\n')
        for clock in ('fixed','browser'):
            subprocess.run(['node',script,path,args.project.resolve(),clock],cwd=path,check=True)
        assert sha(path/'events-fixed.txt')==sha(path/'events-browser.txt')
        subprocess.run([exe,FLIGHT,path],cwd=path,check=True,stdout=subprocess.PIPE)
        record={'epoch_ms':epoch,'stimulus':sha(script),'events':sha(path/'events-fixed.txt'),
                'native':sha(path/'path-native.txt')}
        for key in ('fixed','browser'):
            value=trajectories(path,key)
            value.pop('results')
            record[key]=value
        print(epoch,record['fixed']['failed'],record['browser']['failed'],record['browser']['js_step_seconds'])
        summary.append(record)
        dump(folder/'report.json',dict(original_sources=inputs,three=three,sha_exe=sha(exe),rows=summary))
    if any(row['fixed']['failed'] for row in summary): raise SystemExit(1)
if __name__=='__main__':
    main()
