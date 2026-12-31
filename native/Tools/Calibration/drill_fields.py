"""Validate Airshift's six carrier-specific practice rows without the game or an editor.

Run with no arguments to check the committed subset against TrainingFields.inl,
the existing range subset and the shared weapons in the practice catalogue.
To repeat the source check, give --exports DIR --wire DIR --viewer vehicles.json.
DIR for exports contains the three previously reviewed table summaries. DIR for
wire is the existing WireAudit folder, including the already expanded tables.
Use --write to regenerate the include or both outputs when supplying the inputs.
"""
import argparse
import hashlib
import json
import math
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SIM = ROOT / 'Source/Airshift/Sim'
REPORT = ROOT / 'Reports/ranges/drills.json'
INCLUDE = SIM / 'TrainingFields.inl'
# Each entry joins a practice weapon and carrier to one reviewed game ID.
ROWS = (
    ('Ground', 'Jet', 18120000055, 1869, 1301007),
    ('Ground', 'Heavy', 18120000019, 1807, 1301002),
    ('AA20', 'AA', 18120000031, 1813, 1101002),
    ('AA30', 'AA', 18120000004, 1835, 1101002),
    ('AAPair', 'AA', 18120000007, 1807, 1101002),
    ('AARadar', 'AA', 18120000074, 1871, 1101002),
)
UNITS = 'Jet Scout Heavy Transport AA Light Runner Armor Tank LightTank Hauler'.split()
ARMOR = 'LittleBird LittleBird Light CSV35 Middle Default LightMiddle Middle Heavy GTQ35 Middle'.split()
BULLET_FIELDS = 'BulletId InitSpeedFor1P InitSpeedFor3P GravityParam ZeroGravityDistance MaxDistance ValidDistance'
MP_FIELDS = ('RecId BulletFlyingId AttackerValueId WaistShootSpreadId WeaponClipAmmoCount FireInterval '
             'bEnableAutoModifyAmmo AutoModifyAmmoInterval DeltaAmmoOnce HeatIncreasePerFire '
             'HeatDecreasePerSecond OverHeatCDSeconds')
GUIDE_FIELDS = ('RecId MaxSpeed EngineDelayTime EngineAcc AngularAcc AngularAccMap MaxLockDistance '
                'MaxDetectDistance LaserPointerAddRange IsIgnoreLowHeightState bLaunchRequireLock AutoUnlockOnFire')


def require(test, detail):
    if not test:
        raise ValueError(detail)


def one(table, field, value):
    found = [v for v in table if v.get(field) == value]
    require(len(found) == 1, f'{field}={value}, got {len(found)} rows')
    return found[0]


def select(row, names):
    return {key: row[key] for key in names.split()}


def near(a, b):
    return math.isclose(a, b, rel_tol=1.e-6, abs_tol=1.e-5)


def read(path):
    return json.loads(path.read_bytes())


def digest(data):
    return hashlib.sha256(data).hexdigest()


