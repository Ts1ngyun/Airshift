"""Verify the F-45A PC data used by Airshift, independently of the flight integrator.
The optional --original argument points to Flight16/F45A or a folder containing
all-curves.json, component-fields.csv and seat-and-input-checks.csv from the same handoff.
"""
import argparse, csv, hashlib, io, json, struct, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
CHECK=ROOT/'Reports/jet/pc-engine.json'
CONTROL=ROOT.parent/'ASUE/Project/assets/motion/jet-cruise16.json'
sys.path.insert(0,str(ROOT/'Tools'))
import flight
from flight_fields import rows

def require(ok,message):
    if not ok: raise ValueError(message)
def original(folder):
    raw={}
    def read(name,section):
        f=folder/section/name
        if not f.is_file(): f=folder/name
        data=f.read_bytes()
        raw[name]=hashlib.sha256(data).hexdigest()
        return data.decode('utf-8-sig')
    fields=list(csv.DictReader(io.StringIO(read('component-fields.csv','settings'))))
    item=json.loads(read('all-curves.json','curves'))
    names=['MinRpmPC','IdleRpmPC','MaxRpmPC','UpRpmChangeSpeedPC','LinearDampPC','AngularDampPC',
           'SpeedupEngineExtraForce','HighForwardSpeedSubStepCount','bEnableOnGroundExtraDamping',
           'FollowJetLerpSpeedRoll_TPP','SpeedUpExtraFOV','SpeedUpCameraShakeInterpSpeed','OverShoulderCamFOVLerpSpeed']
    keys=['input_value','output_value','interp_code','arrive_tangent','leave_tangent']
    extracted={c['curve_id']:[[k[n] for n in keys] for k in c['keys']] for c in item}
    require(len(item)==len(extracted)==75,'unexpected Flight16 curve set')
    raw_fields={s['field']:json.loads(s['raw']) for s in fields if s['field'] in names}
    require(len(raw_fields)==len(names),'missing PC field')
    rates=list(csv.DictReader(io.StringIO(read('seat-and-input-checks.csv','verification'))))
    for axis,component in [('Pitch','Up'),('Roll','Roll'),('Yaw','Steering')]:
        for phase in ('Rise','Fall'):
            field='MovementComp.'+component+'InputRate.'+phase.lower()+'_rate'
            row,=[r for r in rates if r['field']==field and r['source']=='BP_Jet_HD.uexp']
            raw_fields[axis+phase]=float(row['value'])
    return dict(source='Flight16/F45A, BP_Jet_HD.uexp',sha256=raw,
                unitsVerified=False,consumerVerified=False,fields=raw_fields,curves=extracted)
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--original',type=Path)
    p.add_argument('--write',action='store_true')
    p.add_argument('--runtime',type=Path,default=ROOT/'Content/Flight/curves.dat')
    args=p.parse_args()
    if args.write:
        if not args.original:p.error('--write requires --original')
        CHECK.write_text(json.dumps(original(args.original),indent=2)+'\n')
        print('Saved original PC curves and fields, rebuild curves.dat with Tools/flight.py')
        return
    doc=json.loads(CHECK.read_bytes())
    if args.original:require(original(args.original)==doc,'different export')
    source=json.loads(CONTROL.read_bytes())
    blob=args.runtime.read_bytes()
    def sample(n,p):
        return [list(struct.unpack_from('<5d',blob,p+40*i)) for i in range(n)] if n else struct.unpack_from('<d',blob,p)[0]
    live={k:sample(n,p) for i,model,k,n,p in rows(blob) if model=='jet'}
    for k,v in doc['fields'].items():require(live.get(k)==v,'scalar '+k)
    required=set(source['curves'])|{'OnGroundExtraDampingCurve'}
    for k in required:
        require(doc['curves'][k]==live.get(k),'knots '+k)
    missing=sorted(set(doc['curves'])-required)
    points=sum(len(doc['curves'][k]) for k in required)
    print('PASS F-45A PC',len(required),'curves,',points,'knots,',len(doc['fields']),'fields. Unselected:',', '.join(missing))
    def value(name,x):
        curve=live[name]
        require(all(k[2]==0 for k in curve),'expected linear damping')
        for a,b in zip(curve,curve[1:]):
            if x<=b[0]:return a[1]+(b[1]-a[1])*(x-a[0])/(b[0]-a[0])
        return curve[-1][1]
    for taxi,name in [(False,'MinRpmPC'),(True,'MaxRpmPC')]:
        thrust=next(k[1] for k in live['RpmAccelerationCurvePC'] if k[0]==live[name])*.01
        low,high=0.,400.
        for _ in range(64):
            x=(low+high)/2.
            resistance=live['LinearDampPC']*x/3.6+.01*value('NormalLinearVelocityDampingCurveXPC',x)
            if taxi:resistance+=.01*value('OnGroundExtraDampingCurve',x)
            if resistance>thrust:high=x
            else:low=x
        print(f"Airshift unit convention, level {'extra ground damping' if taxi else 'air'}, {name}, thrust={thrust:g}, equilibrium={x:.6f} km/h")
if __name__=='__main__':main()
