"""Rebuild the compact client tuning set from previously verified, readable sidecars."""
import argparse
import csv
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('reports', type=Path)
parser.add_argument('--blueprints', type=Path, default=root.parent/'Airshift-PAK-64-已解包'/'JSON')
parser.add_argument('--check', action='store_true')
args = parser.parse_args()
a = args.reports/'97项补件核查'
b = args.reports/'四包可用性核查-2-35-67-68'
c = args.reports/'补件核查-30-31-361-35opt-68opt'
def read(file):
    return json.loads(file.read_text(encoding='utf-8-sig'))

def only(rows, key, value):
    row, = [r for r in rows.values() if r[key] == value]
    return row

raw = read(a/'19张表基础字段.json')
bullets = read(b/'WeaponBulletTable-基础字段.json')
guided = read(b/'StingerMissileTable-基础字段.json')
vehicle = read(b/'VehicleWeaponTable-基础字段.json')
delay = read(c/'弹体蓝图静态字段.json')['BP_DelayHomingStingerMissile']['exports']
loft = {**delay['Default__BP_DelayHomingStingerMissile_C']['fields'], **delay['ProjectileMovementComponent']['fields']}
ids = dict(mg762=41, cannon20=42, infantry=43, ground=44, vehicle=28, wire=70,
           cannon25=52, cannon30=53, jetRadar=56, rocket70=57, heavyAir=38, jetAir=54,
           aa=4, aaPair=7, aaRadar=74, tank=21, hauler=29, lightTank=58, runner=46)
weapons = {k:18120000000+v for k,v in ids.items()}
weapons.update(at4=18080000003, stinger=18080000005, javelin=18080000014, footWire=18080000021)
rows = {}
for name, rec in weapons.items():
    if name in ids:
        only(vehicle, 'WeaponId', rec)
    r = only(raw['MP_WeaponAttributeTable'], 'RecId', rec)
    bid = r['BulletFlyingId']
    p = only(bullets, 'BulletId', bid)
    assert p['InitSpeedFor1P'] == p['InitSpeedFor3P']
    line = dict(rec=rec, bullet=bid, speed=p['InitSpeedFor1P']/100,
                range=p['MaxDistance']/100, gravity=p['GravityParam'],
                flat=p['ZeroGravityDistance']/100, interval=r['FireInterval'])
    if r['WeaponClipAmmoCount'] == 65535:
        line.update(heat=r['HeatIncreasePerFire'], cool=r['HeatDecreasePerSecond'],
                    overheat=r['OverHeatCDSeconds'])
    elif r['bEnableAutoModifyAmmo']:
        assert r['DeltaAmmoOnce'] == 1
        line.update(capacity=r['WeaponClipAmmoCount'], reload=r['AutoModifyAmmoInterval'])
    if any(g['RecId']==rec for g in guided.values()):
        g = only(guided, 'RecId', rec)
        line.update(lock=g['MaxLockDistance']/100, detect=g['MaxDetectDistance']/100,
                    pre=g['PreLockTime'], progress=g['LockValueIncreaseSpeed'],
                    delay=g['EngineDelayTime'], top=g['MaxSpeed']/100, acc=g['EngineAcc']/100,
                    turn=g['AngularAcc'], targets=g.get('AngularAccMap',{}))
    if name in ('jetRadar','aaRadar'):
        bp = p['BulletBPClass'].split('.')[0].replace('/Game/','')
        asset = read(args.blueprints/(bp+'.json'))
        props, = [x['properties'] for x in asset['exports'] if x['name'].startswith('Default__')]
        line.update(seekAfter=props['DelayToLockTarget'], cone=props['MaxLockAngle'])
    if name=='javelin':
        assert 'BP_DelayHomingStingerMissile.' in p['BulletBPClass']
        line.update(loft=loft['DelayLockTime']['value'], up=loft['UpAcceleration']['value']/100,
                    ascent=loft['MaxSpeedBeforeHoming']['value']/100, tilt=loft['MaxRotateUpAngle']['value'])
    rows[name] = line

frames = dict(scout=1301005,heavy=1301002,transport=1301008,jet=1301007)
with (a/'四机型座位技能.csv').open(encoding='utf-8-sig') as file:
    seats = list(csv.reader(file))[1:]
skills = {}
for k,num in [('flare',10003),('repair',10001)]:
    r = raw['VehicleSkillTable'][str(num)]
    skills[k] = dict(seconds=r['SkillLengthTime'], cooldown=r['CDTime'])
    for v in frames.values():
        assert any(int(s[1])==v and s[2] in ('Point_Seat_01','Point_FL') and
                   int(s[4])==num and float(s[6])==r['CDTime'] and float(s[7])==r['SkillLengthTime'] for s in seats)
curves = {key:[[pt[field] for field in ('Time','Value','InterpMode','ArriveTangent','LeaveTangent')]
               for pt in info['Keys']] for key,info in read(b/'BlackHawk-13条曲线.json').items()}
assert len(curves)==13 and sum(map(len,curves.values()))==46
def tidy(value):
    if isinstance(value, dict):
        return {k:tidy(v) for k,v in value.items()}
    if isinstance(value, list):
        return [tidy(v) for v in value]
    if isinstance(value,float):
        return int(value) if value.is_integer() else round(value,6)
    return value
obj = tidy(dict(frames=frames, skills=skills, weapons=rows, curves=curves))
target = root/'assets/motion/client210.json'
text = json.dumps(obj, ensure_ascii=False, indent=2)+'\n'
if args.check:
    if target.read_text()!=text:
        raise SystemExit('client210.json is out of date')
else:
    target.write_text(text)
print(len(rows),'weapons,',len(curves),'curves,',len(frames),'seats')
