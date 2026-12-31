"""Match a supplied historical inventory to an installation without opening containers.

Only use regular non-link paths, version identifiers and public flight table names.
ZIP contents are treated as data, never as commands. Only project reports are written.
"""
from __future__ import annotations

import argparse
from collections import Counter
import csv
import hashlib
import io
import json
import os
from pathlib import Path
import re
from zipfile import ZipFile

P = Path(__file__).resolve().parents[1]
AS = P.parent / 'ASUE'
FAMILY = ('jet','mh6','ah64','qxy35','blackhawk','helicopter','jetfighter','aircraft')
OBJECT = re.compile(r'/blueprints/vehicles/(?:'+'|'.join(FAMILY)+r')/|'
                    r'/[^/]*(?:jet|aircraft|heli|flight|f35n|mh6|ah64|qxy35)[^/]*(?:move|input|cam|phys|curve|damping|drive|flight|hover|control)[^/]*$|'
                    r'/[^/]*(?:move|input|cam|phys|curve|damping|drive|hover|control)[^/]*(?:jet|aircraft|helicopter|f35n|mh6|ah64|qxy35)[^/]*$|'
                    r'/(?:vehicledatatable|vehiclekeytipstable|bp_jet_hd|bp_ah64_hd|bp_mh6_hd|bp_qxy35_hd)$',re.I)
HINT = re.compile(r'flight|jet|f35n|ah64|mh6|qxy35|aircraft|heli(?:copter)?|blackhawk|vtol|pitchdamping|rolldamping|yawdam|liftaccel|vehicledata|curvepc',re.I)
TEXT = {'.csv','.ini','.json','.xml','.tsv','.curve','.txt'}

def digest(file):
    with file.open('rb') as src:
        return hashlib.file_digest(src,'sha256').hexdigest()

def save_table(file, columns, data):
    with file.open('x',encoding='utf-8-sig',newline='') as fp:
        out=csv.writer(fp)
        out.writerow(columns)
        for row in data:
            out.writerow([("'"+x if x[:1] in ['=','@','+','-'] else x) if isinstance(x,str) else x for x in row])

def is_link(f):
    return f.is_symlink() or f.is_junction() or (os.lstat(f).st_file_attributes & 0x400)!=0

def scan(dir):
    files={}
    skip=errors=0
    def fail(_):
        nonlocal errors
        errors+=1
    for base,subs,names in os.walk(dir,followlinks=False,onerror=fail):
        root=Path(base)
        ok=[]
        for sub in subs:
            try:
                if is_link(root/sub): skip+=1
                else: ok.append(sub)
            except OSError as e:fail(e)
        subs[:]=ok
        for name in names:
            path=root/name
            try:
                if is_link(path):
                    skip+=1
                    continue
                s=path.stat()
                files[path.relative_to(dir).as_posix().casefold()]=s.st_size
            except OSError as e:fail(e)
    stats={'regular_files':len(files),'skipped_links':skip,'stat_errors':errors,
           'folder_totals':dict(sorted(Counter(k.split('/')[0] for k in files).items()))}
    versions={}
    for name in ('DefaultGameVersion.ini','UserGameVersion.ini'):
        local='Config/'+name
        if files.get(local.casefold(),1<<23)<65536:
            text=(dir/local).read_bytes().replace(b'\0',b'').decode('ascii','ignore')
            versions[name]=sorted(set(re.findall(r'(?<![\d.])\d{1,3}\.\d{1,4}\.\d{4,6}\.\d{1,4}(?:\.\d+)?',text)))
    stats['version_identifiers_only']=versions
    candidates=[k for k in files if k.startswith(('content/','config/','packcontent/')) and
                HINT.search(k) and Path(k).suffix in TEXT]
    stats['named_loose_flight_tables']=sorted(candidates)
    stats['content_text_files']=sum(1 for k in files if k.startswith('content/') and Path(k).suffix in TEXT)
    return files,stats

