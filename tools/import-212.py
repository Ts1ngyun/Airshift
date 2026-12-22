"""Build only the four pilot profiles from verified offline reports. No game install needed."""
import argparse
import csv
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser()
ap.add_argument('reports', type=Path)
ap.add_argument('--blueprints', type=Path, default=root.parent/'Airshift-PAK-64-已解包/JSON')
ap.add_argument('--check', action='store_true')
args = ap.parse_args()
base = args.reports/'81项数据核查'

def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))

def compact(x):
    if isinstance(x, float):
        return int(x) if x.is_integer() else round(x, 6)
    if isinstance(x, (list, tuple)):
        return list(map(compact, x))
    if isinstance(x, dict):
        return {k: compact(v) for k, v in x.items()}
    return x

tables = read(base/'03-十六张表静态字段.json')
bp = read(base/'04-蓝图镜头与界面.json')
previous = read(args.reports/'97项补件核查/19张表基础字段.json')
client = read(root/'assets/motion/client210.json')
frames = client['frames']
cameras = read(args.reports/'全量索引核对-041757/Flight16-四机型镜头对照.json')['rows']

def rows(k):
    return tables[k]['rows'].values()

def default(k):
    return bp[k]['explicit_defaults']

def by(seq, key):
    result = {}
    for row in seq:
        assert row[key] not in result
        result[row[key]] = row
    return result

def offsets(k, name):
    item, = [o['layout'] for o in bp[k]['layout'] if o['content'] == name]
    return item['Offsets']

def srgb(color):
    def convert(v):
        return round(255*(12.92*v if v <= .0031308 else 1.055*v**(1/2.4)-.055))
    return '#' + ''.join('%02x' % convert(v) for v in color['SpecifiedColor'][:3])

# Leave the already integrated Jet table in jet-cruise16.json.
optics = {}
for name, key in frames.items():
    if name == 'jet':
        continue
    cam = cameras[str(key)]
    curves = {c['path'].split('.')[0]: [[p[k] for k in ('x','y','interp','arrive','leave')]
              for p in c['keys']] for c in cam['curves'] if c['keys']}
    speeds = {p['path'].split('.')[0].removesuffix('LerpSpeed'):p['value']
              for p in cam['camera_values'] if p['path'].endswith(('.InterpolateSpeed','LerpSpeed')) and p['value'] > 0}
    optics[name] = dict(curves=curves, speeds=speeds)
assert sum(len(v['curves']) for v in optics.values()) == 52
shake = {}
for key, view in [('B03','pilot'),('B04','chase')]:
    r = default(key)
    assert r['bSingleInstance']
    shake[view] = dict(seconds=r['OscillationDuration'])
    for kind in ('RotOscillation','LocOscillation'):
        for axis, a in r[kind].items():
            if 'Amplitude' in a and 'Frequency' in a:
                shake[view][axis] = [a['Amplitude'], a['Frequency']]
views = {}
for seat, key in [('jet','B07'),('scout','B08'),('heavy','B09')]:
    d = default(key)
    views[seat] = dict(name=bp[key]['object'], sight=offsets(key,'AimRoot'),
                       speed=d['SpeedScrollLength'], height=d['HeightScrollLength'],
                       projection=d['AimDistance']/100, offset=d.get('AimOffset',[0,0,0]))
lock = default('B10')
warning = dict(colors=[srgb(x) for x in lock['RefColor']],
               audio=dict(pending=lock['LockingAudioName'], locked=lock['LockedAudioName'],
                          incoming=lock['MissileAttackAudioName']),
               layout={k:offsets('B10',k) for k in ['LockWarning','DFCanvasPanel_0','LockBg','DFImage_Icon']})
boxes = bp['A12']['boxes']
assert all(len(set(d)) == 1 for d in boxes.values())
station = dict(cool=default('A12')['CDTime'], delay=default('A12')['MaxSupplyTime'],
               half=boxes['Box_GEN_VARIABLE'][0]/100, hint=boxes['ShowInteractorHUDBox_GEN_VARIABLE'][0]/100)
