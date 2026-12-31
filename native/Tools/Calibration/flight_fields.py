"""Audit packaged flight rows and their observable role using the standalone TestCurveUse.
Runs in temporary copies. No runtime data, project inputs or pilot settings are modified.
Usage: python Tools/Calibration/flight_fields.py <TestCurveUse[.exe]> <report_directory>
"""
import argparse,collections,concurrent.futures,csv,json,math,struct,subprocess,sys,tempfile,zlib
from pathlib import Path
root=Path(__file__).resolve().parents[2]
src=root.parent/'ASUE';runtime=root/'Content/Flight'
sys.path.insert(0,str(root/'Tools'))
import flight

def read(name):return json.loads((src/'Project/assets/motion'/(name+'.json')).read_bytes())
def sha(data):
    import hashlib
    return hashlib.sha256(data).hexdigest()
def origins():
    jet,rot,share,cam=read('jet-cruise16'),read('rotor64')['frames'],read('client210')['curves'],read('client212')['optics']
    craft=json.loads((src/'Ready/Flight/Practice.json').read_bytes())['craft']
    answer={};excluded=[]
    for kind in flight.TYPES:
        model='jet-cruise16' if kind=='jet' else 'rotor64'
        f=jet if kind=='jet' else rot[kind]
        d=flight.table_for(kind,craft,jet,rot,share,cam)
        for k,v in d.items():
            if k in f['curves'] or k in f['fields'] or k.endswith(('Rise','Fall')):tag=model
            elif kind=='jet' and (k in jet['camera'] or k.startswith('speed_')):tag=model+'/camera'
            elif kind!='jet' and (k in cam[kind]['curves'] or k.startswith('speed_')):tag='client212/optics'
            elif k in share:tag='BlackHawk/shared'
            elif k in craft[kind] or k.startswith('wing'):tag='Practice/craft'
            else:raise AssertionError((kind,k))
            answer[(kind,k)]=tag
        if kind!='jet':
            for k in cam[kind]['curves']:
                if k not in d:excluded.append([kind,'client212/optics',k,'not packed'])
        if kind in ('scout','heavy'):
            for k in share:
                if k in f['curves']:excluded.append([kind,'client210/curves',k,'local rotor64 row takes precedence'])
    for k in ('bEnableOnGroundExtraDamping','OnGroundExtraDampingCurve'):
        answer[('jet',k)]='Flight16/F45A'
    original=json.loads((root/'Reports/jet/camera-original.json').read_bytes())
    for frame,fields in original['rows'].items():
        for key in fields:
            assert (frame,key) in answer
            answer[(frame,key)]='Flight16/camera'
    plane=json.loads((root/'Reports/jet/pc-engine.json').read_bytes())
    for key in (*plane['fields'],*plane['curves']):
        if ('jet',key) in answer:answer['jet',key]='Flight16/F45A'
        else:excluded.append(['jet','Flight16/F45A',key,'not selected for cruise'])
    return answer,excluded

def rows(blob):
    assert blob[:8]==b'ASCF0005' and struct.unpack_from('<II',blob,8)==(len(blob)-16,zlib.adler32(blob[16:]))
    p=16
    for i,kind in enumerate(flight.TYPES):
        count=struct.unpack_from('<I',blob,p)[0];p+=4
        for _ in range(count):
            length,points=struct.unpack_from('<BB',blob,p);p+=2
            name=blob[p:p+length].decode('ascii'); p+=length
            yield i,kind,name,points,p
            p+=points*40 if points else 8
    assert p==len(blob)
def sample(exe,data,i,folder):
    with tempfile.TemporaryDirectory(prefix='row-',dir=folder) as tmp:
        q=Path(tmp);out=q/'out';(q/'curves.dat').write_bytes(data)
        result=subprocess.run([exe,q,out,str(i)],capture_output=True,timeout=30)
        if result.returncode:return None
        return tuple(sha((out/name).read_bytes()) for name in ['body.bin','view.bin'])
def compare(exe,data,folder,base,item):
    i,kind,key,n,p=item
    if key in ['vtol','bAllowJetSpeedUp','bEnableOnGroundExtraDamping']:return 'flag',None,None
    # One percent in a throwaway field. Never overwrite zero knots in
    # a nonzero curve. Probe a wholly zero row with a 0.01 offset.
    alt=bytearray(data);indices=[p+40*j+8 for j in range(n)] if n else [p]
    vals=[struct.unpack_from('<d',data,k)[0] for k in indices]
    if key=='HighForwardSpeedSubStepCount':mode='step';vals=[x+1 if x<12 else x-1 for x in vals]
    elif all(x==0 for x in vals):mode='zero+0.01';vals=[.01 for x in vals]
    else:mode='x1.01';vals=[x*1.01 for x in vals]
    for j,x in zip(indices,vals,strict=True):struct.pack_into('<d',alt,j,x)
    struct.pack_into('<I',alt,12,zlib.adler32(alt[16:]))
    got=sample(exe,alt,i,folder)
    if got is None:return 'invalid',None,None
    return mode,int(got[0]!=base[i][0]),int(got[1]!=base[i][1])
