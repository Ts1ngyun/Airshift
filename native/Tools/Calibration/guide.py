"""Build Airshift's offline practice handbook using local completed test batches.

Run inside AirshiftUE with Python 3.10+ and a C++20 compiler:
    python3 -B Tools/Calibration/guide.py Saved/Portable 专项训练手册.html
Use --project for an out-of-tree build. No game, network, editor or Python
packages are needed. C++ samples the game's own terrain, including the margins.
"""
import argparse
import base64
import csv
import json
import math
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = Path(__file__).resolve().parent
CRAFT = ('F-45A', 'MH-33D', 'AH-1035D', 'CSV-35')
UNITS = ('LAV-AA 防空车', 'M1A4 主战坦克', 'LAV-G1 步战车', 'GTQ-35 轻型坦克', '突击车', '轻型战术车')
SITES = ('火山洞口', '机场平地', '临海悬崖')


def require(ok, message):
    if not ok:
        raise ValueError(message)


def near(a, b, tol=0.0001):
    return abs(float(a)-float(b)) < tol


def atom(x):
    if not x:
        return ''
    try:
        n = float(x)
    except ValueError:
        return x
    require(math.isfinite(n), 'non-finite number')
    return int(n) if n.is_integer() else round(n, 6)


def read_csv(folder, filename):
    f = folder / (filename+'.csv')
    with f.open(encoding='utf-8-sig', newline='') as stream:
        rows = list(csv.DictReader(stream, strict=True))
    require(rows and all(None not in r and None not in r.values() for r in rows),
            'empty or incomplete '+filename)
    return [{k: atom(v) for k, v in r.items()} for r in rows]


def latest(core, group, files, parse):
    """Prefer complete, internally consistent batches over a partial recent run.
    core_check.py reuses group.log/status.json for later invocations. Sorted
    per-batch CSV sets and per-run logs are the persistent source of truth.
    """
    candidates = []
    attempts = []
    for f in core.iterdir():
        if not f.is_dir() or not re.fullmatch(group+r'(?:-\d+)?', f.name):
            continue
        paths = [f/(n+'.csv') for n in files]
        attempts.append((max([f.stat().st_mtime_ns]+[p.stat().st_mtime_ns for p in paths if p.is_file()]), f))
        if not all(p.is_file() and p.stat().st_size for p in paths):
            continue
        candidates.append((max(p.stat().st_mtime_ns for p in paths), f))
    errors = []
    for stamp,folder in sorted(candidates, reverse=True):
        try:
            rootlog = core/(group+'.log')
            # The portable runner rotates directories but reuses one log for
            # the latest run. Only consult it for its own, newest candidate.
            if folder==max(attempts)[1] and rootlog.is_file() and rootlog.stat().st_mtime_ns>=stamp:
                txt = rootlog.read_text(encoding='utf8')
                require('PASS ' in txt and 'FAIL ' not in txt, 'unfinished '+rootlog.name)
            log = folder/'checks.log'
            if log.is_file():
                txt = log.read_text(encoding='utf8')
                require('PASS ' in txt and 'FAIL ' not in txt, 'per-run checks.log')
                if group == 'Gunner':
                    require(re.search(r'\d+ checks, 0 failures\s*$', txt), 'unfinished gunner checks')
                if group == 'AAWheels':
                    require('PASS default controls' in txt, 'unfinished wheel checks')
            if group in ('Gunner','AAWheels'):
                require(log.is_file(), 'missing test log')
            values = parse(*(read_csv(folder, n) for n in files))
        except (ValueError, TypeError, KeyError, OSError, IndexError, StopIteration, csv.Error) as exc:
            errors.append(f'{folder.name}: {exc}')
            continue
        print('Verified', folder.name, ', '.join(n+'.csv' for n in files))
        if errors:
            print('Skipped incomplete datasets: '+' / '.join(errors), file=sys.stderr)
        return values
    raise ValueError('No complete '+group+' batch. Run Tools/core_check.py --only '+group+' or check '+str(core)+'\n'+'\n'.join(errors))


