"""Build the local Airshift reference browser from checked, plain project data."""
import argparse
import hashlib
import json
import math
import re
from collections import Counter, defaultdict

from measure_win64 import rows, read, P, sha
from audit_current import current_table


def collect(source):
    meta=read(source/'summary.json')
    def table(name):
        p=source/(name+'.csv')
        if sha(p)!=meta['outputs'][p.name]['sha256']:
            raise ValueError('Changed reference '+name)
        return rows(p)
    def unique(items):
        entries={(item['frame'],item['name']):item for item in items}
        if len(items)!=len(entries): raise ValueError('Duplicate name within a family')
        return entries
    runtime=unique(table('runtime'))
    static=unique(table('curves')+table('fields'))
    sampled=unique(table('observed_use'))
    knots=defaultdict(list)
    for row in table('points'):
        k=(row['frame'],row['name'])
        if len(knots[k])!=int(row['index']):raise ValueError('Knot order '+str(k))
        knots[k].append([float(row[t]) for t in ('x','y','interp','arrive','leave')])
    payload=(P/'Content/Flight/curves.dat').read_bytes()
    packed=current_table(payload)
    def order(k):
        return (['jet','scout','heavy','transport'].index(k[0]),k[1].lower(),k[1])
    items=[]
    for k in sorted(static.keys()|runtime.keys(),key=order):
        frame,name=k
        r=runtime.get(k,{})
        v=static.get(k,{})
        actual=packed[frame].get(name)
        if (actual is None)!=(k not in sampled):
            raise ValueError('Missing sampling row '+str(k))
        if actual is not None and actual!=json.loads(r['runtime_values']):
            raise ValueError('Runtime differs from checked record '+str(k))
        if k in knots and (len(knots[k])!=int(v['points']) or any(not math.isfinite(n) for row in knots[k] for n in row)):
            raise ValueError('Static knots '+str(k))
        if k in knots:
            raw=knots[k]
        elif v:
            raw=json.loads(v['raw'])
        else:
            raw=json.loads(r['source_values'])
        curve=k in knots or r.get('mode')=='curve'
        if curve and any(len(pt)!=5 or pt[2] not in (0,2) for pt in raw):
            raise ValueError('Unsupported curve '+str(k))
        if curve and actual is not None and v.get('runtime')=='identical' and raw!=actual:
            raise ValueError('Value mismatch '+str(k))
        hits=sampled.get(k,{})
        item=dict(frame=frame,name=name,curve=curve,static=bool(v),source=v.get('source') or r.get('project'),
            key=v.get('locator') or r.get('locator'),group=v.get('group') or r['kind'],
            raw=raw,status=v.get('runtime') or r.get('status'),policy=v.get('policy') or r['policy'],
            units=v.get('sim_lookup') or r.get('sim_lookup',''),new=hits.get('added')=='1',
            extra=r.get('project') if r.get('project')!=v.get('source') else '',
            calls=[int(hits.get(m,0)) for m in ('prepare','spawn','during_flight','contact')],
            values=actual,phases=hits.get('phases','').split('|') if hits.get('phases') else [],
            span=[float(hits['min_x']),float(hits['max_x'])] if curve and hits.get('min_x') else None)
        if v.get('key') and v['key']!=name:item['original']=v['key']
        items.append(item)
    s=dict(merged=len(items), curves=sum(t['curve'] for t in items),
           fields=sum(not t['curve'] for t in items), packed=len(sampled),
           static_curves=len(knots), static_knots=sum(len(pts) for pts in knots.values()),
           packed_curves=sum(t['curve'] and t['values'] is not None for t in items),
           observed=sum(sum(t['calls'][2:])>0 for t in items),
           additions=sum(t['new'] for t in items),
           policies=dict(Counter(t['policy'] for t in items)))
    if (s['packed'],s['static_curves'],s['static_knots'],s['packed_curves'],s['observed'],s['additions'])!=(420,279,781,259,304,54):
        raise ValueError(s)
    return dict(summary=s,items=items,table_sha=hashlib.sha256(payload).hexdigest(),job=meta['lookup_job'])


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('reference')
    cli.add_argument('--check',action='store_true')
    a=cli.parse_args()
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_-]{0,64}',a.reference):cli.error('Use job name only')
    source=P/'Reports/Reference'/a.reference
    project=collect(source)
    template=(P/'Tools/FlightReference.html').read_text(encoding='utf8')
    version=read(source/'summary.json')['simulator'].removeprefix('Airshift ')
    if not re.fullmatch(r'\d+\.\d+\.\d+',version):raise ValueError('Invalid version')
    template=template.replace('%VERSION%',version)
    assert template.count('%FLIGHTDATA%')==1
    data=json.dumps(project,separators=(',',':'),ensure_ascii=False,allow_nan=False).replace('<',r'\u003c')
    out=template.replace('%FLIGHTDATA%',data).encode('utf8')
    file=source/'index.html'
    if a.check:
        if file.read_bytes()!=out:raise ValueError('Changed flight browser')
    else:
        with file.open('xb') as stream:stream.write(out)
    print(file,sha(file))
    print(project['summary'])

if __name__=='__main__':main()
