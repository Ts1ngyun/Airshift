"""Read the local handoff as data and compare its flight tables with the UE runtime.

Run at the workspace root with Python 3.12. A job is immutable. --check compares
the current inputs and regenerated rows against the named job without writing.
No game install, archives, binary resources from the handoff, or external tools.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import re
import struct
import zlib

UE = Path(__file__).resolve().parents[1]
BASELINE = 'Saved/Versions/Airshift-0.1.0/'
PACK = UE.parent / 'ASUE'
SIM = 'Source/Airshift/Sim/'
MOTION = 'Project/assets/motion/'
F16 = 'Data/Flight16/'
F45 = F16 + 'F45A/'
BP = 'Data/64/JSON/BluePrints/Vehicles/'
FRAMES = {'jet': 1301007, 'scout': 1301005, 'heavy': 1301002, 'transport': 1301008}
CODES = {'scout': 'MH6', 'heavy': 'AH64', 'transport': 'QXY35'}
AXES = {'Up': 'Pitch', 'Steering': 'Yaw', 'Roll': 'Roll'}
FIVE = ('input_value', 'output_value', 'interp_code', 'arrive_tangent', 'leave_tangent')
UE_FIVE = ('Time', 'Value', 'InterpMode', 'ArriveTangent', 'LeaveTangent')
MOTION_INPUTS = ('jet-cruise16', 'rotor64', 'client210', 'client212', 'flight206')


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def compact(value):
    return json.dumps(value, ensure_ascii=False, separators=(',', ':'), allow_nan=False)


def parse_value(text):
    try:
        return json.loads(text)
    except ValueError:
        return text


def is_curve(x):
    return isinstance(x, list) and bool(x) and isinstance(x[0], list)


def flatten(x):
    if isinstance(x, list):
        for row in x:
            yield from flatten(row)
    else:
        yield x


def compare(ref, actual):
    if actual is None:
        return 'missing', ''
    if ref == actual:
        return 'identical', 0
    if is_curve(ref) and is_curve(actual) and len(ref) == len(actual):
        if any(a[2] != b[2] for a, b in zip(ref, actual)):
            return 'interpolation differs', ''
    elif not (isinstance(ref, (int, float)) and isinstance(actual, (int, float))):
        return 'different', ''
    diff = max(abs(a - b) for a, b in zip(flatten(ref), flatten(actual), strict=True))
    return ('rounded' if diff <= 5.01e-7 else 'different'), diff


def unpack_runtime(data):
    """Decode the simulator's own ASCF output independently of Tools/flight.py."""
    magic, size, checksum = struct.unpack_from('<8sII', data)
    if magic != b'ASCF0002' or len(data) - 16 != size or zlib.adler32(data[16:]) != checksum:
        raise ValueError('Bad runtime flight table header or checksum')
    pos = 16
    out = {}
    for frame in FRAMES:
        count, = struct.unpack_from('<I', data, pos)
        pos += 4
        out[frame] = tab = {}
        for _ in range(count):
            length, n = struct.unpack_from('<BB', data, pos)
            pos += 2
            key = data[pos:pos + length].decode('ascii')
            pos += length
            if key in tab or not key or n > 32:
                raise ValueError(f'Bad flight record {frame}/{key}')
            if n:
                value = [list(struct.unpack_from('<5d', data, pos + i * 40)) for i in range(n)]
                pos += n * 40
                if any(row[2] not in (0, 2) for row in value) or any(
                        b[0] < a[0] for a, b in zip(value, value[1:])):
                    raise ValueError(f'Invalid runtime knots {frame}/{key}')
            else:
                value, = struct.unpack_from('<d', data, pos)
                pos += 8
            if not all(math.isfinite(v) for v in flatten(value)):
                raise ValueError(f'Invalid runtime value {frame}/{key}')
            tab[key] = value
    if pos != len(data):
        raise ValueError('Unconsumed bytes in flight table')
    return out