def drills(intercepts, drops, ai, profiles):
    movies = []
    for r in intercepts:
        m, f, loc = r['mode'], r['aircraft'], r['location']
        # Additional custom scenarios are kept separate from these matched trials.
        if m not in (8,9) or f not in (0,2) or r['target'] != 5 or r['speed_kmh'] not in (0,35):
            continue
        if m == 8 and loc != 1 or m == 9 and not (loc in range(3) and r['speed_kmh']==0):
            continue
        guided = r['weapon']=='空对地导弹'
        if not guided and r['weapon'] != ('反载具火箭弹' if f else '70 mm 火箭弹' if m==9 else '30 mm 机炮'):
            continue
        require(0 < r['hits'] <= r['shots'] and r['kills']==1 and r['replays']==2 and r['seconds']>0,
                'incomplete interception')
        require(m!=9 or r['result']==1 and r['seconds']<14.5, 'late interception')
        key = f'{m}-{f}-{loc if m==9 else r["speed_kmh"]}-{int(guided)}'
        movies.append(dict(id=key, craft=f, mode=m, site=loc, speed=r['speed_kmh'], guided=guided,
                           weapon=r['weapon'], hits=r['hits'], shots=r['shots'], locks=r['locks'],
                           time=r['seconds'], low=r['min_release_rel_m'], high=r['max_release_rel_m']))
    require(len(movies)==len({r['id'] for r in movies})==20, '20 unique strike / air delivery runs required')
    touched = set()
    for r in drops:
        k = (r['aircraft'], r['location'], r['target'])
        require(r['survived']==r['landed']==1 and r['still_active']==int(k[2]==0),
                'landing result changed')
        require(near(r['ignition_s']-r['drop_s'],10) and near(r['touch_s']-r['drop_s'],11.5)
                and near(r['drop_s'],r['call_s'] if r['manual'] else 3), 'delivery clock')
        touched.add(k)
    require(touched=={(p,i,v) for p in (0,2) for i in range(3) for v in range(6)}, 'landing coverage')
    require({r['aircraft'] for r in profiles}=={0,2} and all(
        r['auto_unlock']==1 and r['lock_ticks']==132 and near(r['impact_damage_AA'],37.4) for r in profiles),
        'air-to-ground lock')
    examples=[]
    for hp in (49.99,50,50.01):
        leg=[r for r in ai if r['case']==f'at420-{hp:.6f}']
        last=leg[-1]
        require(near(last['altitude_m'],420,.25) and last['stage']==('压低强攻' if hp<50 else '复飞拉高'),
                'attack branch')
        require(leg[0]['stage']=='高空进近' and any(r['stage']=='俯冲攻顶' for r in leg), 'attack samples')
        examples.append([hp,last['stage']])
    bounds = [[r['attacker_hp'],r['AA_hp'],r['stage']] for r in ai if r['case']=='hp-boundary']
    require(len(bounds)==6 and all((state=='脱离爬升')==(heli<60 and hp>50) for heli,hp,state in bounds),
            'repair boundary')
    recover=[r for r in ai if r['case']=='repair']
    require(recover and recover[-1]['repair_uses'] and recover[-1]['attacker_hp']>93, 'repair trace')
    # These are explicit boundary fixtures. Do not merge them with player-input traces.
    def path(rows):
        return [[round(r['seconds'],3),round(r['altitude_m'],2),r['stage']] for r in rows]
    repeated=[r for r in ai if r['case']=='repeat']
    split=next((i for i in range(1,len(repeated)) if repeated[i]['seconds']<repeated[i-1]['seconds']),len(repeated))
    approach=[r for r in ai if r['case']=='at420-50.000000']
    return dict(runs=movies,landing=len(touched),profiles=profiles,at420=examples,bounds=bounds,
                returnPath=path(approach+repeated[:split]),
                repairPath=path([r for r in approach if r['seconds']<=13]+[r for r in ai if r['case']=='withdraw']+recover),
                repairTo=round(recover[-1]['attacker_hp'],2))


