"""Cross-check the in-game AH collective with the provided offline JSON.
Read only. Given --ah64 and --shared, compare the movement component and
the referenced external curve directly, without using an intermediate CSV.
Without them, verify the shipped table against the handoff in ASUE/Project.
"""
from pathlib import Path
import argparse
import csv
import hashlib
import io
import json
import struct
import zlib

root = Path(__file__).resolve().parents[2]
component_fields = ('MinLiftRpmPC','MaxLiftRpmPC','LiftChangeSpeed','DownLiftChangeSpeedPC','LinearDampPC')
curves = ('LinearVelocityWithInputCurvePCW','LinearVelocityWithInputCurvePCS',
          'LinearVelocityRatioWithInputCurvePCW','NormalLinearVelocityDampingCurveZPC',
          'UpAccelerationRatioCurvePC','LiftAccelerationCurvePC')

def read_rows(path):
    raw = path.read_bytes()
    tag, n, crc = struct.unpack_from('<8sII', raw)
    if tag != b'ASCF0005' or n != len(raw)-16 or zlib.adler32(raw[16:]) != crc:
        raise ValueError('Bad flight data')
    f = io.BytesIO(raw[16:])
    profiles = []
    for _ in range(4):
        count, = struct.unpack('<I', f.read(4))
        profile = {}
        for _ in range(count):
            size, points = struct.unpack('<BB', f.read(2))
            key = f.read(size).decode('ascii')
            if key in profile:
                raise ValueError('Duplicate in flight data: '+key)
            profile[key] = ([list(struct.unpack('<5d', f.read(40))) for _ in range(points)]
                            if points else struct.unpack('<d', f.read(8))[0])
        profiles.append(profile)
    if f.read(1):
        raise ValueError('Trailing bytes')
    return profiles[2]

def points(value):
    columns = ('Time','Value','InterpMode','ArriveTangent','LeaveTangent')
    return [[k[name] for name in columns] for k in value['Keys']]

def raw_components(directory, shared):
    def export(file, cls):
        entries = json.loads((directory/file).read_bytes())['exports']
        result, = [o for o in entries if o['class'] == cls]
        return result['properties']
    movement = export('BP_AH64_HD.json', 'DFMHelicopterMovementComponent')
    values = {key:movement[key] for key in component_fields}
    for key in curves[:-2]:
        values[key] = points(movement[key]['EditorCurveData'])
    ratio, lift = curves[-2:]
    if movement[ratio] != ratio or movement[lift] != lift:
        raise ValueError('Different rotor profile')
    values[ratio] = points(export(ratio+'.json','CurveFloat')['FloatCurve'])
    binding = json.loads(shared.read_bytes())[lift]
    if binding['path'] != '/Game/BluePrints/Vehicles/BlackHawk/'+lift:
        raise ValueError('Unexpected external curve')
    values[lift] = points(binding)
    return values

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--ah64', type=Path)
    p.add_argument('--shared', type=Path)
    p.add_argument('--out', type=Path)
    p.add_argument('--dat', type=Path, default=root/'Content/Flight/curves.dat')
    a = p.parse_args()
    if bool(a.ah64) != bool(a.shared):
        p.error('Specify both --ah64 and --shared or neither')
    raw = raw_components(a.ah64,a.shared) if a.ah64 else None
    motion = root.parent/'ASUE/Project/assets/motion'
    heavy = json.loads((motion/'rotor64.json').read_bytes())['frames']['heavy']
    stored = {**heavy['fields'], **heavy['curves']}
    stored[curves[-1]] = json.loads((motion/'client210.json').read_bytes())['curves'][curves[-1]]
    package = read_rows(a.dat)
    log = io.StringIO()
    report = csv.writer(log)
    report.writerow(('field','source','value_or_knots','components_checked','source_match','runtime_match'))
    total = 0
    for key in component_fields+curves:
        origin = 'BlackHawk' if key==curves[-1] else 'AH64'
        expected = (raw if raw else stored)[key]
        if stored[key] != expected or package[key] != expected:
            raise ValueError(f'{key} differs between source, handoff and runtime')
        num = len(expected)*5 if isinstance(expected,list) else 1
        total += num
        report.writerow((key,origin,json.dumps(expected,separators=(',',':')),num,
                         'yes' if raw else 'handoff only','yes'))
    if a.out:
        a.out.parent.mkdir(exist_ok=True, parents=True)
        a.out.write_text(log.getvalue(),encoding='utf-8-sig')
    print('curves.dat SHA-256',hashlib.sha256(a.dat.read_bytes()).hexdigest())
    print('PASS AH collective:',len(component_fields),'fields,',len(curves),
          'curves,',total,'numbers;', 'original JSON + handoff + runtime' if raw else 'handoff + runtime')
if __name__ == '__main__':
    main()
