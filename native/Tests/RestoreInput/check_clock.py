"""Clock-isolation experiment. Only the dt literal changes in a scratch copy.

Run compare.py first. Its fixed-step result is the release result. This test
determines whether feeding the original web clock to an otherwise identical
native translation accounts for the observed difference. No edits to Source.
"""
import argparse
import json
from datetime import datetime
from pathlib import Path
import shutil
from compare import P, HERE, SIM, FLIGHT, msvc, sha, dump, trajectories, run_command

def read(f):
    return json.loads(f.read_text(encoding='utf8'))

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('comparison',type=Path)
    d=ap.parse_args().comparison.resolve()
    records=read(d/'report.json')
    sources=read(d/'inputs.json')['sources']
    for name,expected in sources.items():
        path=P.parent/name if name.startswith('ASUE/') else P/name
        if sha(path)!=expected:
            raise ValueError('Inputs changed since comparison: '+name)
    [h]=read(d/'dt-browser.json')
    if records['trajectories']['browser']['js_step_seconds']!=[h] or not 0<h<1:
        raise ValueError('Unverified or varying browser clock. This experiment requires a constant h.')
    out=d.parent/datetime.now().strftime('clock-%H%M%S-%f')
    out.mkdir()
    print(out,flush=True)
    native=out/'Sim'
    native.mkdir()
    for f in SIM.iterdir():
        if f.suffix in ('.h','.inl') or f.name in ('Controls.cpp','Settings.cpp','Jet.cpp'):
            shutil.copyfile(f,native/f.name)
    clock=native/'AirMath.h'
    original=b'inline constexpr double dt = 1.0 / 120.0;'
    data=clock.read_bytes()
    if data.count(original)!=1:
        raise ValueError('Unexpected production clock definition')
    clock.write_bytes(data.replace(original,f'inline constexpr double dt = {h!r};'.encode('ascii')))
    files=('path-browser.txt','events-fixed.txt','events-browser.txt','dt-browser.json','labels-browser.json')
    for key in files:
        shutil.copyfile(d/key,out/key)
        if key in records['sha256'] and sha(out/key)!=records['sha256'][key]:
            raise ValueError('Input mismatch: '+key)
    if sha(out/'events-fixed.txt')!=sha(out/'events-browser.txt'):
        raise ValueError('Physical input mismatch')
    env=msvc()
    env['TEMP']=env['TMP']=str(out)
    compiler=Path(env['VCToolsInstallDir'])/'bin/Hostx64/x64/cl.exe'
    exe=out/'clock.exe'
    run_command([compiler,'/nologo','/std:c++20','/W4','/WX','/O2','/EHsc','/permissive-','/utf-8',
                 '/I',native,native/'Controls.cpp',native/'Settings.cpp',native/'Jet.cpp',
                 HERE/'InputFlight.cpp','/Fe:'+str(exe)],out,'build.log',env)
    run_command([exe,FLIGHT,out],out,'replay.log',env)
    stats=trajectories(out,'browser')
    history={k:records['trajectories'][k]['mismatches'] for k in ('fixed','browser')}
    stats.update(production_mismatches=history,production_dt=1/120,experiment_only=True,comparison=d.name,
                 production_header=sha(SIM/'AirMath.h'),experiment_header=sha(clock),msvc=env['VCToolsVersion'],
                 files={k:sha(out/k) for k in (*files,'path-native.txt','replay.log','path-browser-delta.csv')})
    dump(out/'report.json',stats)
    print('Web h:',h,'Failures:',stats['failed'],'Max error:',stats['max_absolute_error'])
    if stats['failed'] or sha(SIM/'AirMath.h')!=sources['Source/Airshift/Sim/AirMath.h']:
        raise SystemExit(1)

if __name__=='__main__':
    main()
