"""Replay every ASUE flight206 observation against the unmodified JS comparison tool.

The observations are an oracle for the measurement gap, never input for tuning a
live control axis. The separate JS-vs-C++ check covers both outputs and time.
"""
import argparse
import csv
import hashlib
import json
import math
import shutil
import statistics
import subprocess
from collections import defaultdict
from datetime import datetime
from pathlib import Path

GAME = Path(__file__).resolve().parents[1]
ROOT = GAME.parent
JS = """
import {tracks,rollTrace,replayKeys,heavyRollTrace,driftTrace,jetTurn} from './src/flight-comparison.js';
const p=__PROFILE__;
const all={roll:rollTrace(p),jet:jetTurn(p)};
for (const name of ['seat','heavyTaps','check']) all[name]=replayKeys(tracks[name],p);
tracks.heavyRoll.forEach((track,i)=>all['heavyRoll'+i]=heavyRollTrace(track,p));
tracks.drift.forEach((track,i)=>all['drift'+i]=driftTrace(track,p));
console.log(JSON.stringify(all));
"""
LIMIT = 1.e-7

def digest(f):
    with f.open('rb') as handle:
        return hashlib.file_digest(handle, 'sha256').hexdigest()

def read(f):
    with f.open('r', encoding='utf-8-sig', newline='') as handle:
        return list(csv.DictReader(handle))

