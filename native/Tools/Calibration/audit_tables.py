"""Cross-check fields from two already exported, user-provided JSON tables.
Run after TestFlightCurves. No game installation, archive or network access needed.
"""
from pathlib import Path
import csv,json,hashlib,math,argparse
root=Path(__file__).resolve().parents[2]
mapping={'Stinger':'stinger','LaserAT4':'at4','AA_pair':'aaPair','Javelin':'javelin','AA_radar':'aaRadar',
         'AT4':'at4','FootWire':'footWire','Jet_radar':'jetRadar','Heavy_air':'heavyAir','Jet_air':'jetAir'}
def one(raw,field,value):
    rows=[x for x in raw.values() if x.get(field)==value]
    if len(rows)!=1:raise ValueError(f'{field} {value} had {len(rows)} rows')
    return rows[0]
def same(tag,a,b):
    if not math.isclose(float(a),float(b),rel_tol=1.e-6,abs_tol=1.e-7):
        raise ValueError(f'{tag} {a} / {b}')
def run(sup,motor,output):
    source=root.parent/'ASUE/Project/assets/motion/client210.json'
    inputs=[source,sup/'StingerMissileTable-基础字段.json',sup/'WeaponBulletTable-基础字段.json']
    key,missile,bullet=(json.loads(f.read_bytes()) for f in inputs)
    with motor.open(encoding='utf-8-sig',newline='') as f:rows=list(csv.DictReader(f))
    data={(r['weapon'],r['profile']):r for r in rows}
    if len(data)!=20 or len(rows)!=20:raise ValueError('Expected 20 unique rows')
    results=[]
    for tag,name in mapping.items():
        src=key['weapons'][name]
        spec=one(missile,'RecId',src['rec'])
        shot=one(bullet,'BulletId',src['bullet'])
        raw={'speed':shot['InitSpeedFor1P']/100,'range':shot['MaxDistance']/100,
             'top':spec['MaxSpeed']/100,'acc':spec['EngineAcc']/100,'delay':spec['EngineDelayTime'],
             'turn':spec['AngularAcc'],'lock':spec['MaxLockDistance']/100,'detect':spec['MaxDetectDistance']/100}
        same(tag+'.third',raw['speed'],shot['InitSpeedFor3P']/100)
        for field,value in raw.items():same(tag+'.'+field,src[field],value)
        train=data[(tag,'training')];early=data[(tag,'table')]
        for row in (train,early):
            for field,col in [('speed','initial_mps'),('top','cap_mps'),('acc','accel_mps2'),('delay','delay_s'),('turn','turn')]:
                desired=raw[field]
                if tag=='AT4' and field in ('acc','top'):desired=0 if field=='acc' else raw['speed']
                same(tag+'.'+col,desired,row[col])
        same(tag+'.baseRange',early['limit_m'],raw['range'])
        same(tag+'.practiceRange',train['limit_m'],raw['range'])
        expected=0 if tag in ('AT4','FootWire','Jet_radar','AA_radar') else raw['lock']
        for row in (train,early):same(tag+'.prelock',row['request_m'],expected)
        results.append([tag,name,src['rec'],src['bullet'],int(spec['bLaunchRequireLock']),
                        *[round(value,6) for value in raw.values()],spec.get('LaserPointerAddRange',0)/100,
                        *[train[col] for col in ('initial_mps','cap_mps','accel_mps2','limit_m','request_m','end_s')]])
    output.mkdir(exist_ok=True,parents=True)
    with (output/'source-vs-practice.csv').open('w',encoding='utf-8',newline='') as f:
        w=csv.writer(f)
        w.writerow(['weapon','reference','rec_id','bullet_id','src_requires_lock','src_initial_mps','src_limit_m','src_cap_mps',
                    'src_accel_mps2','src_delay_s','src_angular_field','src_lock_m','src_detect_m','src_laser_extra_m',
                    'training_initial_mps','training_cap_mps','training_accel_mps2','training_limit_m','training_request_m','training_end_s'])
        w.writerows(results)
    (output/'reference-sha256.txt').write_text(''.join(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+f.name+'\n' for f in [*inputs,motor]),encoding='utf-8')
    print(f'PASS {len(results)} in-game cases, {len(set(mapping.values()))} unique source rows. Direct AT4 override explicit.')
if __name__=='__main__':
    cmd=argparse.ArgumentParser(description=__doc__)
    for name in ['exports','motor_csv','output']:cmd.add_argument(name,type=Path)
    a=cmd.parse_args();run(a.exports,a.motor_csv,a.output)