class Archive:
    def __init__(self):
        self.inputs = {}
        self.expected = {}
        self.sources = {}
        index = self.csv('Index/Data.csv')
        for row in index:
            name = row['本包路径']
            if name.startswith(('Data/Flight16/', 'Data/Flight21/', 'Data/Flight02/', 'Data/Pad/')):
                self.expected[name] = row['SHA256']

    def take(self, name, local=False):
        if local and name != 'Tools/flight_audit.py':
            name = BASELINE + name
        root = UE if local else PACK
        path = (root / name).resolve(strict=True)
        if not path.is_relative_to(root.resolve()) or '\\' in name or '..' in Path(name).parts:
            raise ValueError(name)
        if not local:
            valid = (
                name.startswith(('Ready/Flight/', 'Index/', 'Data/Flight16/', 'Data/Flight21/',
                                 'Data/Flight02/', 'Data/Pad/', BP, MOTION))
                and path.suffix in ('.csv', '.json')
            ) or (name.startswith('Project/src/') and path.suffix == '.js')
            if not valid:
                raise ValueError(name)
        raw = path.read_bytes()
        sha = digest(raw)
        expected = self.expected.get(name)
        if expected and expected != sha:
            raise ValueError(f'Static reference digest mismatch {name}')
        ident = f'{root.name}/{name}'
        record = dict(path=ident, size=len(raw), sha256=sha, check=self.sources.get(name, 'index')
                      if expected else 'measured')
        if self.inputs.setdefault(ident, record) != record:
            raise ValueError(f'Input changed while auditing {ident}')
        return raw

    def csv(self, name):
        return list(csv.DictReader(io.StringIO(self.take(name).decode('utf-8-sig'))))

    def json(self, name):
        return json.loads(self.take(name))

    def text(self, name, local=False):
        return self.take(name, local).decode('utf-8-sig')


def reader_lines(cpp, key):
    """References in Jet.cpp, including Profile::prepare's axis concatenation.

    A matching token means a candidate consumer, not an executed branch.
    """
    patterns = {f'"{key}"'}
    for axis in AXES.values():
        if axis not in key:
            continue
        if key.startswith(axis + 'DampingWithReverse' + axis + 'AngularVel'):
            patterns.add('curve(reverse+"' + key.split('AngularVel')[-1] + '")')
        if key.count(axis) == 1:
            prefix, suffix = key.split(axis)
            patterns.add((f'"{prefix}"+' if prefix else '') + 'axis' +
                         (f'+"{suffix}"' if suffix else ''))
    return '|'.join(str(i) for i, line in enumerate(cpp, 1) if any(token in line for token in patterns))


def role(frame, key, cpp):
    ref = reader_lines(cpp, key)
    if not ref:
        return 'no reference found'
    if frame in ('jet', 'transport') and key == 'follow':
        return 'rotor branch only'
    if frame in ('scout', 'heavy') and key in ('drag', 'pitch', 'yaw', 'roll'):
        if key == 'drag':
            return 'wing branch only'
        if key == 'roll':
            return 'roll returns before pointer'
    if frame == 'jet' and key in ('roll', 'wingRoll'):
        return 'roll returns before pointer'
    if frame == 'transport':
        if 'OverShoulder' in key and 'pilot||kind==transport?' in ''.join(cpp):
            return 'shoulder output not displayed'
        if key == 'PropellerRotMaxSpeedWithRPMCurve':
            return 'rotor phase state only'
        if key == 'extra':
            return 'jet branch only'
    return 'source reference'


def camera_key(frame, path):
    if path.endswith('.InterpolateSpeed'):
        return 'speed_' + path.split('.')[0]
    if path.startswith('Jet') and path.endswith('LerpSpeed'):
        return 'speed_' + path[3:-len('LerpSpeed')]
    return path


def knot_rows(rows, names):
    return [[float(row[k]) for k in names] for row in rows]