def extract(folder, wire, viewer):
    hashes = {}

    def raw(path):
        data = path.read_bytes()
        hashes[path.name] = digest(data)
        return data

    def table(path):
        return json.loads(raw(path))

    # Only follow typed value offsets recorded by the existing local audit.
    # No filename resolution or package reader is needed.
    def integer(field):
        kind, _, offset, size = field
        require(kind == 'Int64Property' and size == 8 and offset >= 0, 'unexpected ID field')
        return struct.unpack_from('<q', mp_data, offset)[0]

    def pair(field):
        kind, typ, offset, size = field
        require((kind, typ, size) == ('ArrayProperty', 'FloatProperty', 12) and offset >= 0,
                'expected two attenuation points')
        n, x, y = struct.unpack_from('<iff', bullet_data, offset)
        require(n == 2, 'unexpected attenuation count')
        return [x, y]

    base = folder / '四包可用性核查-2-35-67-68'
    bullets = table(base / 'WeaponBulletTable-基础字段.json')
    guide = table(base / 'StingerMissileTable-基础字段.json')
    vehicles = table(base / 'VehicleWeaponTable-基础字段.json')
    attrs = table(folder / '97项补件核查/19张表基础字段.json')
    damage = table(folder / '81项数据核查/03-十六张表静态字段.json')
    detail = table(wire / 'MP_WeaponAttributeTable.json')
    mp_data = raw(wire / 'MP_WeaponAttributeTable.uexp')
    bullet_detail = table(wire / 'WeaponBulletTable.json')
    bullet_data = raw(wire / 'WeaponBulletTable.uexp')
    spread = table(wire / 'spread-all.json')
    view = table(viewer)
    records = {}
    for weapon, mount, rid, bid, vehicle in ROWS:
        a = one(attrs['MP_WeaponAttributeTable'].values(), 'RecId', rid)
        b = one(bullets.values(), 'BulletId', bid)
        meta = one(detail.values(), 'RecId', rid)
        require(integer(meta['BulletFlyingId']) == a['BulletFlyingId'] == bid, rid)
        require(integer(meta['AttackerValueId']) == a['AttackerValueId'], rid)
        extra = one(meta['ExtraAttackerValueId'], 'TriggerMode', 'EWeaponAttackTriggerMode::OnExplode')
        blast = integer(extra['AttackerValue'])
        x = one(view['weapons'], 'weaponId', rid)
        carrier = one(view['vehicles'], 'id', vehicle)
        require(x['vehicle'] == carrier['name'] and x['mountCount'] > 0, rid)
        require(x['ballistics']['bulletId'] == bid and near(x['fireInterval'], a['FireInterval']), rid)
        require(x['clipAmmo'] == a['WeaponClipAmmoCount'] and near(x['initSpeed'], b['InitSpeedFor1P']/100), rid)
        require(near(x['ballistics']['maxRangeM'], b['MaxDistance']/100), rid)
        require(one(vehicles.values(), 'WeaponId', rid)['WeaponId'] == rid, rid)
        profile = one(spread.values(), 'SpreadId', a['WaistShootSpreadId'])
        z = dict(weapon=weapon, mount=mount, vehicle=vehicle, attribute=select(a, MP_FIELDS),
                 bullet=select(b, BULLET_FIELDS), spread=select(profile, 'SpreadId AreaSize SpreadMax'),
                 components={}, viewerDamage={key: x['damageByArmor'][key] for key in dict.fromkeys(ARMOR)})
        for label, source, kind, table_id, field in (
                ('point', a['AttackerValueId'], 'Point', 'B16', 'AttackerValueId'),
                ('explosion', blast, 'Radial', 'B17', 'ExplodeValueId')):
            link = one(damage['B15']['rows'].values(), 'AttackerValueId', source)
            require(link['DamageType'].endswith('::'+kind), rid)
            hit = one(damage[table_id]['rows'].values(), field, link['DefaultDamageId'])
            group = hit['VehicleArmorDamageId']
            armor = one(attrs['VehicleArmorDamageCorrectConfig'].values(), 'Id', group)
            part = one(x['components'], 'isRadial', label == 'explosion')
            require(part['armorGroupId'] == group and near(part['base'], hit['VehicleDamage']), rid)
            z['components'][label] = dict(attack=source, row=link['DefaultDamageId'], group=group,
                                          base=hit['VehicleDamage'], armor={k: armor[k] for k in z['viewerDamage']})
        if weapon in ('AA20', 'AA30'):
            full = one(bullet_detail.values(), 'BulletId', bid)
            curves = full['VehicleDamageFalloffSettings']
            points = [list(item) for item in zip(pair(full['AttenDistances']), pair(full['AttenRates']))]
            require(len(x['ballistics']['falloff']) == len(points), rid)
            for (distance, rate), node in zip(points, x['ballistics']['falloff']):
                require(near(distance/100, node['distanceM']) and near(rate, node['rate']), rid)
            z['attenuation'] = dict(distanceRate=points, vehicleEnabled=curves['bEnabled'],
                                     disabledOverrides=[e['VehicleId'] for e in curves['Overrides']])
        else:
            z['guidance'] = select(one(guide.values(), 'RecId', rid), GUIDE_FIELDS)
        records[str(rid)] = z
    return dict(version=1, units='source lengths and speeds in cm and cm/s, time in s, angles in degrees',
                sha256=hashes, rows=records,
                notes=['Training HP = sum of point and explosion vehicle damage by armor / 10.',
                       'Ground keeps the incoming Scout row lock time and angle. Pair uses practice 1.2 s and 12 degrees.',
                       'Radar uses the existing no-prelock rule and terminal seeker. Both AA missiles keep air targets only.',
                       'AA guns use the global points. Vehicle-specific falloff is disabled in both bullet rows.',
                       'Spread uses LaunchData.h. 65535 on the two guns selects heat instead of a magazine.'])


