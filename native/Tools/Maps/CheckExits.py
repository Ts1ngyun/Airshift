"""Sweep the three SpaceCenter patrols on actual pavement against both detail levels.
Only uses the pre-existing outer exit roads. The game never generates new lane decks.
"""
from pathlib import Path
import os,sys,struct,json,collections
import numpy as np
from scipy.spatial import cKDTree
base=Path(sys.argv[1] if len(sys.argv)>1 else os.environ["AIRSHIFT_OUTPUT"]+'/Baked')
def load_base():
 with (base/'SpaceCenter.airmap').open('rb')as f:
  assert f.read(8)==b'AIRMAP01'
  header=json.loads(f.read(struct.unpack('<I',f.read(4))[0]))
  assert header['mapName']=='航天基地'
  for s in header['surfaces']:
   v=np.frombuffer(f.read(36*s['vertices']),'<f4').reshape(-1,9)
   t=np.frombuffer(f.read(4*s['indices']),'<u4').reshape(-1,3)
   yield s['name'],v,t
def detailed():
 with (base/'SpaceCenter.hdmesh').open('rb')as f:
  assert f.read(8)==b'ASMMESH1'
  f.read(64)
  for i in range(struct.unpack('<I',f.read(4))[0]):
   x,y,z,r=struct.unpack('<4f',f.read(16))
   for j in range(2):
    n,k=struct.unpack('<II',f.read(8))
    if tree.query([x,y])[0]>r+8:f.seek(n*36+k*4,1);continue
    v=np.frombuffer(f.read(n*36),'<f4').reshape(-1,9)
    t=np.frombuffer(f.read(k*4),'<u4').reshape(-1,3)
    yield 'hd'+str(j)+'-'+str(i),v,t
with (base/'SpaceCenter.airmap').open('rb')as f:
 f.seek(8);m=json.loads(f.read(struct.unpack('<I',f.read(4))[0]))
paths=[];travel=[];summary={}
for r in m['routes']:
 if not r['speedKmh']:continue
 p=np.array(r['points'])
 d=np.linalg.norm(np.diff(p[:,:2],axis=0),axis=1)
 path=np.r_[0.,np.cumsum(d)]
 stations=np.linspace(0,path[-1],int(path[-1]*2)+2)
 center=np.column_stack([np.interp(stations,path,c)for c in p.T])
 tangent=np.gradient(center[:,:2],axis=0);tangent/=np.linalg.norm(tangent,axis=1)[:,None]
 side=np.column_stack((-tangent[:,1],tangent[:,0],np.zeros(len(center))))
 for offset in [0.,-1.3,1.3,-2.,2.]:paths.append(center+offset*side)
 travel.append((r['unit'],len(center)*5))
 summary[r['unit']]={'length_m':round(path[-1],1),'stations':len(center),'waypoints':len(p),'speed_kmh':r['speedKmh'],'max_grade_pct':round(float(np.max(abs(np.diff(p[:,2])/d)))*100,1)}
assert len(travel)==3
points=np.vstack(paths);q=points[:,:2];tree=cKDTree(q)
def heights(geom,verts,faces,label,baseOnly=False):
 x=verts[:,:3]
 lo=x[faces].min(1);hi=x[faces].max(1)
 dist=np.linalg.norm((hi-lo)[:,:2],axis=1)/2
 centers=(hi+lo)[:,:2]*.5
 select=np.nonzero((hi[:,2]>87)&(lo[:,2]<128.)&(tree.query(centers,distance_upper_bound=50.)[0]<=dist+.0001))[0]
 if len(select)==0:return
 rows=tree.query_ball_point(centers[select],dist[select]+.0001)
 n=np.fromiter((len(k)for k in rows),dtype=int)
 iix=np.repeat(select,n);jix=np.concatenate(rows).astype(int)
 a,b,c=np.split(x[faces[iix]].astype(float),3,axis=1)
 a=a[:,0];u=b[:,0]-a;v=c[:,0]-a
 den=u[:,0]*v[:,1]-u[:,1]*v[:,0]
 t=q[jix]-a[:,:2]
 with np.errstate(divide='ignore',invalid='ignore'):
  s=(t[:,0]*v[:,1]-t[:,1]*v[:,0])/den
  r=(t[:,1]*u[:,0]-t[:,0]*u[:,1])/den
  keep=(np.abs(den)>1.e-9)&(s>=-.00005)&(r>=-.00005)&(s+r<=1.00005)
 hit=jix[keep];height=a[keep,2]+s[keep]*u[keep,2]+r[keep]*v[keep,2]
 if not baseOnly:
  use=height<points[hit,2]+5.
  hit=hit[use];height=height[use]
 np.maximum.at(geom,hit,height)
 if label!='Highway' and len(hit):
  excess=height-points[hit,2]
  if max(excess)>.56: print('candidate',label,'max +',round(float(max(excess)),2),'m at',points[hit[np.argmax(excess)]].round(2),'samples',sum(excess>.56),flush=True)
pave=np.zeros(len(q));other=np.zeros(len(q));hi=np.zeros(len(q));mid=np.zeros(len(q))
for name,v,t in load_base():
 assert name not in ('Road surfaces','Markings')
 if name=='Highway':heights(pave,v,t,name,True)
 else:heights(other,v,t,name)
for name,v,t in detailed():heights(hi if name.startswith("hd0")else mid,v,t,name)
pos=0
for unit,n in travel:
 take=slice(pos,pos+n)
 err=abs(pave[take]-points[take,2]);above=np.maximum(np.maximum(hi,mid),other)[take]-pave[take]
 summary[unit].update(samples=n,missingRoad=int(sum(pave[take]<1)),maxCrossfallMetres=round(float(max(err)),3),obstacleSamples=int(sum(above>.56)))
 pos+=n
print(json.dumps(summary,indent=1),flush=True)
(base/'SpaceCenter.approaches.json').write_text(json.dumps(summary,indent=2)+'\n')
assert all(not item['missingRoad'] and not item['obstacleSamples']and item['maxCrossfallMetres']<.60 for item in summary.values())