def write(path,head,table):
    with path.open('w',newline='',encoding='utf-8-sig') as f:
        w=csv.writer(f);w.writerow(head);w.writerows(table)
def main():
    cmd=argparse.ArgumentParser(description=__doc__)
    cmd.add_argument('test_executable',type=Path);cmd.add_argument('output',type=Path)
    cmd.add_argument('--jobs',type=int,default=3)
    a=cmd.parse_args();exe=a.test_executable.resolve();dest=a.output.resolve();dest.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='measure-',dir=dest) as folder:
        tmp=Path(folder)
        meta=flight.prepare(src,tmp/'curves.dat',tmp/'reports')
        for name in ('curves.dat','profile.dat'):
            assert (tmp/name).read_bytes()==(runtime/name).read_bytes(),name+' mismatched'
        assert (tmp/'reports/replay.tsv').read_bytes()==(root/'Reports/jet/replay.tsv').read_bytes()
        data=(runtime/'curves.dat').read_bytes()
        source,excluded=origins()
        subprocess.run([exe,tmp,tmp/'reads'],check=True,timeout=60)
        counts=collections.defaultdict(collections.Counter)
        normal={'trim','external','shoulder','cockpit','level','first_transition','second_transition','third_transition','second_cruise','vertical','vertical_high'}
        with (tmp/'reads/samples.csv').open() as f:
            for r in csv.DictReader(f):
                kind,key,phase=r['frame'],r['name'],r['phase']
                phase='standard' if phase in normal else 'optional' if phase not in ('preparation','spawn','ground_contact') else phase
                counts[(kind,key)][phase]+=int(r['calls'])
        entries=list(rows(data));assert len(entries)==sum(m['records'] for m in meta['airframes'].values())
        assert set(counts)<=set((k,key) for _,k,key,_,_ in entries)
        base=[sample(exe,data,i,folder) for i in range(4)]
        assert all(base) and base==[sample(exe,data,i,folder) for i in range(4)],'probe did not repeat'
        results=[];totals=collections.defaultdict(collections.Counter)
        with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
            jobs=pool.map(lambda item:compare(exe,data,folder,base,item),entries)
            for item,(how,body,eye) in zip(entries,jobs,strict=True):
                i,kind,key,n,p=item
                tag=source.get((kind,key))
                if tag is None:
                    if key.startswith(('mdv','gain')):tag='client212/zoom'
                    else:assert key in ['verticalRatio04','seatRatio04'];tag='flight04/settings'
                count=counts[(kind,key)]
                phases=['preparation','spawn','standard','optional','ground_contact']
                if count['standard']:role='standard'
                elif count['optional']:role='optional'
                elif count['ground_contact']:role='contact'
                elif count['spawn']:role='spawn'
                elif count['preparation']:role='preparation'
                else:role='no_call'
                effect='body' if body else 'camera_only' if eye else 'unchanged' if body==0 else how
                results.append([kind,key,'curve' if n else 'scalar',n,tag,*[count[k] for k in phases],role,how,body,eye,effect])
                for fmt in ['all','curve' if n else 'scalar']:
                    c=totals[(kind,fmt)];c['total']+=1;c[role]+=1;c[effect]+=1
                    if tag.startswith('Practice'):c['practice']+=1
        write(dest/'flight-rows.csv','frame field type knots source prepare_reads spawn_reads standard_reads optional_reads contact_reads read_class temporary_probe body_changed camera_changed effect'.split(),results)
        write(dest/'excluded.csv',['frame','source','field','reason'],excluded)
        keys='total standard optional contact spawn preparation no_call body camera_only unchanged flag invalid practice'.split()
        write(dest/'counts.csv',['frame','type',*keys],([*key,*[c[k] for k in keys]] for key,c in totals.items()))
        (dest/'provenance.json').write_text(json.dumps(meta,indent=2,ensure_ascii=False)+'\n',encoding='utf8')
        for key,c in totals.items():
            if key[1]!='scalar':print(key,c)
        assert not any(c['invalid'] for c in totals.values())
        print('PASS Flight fields',len(entries),'source and load check plus independent body and view comparisons')
if __name__=='__main__':main()
