"""Compare selected MH6, AH64, QXY35 and shared flight curves with the
provided readable exports and the packed binary. Never edits the exports.
For a new handoff pass --json-root .../JSON --shared BlackHawk-13条曲线.json.
Use --write only to set up the reference after checking the handoff.
"""
import argparse, csv, hashlib, json, struct
from pathlib import Path
from flight_fields import rows, read, root

reference = root/'Reports/jet/rotor-original.json'
axes = {'SteeringInputRate':'Yaw','UpInputRate':'Pitch','RollInputRate':'Roll'}
columns = ('Time','Value','InterpMode','ArriveTangent','LeaveTangent')

def require(condition, message):
    if not condition: raise ValueError(message)
def digest(raw):
    return hashlib.sha256(raw).hexdigest()
def points(curve):
    keys=curve['Keys']
    require(keys and all(k.get('TangentWeightMode',0)==0 for k in keys),'weighted tangent')
    return [[k[c] for c in columns] for k in keys]
def extract(folder, shared_path, compact):
    docs={}
    for name, expected in compact['sources'].items():
        raw=(folder/name).read_bytes()
        require(digest(raw)==expected,'source changed '+name)
        docs[name]=json.loads(raw)['exports']
    raw=shared_path.read_bytes()
    origins={'sha256':{**compact['sources'],shared_path.name:digest(raw)},
             'components':{},'shared':{}}
    for key, value in json.loads(raw).items():
        require(value['path']=='/Game/BluePrints/Vehicles/BlackHawk/'+key,key)
        origins['shared'][key]=points(value)
    require(len(origins['shared'])==13,'shared row count')
    for frame, group in compact['frames'].items():
        code=group['code']
        path='BluePrints/Vehicles/'+code+'/'
        main=path+'BP_'+code+'_HD.json'
        exports=docs[main]
        component,=[e['properties'] for e in exports if e['name']=='MovementComp']
        result={}
        # Account for the propeller animation on the vehicle rather than MovementComp.
        for key in group['curves']:
            entry=component.get(key)
            if key=='PropellerRotMaxSpeedWithRPMCurve':
                entry,=[e['properties'][key] for e in exports if key in e.get('properties',{})]
            if isinstance(entry,dict):
                source=entry['EditorCurveData']
            else:
                require(key in component.values(),frame+' missing reference '+key)
                source,=[e['properties']['FloatCurve'] for e in docs[path+key+'.json'] if e['class']=='CurveFloat']
            result[key]=points(source)
        for key in group['fields']:
            result[key]=component[key]
        require(result=={**group['fields'],**group['curves']},'component mismatch '+frame)
        origins['components'][frame]=digest(json.dumps(result,sort_keys=True,separators=(',',':')).encode())
    return origins

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--json-root',type=Path)
    parser.add_argument('--shared',type=Path)
    parser.add_argument('--out',type=Path)
    parser.add_argument('--write',action='store_true')
    parser.add_argument('--runtime',type=Path,default=root/'Content/Flight/curves.dat')
    a=parser.parse_args()
    if bool(a.json_root)!=bool(a.shared):parser.error('pass both source locations')
    data=read('rotor64')
    if a.json_root:
        proof=extract(a.json_root,a.shared,data)
        if a.write:
            reference.write_text(json.dumps(proof,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
            print('Recorded source comparison. Rebuild curves.dat and verify without --write.')
            return
        require(proof==json.loads(reference.read_bytes()),'changed raw source')
    elif a.write:parser.error('source files required')
    else:proof=json.loads(reference.read_bytes())
    old=read('client210')['curves']
    original=proof['shared']
    require(set(original)==set(old),'mismatched shared data')
    changed={key for key in old if old[key]!=original[key]}
    require(len(changed)==6,'unexpected number of legacy shared fields')
    for key in changed:
        require([[round(c,6) for c in row] for row in original[key]]==old[key],
                'older export is not six-decimal data '+key)
    runtime=a.runtime.read_bytes()
    binary={(model,key):[list(struct.unpack_from('<5d',runtime,off+40*i)) for i in range(count)]
           if count else struct.unpack_from('<d',runtime,off)[0] for _,model,key,count,off in rows(runtime)}
    checked=[]
    for name,profile in data['frames'].items():
        active={**profile['fields'],**profile['curves']}
        require(digest(json.dumps(active,sort_keys=True,separators=(',',':')).encode())==proof['components'][name],
                'unverified component '+name)
        package={}
        for key,value in active.items():
            if key in axes:
                for phase in ('Rise','Fall'): package[axes[key]+phase]=value[phase+'Rate']
            else: package[key]=value
        if name!='transport':
            for key,curve in original.items():package.setdefault(key,curve)
        for key,value in package.items():
            shared=key not in active and key in original
            require(binary.get((name,key))==value,f'wrong runtime value {name}:{key}')
            checked.append((name,key,'BlackHawk' if shared else profile['code'],len(value) if type(value)==list else 0,
                            int(shared and key in changed),1))
    if a.out:
        a.out.parent.mkdir(exist_ok=True,parents=True)
        with a.out.open('w',newline='',encoding='utf-8-sig') as fp:
            w=csv.writer(fp)
            w.writerow(['aircraft','field','source','knots','legacy_rounded','equal_to_runtime'])
            w.writerows(checked)
    print('PASS',len(proof['sha256']),'source fingerprints,',len(checked),'rows,',
          sum(x[3]>0 for x in checked),'curve uses,',sum(x[3] for x in checked),'knots,',
          sum(x[4] for x in checked),'legacy rounded uses on two aircraft')
if __name__=='__main__':main()
