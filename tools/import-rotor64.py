"""Build Airshift rotor tables from the supplied readable vehicle JSON and CSV."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / 'assets/motion/rotor64.json'
FRAMES = {'scout': ('MH6', 1301005), 'heavy': ('AH64', 1301002), 'transport': ('QXY35', 1301008)}
COLUMNS = ('Time', 'Value', 'InterpMode', 'ArriveTangent', 'LeaveTangent')
BASE = 'BluePrints/Vehicles/'
COMMON = ['LinearDampPC', 'AngularDampPC']
HELO = ['MaxLiftRpmPC', 'MinLiftRpmPC', 'LiftChangeSpeed', 'DownLiftChangeSpeedPC',
        'PitchBalanceThresholdPC', 'RollBalanceThresholdPC']
TILT = ['MinRpmPC', 'IdleRpmPC', 'MaxRpmPC', 'UpRpmChangeSpeedPC',
        'JetDriveModeChangeTime', 'JetDriveModeChangeTimeScalar', 'bAllowJetSpeedUp',
        'SuspMaxLiftRpmPC', 'SuspMinLiftRpmPC', 'SuspUpLiftChangeSpeedPC',
        'SuspDownLiftChangeSpeedPC', 'RollInputRate', 'UpInputRate', 'SteeringInputRate']
SKIP = ('OnGround', 'Land', 'OverShoulderCam')


def read(root):
    sources = {}
    def load(name):
        path = BASE + name + '.json'
        raw = (root / 'JSON' / path).read_bytes()
        sources[path] = hashlib.sha256(raw).hexdigest()
        return json.loads(raw.decode('utf-8-sig'))

    with (root / '曲线关键点.csv').open(encoding='utf-8-sig', newline='') as f:
        keys = {(r['资源路径'], r['对象'], r['属性路径']): r for r in csv.DictReader(f)}

    def compact(name, obj, prop, items):
        rows = []
        for i, k in enumerate(items):
            csvrow = keys[BASE + name + '.uasset', obj, prop + '.Keys[' + str(i) + ']']
            row = [k[col] for col in COLUMNS]
            if (not all(math.isfinite(a) for a in row) or k['TangentWeightMode'] != 0
                    or k['InterpMode'] not in (0, 2) or (rows and rows[-1][0] >= row[0])
                    or row != [float(csvrow[col]) for col in COLUMNS]):
                raise ValueError((name, prop, i))
            rows.append(row)
        if not rows:
            raise ValueError((name, prop))
        return rows

    frames = {}
    for aircraft, (code, vid) in FRAMES.items():
        name = code + '/BP_' + code + '_HD'
        bp = load(name)
        exports = {x['name']: x for x in bp['exports']}
        owner = 'Default__BP_' + code + '_HD_C'
        default = exports[owner]['properties']
        comp = exports['MovementComp']
        tilt = aircraft == 'transport'
        expected = 'DFMJetMovementComponent' if tilt else 'DFMHelicopterMovementComponent'
        if int(default['VehicleId']) != vid or comp['class'] != expected or '_unparsed' in str(comp['properties']):
            raise ValueError(name)
        props = comp['properties']
        curves = {}
        for key, p in props.items():
            if isinstance(p, dict) and 'EditorCurveData' in p and not key.startswith(SKIP):
                curves[key] = compact(name, 'MovementComp', key + '.EditorCurveData', p['EditorCurveData']['Keys'])
        if tilt:
            key = 'PropellerRotMaxSpeedWithRPMCurve'
            curves[key] = compact(name, owner, key + '.EditorCurveData', default[key]['EditorCurveData']['Keys'])
        else:
            external = ['UpAccelerationRatioCurvePC', 'ForwardAccelerationRatioCurvePC']
            if aircraft == 'scout':
                external.extend(axis + 'DampingCurvePC' for axis in ('Pitch', 'Roll', 'Yaw'))
            for key in external:
                path = code + '/' + key
                if '/Game/' + BASE + path not in bp['imports']:
                    raise ValueError('Wrong reference: ' + path)
                ext = next(x for x in load(path)['exports'] if x['class'] == 'CurveFloat' and x['name'] == key)
                curves[key] = compact(path, key, 'FloatCurve', ext['properties']['FloatCurve']['Keys'])
        fields = {k: props[k] for k in COMMON + (TILT if tilt else HELO)}
        if tilt and fields['bAllowJetSpeedUp'] is not False:
            raise ValueError('Unexpected transport drive')
        frames[aircraft] = dict(id=vid, code=code, fields=fields, curves=curves)
    return dict(frames=frames, sources=sources)


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    cli.add_argument('root', type=Path)
    cli.add_argument('--check', action='store_true')
    args = cli.parse_args()
    result = read(args.root)
    text = json.dumps(result, ensure_ascii=False, allow_nan=False, separators=(',', ':')) + '\n'
    if args.check:
        if text != OUT.read_text():
            raise ValueError('Export does not match embedded tables')
    else:
        OUT.write_text(text)
    for name, f in result['frames'].items():
        print(name, f['id'], len(f['curves']), 'curves', sum(map(len, f['curves'].values())), 'keys')