def infer_domain(key, frame):
    """C++ lookup input conventions. These are not original client unit claims."""
    wing = frame in ('jet', 'transport') and not key.startswith('Susp')
    if key.startswith(('Jet', 'SpeedUpCameraShake', 'SpeedUpExtra', 'Spring')):
        return 'camera or view'
    if key in ('RpmAccelerationCurvePC', 'PropellerRotMaxSpeedWithRPMCurve'):
        return 'rpm'
    if key.endswith('LiftAccelerationCurvePC'):
        return 'km/h' if wing else 'lift rpm'
    if 'AccelerationRatioCurvePC' in key:
        return 'degrees from dot' if key.startswith('Susp') else 'signed dot'
    if 'AccelerationScalarCurvePC' in key:
        return 'angle magnitude, degrees'
    if 'LinearVelocityRatioWithInputCurvePCW' in key:
        return 'positive up dot'
    if 'LinearVelocity' in key:
        return 'km/h' if wing else 'cm/s'
    if 'MouseInput' in key:
        return 'normalized mouse rate or correction'
    if 'BalanceAcceleration' in key:
        return 'absolute degrees'
    if 'WithVelocityCurve' in key or 'WithForwardSpeed' in key:
        return 'axial km/h'
    if 'WithZAngle' in key or 'WithUpVector' in key or 'WithForwardVector' in key:
        return 'degrees from dot'
    if 'DampingWithReverse' in key and 'Scalar' in key:
        return 'absolute stick'
    if wing and key in (f'{axis}AccelerationCurvePC' for axis in AXES.values()):
        return 'axial km/h'
    if key.startswith('ControlCam'):
        return 'scaled pointer delta'
    if key.startswith('Movement') or any(x in key for x in ('VelocityDamping', 'DampingCurvePC',
            'AngularVel', 'AccelerationCurvePC', 'DampingWhenStop')):
        return 'angular speed magnitude, degrees/s'
    return 'camera or view'