def validate(doc):
    require(doc['version'] == 1 and set(doc['rows']) == {str(x[2]) for x in ROWS}, 'profile coverage')
    require(all(re.fullmatch('[0-9a-f]{64}', h) for h in doc['sha256'].values()), 'digest format')
    reference = read(REPORT.with_name('source.json'))
    for name, h in reference['sha256'].items():
        if name in doc['sha256']:
            require(doc['sha256'][name] == h, 'source revision mismatch '+name)
    header = (SIM/'Ordnance.h').read_text(encoding='utf-8')
    units = re.search(r'enum class Unit\s*\{([^}]+)\}', header)
    require(units and re.findall(r'\w+', units[1]) == UNITS + ['Dummy','Infantry','Laser','Count'], 'Unit order changed')
    raw = (ROOT/'Content/Flight/ordnance.dat').read_text(encoding='utf-8').splitlines()
    require(raw[0].split() == ['AIRSHIFT_ORDNANCE_2','24','14'], 'ordnance schema')
    for w, mount, rid, bid, vehicle in ROWS:
        z = doc['rows'][str(rid)]
        a, b = z['attribute'], z['bullet']
        require((z['weapon'],z['mount'],z['vehicle']) == (w,mount,vehicle), rid)
        require(a['RecId'] == rid and a['BulletFlyingId'] == b['BulletId'] == bid, rid)
        require(b['InitSpeedFor1P'] == b['InitSpeedFor3P'] > 0 and b['MaxDistance'] > 0, rid)
        require(a['FireInterval'] > 0 and z['spread']['SpreadId'] == a['WaistShootSpreadId'], rid)
        require(a['AttackerValueId'] == z['components']['point']['attack'], rid)
        for key in ARMOR:
            value = sum(x['base']*x['armor'][key] for x in z['components'].values())
            require(near(value, z['viewerDamage'][key]), f'armor {rid} {key}')
        if w in ('AA20', 'AA30'):
            att = z['attenuation']
            require(not att['vehicleEnabled'], 'revisit vehicle-specific falloff')
            (d1, r1), (d2, r2) = att['distanceRate']
            require(0 < b['ValidDistance'] <= d1 < d2 and 0 <= r2 <= r1 <= 1, rid)
            require(a['WeaponClipAmmoCount'] == 65535 and not a['bEnableAutoModifyAmmo'], rid)
            require(min(a['HeatIncreasePerFire'],a['HeatDecreasePerSecond'],a['OverHeatCDSeconds']) > 0, rid)
        else:
            m = z['guidance']
            require(m['RecId'] == rid and m['MaxSpeed'] >= b['InitSpeedFor1P'] and m['EngineAcc'] > 0, rid)
            require(0 < m['MaxLockDistance'] <= m['MaxDetectDistance'] <= b['MaxDistance'], rid)
            require(0 < a['WeaponClipAmmoCount'] < 65535 and a['bEnableAutoModifyAmmo'] and a['DeltaAmmoOnce']==1, rid)
        if w == 'AA20':
            continue
        # The existing shared catalogue records the Ground slot with the Scout weapon.
        index = {'Ground':10, 'AAPair':14, 'AARadar':16, 'AA30':20}[w]
        prev = list(map(float,raw[index].split()))
        require(prev[0] == index, 'catalogue index')
        n = 4 if w in ('AAPair','AARadar') else len(UNITS)
        for i, key in enumerate(ARMOR[:n]):
            require(near(prev[29+i],z['viewerDamage'][key]/10), f'catalogue damage {rid} {key}')
        if w != 'Ground':
            key = {'AA30':'aa','AAPair':'aaPair','AARadar':'aaRadar'}[w]
            src = reference['weapons'][key]
            require(src['RecId']==rid and src['MaxDistance']==b['MaxDistance'], key)
            if 'guidance' in z:
                require(all(src[k]==z['guidance'][k] for k in
                            ('MaxDetectDistance','MaxLockDistance','LaserPointerAddRange')), key)


def number(x):
    return format(round(x, 6), '.12g')