def process(a):
    dest=P/'Reports/Reference'/a.job
    dest.mkdir(parents=True)
    current,stats=scan(a.install)
    paks={k:v for k,v in current.items() if k.endswith('.pak')}
    facts={'archive_sha256':digest(a.index),'archive_bytes':a.index.stat().st_size,'installation':stats}
    incoming={}
    for f in (AS/'Data/64/JSON').rglob('*.json'):
        ref='/Game/'+f.relative_to(AS/'Data/64/JSON').with_suffix('').as_posix()
        if OBJECT.search(ref):incoming[ref.casefold()]=f
    vehicle_file=AS/'Data/Flight16/vehicles/vehicle-map.csv'
    with vehicle_file.open(encoding='utf-8-sig',newline='') as fp:
        vehicles=list(csv.DictReader(fp))
    classes={row['vehicle_class'].split('.')[0].casefold():row['model'] for row in vehicles}
    prev_file=AS/'Data/Flight21/AB-curve-audit.csv'
    with prev_file.open(encoding='utf-8-sig',newline='') as fp:
        absent=list(csv.DictReader(fp))
    pending={r['object'].casefold() for r in absent}
    index=AS/'Index/Data.csv'
    with index.open(encoding='utf-8-sig',newline='') as fp:
        lookup={r['SHA256'].lower():r['本包路径'] for r in csv.DictReader(fp)}
    facts['mapping_hashes']={f.relative_to(AS).as_posix():digest(f) for f in [index,prev_file,vehicle_file]}
    objects={}
    with ZipFile(a.index) as z:
        root=a.index.stem+'/'
        meta=z.read(root+'SHA256SUMS.txt').decode('utf-8-sig')
        sums={row[66:].strip():row[:64].lower() for row in meta.splitlines() if row.strip()}
        verified={}
        def member(name):
            raw=z.read(root+name)
            sig=hashlib.sha256(raw).hexdigest()
            if sums.get(name)!=sig:raise ValueError('Mismatch: '+name)
            verified[name]=sig
            return raw
        def table(name):
            data=member(name)
            yield from (r for r in csv.reader(io.TextIOWrapper(io.BytesIO(data),encoding='utf-8-sig',newline='')) if r)
        base=json.loads(member('coverage-summary.json').decode('utf-8-sig'))
        facts['base']=base['baseline']
        historical={r[1].replace('\\','/').casefold():(int(r[2]),int(r[5])) for r in list(table('installed-pak-index.csv'))[1:]}
        same={k for k,(size,_) in historical.items() if paks.get(k)==size}
        named={Path(k).name for k in same}
        counts=Counter()
        for info in z.infolist():
            if not info.filename.startswith(root+'by-pak/') or not info.filename.endswith('.csv'):continue
            stream=table(info.filename[len(root):])
            header=next(stream)
            if header[:4]!=['历史行号','PAK文件名','完整相对路径','对象路径']:raise ValueError(header)
            counts['inventories']+=1
            for r in stream:
                counts['paths']+=1
                ref=r[3]
                key=ref.casefold()
                if key not in pending and key not in classes and key not in incoming and not OBJECT.search(ref):continue
                record=objects.setdefault(key,{'object':ref,'files':0,'extensions':set(),'grades':set(),'matched_physical_names_and_lengths':True})
                record['extensions'].add(r[4])
                record['files']+=1
                record['grades'].add(r[11])
                record['matched_physical_names_and_lengths']&=r[1].casefold() in named
        if counts['paths']!=base['historical_rows'] or counts['inventories']!=base['per_pak_csvs']:
            raise ValueError('Incomplete index')
        evidence=[]
        for name,_,sha in list(table('evidence-sources.csv'))[1:]:
            f=lookup.get(sha)
            match=bool(f and f.casefold().startswith('data/') and '..' not in Path(f).parts and
                       (AS/f).is_relative_to(AS) and (AS/f).is_file() and digest(AS/f)==sha)
            evidence.append([name,f if match else '',sha,match])
        save_table(dest/'evidence.csv',['index_evidence','verified_handoff_file','sha256','match'],evidence)
        facts['supplied_evidence']={'total':len(evidence),'matches_by_sha256':sum(row[-1] for row in evidence)}
        facts['physical_comparison']={'old_paks':len(historical),'current_paks':len(paks),
            'same_relative_name_and_size':len(same),'missing_from_installation':len(set(historical)-paks.keys()),
            'same_path_different_size':len(historical.keys()&paks.keys()-same),
            'additional_since_snapshot':len(set(paks)-historical.keys()),
            'historically_listed':sum(v[1]>0 for v in historical.values()),
            'listed_and_same_length':sum(historical[k][1]>0 for k in same)}
        facts['checked_index_members']=len(verified)
        facts['historical_catalog']=dict(counts)
    data=[]
    for key,rec in sorted(objects.items()):
        src=incoming.get(key)
        data.append([classes.get(key,''),rec['object'],rec['files'],' '.join(sorted(rec['extensions'])),
                     ' / '.join(sorted(rec['grades'])),rec['matched_physical_names_and_lengths'],
                     src.relative_to(AS).as_posix() if src else '',digest(src) if src else ''])
    save_table(dest/'public_flight_catalog.csv',['airframe','historical_reference','rows','extensions',
               'inventory_evidence','container_metadata_matches','supplied_readable_export','sha256'],data)
    facts['crosscheck']={'candidate_objects':len(objects),'vehicle_classes':len(classes),
        'vehicle_classes_located':sorted(v for k,v in classes.items() if k in objects),
        'historical_pending_curves':len(pending),'located_pending_names':len(pending&objects.keys()),
        'direct_json_matches':len(incoming.keys()&objects.keys()),'pending_with_exact_json':len(pending&incoming.keys()),
        'standalone_curve_objects':sum('curve' in k.rsplit('/',1)[-1] for k in objects)}
    save_table(dest/'curve_availability.csv',['historical_reference','name_in_index','handoff_exact_json','prior_payload_status'],
           ((r['object'],r['object'].casefold() in objects,r['object'].casefold() in incoming,r['payload_status']) for r in absent))
    facts['limits']='Metadata and existing plain exports only. Inventory names and byte lengths do not establish numerical content or current game behavior.'
    (dest/'source.json').write_text(json.dumps(facts,indent=2,ensure_ascii=False),encoding='utf8')
    print(json.dumps(facts,indent=2,ensure_ascii=False))

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('index',type=Path)
    parser.add_argument('install',type=Path)
    parser.add_argument('job')
    args=parser.parse_args()
    if not re.fullmatch('[a-zA-Z0-9_-]+',args.job):parser.error('Use a new job name')
    process(args)