class Audit:
    def __init__(self):
        self.a = a = Archive()
        self.packed = unpack_runtime(a.take('Content/Flight/curves.dat', True))
        self.cpp = a.text(SIM + 'Jet.cpp', True).splitlines()
        for name in ('Tools/flight.py', 'Tools/flight_audit.py', SIM + 'Jet.h', SIM + 'RangeSession.cpp',
                     SIM + 'FlightModels.cpp', 'Tests/TestJet.cpp'):
            a.take(name, True)
        for name in ('flight', 'jet-energy', 'jet-cruise', 'jet-motion', 'jet-camera',
                     'rotor64', 'flight-comparison', 'camera212', 'client210'):
            a.take(f'Project/src/{name}.js')
        self.motion = {n: a.json(MOTION + n + '.json') for n in MOTION_INPUTS}
        self.by_id = {str(v): k for k, v in FRAMES.items()}
        self.project = {}
        self.fields = []
        self.curves = []
        self.keys = []
        self.raw = defaultdict(list)
        self.cam_paths = {}
        self.direct_refs = []
        self.static_index = {}
        self.outputs = {}

    def project_values(self):
        motion = self.motion
        craft = self.a.json('Ready/Flight/Practice.json')['craft']
        if motion['client210']['frames'] != FRAMES:
            raise ValueError('Vehicle id mismatch')
        for rel, expected in motion['rotor64']['sources'].items():
            path = 'Data/64/JSON/' + rel
            if not path.startswith(BP) or not path.endswith('.json'):
                raise ValueError(rel)
            self.a.expected[path] = expected
            self.a.sources[path] = 'rotor64.sources'
        for frame in FRAMES:
            plane = frame == 'jet'
            mf = 'jet-cruise16' if plane else 'rotor64'
            source = motion[mf] if plane else motion[mf]['frames'][frame]
            if not plane and source['id'] != FRAMES[frame]:
                raise ValueError(frame)

            def insert(key, value, name, field, label, overwrite=True):
                path = 'Ready/Flight/Practice.json' if name == 'Practice' else MOTION + name + '.json'
                if overwrite or (frame, key) not in self.project:
                    self.project[frame, key] = (value, path, field, label)

            for key, value in craft[frame].items():
                if key == 'wing':
                    for i, axis in enumerate(('Pitch', 'Roll', 'Yaw')):
                        insert('wing' + axis, value[i], 'Practice', f'craft.{frame}.wing[{i}]', 'training')
                elif isinstance(value, (float, int)):
                    insert(key, value, 'Practice', f'craft.{frame}.{key}', 'training')
            for key, value in source['fields'].items():
                if isinstance(value, dict):
                    axis = AXES[key.removesuffix('InputRate')]
                    for k, x in value.items():
                        insert(axis + k.removesuffix('Rate'), x, mf, f'fields.{key}.{k}', 'component')
                else:
                    insert(key, value, mf, 'fields.' + key, 'component')
            if plane:
                for k, pair in source['rates'].items():
                    for i, rate in enumerate(('Rise', 'Fall')):
                        insert(AXES[k] + rate, pair[i], mf, f'rates.{k}[{i}]', 'component')
            for key, curve in source['curves'].items():
                insert(key, curve, mf, 'curves.' + key, 'movement or spring')
            if frame in ('scout', 'heavy'):
                for key, curve in motion['client210']['curves'].items():
                    insert(key, curve, 'client210', 'curves.' + key, 'shared project curve', False)
            optics = source if plane else motion['client212']['optics'][frame]
            cam = 'camera' if plane else 'curves'
            for key, curve in optics[cam].items():
                insert(key, curve, mf if plane else 'client212', cam + '.' + key, 'camera')
            for key, speed in optics['speeds'].items():
                target = key.removeprefix('Jet') if frame == 'transport' else key
                insert('speed_' + target, speed, mf if plane else 'client212', 'speeds.' + key, 'camera')

    def source_link(self, frame, name, value):
        src = self.project.get((frame, name))
        packed = self.packed[frame].get(name)
        ret = dict(project=src[1] if src else '', projected=compare(value, src[0] if src else None)[0])
        status, gap = compare(value, packed)
        ret.update(runtime=status, max_delta=gap,
                   ref=role(frame, name, self.cpp) if packed is not None else '',
                   jet_cpp_lines=reader_lines(self.cpp, name) if packed is not None else '')
        return ret

    def field(self, frame, category, key, value, source, locator, target=None):
        target = target or key
        row = dict(frame=frame, group=category, key=key, name=target, raw=compact(value),
                   source=source, locator=locator)
        row.update(self.source_link(frame, target, value))
        self.fields.append(row)
        self.static_index.setdefault((frame, target), row)

    def curve(self, frame, category, name, values, source, locator, *, orders=None, valid=None, weighted=False):
        if not values:
            return
        if any(b[0] < a[0] for a, b in zip(values, values[1:])):
            raise ValueError(f'Descending key order {frame}/{name} at {source}')
        runtime = self.packed[frame].get(name)
        row = dict(frame=frame, group=category, name=name, points=len(values),
                   x_min=values[0][0], x_max=values[-1][0], y_min=min(k[1] for k in values),
                   y_max=max(k[1] for k in values), orders=compact(orders) if orders else '',
                   orders_valid=valid, weighted=weighted, duplicate_x=len({k[0] for k in values}) != len(values),
                   source=source, locator=locator)
        row.update(self.source_link(frame, name, values))
        row['policy'] = ('quarantine' if valid is False else 'reference_only') if category == 'F45A component' else ''
        row['sim_lookup'] = infer_domain(name, frame) if runtime is not None else ''
        self.curves.append(row)
        self.raw[frame, name].append((category, values))
        self.static_index.setdefault((frame, name), row)
        for i, (x, y, interp, arrive, leave) in enumerate(values):
            self.keys.append(dict(frame=frame, group=category, name=name, index=i, x=x, y=y,
                                  interp=int(interp), arrive=arrive, leave=leave, source=source, locator=locator))

    def jet(self):
        path = F45 + 'curves/all-curves.json'
        curve_data = self.a.json(path)
        check = defaultdict(list)
        for r in self.a.csv(F45 + 'curves/all-keys.csv'):
            check[r['curve_id']].append(r)
        self.anomalies = self.a.csv(F45 + 'curves/anomalies.csv')
        self.meta = self.a.json(F16 + 'airshift-data.json')
        if self.meta['runtime_verified'] or self.motion['jet-cruise16']['runtimeVerified']:
            raise ValueError('New source verification state, review manually')
        for item in curve_data:
            name = item['curve_id']
            if item['use'] != ('reference_only' if item['orders_valid'] else 'quarantine'):
                raise ValueError('Updated reference status ' + name)
            if any(item[key] is not None for key in ('input_unit', 'output_unit', 'native_consumer')):
                raise ValueError('Updated unit information ' + name)
            values = knot_rows(item['keys'], FIVE)
            if knot_rows(check[name], FIVE) != values or len(values) != item['key_count']:
                raise ValueError('F45A JSON/CSV mismatch ' + name)
            self.curve('jet', 'F45A component', name, values, path, f"{item['owner']}@{item['offset']}",
                       orders=item['orders'], valid=item['orders_valid'],
                       weighted=any(x['tangent_weight_mode_code'] for x in item['keys']))
        if len(curve_data) != len(check):
            raise ValueError('F45A extra CSV rows')
        path = F45 + 'settings/component-fields.csv'
        for row in self.a.csv(path):
            self.field('jet', 'component', row['field'], parse_value(row['raw']),
                       path, row['owner'] + '@' + row['offset'])
        path = F45 + 'settings/configuration-dictionary.csv'
        for row in self.a.csv(path):
            name = row['name']
            if name.startswith('MovementComp.') and name.endswith('InputRate'):
                axis = AXES[name[13:-len('InputRate')]]
                rates = json.loads(row['value'])
                for side in ('Rise', 'Fall'):
                    self.field('jet', 'axis rate', name + '.' + side, rates[side.lower() + '_rate'],
                               path, row['id'], axis + side)
            elif re.search(r'FPPFreeCam|bDefaultFPP|bEnableOverShoulder|DriveMode|JetInputMode', name):
                self.field('jet', 'control metadata', name, parse_value(row['value']), path, row['id'])

    def rotor(self):
        for frame, code in CODES.items():
            path = f'{BP}{code}/BP_{code}_HD.json'
            exports = self.a.json(path)['exports']
            for item in exports:
                owner = item['class']
                is_cdo = owner == f'BP_{code}_HD_C'
                if not (is_cdo or owner in ('DFMHelicopterMovementComponent', 'DFMJetMovementComponent',
                         'DFMHelicopterSpringComponent', 'DFMJetSpringComponent', 'DFJetAdvancedPhysicsComponent')):
                    continue
                for key, value in item['properties'].items():
                    if is_cdo and not re.match('MinRotSpeed|PropellerRotMax|(?:Susp)?LandingGearRetract', key):
                        continue
                    if key == 'WheelSetups' or isinstance(value, list):
                        continue
                    if isinstance(value, str) and ('Curve' in key or 'ForceCurve' in value):
                        target = value
                        which = f'{BP}{code}/{target}.json'
                        where = self.project.get((frame, target))
                        if which in self.a.expected:
                            properties = next(x['properties'] for x in self.a.json(which)['exports']
                                              if x['class'] == 'CurveFloat')
                            records = properties['FloatCurve']['Keys']
                            self.curve(frame, 'local reference', target, knot_rows(records, UE_FIVE),
                                       which, owner + '.' + key,
                                       weighted=any(r['TangentWeightMode'] for r in records))
                        self.direct_refs.append(dict(frame=frame, field=key, object=target, parent=path,
                             static=which if which in self.a.expected else '',
                             project=where[1] if where else '', packed=target in self.packed[frame]))
                    elif isinstance(value, dict) and 'EditorCurveData' in value:
                        body = value['EditorCurveData']
                        parts = body.get('Keys', [])
                        self.curve(frame, 'HD component', key, knot_rows(parts, UE_FIVE), path,
                                   owner + '.' + key, orders=body.get('Orders'),
                                   weighted=any(k['TangentWeightMode'] for k in parts))
                    elif key.endswith('InputRate') and isinstance(value, dict):
                        axis = AXES[key.removesuffix('InputRate')]
                        for k, v in value.items():
                            self.field(frame, 'axis rate', key + '.' + k, v, path, owner, axis + k.removesuffix('Rate'))
                    elif not isinstance(value, str) or key == 'DefaultDriveMode':
                        self.field(frame, 'component', key, value, path, owner)
        path = F16 + 'vehicles/physics.csv'
        for row in self.a.csv(path):
            if row['field'] not in ('RowDescription', 'VehicleId'):
                self.field(self.by_id[row['vehicle']], 'contact table', row['field'],
                           parse_value(row['value']), path, row['offset'])

    def camera(self):
        groups = defaultdict(list)
        path = F16 + 'camera/keys.csv'
        for row in self.a.csv(path):
            groups[row['vehicle'], row['path']].append(row)
        slots = {(r['vehicle'], r['path']): r for r in self.a.csv(F16 + 'camera/slots.csv')}
        for (vehicle, field), records in groups.items():
            slot = slots[vehicle, field]
            if len(records) != int(slot['points']):
                raise ValueError(f'Camera slot mismatch {vehicle}/{field}')
            frame = self.by_id[vehicle]
            name = field.split('.')[0]
            self.curve(frame, 'camera table', name, knot_rows(records, ('x', 'y', 'interp', 'arrive', 'leave')),
                       path, field + '@' + slot['offset'], orders=parse_value(slot['orders']),
                       weighted=any(int(k['weight_mode']) for k in records))
            self.cam_paths[frame, name] = field
        path = F16 + 'camera/fields.csv'
        for rec in self.a.csv(path):
            key = rec['path']
            if key == 'VehicleId' or key == 'RowDescription':
                continue
            if '.' in key and not key.endswith('.InterpolateSpeed') and not key.startswith('JetCamParams.'):
                continue
            frame = self.by_id[rec['vehicle']]
            self.field(frame, 'camera table', key, parse_value(rec['value']), path, rec['offset'],
                       camera_key(frame, key))

    def observations(self):
        rows = []
        path = 'Ready/Flight/JetReplay.json'
        replay = self.a.json(path)
        for run in replay['jetRuns']:
            samples = run['samples']
            rows.append(dict(frame='jet', track=run['name'], from_sec=run['from'], rows=len(samples),
                             channels='reticle Y in 1080p pixels', hz='irregular', step='', source=path,
                             controls=compact(run['buttons']), prepared_for_replay=True,
                             first=samples[0][1], last=samples[-1][1]))
        roll_path = 'Project/src/jet-reference.js'
        match = re.search(r'const rollDegrees=\[([0-9.,\s+\-]+)\]', self.a.text(roll_path))
        if not match:
            raise ValueError('Roll series absent')
        roll = [float(x) for x in match[1].split(',')]
        rows.append(dict(frame='jet', track='rollDegrees', from_sec='', rows=len(roll),
                         channels='unwrapped roll deg', hz=10, step=1, source=roll_path, controls='',
                         prepared_for_replay=True, first=roll[0], last=roll[-1]))
        desc = {'seat': 'yaw pitch roll deg, pitch proxy', 'check': 'yaw deg',
                'roll': 'unwrapped roll deg', 'jet': 'heading deg',
                'heavyTaps': 'yaw pitch roll deg, pitch proxy', 'heavyRoll': 'roll deg',
                'drift': 'legacy horizontal vx,vz m/s then pitch bank yaw deg'}
        for series, records in self.motion['flight206'].items():
            many = isinstance(records, list)
            for index, obj in enumerate(records if many else [records]):
                values = obj['rows']
                frame = obj.get('frame') or ('jet' if series == 'jet' else
                                            'heavy' if series.startswith('heavy') else 'scout')
                track = f'{series}[{index}]' if many else series
                # flight-comparison.js samples the scout roll via i/20. Its
                # 60 Hz is the key-span frequency, not the observation rate.
                stride = obj['hz'] / 20 if series == 'roll' else obj.get('step', 1)
                keys = obj.get('keys', {})
                if series == 'roll':
                    keys = {'W': [[0, (len(values) - 1) * stride + 1]], 'E': [[0, obj['frames']]]}
                rows.append(dict(frame=frame, track=track, from_sec=obj['fromSec'], rows=len(values),
                                 channels=desc[series], hz=obj['hz'], step=stride,
                                 source=MOTION + 'flight206.json', controls=compact(keys),
                                 prepared_for_replay=series == 'jet',
                                 first=compact(values[0]), last=compact(values[-1])))
        self.outputs['observations.csv'] = rows

    def controls(self):
        bindings = self.a.json(F16 + 'controls/keyboard.json')
        ready = self.a.json('Ready/Flight/Keymaps.json')
        names = {'ThrottleUp': 'KeyW', 'ThrottleDown': 'KeyS', 'PitchUp': 'ArrowDown',
                 'PitchDown': 'ArrowUp', 'YawLeft': 'KeyA', 'YawRight': 'KeyD',
                 'RollLeft': 'KeyQ', 'RollRight': 'KeyE', 'JetDriveModeChange': 'KeyZ',
                 'VehicleSpeedup': 'ShiftLeft', 'VehicleBlanceAssist': 'Balance'}
        rows = []
        for axis, (key, scale, line) in bindings['axes'].items():
            rows.append(dict(type='axis', action=axis, defaults=f'{key} * {scale}', local_line=line,
                             diff_group_a='', diff_group_b='', pc='', kiana='', active_profile=''))
        for r in bindings['bindings']:
            name = r['action']
            key = names.get(name.removeprefix('Air').removeprefix('Heli'))
            rows.append(dict(type='action', action=name, defaults=compact([r['primary'], r['secondary']]),
                             local_line=compact(r['local_keys_lines']), diff_group_a=compact(r['diff_0']),
                             diff_group_b=compact(next(v for k, v in r.items() if k.startswith('diff_8'))),
                             pc=compact(ready['PC'].get(key)) if key else '',
                             kiana=compact(ready['Kiana'].get(key)) if key else '',
                             active_profile=r['active_group']))
        self.outputs['bindings.csv'] = rows
        self.outputs['sensitivity.csv'] = self.a.csv(F16 + 'controls/sensitivity-layers.csv')
        self.outputs['control_metadata.csv'] = [
            {k: row[k] for k in ('vehicle_id', 'status', 'active_pc_input_mode', 'axis_units',
                                 'active_camera_profile', 'final_sensitivity', 'default_inheritance_override_order')}
            for row in self.a.csv('Data/Flight21/C-vehicle-control-audit.csv')]

    def runtime_rows(self):
        rows = []
        names = set(self.project)
        names.update((frame, k) for frame, data in self.packed.items() for k in data)
        for frame, key in sorted(names):
            packed = self.packed[frame].get(key)
            val, source, field, label = self.project.get((frame, key), (None, '', '', 'not in motion pack'))
            if not source:
                val = packed
            status, diff = compare(val, packed) if source else ('new runtime record', '')
            static = self.static_index.get((frame, key))
            lines = reader_lines(self.cpp, key) if packed is not None else ''
            info = role(frame, key, self.cpp) if packed is not None else ''
            rows.append(dict(frame=frame, name=key, kind=label,
                             mode='curve' if is_curve(val) else 'field',
                             project=source, locator=field, status=status, max_delta=diff,
                             source_values=compact(val), runtime_values=compact(packed) if packed is not None else '',
                             static=static['source'] if static else '',
                             static_to_runtime=static['runtime'] if static else '',
                             jet_cpp_lines=lines, ref=info,
                             sim_lookup=infer_domain(key, frame) if packed is not None and is_curve(val) else ''))
        self.outputs['runtime.csv'] = rows

    def comparisons(self):
        rows = []
        for (frame, name), data in sorted(self.raw.items()):
            if frame != 'jet' or ('transport', name) not in self.raw:
                continue
            group, original = data[0]
            _, other = self.raw['transport', name][0]
            status, delta = compare(original, other)
            rows.append(dict(name=name, family='Susp' if name.startswith('Susp') else group,
                             jet=compact(original), transport=compact(other), comparison=status, max_delta=delta,
                             jet_reference=self.static_index['jet', name]['source'],
                             transport_reference=self.static_index['transport', name]['source']))
        self.outputs['jet_transport.csv'] = rows


    def summary(self):
        records = self.outputs['runtime.csv']
        counts = []
        for frame, vehicle in FRAMES.items():
            current = self.packed[frame]
            static = [r for r in self.curves if r['frame'] == frame]
            cam = [r for r in static if r['group'] == 'camera table']
            body = [r for r in static if r['group'] != 'camera table']
            active = [r for r in records if r['frame'] == frame and r['status'] != 'missing']
            if not all(r['status'] == 'identical' for r in active) or len(active) != len(current):
                raise ValueError('Runtime vs handoff mismatch ' + frame)
            if any(r['runtime'] not in ('missing', 'rounded', 'identical') for r in static):
                raise ValueError('Unexpected static mismatch ' + frame)
            counts.append(dict(frame=frame, vehicle_id=vehicle, records=len(current),
                          curves=sum(is_curve(v) for v in current.values()),
                          knots=sum(len(v) for v in current.values() if is_curve(v)),
                          body_static=len(body), body_exact=sum(r['runtime'] == 'identical' for r in body),
                          camera_static=len(cam), camera_exact=sum(r['runtime'] == 'identical' for r in cam),
                          camera_rounded=sum(r['runtime'] == 'rounded' for r in cam),
                          shared_project=sum(r['kind'] == 'shared project curve' for r in active),
                          practice_values=sum(r['kind'] == 'training' for r in active)))
        self.outputs['frames.csv'] = counts
        return {'simulator': BASELINE.rstrip('/'), 'handoff_version': self.meta['version'],
                'client_runtime_verified': self.meta['runtime_verified'],
                'coverage': counts, 'archived_runtime_equal_to_pack': True,
                'units': 'simulator conventions only, no original engine unit claims',
                'reference_qualification': 'comparison uses time, value, interpolation, arrive, leave only',
                'isolated': [row['curve_id'] for row in self.anomalies],
                'comparison_scope': 'Jet.cpp references are textual candidates, not execution traces',
                'missing_means': 'absent as a named value in ASCF0002, not proof of missing behavior'}

    def run(self):
        self.project_values()
        self.jet()
        self.rotor()
        self.camera()
        self.controls()
        self.observations()
        self.runtime_rows()
        self.comparisons()
        self.outputs.update({'curves.csv': self.curves, 'points.csv': self.keys, 'fields.csv': self.fields,
                             'curve_links.csv': self.direct_refs})
        self.outputs['vehicle_map.csv'] = [{k: row[k] for k in
                  ('vehicle', 'model', 'vehicle_class', 'movement_export', 'bEnableToLockCamera',
                   'bEnableFPPFreeCamera', 'bEnableOverShoulderCamera', 'OverShoulderCameraZoomRate',
                   'camera_nonempty', 'camera_points', 'binding_status')}
                  for row in self.a.csv(F16 + 'vehicles/vehicle-map.csv')]
        self.outputs['open_questions.csv'] = self.a.csv(F45 + 'verification/unresolved-questions.csv')
        self.outputs['conflicts.csv'] = self.a.csv(F45 + 'settings/configuration-conflicts.csv')
        earlier = self.a.json('Data/Flight02/flight.json')
        if earlier['verifiedBindingCount'] or earlier['confirmedVehicleParameters']:
            raise ValueError('Additional verified static data, review source scope')
        self.outputs['shared_metadata.csv'] = [
            dict(object=row['object'], payload_status=row['payload_status'], baseline=row['version_baseline'],
                 input_unit=row['input_unit'], output_unit=row['output_unit'], owner_binding=row['owner_binding'])
            for row in self.a.csv('Data/Flight21/AB-curve-audit.csv')]
        self.a.take(F16 + 'controls/sensitivity.csv')
        self.a.take(F16 + 'controls/input-overrides.json')
        self.a.take('Data/Pad/flight.json')
        summary = self.summary()
        self.outputs['inputs.csv'] = [self.a.inputs[k] for k in sorted(self.a.inputs)]
        payload = {name: format_csv(rows) for name, rows in self.outputs.items()}
        summary['outputs'] = {k: {'rows': len(self.outputs[k]), 'sha256': digest(raw)}
                              for k, raw in sorted(payload.items())}
        payload['summary.json'] = (json.dumps(summary, ensure_ascii=False, indent=2) + '\n').encode('utf-8')
        return payload


