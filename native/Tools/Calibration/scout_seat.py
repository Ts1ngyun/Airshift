"""Check the supplied scout pilot seat, local model origin and shared sight.

The ordinary check uses the packaged manifest and has no extra dependency.
Optional --source points at an already exported Content and JSON tree.
Optional --ready uses the original ASUE handoff for the one GLB export.
"""
from pathlib import Path
import argparse, hashlib, json, struct, sys, math
root=Path(__file__).resolve().parents[2]
record=root.parent/'ASUE/Ready/Flight/ScoutSeat.json'
header=root/'Source/Airshift/Sim/ScoutSeat.inl'
model=root/'Content/Flight/Models/Cabin_scout.asmesh'
def digest(data): return hashlib.sha256(data).hexdigest()
def selected(base):
    docs={}
    def read(path):
        data=(base/path).read_bytes()
        docs[path]=digest(data)
        return data
    bp=json.loads(read('JSON/BluePrints/Vehicles/MH6/BP_MH6_HD.json'))
    slots,=[a['properties']['SeatConfig'] for a in bp['exports'] if a['name']=='Default__BP_MH6_HD_C']
    seats={s['key']:s['value'] for s in slots}
    filename='Models/Vehicles/LittleBird/UI/LittleBird_Preview'
    mesh=json.loads(read('JSON/'+filename+'.json'))
    body=read('Content/'+filename+'.uexp')
    assert mesh['exports'][0]['class']=='SkeletalMesh' and mesh['exports'][0]['size']==len(body)-4
    names=mesh['names']
    # Only the reference pose of the supplied LittleBird_Preview is read.
    offset=2176
    count,=struct.unpack_from('<i',body,offset)
    assert count==33
    origin=offset+4
    poses=origin+12*count
    assert struct.unpack_from('<i',body,poses)==(count,)
    anchors={}
    for k in range(count):
        idx,number,parent=struct.unpack_from('<iii',body,origin+12*k)
        assert -1<=parent<k and 0<=idx<len(names)
        if k not in (0,1,4,5):continue
        q=struct.unpack_from('<10f',body,poses+4+40*k)
        assert max(map(abs,q[:3]))<1.e-5 and abs(abs(q[3])-1)<1.e-5 and max(abs(x-1) for x in q[7:])<1.e-5
        if k<=1:
            assert names[idx] in ('Root','Point_Bodycontrol') and max(map(abs,q[4:7]))<.0001
            continue
        assert parent==1 and number==0
        seat=seats[names[idx]]
        anchors[names[idx]]={'position':seat['SeatPosType'].split('::')[-1],
            'control':seat['SeatInteractionType'].split('::')[-1],
            'preview_cm':list(q[4:7])}
    return dict(source_sha256=docs,seats=anchors)
def check(s):
    left=s['seats']['Point_Seat_01'];right=s['seats']['Point_Seat_02']
    assert (left['position'],left['control'])==('Seat_FL','Drive')
    assert (right['position'],right['control'])==('Seat_FR','Ride')
    y=left['preview_cm'][1]/100
    assert -.5<y<-.2 and right['preview_cm'][1]>0 and math.isfinite(y)
    return y
def cook(base,y=None):
    sys.path.insert(0,str(root/'Tools'))
    import fleet
    source=fleet.Sources(base)
    row,=[r for r in json.loads(source.read('Ready/Models/manifest.json')) if Path(r['file']).stem=='Cabin_scout']
    data,info=fleet.asset(source,row,fleet.new_palette(),scout_y=y)
    return data,dict(glb_sha256=source.used['Ready/Models/Cabin_scout.glb'],mesh_sha256=digest(data),
                     local_eye_m=list(info['eye_m']),triangles=info['triangles'],bounds_m=info['bounds_m'])
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source',type=Path);p.add_argument('--ready',type=Path)
    p.add_argument('--write',action='store_true')
    a=p.parse_args()
    if a.write:
        if not (a.source and a.ready):p.error('Both reference folders are required for --write')
        result=selected(a.source)
        data,output=cook(a.ready,check(result))
        result['model']=output
        record.write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
        model.write_bytes(data)
    result=json.loads(record.read_bytes())
    y=check(result)
    if a.source:
        subset=selected(a.source)
        assert all(v==result[k] for k,v in subset.items())
    if a.ready:
        actual,info=cook(a.ready)
        assert actual==model.read_bytes() and info==result['model']
    assert result['model']['local_eye_m'][1]==y
    assert result['model']['mesh_sha256']==digest(model.read_bytes())
    text=('// Generated from the user-supplied MH6 seat roles and preview anchors.\n'
          '// Seat_FL drives. Positive local Y points right. This is a seat reference, not a head socket.\n'
          'constexpr double scoutPilotY='+repr(y)+';\n')
    if a.write:header.write_bytes(text.encode())
    assert header.read_text()==text
    print('PASS scout Seat_FL Drive',round(y,6),'m, Seat_FR Ride, 1P mesh and active sight offset verified')
if __name__=='__main__':main()