def generate(doc):
    validate(doc)
    fingerprint = digest(json.dumps(doc,ensure_ascii=False,sort_keys=True).encode())
    out = ['// Generated by Tools/Calibration/drill_fields.py from the supplied practice tables.',
           '// Source subset SHA256 '+fingerprint,
           '// Same Unit ordering as Ordnance.h. All lengths here are in simulation metres.',
           'inline void trainingFields(WeaponSpec& r, Weapon w, Unit mount){']
    for w, mount, rid, _, _ in ROWS:
        z = doc['rows'][str(rid)]
        a,b = z['attribute'],z['bullet']
        m = z.get('guidance')
        out.append(f'    if(w==Weapon::{w} && mount==Unit::{mount}){{ // {rid} / {b["BulletId"]}')
        def assign(**values):
            out.append('        '+' '.join(f'r.{k}={number(v)};' for k,v in values.items()))
        assign(speed=b['InitSpeedFor1P']/100,top=m['MaxSpeed']/100 if m else b['InitSpeedFor1P']/100,
               range=b['MaxDistance']/100,interval=a['FireInterval'])
        if m:
            assign(capacity=a['WeaponClipAmmoCount'],reload=a['AutoModifyAmmoInterval'],
                   delay=m['EngineDelayTime'],acc=m['EngineAcc']/100)
            turn = m['AngularAcc']
            assign(turn=turn,jetTurn=m['AngularAccMap'].get('1301007',turn),
                   transportTurn=m['AngularAccMap'].get('1301008',turn))
            assign(lock=0 if w=='AARadar' else m['MaxLockDistance']/100,
                   detect=m['MaxDetectDistance']/100,laserBonus=m['LaserPointerAddRange']/100)
            out.append('        r.tracking=true; r.ignoreLow='+str(m['IsIgnoreLowHeightState']).lower()+'; r.autoUnlock='+str(m['AutoUnlockOnFire']).lower()+';')
            if w == 'AAPair':
                out.append('        r.lockTime=1.2; r.lockAngle=12; // Practice settings, independent of PreLockTime.')
            if w == 'AARadar':
                out.append('        // Keep the existing seeker delay, terminal range and cone.')
            if w == 'Ground':
                out.append('        // Keep the original Ground lock time, angle and non-vehicle practice targets.')
        else:
            assign(gravity=b['GravityParam'],flat=b['ZeroGravityDistance']/100,heat=a['HeatIncreasePerFire']/100,
                   cool=a['HeatDecreasePerSecond']/100,overheat=a['OverHeatCDSeconds'])
            out.append('        r.capacity=0; r.reload=0; r.count=0;')
        if w=='Ground':
            # The aircraft's tableFire switch already selected its spread.
            out.append('        r.client=true; r.sourceDistances=true;')
        else:
            out.append('        r.client=true; r.tableFire=true; r.sourceDistances=true;')
            out.append('        r.spread=launch::get(w).base*rad;')
        values = [number(z['viewerDamage'][k]/10) for k in ARMOR]
        if w in ('AAPair','AARadar'):
            values = values[:4]
        if w=='Ground':
            values += [f'r.damage[static_cast<int>(Unit::{key})]' for key in ('Dummy','Infantry','Laser')]
        out.append('        r.damage={'+', '.join(values)+'};')
        out += ['        return;', '    }']
    out += ['}', '', '// VehicleDamageFalloffSettings.bEnabled is false for both rounds.',
            '// Only the projectile controls travel limits. Full damage includes ValidDistance.',
            'inline double trainingFalloff(Weapon w, Unit /*victim*/, double metres){']
    for w, _, rid, _, _ in ROWS:
        if w not in ('AA20','AA30'):
            continue
        z = doc['rows'][str(rid)]
        start = z['bullet']['ValidDistance']/100
        points = [(d/100,round(rate,6)) for d,rate in z['attenuation']['distanceRate']]
        if start < points[0][0]:
            points.insert(0,(start,1))
        out += [f'    if(w==Weapon::{w}){{', f'        if(metres<={number(start)})return 1.;']
        for (d0,y0),(d1,y1) in zip(points,points[1:]):
            out.append(f'        if(metres<={number(d1)})return {number(y0)} - {number(y0-y1)}*(metres-{number(d0)})/{number(d1-d0)};')
        out += [f'        return {number(points[-1][1])};', '    }']
    out += ['    return 1.;','}']
    return '\n'.join(out)+'\n'


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('exports','wire','viewer'):
        parser.add_argument('--'+key,type=Path)
    parser.add_argument('--write',action='store_true')
    args=parser.parse_args()
    paths=(args.exports,args.wire,args.viewer)
    if any(paths) and not all(paths):
        parser.error('provide --exports, --wire and --viewer together')
    doc=extract(*paths) if all(paths) else read(REPORT)
    code=generate(doc)
    if args.write:
        if all(paths):
            REPORT.write_text(json.dumps(doc,ensure_ascii=False,indent=2,allow_nan=False)+'\n',encoding='utf-8')
        INCLUDE.write_text(code,encoding='utf-8')
    require(read(REPORT)==doc,'stale drills.json')
    require(INCLUDE.read_text(encoding='utf-8')==code,'stale TrainingFields.inl')
    print('PASS 6 training rows, 2 AA attenuation profiles, '+('full field cross-check' if all(paths) else 'local subset and catalogue'))


if __name__=='__main__':
    main()
