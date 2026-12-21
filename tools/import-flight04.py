"""Reconcile the two Flight-04 subsets. Run with both archives in either order."""
import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import re
from zipfile import ZipFile


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


class Source:
    def __init__(self, path):
        self.digest = hashlib.sha256(path.read_bytes()).hexdigest()
        self.files = {}
        with ZipFile(path) as z:
            require(sum(e.file_size for e in z.infolist()) <= 8_000_000, 'Unexpected archive size')
            for item in z.infolist():
                if item.is_dir():
                    continue
                base = Path(item.filename).name
                require(base not in self.files, 'Duplicate member ' + base)
                self.files[base] = z.read(item)
        seen = set()
        for line in self.text('SHA256SUMS.txt').splitlines():
            digest, name = line.split(None, 1)
            name = Path(name.strip().lstrip('*')).name
            require(digest.lower() == hashlib.sha256(self.files[name]).hexdigest(), name)
            seen.add(name)
        require(seen == self.files.keys() - {'SHA256SUMS.txt'}, 'Incomplete manifest')

    def text(self, name):
        return self.files[name].decode('utf-8-sig')

    def table(self, stem):
        return list(csv.DictReader(io.StringIO(self.text(stem+'.csv'))))

    def overrides(self):
        return json.loads(self.text('input-overrides.json'))


def value(s):
    if s == 'True':
        return True
    if s == 'False':
        return False
    if s in (None, ''):
        return None
    if re.fullmatch(r'-?[0-9]+(?:[.][0-9]+)?', s):
        f = float(s)
        return int(f) if f.is_integer() else f
    return s.strip('"')


def merge(dest, key, val):
    if key in dest:
        require(dest[key] == val, 'Conflicting field '+str(key))
        return 1
    dest[key] = val
    return 0


def reconcile(short, full):
    version = full.overrides()['version']
    require({r['资源版本'] for r in short.table('index')} == {version}, 'Resource version')
    by_line = {}
    shared = 0
    for r in short.table('input-main'):
        merge(by_line, int(r['Input.ini 行号']), (r['ActionOrAxisName'], r['Key'], value(r['Scale'])))
    for r in full.table('input-main'):
        expected = '' if r['类型']=='AxisMappings' else 'False'
        require(all(r[k] == expected for k in ('Shift','Alt','Ctrl','Cmd')), 'Unexpected chord')
        shared += merge(by_line, int(r['行号或定位']), (r['动作或轴'],r['按键'],value(r['Scale'])))
    main, axes = {}, {}
    for line, (action, key, scale) in sorted(by_line.items()):
        if scale is None:
            main.setdefault(action, []).append(key)
        else:
            axes[action] = [key, scale]
    groups = {}
    overlap = 0
    for group in short.overrides():
        small = [r['fields'] for r in group['rows']]
        matches = [g for g in full.overrides()['groups'] if all(r in g['KMSettingDiffRows'] for r in small)]
        require(len(matches) == 1, 'Unresolved override set')
        match = matches[0]
        require(match['selected'] is None and group['selected'] is None, 'Review changed preset status')
        overlap += len(small)
        # Only the flight axes are used. Do not forward source account or map identifiers.
        groups[group['group']] = {
            r['ActionOrAxisName']: {field: r[field] for field in ('Key','Key_Second') if field in r}
            for r in match['KMSettingDiffRows']
            if r['ActionOrAxisName'].startswith(('Air','Heli','VehicleSpeedup'))}
    require(set(groups) == {'A','B'}, 'Expected both subsets')
    settings = {}
    for r in full.table('sensitivity'):
        key, sub = r['字段'], r['子字段']
        if key == 'AxisConfig':
            key = r['鼠标轴']
            sub = sub.removeprefix('AxisProperties.')
        key += ('.'+sub if sub else '')
        merge(settings, key, value(r['原值']))
    shared_sens = 0
    for r in short.table('sensitivity'):
        key = r['字段']
        if not key:
            continue
        area = r['视角或范围']
        if area in ('MouseX','MouseY'):
            key = area + '.' + key
        if 'ZoomratedMDV.Value' in key:
            level = int(re.search('[0-9]+', area)[0])
            key = key.replace('ZoomratedMDV.', 'ZoomratedMDV['+str(level-2)+'].')
            require(settings[key.replace('.Value','.ZoomRate')] == level, 'Zoom order')
        shared_sens += merge(settings, key, value(r['配置原值']))
    counts = {k:len(full.table(k)) for k in ('asset-index','texture-index','model-index','material-index','dependencies','missing-data')}
    counts.update(inputRows=len(by_line), repeatedInputs=shared, repeatedOverrides=overlap,
                  repeatedSensitivity=shared_sens, sensitivityFields=len(settings),
                  observedDifferences=sum(len(g['KMSettingDiffRows']) for g in full.overrides()['groups']),
                  boundMovement=sum(bool(r['玩家驾驶位引用'] and r['运动组件引用']) for r in full.table('vehicle-map')))
    return dict(resourceVersion=version,sourceHashes=[short.digest,full.digest],counts=counts,
                main=main,axes=axes,groups=groups,selected=None,settings=settings)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('archives', nargs=2, type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    short, full = sorted(map(Source,args.archives),key=lambda s:'asset-index.csv' in s.files)
    data = reconcile(short,full)
    dest = Path(__file__).resolve().parents[1]/'assets/motion/flight04.json'
    encoded = json.dumps(data,ensure_ascii=False,indent=2)+'\n'
    if args.check:
        require(encoded == dest.read_text(encoding='utf-8'), 'Source data differ')
    else:
        dest.write_text(encoded,encoding='utf-8')
    print(data['counts'])