def gunner(rows):
    out={}
    for name in ('level_20','level_30','hill_30','pair','radar','idle'):
        part = [r for r in rows if r['scenario']==name]
        end = next(r for r in part if r['event']=='end')
        must = 'Lost' if name=='idle' else 'Active' if name=='level_20' else 'Defended'
        require(end['result']==must, 'gunner result '+name)
        own = [r for r in part if r['enemy']==0]
        launched = [r for r in own if r['event']=='launch']
        hits = [r for r in own if r['event']=='hit']
        require(name=='idle' or hits and len(launched)>=len(hits), 'gunner shots')
        if name in ('pair','radar'):
            require(len(launched)==len(hits)==(2 if name=='pair' else 4), 'AA volley')
        out[name]=dict(time=end['seconds'],hp=end['vehicle_hp'],enemy=end['heavy_hp'],result=must,
                       shots=len(launched),hits=len(hits),first=hits[0]['travel_m'] if hits else 0,
                       events=[[r['seconds'],r['vehicle_hp'],r['heavy_hp']] for r in part])
    vertical=[r for r in rows if r['scenario']=='hill_30' and r['overhead_hit']==1 and r['event']=='hit']
    require(vertical and all(r['bore_deg']>89.95 and r['turret_pitch_deg']<=80 for r in vertical),'zenith proof')
    top=vertical[0]
    out['overhead']=[len(vertical),top['hull_pitch_deg'],top['turret_pitch_deg'],top['bore_deg']]
    for code,yaw,pitch in [('cannon_slew',120,90),('launcher_slew',45,45)]:
        checks=[r for r in rows if r['event']==code]
        require(len(checks)>=4 and all(near(r['yaw_deg_s'],yaw) and near(r['pitch_deg_s'],pitch) for r in checks),code)
    return out


def havok(track,aim):
    # The positions belong to the 30 mm Pro trial only. The other five
    # combinations per route use the same controller, not the same aim input.
    paths=[]
    trials=[]
    for idx,key in enumerate(('direct','weave')):
        samples=[p for p in track if p['scenario']==key]
        require(samples and samples[0]['time_s']<.1 and len(samples)>=100,'incomplete AA trace')
        require(all(p['AA_hp']==p['Heavy_hp']==100 and p['range_m']>0 for p in samples),'unlimited setting')
        require(all(0<b['time_s']-a['time_s']<.2 for a,b in zip(samples,samples[1:])),'track interval')
        high=[p for p in samples if p['phase']=='高空进近']
        require(high and min(p['level_m'] for p in high)>=499.99,'approach height')
        require(any(p['move']=='急转规避' for p in samples)==bool(idx),'manoeuvre flag')
        paths.append([[round(p['time_s'],3),round(p['x_m'],2),round(p['y_m'],2),
                       round(p['level_m'],2),p['phase'],p['move'],round(p['range_m'],2)] for p in samples])
        for gun in (20,30):
            for mode in range(3):
                r,=[a for a in aim if (a['scenario'],a['gun'],a['mode'])==(key,gun,mode)]
                require(0<=r['pro_hits']<=r['hits']<=r['shots'] and r['shots']>0 and
                        (r['pro_shots']>0)==(mode==2) and r['pro_shots']<=r['shots'] and
                        0<=r['pro_hits']<=r['pro_shots'] and r['received']>0 and
                        0<r['seconds']-samples[-1]['time_s']<.2,'incomplete aim trial')
                trials.append({k:r[k] for k in ('seconds','shots','hits','pro_shots','pro_hits','dealt','received')})
    require(len(paths[0])==len(paths[1]),'AA track length')
    return dict(paths=paths,trials=trials)