def format_csv(rows):
    buf = io.StringIO(newline='')
    out = csv.DictWriter(buf, list(rows[0]), lineterminator='\n')
    out.writeheader()
    out.writerows(rows)
    return buf.getvalue().encode('utf-8-sig')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--job', required=True, help='new run name under AirshiftUE/Reports/reference')
    parser.add_argument('--check', action='store_true', help='verify the named job, no output files')
    args = parser.parse_args()
    if not re.fullmatch(r'flight-[A-Za-z0-9][A-Za-z0-9_-]{0,64}', args.job):
        parser.error('Choose a job name starting with flight-')
    root = UE / 'Reports/reference'
    out = root / args.job
    if not out.resolve().is_relative_to(root.resolve()) or not root.resolve().is_relative_to(UE):
        raise ValueError('Invalid report location')
    if out.exists() and not args.check:
        parser.error('Existing job, use --check or a new job name')
    payload = Audit().run()
    if args.check:
        for name, raw in payload.items():
            if (out / name).read_bytes() != raw:
                raise ValueError('Regenerated file differs: ' + name)
    else:
        out.mkdir(parents=True, exist_ok=False)
        for name, raw in payload.items():
            with (out / name).open('xb') as stream:
                stream.write(raw)
    print('Airshift 0.1.0 flight audit', 'verified' if args.check else 'written', out, len(payload), 'files')


if __name__ == '__main__':
    main()