assert default('B01')['LaserPointerReflectAngle'] == default('B02')['LaserPointerReflectAngle']
zoom = {}
for key in ['A03','A04','A05','A06']:
    for z in rows(key):
        row = zoom.setdefault(int(z['ZoomRate']),dict(mdv=z['DefaultMDV'],gain=[]))
        row['gain'].append([z['DefaultADSSensitivity'],z['DefaultADSSensitivity2']])
assert sorted(zoom) == [2,3,4,5]
maps = {}
for r in rows('A14'):
    for skill, rule in r['VehicleSkillExtraDataConfigMap']:
        if skill in (10001,10003):
            maps.setdefault(r['MapID'],{})['flare' if skill==10003 else 'repair'] = dict(
                seconds=rule['SkillLengthTime'],cooldown=rule['CDTime'])
assert len(maps)==19
threats = set()
coverage = {}
for r in rows('A10'):
    if r['MapID'] == -1:
        continue
    for side in ['AttackerVehicleConfig','DefenderVehicleConfig']:
        for vehicle, rule in r[side]:
            if vehicle in frames.values():
                coverage.setdefault(r['MapID'],set()).add(vehicle)
                threats.add((r['CheckHighThreatInterval'], r['CheckCDWhileHighThreatDead'],
                             rule['ThreatValue'], rule['ScoreToThreatRatio'], rule['BehaviorScoreMultiplier']))
(interval, death, threshold, ratio, multiplier), = threats
assert len(coverage)==63
threat = dict(interval=interval, death=death, threshold=threshold, ratio=ratio, multiplier=multiplier,
              coverage={k:[n for n, i in frames.items() if i in v] for k,v in sorted(coverage.items())})
# Link direct hits by keys only. Neither a numeric match nor identical order proves explosion ownership.
damage = {}
with next(base.glob('08-*.csv')).open(encoding='utf-8-sig') as f:
    residual = {int(row['RecId']):dict(zip(('air','heavy','transport'),
                map(float,row['折百差额 小鸟/武直/鱼鹰'].split(' / ')))) for row in csv.DictReader(f)}
predict = {r['ConfigID']:[r['SimFrequency'],r['MaxPredictTime']] for r in rows('B14')}
attr = by(previous['MP_WeaponAttributeTable'].values(),'RecId')
armor = by(previous['VehicleArmorDamageCorrectConfig'].values(),'Id')
attack = by(rows('B15'),'AttackerValueId')
point = by(rows('B16'),'AttackerValueId')
for name, w in client['weapons'].items():
    weapon = attr[w['rec']]
    a = attack[weapon['AttackerValueId']]
    p = point[a['DefaultDamageId']]
    corr = armor[p['VehicleArmorDamageId']]
    mapping = dict(air='LittleBird',heavy='Light',transport='CSV35',light='Default',
                   runner='LightMiddle',armor='Middle',tank='Heavy',lightTank='GTQ35')
    values = {n:round(p['VehicleDamage']*corr[col]/10, 3) for n,col in mapping.items()}
    damage[name] = dict(attacker=a['AttackerValueId'],point=a['DefaultDamageId'],armor=corr['Id'],
                        direct=values, residual=residual[w['rec']], prediction=weapon['WeaponHitPosPredictConfigID'])
assert len(damage) == 23 and sum(d['prediction']==1004 for d in damage.values())==7
trails = {}
for name, slug in [('jetRadar','Radar'),('jetAir','SkySky'),('rocket70','Hydra')]:
    fx = read(args.blueprints/('Effects_HD/Vehicle_HD/Module_Weapons/P_Vehicle_Jet_'+slug+'_TrailSmoke_HD.json'))
    times = [v for item in fx['exports'] if item['class']=='ParticleModuleLifetime'
             for v in item['properties']['Lifetime']['Table']['Values']]
    trails[name] = [min(times),max(times)]
data = compact(dict(optics=optics,shake=shake,views=views,warning=warning,station=station,zoom=zoom,
                    laserAngle=default('B01')['LaserPointerReflectAngle'],maps=maps,threat=threat,
                    damage=damage,predict=predict,trails=trails))
out = root/'assets/motion/client212.json'
text = json.dumps(data,ensure_ascii=False,separators=(',',':'))+'\n'
if args.check:
    assert out.read_text()==text
else:
    out.write_text(text)
print('Airshift 2.1.2',len(damage),'weapons',len(maps),'overrides',len(text),'bytes')
