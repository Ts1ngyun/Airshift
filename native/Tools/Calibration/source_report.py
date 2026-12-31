"""Build the standalone source+playtest viewer without publishing local recordings.
Run after core_check.py, flight_fields.py, and the source checks in the same project.
"""
import argparse,collections,csv,hashlib,json,struct
from pathlib import Path
from flight_fields import rows,root,runtime

def csvdata(p):
    with p.open(encoding='utf-8-sig',newline='') as f:return list(csv.DictReader(f))

def doc(n):return json.loads((root/'Reports'/n).read_bytes())
def check(val,msg):
    if not val:raise ValueError(msg)

def inventory(probe):
    fields=csvdata(probe/'flight-rows.csv')
    packed=(runtime/'curves.dat').read_bytes()
    digest=hashlib.sha256(packed).hexdigest()
    check(digest==json.loads((probe/'provenance.json').read_bytes())['curves.dat']==doc('jet/provenance.json')['curves.dat'],'refresh the flight probe')
    values={(f,k):[list(struct.unpack_from('<5d',packed,p+i*40)) for i in range(n)] if n
            else struct.unpack_from('<d',packed,p)[0] for _,f,k,n,p in rows(packed)}
    jet=doc('jet/pc-engine.json')
    cam=doc('jet/camera-original.json')
    keys=set()
    data=[]
    for r in fields:
        f,k,s=r['frame'],r['field'],r['source']
        key=f,k
        check(key not in keys,k)
        keys.add(key)
        val=values[key]
        if s=='Flight16/F45A':check(val==jet['curves' if r['type']=='curve' else 'fields'][k],k)
        path=''
        if s=='Flight16/camera':
            obj=cam['rows'][f][k];check(obj['value']==val,k)
            path=obj['path']+' · '+str(obj['offset'])
        if s=='BlackHawk/shared':check(doc('jet/rotor-original.json')['shared'][k]==val,k)
        reads=sum(int(r[n]) for n in r if n.endswith('_reads'))
        data.append([f,k,s,r['effect'],r['read_class'],reads,val,path])
    check(keys==values.keys(),'probe coverage')
    check(sum(isinstance(r[6],list) for r in data)==259 and sum(len(r[6]) for r in data if isinstance(r[6],list))==753,'curve count')
    check(sum(r[2] in ('Flight16/F45A','Flight16/camera','rotor64','BlackHawk/shared') for r in data)==367,'field count')
    for k,v in jet['curves'].items():
        if ('jet',k) not in keys:data.append(['jet',k,'Flight16/F45A','excluded','excluded',0,v,''])
    for f,records in cam['excluded'].items():
        for k,d in records.items():data.append([f,k,'Flight16/camera','excluded','excluded',0,d['value'],d['path']])
    check(len(data)==538,'runtime plus pending')
    return data,digest

def ordnance(core):
    names={'Stinger':['毒刺','stinger'],'LaserAT4':['镭射 AT4','laserAT4'],'AAPair':['AA 防空双发','aa_pair'],
           'Javelin':['标枪','javelin'],'AARadar':['AA 雷达','aa_radar'],'JetRadar':['固定翼雷达','jet_radar'],
           'AirMissile':['武直空空','heavy_air'],'JetAir':['固定翼空空','jet_air'],'Ground':['小鸟空地',''],
           'JetGround':['固定翼空地',''],'HeavyGround':['武直空地','']}
    ranges={v['RecId']:v for v in doc('ranges/source.json')['weapons'].values()}
    raw=doc('ranges/tracking.json')['weapons']
    drill=doc('ranges/drills.json')['rows']
    for tag,identifier in [('JetGround','18120000055'),('HeavyGround','18120000019')]:
        row=drill[identifier];combined={**row['guidance'],**row['bullet']}
        ranges[int(identifier)]=combined
        raw[tag]=combined
    table={}
    for tag,(name,ref) in names.items():
        g=raw[tag];r=ranges[g['RecId']]
        check(g['BulletId']==r.get('BulletFlyingId',r.get('BulletId')),name)
        table[tag]=dict(name=name,key=ref,row={**r,**g})
    stats={}
    for item in csvdata(core/'Pursuit/pursuit.csv'):
        if int(item['legacy']):continue
        key='/'.join(item[n] for n in ['weapon','agl','control'])
        stats[key]=[int(item[k]) for k in ['attempts','launched_cases','warned_cases','first_hits','all_rounds','hits','damaged_cases']]
    check(len(stats)==120,'pursuit count')
    traces=collections.defaultdict(list)
    for item in csvdata(core/'Pursuit/playback.csv'):
        key=item['weapon']+'/'+str(int(float(item['agl'])))+'/'+item['control']
        traces[key].append([float(item[k]) for k in 'frame px py pz id sx sy sz travel state'.split()])
    check(traces.keys()==stats.keys(),'pursuit film mismatch')
    return table,stats,traces

def metrics(core):
    items=collections.defaultdict(list)
    for r in csvdata(core/'Jet/turn-roll.csv'):
        items[{'D':'turn','Q':'roll'}[r['key']]].append([float(r[k]) for k in ('elapsed_seconds','observation_deg','simulated_deg')])
    for r in csvdata(core/'Jet/sight.csv'):
        items[r['run']].append([float(r[k]) for k in ('seconds','observation_y_px','simulated_y_px')])
    for x in csvdata(core/'Jet/replay.csv'):
        arr=items[x['run']];n=len(arr)
        check(n==int(x['observations']) and abs(sum(abs(y-z) for _,y,z in arr)/n-float(x['mae']))<1e-7,x)
    speed=collections.defaultdict(list)
    for r in csvdata(core/'JetEnergy/energy.csv'):
        speed[r['input']].append([float(r['time_s']),round(float(r['speed_kmh']),5),int(r['rolling'])])
    return items,speed

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('core','probe','out'):p.add_argument('--'+k,type=Path,required=True)
    a=p.parse_args()
    fields,digest=inventory(a.probe)
    ordn,stats,traces=ordnance(a.core)
    runs,speed=metrics(a.core)
    data=dict(fields=fields,hash=digest,weapons=ordn,stats=stats,traces=traces,runs=runs,speed=speed)
    data["rotor"]=[r for r in csvdata(a.core/"RotorReplay/groups.csv") if r["family"]=="heavyRoll" and r["variant"] in ("cockpit","chase_camera")]
    payload=json.dumps(data,separators=(',',':'),allow_nan=False,ensure_ascii=False).replace('<','\\u003c')
    template=Path(__file__).with_suffix('.html').read_text()
    check(template.count('__AIRSHIFT_DATA__')==1,'data token')
    a.out.parent.mkdir(exist_ok=True,parents=True)
    a.out.write_text(template.replace('__AIRSHIFT_DATA__',payload),encoding='utf-8')
    print('PASS',len(fields),'records;',len(stats),'pursuit samples;',len(runs),'video series;',len(speed),'speed runs;',len(payload),'characters')
if __name__=='__main__':main()