def wheels(rows):
    require([r['tick'] for r in rows]==list(range(1,451)), 'incomplete wheel controls')
    for r in rows:
        require(near(r['front_deg'],r['steer']*40) and near(r['second_deg'],r['steer']*25) and
                not r['third_deg'] and not r['fourth_deg'],'wheel steer')
    require(rows[119]['speed_mps']>0 and rows[359]['speed_mps']<0 and rows[-1]['speed_mps']==0,
            'wheel directions')
    return [[r['tick'],r['speed_mps'],r['metres'],r['front_deg'],r['second_deg'],r['gun_yaw_deg']]
            for r in rows]


def plan_rules(project):
    code=(project/'Source/Airshift/Sim/Courses.h').read_text(encoding='utf-8')
    values=re.findall(r'\{"([^"]+)","([^"]+)",(\w+),(\d+),(\d+),\{([\d,]+)\}\}',code)
    require(len(values)==6,'current six route definitions')
    data={}
    for j,(title,hint,path,quota,radius,times) in enumerate(values):
        pts=re.search(r'Vec3\s+'+path+r'\[\]\s*=?\s*\{(.*?)\};',code,re.S)[1]
        points=[[atom(v) for v in p.split(',')] for p in re.findall(r'\{([^{}]+)\}',pts)]
        data[(6+j//3,j%3)]=dict(title=title,hint=hint,radius=int(radius),quota=int(quota),
                               points=points,limits=list(map(int,times.split(','))),flights=[])
    anchors=re.search(r'Vec3 guns\[\]\s*=?\s*\{(.*?)\};',code,re.S)[1]
    posts=[[atom(x) for x in p.split(',')[:2]] for p in re.findall(r'\{([^{}]+)\}',anchors)]
    require(len(posts)==2,'airport gun positions')
    return data,posts


def courses(project, summaries, gates):
    plans,posts=plan_rules(project)
    for (mode,tier),plan in plans.items():
        for aircraft in range(4):
            def matches(r):
                return (r['mode'],r['tier'],r['craft'])==(mode,tier,aircraft)
            main,=[r for r in summaries if matches(r)]
            pts=[r for r in gates if matches(r)]
            count=len(pts)
            require(main['passed']==1 and main['title']==plan['title'] and main['limit']==plan['limits'][aircraft]
                    and count==main['total']==len(plan['points']),'incomplete course')
            require(sum(r['result']==3 for r in pts)==main['centres'] and sum(r['result']>=2 for r in pts)==main['cleared'],
                    'gate counts')
            for i,r in enumerate(pts):
                require(r['gate']==i+1 and r['radius']==plan['radius'] and [r['x'],r['y'],r['altitude']]==plan['points'][i],
                        'route or gate changed')
                require(r['crossed_at']>0 and (not i or pts[i-1]['crossed_at']<r['crossed_at']), 'gate order')
            require(near(pts[-1]['crossed_at'],main['seconds'],.01), 'race time')
            plan['flights'].append(dict(time=main['seconds'],shots=main['gun_shots'],hits=main['gun_hits'],
                                        centres=main['centres'],passed=main['cleared'],stars=main['stars'],
                                        hp=main['hp'],agls=main['lowest_agl'],
                                        gates=[[p['crossed_at'],p['side'],p['up'],p['result']] for p in pts]))
    return dict(routes=list(plans.values()),posts=posts)


def project_rows(project,paths):
    db=json.loads((project/'Reports/ranges/drills.json').read_text(encoding='utf8'))['rows']
    require(len(db)==6 and len(paths)>=36,'practice source and 36 measured flights')
    names = [('Ground','Jet','JetGround','固定翼 · 空对地'),('Ground','Heavy','HeavyGround','武直 · 空对地'),
             ('AA20','AA','AA20','AA 20 mm 机炮'),('AA30','AA','AA30','AA 30 mm 机炮'),
             ('AAPair','AA','AAPair','防空导弹'),('AARadar','AA','AARadar','AA 雷达导弹')]
    records=[]
    for kind,carrier,key,title in names:
        row,=[r for r in db.values() if r['weapon']==kind and r['mount']==carrier]
        run,=[r for r in paths if r['weapon']==key and r['side']==('gunner' if carrier=='AA' else 'player')]
        b=row['bullet']
        attr=row['attribute']
        guide=row.get('guidance',{})
        require(near(run['measured_m'],run['limit_m']) and near(b['MaxDistance']/100,run['limit_m']) and
                near(guide.get('MaxDetectDistance',0)/100,run['detect_m']) and
                near(guide.get('MaxLockDistance',0)/100,run['source_lock_m']), 'paths disagree '+title)
        require(run['prelock_m']==(0 if kind=='AARadar' else run['source_lock_m']),'prelock')
        records.append(dict(name=title,capacity=attr['WeaponClipAmmoCount'] if guide else 0,
                            reload=attr['AutoModifyAmmoInterval'] if guide else attr['OverHeatCDSeconds'],
                            cooldown=round(attr['FireInterval'],4),limit=run['limit_m'],detect=run['detect_m'],
                            lock=run['prelock_m'],terminal=run['terminal_m'],measured=run['measured_m'],
                            initial=round(b['InitSpeedFor1P']/100),peak=round(guide.get('MaxSpeed',b['InitSpeedFor1P'])/100),
                            damage=round(row['viewerDamage']['Middle' if kind=='Ground' else 'Light']/10,3)))
    require([r['lock'] for r in records]==[500,380,0,0,500,0] and records[-1]['terminal']==400,
            'check manual guidance notes')
    raw=(project/'Tools/Calibration/drill_fields.py').read_text(encoding='utf8')
    def words(key):
        return re.search(r"(?m)^"+key+r"\s*=\s*'([^']+)'\.split",raw)[1].split()
    armor=dict(zip(words('UNITS'),words('ARMOR'),strict=True))
    for w in ('AA20','AA30'):
        row,=[r for r in db.values() if r['weapon']==w]
        target=records[2 if w=='AA20' else 3]
        target['full']=round(row['bullet']['ValidDistance']/100,3)
        target['fall']=[[d/100,round(rate,4)] for d,rate in row['attenuation']['distanceRate']]
    keys=('AA','Tank','Hauler','LightTank','Runner','Light')
    for idx,name in enumerate(('Jet','Heavy')):
        row,=[r for r in db.values() if r['weapon']=='Ground' and r['mount']==name]
        records[idx]['hits']=[round(row['viewerDamage'][armor[key]]/10,3) for key in keys]
    require(records[0]['hits']==records[1]['hits'] and len(set(records[0]['hits']))>=4,'air to ground armor data')
    return records


def presets(project):
    raw=(project/'Source/Airshift/Sim/Training.h').read_text(encoding='utf8')
    hp=re.search(r'healthSteps\[\]\s*=\s*\{([^}]+)\}',raw)[1]
    steps=list(map(int,hp.split(',')))
    require(steps==[25,50,75,100,125,150,200,0] and '德穆兰' in raw and '德穆兰 Pro' in raw,
            'AA options changed')
    return steps


def drive_data(project):
    source=json.loads((project/'Reports/ranges/aa-drive.json').read_text(encoding='utf-8'))
    angles=source['angles']['min']
    front=source['wheels']['FrontWheel']['SteerAngle']
    mid=source['wheels']['FrontWheel2']['SteerAngle']
    require(len(source['ratios'])==len(source['bounds'])==5 and len(source['audio']['bands'])==4,'gear definitions')
    require(len(angles)==9 and source['powertrain']['MaxVelocity']==70 and (front,mid)==(40,25) and
            all(p[1]==80 for p in source['angles']['max']),'vehicle geometry')
    return dict(angles=angles,gears=[round(i,4) for i in source['ratios']],bounds=source['bounds'],
                maxVel=source['powertrain']['MaxVelocity'],maxRpm=source['maxRPM'],axes=[front,mid,0,0])


# Use the simulation's own full map sampler. Positive X (north) runs right,
# positive Y (east) runs down so the long channel fits a landscape screen.
TERRAIN = r"""
#include "Terrain.h"
#include <cmath>
#include <fstream>
int main(int argc,char** argv){
    air::Terrain t;
    if(argc!=3 || !t.load(argv[1]))return 2;
    std::ofstream out(argv[2],std::ios::binary);
    constexpr int n=960;
    for(int j=0;j<n;j++){
        for(int i=0;i<n;i++){
            const double x=(i+.5-n/2)*5.,y=(j+.5-n/2)*5.;
            const double z=t.ground(x,y),slope=t.floor(x+5,y+3)-t.floor(x-5,y-3);
            int p=std::clamp(int(11.+z*.55),0,11);
            if(z>=0.){
                const auto contour=std::abs(std::remainder(z,40.))<1.25?6.:0.;
                p=std::clamp(int(17+z*.055-slope*.8+contour),12,48);
                if(z<2.)p=37;
            }
            out.put(char(p));
        }
    }
    return !out;
}
"""


def terrain(project, cxx):
    # Encode the palette directly. Identical project inputs do not depend on
    # a browser, external map service, image libraries or screenshots.
    compiler=shlex.split(cxx)
    sim=project/'Source/Airshift/Sim'
    with tempfile.TemporaryDirectory(prefix='map-') as tmp:
        folder=Path(tmp)
        cpp=folder/'map.cpp'
        cpp.write_text(TERRAIN,encoding='utf-8')
        out=folder/'relief.raw'
        exe=folder/('map.exe' if os.name=='nt' else 'map')
        if Path(compiler[-1]).name.lower() in ('cl','cl.exe'):
            flags=['/nologo','/std:c++20','/utf-8','/EHsc','/O1','/I'+str(sim),cpp,sim/'Terrain.cpp',sim/'MapLayout.cpp','/Fe:'+str(exe)]
        else:
            flags=['-std=c++20','-O1','-I'+str(sim),cpp,sim/'Terrain.cpp',sim/'MapLayout.cpp','-o',exe]
        subprocess.run([*compiler,*flags],cwd=folder,check=True)
        subprocess.run([exe,project/'Content/Flight',out],cwd=folder,check=True)
        bits=out.read_bytes()
    n=960
    require(len(bits)==n*n and 0<=min(bits)<max(bits)<=48,'terrain sample')
    palette=bytes(x for i in range(49) for x in (
        (11+i,32+i*2,48+i*2) if i<12 else (13+i,33+i,36+i)))
    def chunk(name, value):
        return struct.pack('>I',len(value))+name+value+struct.pack('>I',zlib.crc32(name+value))
    raw=b''.join(b'\x00'+bits[i:i+n] for i in range(0,n*n,n))
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,3,0,0,0))+
            chunk(b'PLTE',palette)+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b''))