def save(f, rows):
    with f.open('x', encoding='utf-8-sig', newline='') as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('core', type=Path, help='output folder of check_core.py --only RotorReplay Jet')
    parser.add_argument('--source', type=Path, default=ROOT/'ASUE')
    parser.add_argument('--project', type=Path, default=ROOT/'runs/airshift-ue-01/base/Project')
    parser.add_argument('--output', type=Path)
    opt = parser.parse_args()
    now = datetime.now()
    folder = opt.output or GAME/'Saved/Restore'/now.strftime('%Y%m%d')/'observations'/now.strftime('%H%M%S-%f')
    folder.mkdir(parents=True, exist_ok=False)
    print(folder,flush=True)
    base = opt.source/'Project'
    profile = opt.source/'Ready/Flight/Practice.json'
    spec = json.loads(profile.read_text('utf-8-sig'))['profile']
    files = {}
    for sub, pattern in [('src','*.js'),('assets/motion','*.json')]:
        found = sorted((base/sub).rglob(pattern))
        if not found:
            raise FileNotFoundError(base/sub)
        for file in found:
            rel = file.relative_to(base)
            sha = digest(file)
            if sha != digest(opt.project/rel):
                raise ValueError(f'cannot compare against changed reference {rel}')
            files['Project/'+rel.as_posix()] = sha
    for name in ['package.json','build/three.core.js','build/three.module.js']:
        files['three/'+name] = digest(opt.project/'node_modules/three'/name)
    files['Ready/Flight/Practice.json'] = digest(profile)
    node = shutil.which('node')
    if not node:
        raise RuntimeError('Node.js with JSON module support required')
    result = subprocess.run([node,'--input-type=module','-'],cwd=opt.project,input=JS.replace('__PROFILE__',json.dumps(spec)),
                            capture_output=True,text=True,encoding='utf-8',check=True)
    (folder/'original.json').write_text(result.stdout,encoding='utf-8')
    reference = json.loads(result.stdout)
    native = defaultdict(list)
    for row in read(opt.core/'RotorReplay/samples.csv'):
        native[row['track'],row['variant'],row['channel']].append(
            tuple(float(row[k]) for k in ('local_s','observed','simulated')))
    for row in read(opt.core/'Jet/turn-roll.csv'):
        if row['key']=='D':
            native['jet','D','heading'].append(tuple(float(row[k]) for k in ('elapsed_seconds','observation_deg','simulated_deg')))
    for row in read(opt.core/'RotorReplay/roll_crossings.csv'):
        if row['reached']!='1':
            raise ValueError('unreached roll crossing')
        native['roll','hold','crossing'].append((float(row['roll_deg']),0.,float(row['simulated_s'])))
    for rel in ('RotorReplay/samples.csv','RotorReplay/roll_crossings.csv','Jet/turn-roll.csv'):
        files['native/'+rel]=digest(opt.core/rel)
    for rel in ['Source/Airshift/Sim/Jet.cpp','Source/Airshift/Sim/Jet.h','Source/Airshift/Sim/JetCamera.inl',
                'Tests/TestRotorReplay.cpp','Tests/TestJet.cpp','Content/Flight/curves.dat','Reports/jet/replay.tsv',
                'Tools/rotor_observations.py','Tools/compare_observations.py']:
        files['AirshiftUE/'+rel]=digest(GAME/rel)
    output, summary = [], []
    def compare(name,variant,channel,expected,unit='deg'):
        actual = native[name,variant,channel]
        if not actual or len(actual)!=len(expected):
            raise ValueError((name,variant,channel,len(actual),len(expected)))
        gap, fit, wrong = [], [], 0
        for i,((time,obs,js),(clock,measured,cpp)) in enumerate(zip(expected,actual,strict=True)):
            if not all(map(math.isfinite,(time,obs,js,clock,measured,cpp))):
                raise ValueError('nonfinite result')
            diff = abs(js-cpp)
            error = abs(math.remainder(js-obs,360.)) if unit=='deg' and name!='roll' else abs(js-obs)
            ok = max(abs(time-clock),abs(obs-measured),diff)<=LIMIT
            gap.append(diff)
            fit.append(error)
            wrong += int(not ok)
            output.append(dict(track=name,variant=variant,channel=channel,unit=unit,index=i,
                               local_s_or_crossing_deg=time,observed=obs if channel!='crossing' else '',
                               js=js,native=cpp,abs_js_native=diff,abs_js_observation=error if channel!='crossing' else '',
                               passed=int(ok)))
        summary.append(dict(track=name,variant=variant,channel=channel,unit=unit,n=len(actual),failed=wrong,
                            js_native_max=max(gap),js_recording_mae=statistics.fmean(fit) if channel!='crossing' else ''))
    total = 0
    for name, ref in reference.items():
        points=ref['trajectory']
        total+=len(points)
        if name=='jet':
            compare(name,'D','heading',points)
        elif name=='roll':
            compare(name,'hold','integrated_roll',points)
            compare(name,'hold','crossing',[(90*(i+1),0,t) for i,t in enumerate(ref['crossings'])],'s')
        elif name.startswith('heavyRoll'):
            cockpit=name=='heavyRoll0'
            compare(name,'cockpit' if cockpit else 'source_chase','bank' if cockpit else 'relative_bank',points)
        elif name.startswith('drift'):
            compare(name,'attitude_held','sim_x',[(r[0],-r[4],-r[6]) for r in points],'m/s')
            compare(name,'attitude_held','sim_y',[(r[0],r[3],r[5]) for r in points],'m/s')
            compare(name,'attitude_held','velocity_error_norm',
                    [(r[0],0.,math.hypot(r[3]-r[5],r[4]-r[6])) for r in points],'m/s')
        else:
            cockpit=points[0][3] is not None
            compare(name,'pitch_proxy' if cockpit else 'keys_only','heading',[r[:3] for r in points])
            if cockpit:
                compare(name,'pitch_proxy','bank',[(r[0],r[3],r[4]) for r in points])
    save(folder/'details.csv',output)
    save(folder/'tracks.csv',summary)
    report=dict(reference='ASUE 2.1.3 / Project/src/flight-comparison.js',track_count=len(reference),
                observations=total,comparisons=len(output),epsilon=LIMIT,failed=sum(i['failed'] for i in summary),
                max_error={u:max(r['js_native_max'] for r in summary if r['unit']==u) for u in ['deg','m/s','s']})
    print(json.dumps(report,ensure_ascii=False))
    (folder/'report.json').write_text(json.dumps(dict(**report,inputs=files),indent=2),encoding='utf-8')
    if report['failed'] or total!=921 or len(reference)!=12:
        raise SystemExit(1)

if __name__=='__main__':
    main()
