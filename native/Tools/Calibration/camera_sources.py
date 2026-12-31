"""Check Flight16/VehicleCameraTable against each installed camera curve and interpolation speed.
Pass --original <Flight16/camera> to also read the supplied CSVs. --write saves the
source subset only. This never modifies the original export or pilot settings.
"""
from pathlib import Path
import argparse,csv,hashlib,io,json,struct
from flight_fields import rows, read, root
import flight

REFERENCE=root/'Reports/jet/camera-original.json'
VEHICLES={'1301002':'heavy','1301005':'scout','1301007':'jet','1301008':'transport'}

def require(test,message):
    if not test:raise ValueError(message)

def extract(base):
    doc={'sha256':{},'source':'VehicleCameraTable.uexp','vehicle':VEHICLES,
         'rows':{k:{} for k in VEHICLES.values()},'excluded':{}}
    def csv_file(name):
        data=(base/name).read_bytes()
        doc['sha256'][name]=hashlib.sha256(data).hexdigest()
        return list(csv.DictReader(io.StringIO(data.decode('utf-8-sig'))))
    slots={(s['vehicle'],s['path']):s for s in csv_file('slots.csv') if int(s['points'])}
    for key in csv_file('keys.csv'):
        path=key['path']
        slot=slots[key['vehicle'],path]
        require(slot['source']==doc['source'] and int(key['weight_mode'])==0, path)
        k=path.split('.')[0]
        frame=VEHICLES[key['vehicle']]
        dest=doc['rows'][frame]
        if frame=='scout' and k=='HelicopterRollPitchCurve':dest=doc['excluded'].setdefault(frame,{})
        entry=dest.setdefault(k,dict(path=path,offset=int(slot['offset']),value=[]))
        require(entry['path']==path and int(key['index'])==len(entry['value']),path)
        entry['value'].append([float(key[x]) for x in ('x','y','interp','arrive','leave')])
    for (v,path),slot in slots.items():
        frame=VEHICLES[v]
        entry={**doc['rows'][frame],**doc['excluded'].get(frame,{})}[path.split('.')[0]]
        require(entry['path']==path and len(entry['value'])==int(slot['points']),path)
    wing_speeds=set(read('jet-cruise16')['speeds'])
    for field in csv_file('fields.csv'):
        path=field['path']
        if path.endswith('.InterpolateSpeed'):key=path.split('.')[0]
        elif path.startswith('Jet') and path.endswith('LerpSpeed'):key=path[3:-len('LerpSpeed')]
        else:continue
        frame=VEHICLES[field['vehicle']]
        dest=doc['rows'][frame]
        if key not in (wing_speeds if frame in ('jet','transport') else dest):continue
        name='speed_'+key
        require(field['kind']=='Float' and name not in dest,path)
        dest[name]=dict(path=path,offset=int(field['offset']),value=float(field['value']))
    return doc

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--original',type=Path)
    ap.add_argument('--write',action='store_true')
    ap.add_argument('--runtime',type=Path,default=root/'Content/Flight/curves.dat')
    ap.add_argument('--out',type=Path)
    args=ap.parse_args()
    if args.write and not args.original:ap.error('supply original exports to update the source reference')
    doc=extract(args.original) if args.original else json.loads(REFERENCE.read_bytes())
    if args.original and not args.write:require(doc==json.loads(REFERENCE.read_bytes()),'different camera export')
    jet,rotor,optics=read('jet-cruise16'),read('rotor64')['frames'],read('client212')['optics']
    craft=json.loads((root.parent/'ASUE/Ready/Flight/Practice.json').read_bytes())['craft']
    data=args.runtime.read_bytes()
    runtime={(f,k):[list(struct.unpack_from('<5d',data,p+i*40)) for i in range(n)] if n else struct.unpack_from('<d',data,p)[0]
             for _,f,k,n,p in rows(data)}
    audited=[]
    for frame,src in doc['rows'].items():
        sel=flight.table_for(frame,craft,jet,rotor,read('client210')['curves'],optics)
        expected=set(jet['camera'] if frame=='jet' else optics[frame]['curves'])
        expected.discard('HelicopterRollPitchCurve')
        expected.update(k for k in sel if k.startswith('speed_'))
        require(set(src)==expected,str((frame,set(src)^expected)))
        for key,entry in src.items():
            v=entry['value']
            n=len(v) if isinstance(v,list) else 0
            legacy=sel[key]
            if v!=legacy:
                older=[[round(x,6) for x in p] for p in v] if n else round(v,6)
                require(legacy==older,frame+' unverified legacy deviation '+key)
            if not args.write:require(runtime.get((frame,key))==v,'wrong runtime '+frame+' '+key)
            audited.append([frame,key,entry['path'],entry['offset'],n,int(v!=legacy)])
    if args.write:
        REFERENCE.write_text(json.dumps(doc,ensure_ascii=False,indent=2)+'\n')
        print('Saved source references. Rebuild curves.dat and run the check without --write.')
        return
    if args.out:
        args.out.parent.mkdir(exist_ok=True,parents=True)
        with args.out.open('w',encoding='utf-8-sig',newline='') as f:
            writer=csv.writer(f)
            writer.writerow('frame field path offset knots legacy_rounded'.split())
            writer.writerows(audited)
    print('PASS camera:',len(doc['sha256']),'source files,',sum(x[-2]>0 for x in audited),'curves,',
          sum(x[-2] for x in audited),'knots,',sum(not x[-2] for x in audited),'speeds,',
          sum(x[-1] for x in audited),'legacy rounded rows. MH-33D HelicopterRollPitchCurve left unused.')
if __name__=='__main__':main()