def pursuit(summary, scenarios, film, hover):
    """Check one complete simulated trajectory per live case against aggregate hits."""
    weapons=('stinger','laserAT4','aa_pair','javelin','aa_radar','jet_radar','heavy_air','jet_air')
    kinds=('straight','bank','turn','power','flare')
    heights=(22,55,105)
    def index(r):
        return (weapons.index(r['weapon'])*len(heights)+heights.index(r['agl']))*len(kinds)+kinds.index(r['control'])
    require(len(summary)==240 and len(scenarios)==9600 and len(hover)==432,'pursuit counts')
    cases=[dict(rows={},total=None) for _ in range(120)]
    expected={}
    for r in scenarios:
        if not r['legacy'] and (r['position_x'],r['yaw'],r['start_kmh'])==(300,90,350):
            expected[index(r)]=(r['launched'],r['hits'])
    for r in summary:
        if r['legacy']: continue
        require(r['attempts']==40 and 0<=r['damaged_cases']<=r['launched_cases']<=40,'pursuit trials')
        cases[index(r)]['total']=[r[k] for k in ('launched_cases','damaged_cases','all_rounds','hits')]
    for r in film:
        path=cases[index(r)]['rows'].setdefault(r['id'],[])
        row=[r['frame']]+[round(r[k],2) for k in ('px','py','pz','sx','sy','sz','travel')]+[r['state']]
        require((not path or (path[-1][0]<row[0] and path[-1][7]<=row[7])) and 0<=row[7]<=1000,
            'nonmonotone pursuit frames')
        path.append(row)
    for k,c in enumerate(cases):
        paths=[a for n,a in sorted(c['rows'].items()) if n]
        require(c['total'] is not None and all(a[-1][-1] in (8,16,32) for a in paths),'incomplete shot')
        require((len(paths),sum(a[-1][-1]==8 for a in paths))==expected[k],'trajectory mismatch')
        c['rows']=paths
    rotor=[]
    for weapon in weapons:
        group=[r for r in hover if r['source']==weapon]
        require(len(group)==54 and all(r['release_s']>0 for r in group),'rotor sample')
        rotor.append([sum(r['damage']>0 and r['side_mps']==0 for r in group),
                      sum(r['damage']>0 and r['side_mps']!=0 for r in group)])
    print(f'Pursuit: {len(cases)} paths, {len(film)} samples, {len(scenarios)} matched tests, {len(hover)} rotor controls')
    return dict(cases=cases,rotor=rotor)


