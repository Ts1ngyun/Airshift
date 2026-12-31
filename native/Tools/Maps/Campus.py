"""Retire covered parts of the visual HLOD shell, retaining the entire base for collision."""
from Native import struct,np,json,out,sformat
import subprocess,sys

def append_masks(folder,tool):
    mesh=folder/'SpaceCenter.hdmesh'
    bands=out/'SpaceCenter.bands'
    scene=out/'coarse.f32';marks=out/'visibility.u8'
    batches=[]
    with (folder/'SpaceCenter.airmap').open('rb')as f, scene.open('wb') as raw:
        f.seek(8);header=json.loads(f.read(struct.unpack('<I',f.read(4))[0]))
        for m in header['surfaces']:
            vv=np.frombuffer(f.read(36*m['vertices']),dtype=sformat)
            ff=np.frombuffer(f.read(4*m['indices']),dtype='<u4').reshape(-1,3)
            if not m['name'].startswith('World.HLOD0'):continue
            raw.write(vv['p'][ff].tobytes())
            tri=vv['p'][ff]
            x,y,z=tri.mean(1).T
            # The manufacturing campus has supplied roof skins, lifts,
            # antennae, gates and service decks. Its low shell wraps empty
            # corners with solid wedges, notably the hangar shutters.
            core=(abs(x)<320)&(abs(y)<350)&(z>101.55)&(tri[:,:,2].max(1)>102.)
            rim=(abs(x)<442)&(abs(y)<401)&(z>104.)&(tri[:,:,2].min(1)>96.5)
            if 'Rock' in m['name']:core[:]=False;rim[:]=False
            batches.append((m['name'],len(ff),core|rim))
    subprocess.run([tool,mesh,bands,scene,marks],check=True)
    sides=np.fromfile(marks,dtype='u1')
    assert len(sides)==sum(n for _,n,_ in batches)
    entries=[];start=0
    for tile,n,core in batches:
        remove=np.flatnonzero((sides[start:start+n]==3)|core).astype('<u4')
        start+=n
        if len(remove):entries.append((tile,n,remove))
    assert entries and len(entries)<=128
    with mesh.open('r+b')as f:
        assert f.read(8)==b'ASMMESH1' and f.read(64)==header['geometry'].encode()
        count=struct.unpack('<I',f.read(4))[0]
        for _ in range(count):
            f.seek(16,1)
            for _ in range(2):
                n,m=struct.unpack('<II',f.read(8))
                f.seek(n*36+m*4,1)
        assert f.tell()==f.seek(0,2),'unexpected mesh trailer'
        f.write(struct.pack('<8sI',b'ASMASK01',len(entries)))
        for name,faces,removed in entries:
            assert len(name.encode())<64 and len(removed)<=faces
            f.write(struct.pack('<64sII',name.encode(),faces,len(removed)))
            f.write(removed.tobytes())
        b=bands.read_bytes();assert len(b)==count and max(b)<=3
        f.write(struct.pack('<8sI',b'ASBAND01',count));f.write(b)
    info={k:[n,len(i)] for k,n,i in entries}
    print('SpaceCenter high mesh: retired',sum(a[1]for a in info.values()),'coarse faces in',len(info),'surfaces')
    record=folder/'SpaceCenter.details.json'
    data=json.loads(record.read_text())
    data['shellSurfaces']=len(entries);data['shellRetired']=sum(a[1]for a in info.values())
    data['bytes']=mesh.stat().st_size
    record.write_text(json.dumps(data,indent=2)+'\n')
    (folder/'SpaceCenter.shell.json').write_text(json.dumps(info,indent=2)+'\n')
if __name__=='__main__':append_masks(out/'Baked',sys.argv[1])
