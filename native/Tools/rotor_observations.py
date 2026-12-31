"""Prepare four rotor replay families using only the handed-off flight206.json.

Input ticks are 120 Hz, key intervals are half open, and measurements are in a
separate stream. The exporter never imports a solver or executes the JS project.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT.parent / 'ASUE/Project/assets/motion/flight206.json'
HZ = 120
FAMILIES = ('roll', 'keys', 'heavyRoll', 'drift')


def check(ok, label):
    if not ok:
        raise ValueError(label)


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def tracks(d):
    yield 'roll', 'roll', 'scout', d['roll']
    for name in ('seat', 'check', 'heavyTaps'):
        item = d[name]
        yield 'keys', name, item.get('frame', 'scout'), item
    for i, item in enumerate(d['heavyRoll']):
        yield 'heavyRoll', 'heavyRoll' + str(i), 'heavy', item
    for i, item in enumerate(d['drift']):
        yield 'drift', 'drift' + str(i), item['frame'], item


def prepare():
    raw = SOURCE.read_bytes()
    data = json.loads(raw)
    lines = []
    runs = []

    def emit(*values):
        lines.append('\t'.join(map(str, values)))

    emit('ASROTOR', 1, HZ)
    for family, name, frame, obj in tracks(data):
        samples = obj['rows']
        fps = obj['hz']
        check(frame in ('scout', 'heavy') and fps in (15, 60) and HZ % fps == 0, name)
        # The legacy comparison clocks roll observations at i / 20. The 60 Hz
        # frequency in that record belongs to the E hold's frame count.
        stride = HZ // 20 if family == 'roll' else (HZ // fps) * obj.get('step', 1)
        pilot = obj.get('seat', family == 'roll')
        width = 5 if family == 'drift' else 3 if family == 'keys' and pilot else 1
        check(1 < len(samples) < 10000 and stride in (4, 6, 8), name)
        if family == 'keys':
            check(len(samples) == math.ceil(obj['frames'] / obj['step']), name)
        emit('RUN', family, name, frame, int(pilot), obj['fromSec'], stride, width, len(samples))
        intervals = 0
        if family == 'roll':
            # Reproduce the documented E key hold and simultaneous W. The final
            # observation follows release. No new observations are synthesized.
            emit('HOLD', 'W', 0, len(samples) * stride)
            emit('HOLD', 'E', 0, obj['frames'] * (HZ // fps))
            intervals = 2
            markers = obj['observedSec']
            check(len(markers) == 4 and all(math.isfinite(v) and v > 0 for v in markers), name)
            emit('CROSS', *markers)
        for key, spans in sorted(obj.get('keys', {}).items()):
            check(key in ('A', 'D', 'Q', 'E', 'W'), name)
            for start, stop in spans:
                check(isinstance(start, int) and isinstance(stop, int) and
                      0 <= start < stop <= len(samples) * stride * fps / HZ, name)
                emit('HOLD', key, start * (HZ // fps), stop * (HZ // fps))
                intervals += 1
        for n, row in enumerate(samples):
            parts = row if isinstance(row, list) else [row]
            check(len(parts) == width and all(math.isfinite(v) for v in parts), name)
            emit('OBS', n * stride, *parts)
        emit('END')
        runs.append(dict(family=family, name=name, frame=frame, from_sec=obj['fromSec'],
                         seat=pilot, source_hz=fps, observation_hz=HZ / stride, stride_ticks=stride,
                         channels=width, holds=intervals, observations=len(samples)))
    check([sum(r['family'] == k for r in runs) for k in FAMILIES] == [1, 3, 4, 3], 'fixture shape')
    tsv = ('\n'.join(lines) + '\n').encode('ascii')
    info = {'input': SOURCE.relative_to(ROOT.parent).as_posix(), 'input_sha256': digest(raw),
            'exporter_sha256': digest(Path(__file__).read_bytes()), 'tsv_sha256': digest(tsv),
            'ticks_per_second': HZ, 'intervals': 'start inclusive, end exclusive',
            'groups': list(FAMILIES), 'runs': runs, 'observations': sum(r['observations'] for r in runs),
            'conventions': {'roll': 'W held, E duration from frames/hz, samples every 1/20 s',
                            'keys': 'seat observations include pitch as a proxy, no measured pointer counts',
                            'heavyRoll': 'first cockpit run then three camera-relative stripe series',
                            'drift': 'legacy horizontal vx,vz m/s followed by pitch,bank,yaw in degrees'}}
    return tsv, (json.dumps(info, indent=2) + '\n').encode('utf-8')


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--output', type=Path, required=True, help='new .tsv path with adjacent .json manifest')
    cli.add_argument('--check', action='store_true', help='only compare regenerated data')
    args = cli.parse_args()
    out = args.output.resolve()
    if out.suffix.lower() != '.tsv' or not out.is_relative_to(ROOT):
        cli.error('Choose a .tsv path inside AirshiftUE')
    files = (out, out.with_suffix('.json'))
    values = prepare()
    if args.check:
        for p, raw in zip(files, values):
            check(p.read_bytes() == raw, str(p))
    else:
        if any(p.exists() for p in files):
            cli.error('Choose a new run or use --check')
        out.parent.mkdir(parents=True, exist_ok=True)
        for p, raw in zip(files, values):
            with p.open('xb') as stream:
                stream.write(raw)
    print('Rotor replay', 'verified' if args.check else 'prepared', json.loads(values[1])['observations'],
          'observations across 11 tracks', out)


if __name__ == '__main__':
    main()