def iceland(shots, drops, angles, landed):
    trials=[];footprints={}
    for r in shots:
        s,f,g=r['site'],r['craft'],r['guided']
        require(f in (0,2) and s in range(3) and g in (0,1) and
                0<r['hits']<=r['launches'] and 3<r['intercept_s']<14.5 and
                near(r['intercept_s']+r['remaining_s'],14.5),'incomplete Iceland interception')
        require(s!=2 or f!=2 or r['highest_launch_relative_m']<0,'cliff approach')
        trials.append(dict(mode=9,site=s,craft=f,guided=bool(g),shots=r['launches'],
                           time=r['intercept_s'],hits=r['hits'],high=r['highest_launch_relative_m'],
                           weapon='空对地导弹' if g else '反载具火箭弹' if f else '70 mm 火箭弹'))
    require(len({(t['site'],t['craft'],t['guided']) for t in trials})==len(trials)==12,'Iceland aircraft')
    seen=set()
    for r in drops:
        key=(r['site'],r['craft'],r['vehicle'],r['manual'])
        require(r['AA_active']==int(r['vehicle']==0) and near(r['touch_s']-r['release_s'],11.5)
                and (r['manual'] or near(r['release_s'],3)),'Iceland touchdown')
        seen.add(key);xyz=[r[v+'_m'] for v in 'xyz']
        # Vehicle ground offset depends on hull clearance at the sloped cliff.
        prior=footprints.setdefault(r['site'],xyz)
        require(prior[:2]==xyz[:2] and near(prior[2],xyz[2],.001 if r['site']==2 else .00001),
                'unstable landing pad')
        if r['vehicle']==5:footprints[r['site']]=xyz
    require(len(seen)==len(drops)==72 and seen=={(s,f,v,m) for s in range(3) for f in (0,2)
            for v in range(6) for m in (0,1)},'Iceland deployment coverage')
    require(len(landed)==6 and {(r['site'],r['manual']) for r in landed}=={(s,m) for s in range(3) for m in range(2)}
            and all(r['shots']==r['hits']==3 and near(r['damage'],100)
                    and r['first_launch_s']>r['touch_s'] for r in landed),'AA follow-up')
    bands={}
    for r in angles:
        h=r['centre_height_m'];row=bands.setdefault(h,[])
        require(r['elevation_deg']==5*len(row) and r['blocked_of_360']+r['clear_of_360']==360,
                'incorrect visibility band')
        row.append(r['clear_of_360'])
    require(len(bands)==10 and all(len(row)==19 and row[-2:]==[360,360] for row in bands.values())
            and not any(bands[2.35][:12]),'invalid opening')
    return dict(runs=trials,landing=len(seen),pads=[footprints[s] for s in range(3)],
                aa=[next(r['kill_s'] for r in landed if r['site']==s and not r['manual']) for s in range(3)],
                angles=[dict(height=h,clear=row) for h,row in sorted(bands.items())])


