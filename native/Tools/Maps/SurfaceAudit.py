"""Verify that material sections from a local scene bake address exactly the
same vertices and triangle order as the final, separately occlusion-baked mesh.
The final mesh and source UVs are never overwritten by this program."""
from pathlib import Path
from collections import Counter
import struct,os,json,hashlib
import numpy as np
def verify(root,assembled):
    dst=root/'SpaceCenter.hdmesh'
    src=assembled/'Baked'/'SpaceCenter.hdmesh'
    queue=json.loads((assembled/'SpaceCenter.sections.json').read_bytes())
    totals=[0,0];updated=0;counts=Counter()
    with dst.open('rb') as a,src.open('rb') as b:
        header=a.read(76)
        if header!=b.read(76) or header[:8]!=b'ASMMESH1':raise ValueError('wrong material geometry')
        cells=struct.unpack_from('<I',header,72)[0]
        if len(queue)!=cells*2:raise ValueError('section count mismatch')
        for cell in range(cells):
            if a.read(16)!=b.read(16):raise ValueError(('bounds',cell))
            for level in range(2):
                rec=a.read(8)
                if rec!=b.read(8):raise ValueError(('LOD',cell,level))
                v,n=struct.unpack('<II',rec)
                x,y=(np.frombuffer(f.read(36*v),np.uint8).reshape(-1,36) for f in (a,b))
                if not np.array_equal(x[:,:32],y[:,:32]):raise ValueError(('uv or vertex order',cell,level))
                updated+=int(np.any(x[:,32:36]!=y[:,32:36],1).sum())
                if a.read(n*4)!=b.read(n*4):raise ValueError(('indices',cell,level))
                runs=queue[cell*2+level]
                if sum(k*3 for k,_ in runs)!=n or min(k for k,_ in runs)<1:raise ValueError('triangle coverage')
                totals[level]+=n//3
                if not level:
                    for k,name in runs:counts[name]+=k
        if b.read(1):raise ValueError('unexpected rebuilt mesh trailer')
        extra=len(a.read())
    result=dict(mesh=hashlib.file_digest(dst.open('rb'),'sha256').hexdigest(),
                sections=hashlib.file_digest((assembled/'SpaceCenter.sections.json').open('rb'),'sha256').hexdigest(),
                cells=cells,triangles=totals,shadedVertices=updated,occlusionTrailer=extra,materials=len(counts))
    print(result,flush=True)
    (assembled/'verified-sections.json').write_text(json.dumps(result,indent=2))
    return counts
if __name__=='__main__':verify(Path(__file__).resolve().parents[2]/'Content/Flight/Maps',Path(os.environ['AIRSHIFT_OUTPUT']))
