"""Probe camera dependencies in isolated in-memory tables, never in project files."""
import argparse
import collections
import csv
import datetime
import json
from pathlib import Path
import subprocess
import sys

from run import p, root, here, src, data, msvc, sha


def camera_fields(original):
    def asset(name):
        return json.loads((original/'assets/motion'/(name+'.json')).read_text(encoding='utf-8-sig'))
    jet=asset('jet-cruise16')
    optics=asset('client212')['optics']
    for i,name in enumerate(('jet','scout','heavy','transport')):
        yield i,'follow'
        if i in (0,3):
            curves=jet['camera'] if not i else optics[name]['curves']
            for key in curves:
                yield i,key
            for key in jet['speeds']:
                yield i,'speed_'+key
            if i==0:
                for key in ('SpeedUpCameraShakeInterpSpeed','SpeedUpExtraFOV','SpeedUpExtraFOVChangeCurve',
                            'SpeedUpCameraShakeXOffsetCurve','SpeedUpCameraShakeYOffsetCurve','SpeedUpCameraShakeZOffsetCurve',
                            'FollowJetLerpSpeedRoll_TPP','OverShoulderCamFOVLerpSpeed'):
                    yield i,key
        else:
            for key in ('SpringTargetOffsetXCurve_M1','SpringLengthCurve_M1'):
                yield i,key
            for key in optics[name]['curves']:
                if key=='HelicopterRollPitchCurve':continue
                yield i,key
                if key in optics[name]['speeds']:yield i,'speed_'+key


def main():
    jobs=p/'Saved/Restore/20261227/camera'
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--verify',type=Path,help='successful run.py output, defaults to most recent successful verification')
    cli.add_argument('--source',type=Path,default=root/'ASUE/Project')
    cli.add_argument('--curves',type=Path,default=data/'curves.dat')
    args=cli.parse_args()
    if args.verify:
        prior=args.verify.resolve()
    else:
        prior=next((f for f in sorted(jobs.glob('verify-*'),reverse=True)
                    if (f/'manifest.json').exists() and json.loads((f/'manifest.json').read_text('utf8')).get('passed')),None)
    if not prior:raise RuntimeError('Run RestoreCamera/run.py first')
    source=args.source.resolve()
    curves=args.curves.resolve()
    manifest=json.loads((prior/'manifest.json').read_text(encoding='utf8'))
    inputs=prior/'inputs.csv'
    if not manifest.get('passed') or sha(inputs)!=manifest['fixtures']['inputs.csv']:
        raise ValueError('Unverified control input')
    dependencies=[curves,src/'AirMath.h',src/'Jet.cpp',src/'Jet.h',src/'JetCamera.inl',src/'JetCameraState.h',
                  source/'assets/motion/jet-cruise16.json',source/'assets/motion/client212.json']
    for f in dependencies:
        if sha(f) not in manifest['files'].values():
            raise ValueError(f'Verification used different source files, rerun first: {f}')
    destination=jobs/('influence-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f'))
    destination.mkdir(parents=True)
    print(destination,flush=True)
    keys=list(camera_fields(source))
    if len(set(keys))!=len(keys):raise ValueError('Duplicate fields')
    (destination/'fields.txt').write_text(''.join(f'{kind} {key}\n'for kind,key in keys),encoding='ascii')
    # Insert one test-only callback in a separate compile unit. The original
    # loader still checks and decodes the exact verified file before this call.
    text=(src/'Jet.cpp').read_text(encoding='utf-8-sig')
    anchor='    data=std::move(next);'
    if text.count(anchor)!=1:raise ValueError('Review the loader instrument point')
    declaration='#include <string_view>\nnamespace air { void cameraSensitivity(int,std::string_view,double&); }\n'
    insertion="""    for(int probe=0;probe<4;++probe)
        for(auto& [key,curve]:next->frames[probe].values)
            for(auto& knot:curve.points)cameraSensitivity(probe,key,knot.y);
"""
    unit=destination/'InstrumentedJet.cpp'
    unit.write_text(declaration+text.replace(anchor,insertion+anchor),encoding='utf8')
    env=msvc()
    cl=Path(env['VCToolsInstallDir'])/'bin/Hostx64/x64/cl.exe'
    result=destination/'influence.csv'
    commands=[[cl,'/nologo','/std:c++20','/permissive-','/utf-8','/O2','/W4','/WX','/EHsc','/I',src,
               here/'influence.cpp',unit,'/Fe:influence.exe'],
              [destination/'influence.exe',curves,inputs,destination/'fields.txt',result]]
    for command in commands:
        subprocess.run(command,env=env,cwd=destination,check=True)
    with result.open() as f:
        results=list(csv.DictReader(f))
    last={(int(r['model']),r['key']):r for r in results}
    if sorted(last)!=sorted(keys):raise ValueError('Missing sensitivity results')
    report={'verified':str(prior),'sha256':{str(f):sha(f)for f in [*dependencies,here/'influence.cpp',
            here/'influence.py',inputs,unit,result]},'fields':len(keys),'tests':len(results),
            'model_order':['jet','scout','heavy','transport'],'groups':{}}
    for kind in range(4):
        table={key:r for (frame,key),r in last.items() if frame==kind}
        stat=collections.Counter(r['method'] if int(r['tick']) else 'no_response' for r in table.values())
        groups={'total':len(table),**stat,'ramp_only':[k for k,r in table.items() if r['method']=='ramp' and int(r['tick'])],
                'no_response_keys':[k for k,r in table.items() if not int(r['tick'])]}
        report['groups'][report['model_order'][kind]]=groups
        print(report['model_order'][kind],groups)
    (destination/'summary.json').write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
    if sha(curves)!=report['sha256'][str(curves)]:raise ValueError('runtime table changed during probe')


if __name__=='__main__':
    main()