def collect(project, core):
    # Existing offline subset checkers do not write data without --write.
    for checker in ['drive_fields.py','drill_fields.py']:
        subprocess.run([sys.executable,'-B',project/'Tools/Calibration'/checker],check=True)
    d=latest(core,'Drills',['intercepts','drops','attacker','profiles'],drills)
    d['iceland']=latest(core,'IcelandDelivery',['shots','drops','angles','landed-AA'],iceland)
    d['havok']=latest(core,'Havok',['track','aim'],havok)
    d['aa']=latest(core,'Gunner',['gunner'],gunner)
    d['wheel']=latest(core,'AAWheels',['wheels'],wheels)
    d.update(latest(core,'Courses',['courses','gates'],lambda *a:courses(project,*a)))
    d['weapons']=latest(core,'Ranges',['actual-paths'],lambda r:project_rows(project,r))
    d['pursuit']=latest(core,'Pursuit',['pursuit','scenarios','playback','rotor-controls'],pursuit)
    d['drive']=drive_data(project)
    d['hp']=presets(project)
    for p in d['profiles']:
        m=d['weapons'][p['aircraft']//2]
        for a,b in [('detect_m','detect'),('lock_m','lock'),('flight_m','limit'),('speed_mps','initial'),
                    ('top_mps','peak'),('reload_s','reload'),('impact_damage_AA','damage')]:
            require(near(p[a],m[b]),'weapon profile '+a)
    d.update(craft=CRAFT,units=UNITS,sites=SITES)
    return d


def generate(project,core,out,cxx):
    d=collect(project,core)
    def uri(png):
        require(png.startswith(b'\x89PNG\r\n\x1a\n'),'invalid PNG')
        return 'data:image/png;base64,'+base64.b64encode(png).decode('ascii')
    art={n:uri((project/f'Content/Flight/Textures/Deck{n:02}.png').read_bytes()) for n in [0,1,2,3,*range(12,21)]}
    art['atlas']=uri(terrain(project,cxx))
    def encode(obj):
        return json.dumps(obj,ensure_ascii=False,allow_nan=False,separators=(',',':')).replace('<',r'\u003c')
    html=(HERE/'guide.html').read_text(encoding='utf8')
    require(html.count('__GUIDE_DATA__')==html.count('__GUIDE_ART__')==1,'template slots')
    html=html.replace('__GUIDE_DATA__',encode(d)).replace('__GUIDE_ART__',encode(art))
    require(not re.search(r'(?:https?:|file:|/Users/|/Volumes/|[A-Z]:\\|__GUIDE_)',html,re.I),'external reference')
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_bytes(html.encode('utf-8'))
    print(f'Built {out.name}, {out.stat().st_size:,} bytes. {len(d["runs"])+len(d["iceland"]["runs"])} intercepts, '
          f'{len(d["havok"]["trials"])} AA sight trials, {len(d["routes"])} routes, {sum(len(p["points"])*len(p["flights"]) for p in d["routes"])} gate crossings.')


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('core',type=Path)
    ap.add_argument('output',type=Path)
    ap.add_argument('--project',type=Path,default=HERE.parents[1])
    ap.add_argument('--cxx',default=os.environ.get('CXX','cl' if os.name=='nt' else 'c++'))
    args=ap.parse_args()
    generate(args.project.resolve(),args.core.resolve(),args.output.resolve(),args.cxx)


if __name__=='__main__':
    main()
