from pathlib import Path
import os,re,sys,json,math,struct,collections,csv
site=Path(__file__).resolve().parent
rr=Path(os.environ["AIRSHIFT_SCENES"]).resolve()
out=Path(os.environ["AIRSHIFT_OUTPUT"]).resolve()
import worldUE as loose
from AirshiftTerrain import load
def pkg(p):
 loose.assets['_']=p
 return loose.Package('_')
def maps(kin,mask='*.umap'):
 return (rr/kin).rglob(mask)
def ccount(a,n=18):return collections.Counter(a).most_common(n)
def brief(v,n=340):return str(v)[:n]

def val(x):
 if type(x)==dict and x.get('kind') in ('EncVector','EncRotator','EncVector3','EncVector3D','EncQuat') and x.get('size') in (12,16):
  return struct.unpack('<'+str(x['size']//4)+'f',bytes.fromhex(x['data']))
 return x
def rot(x):return val(x.get('RelativeRotation',(0.,0.,0.)))
def loc(x):return val(x.get('RelativeLocation',(0.,0.,0.)))
def scal(x):return val(x.get('RelativeScale3D',(1.,1.,1.)))


def cleanname(s):
 return re.sub(r'_[0-9]+$','',s)
def allrows(kin,topic='meshes'):
 with (out/(kin+'_'+topic+'.jsonl')).open() as src:
  for l in src:yield json.loads(l)

from collections import Counter,defaultdict
for kin in ['iceland','spacecenter']:
 fs=sorted(maps(kin));t=load(kin);count=Counter();stats=Counter();kinds=Counter();asset=defaultdict(Counter)
 logs={topic:(out/(kin+'_'+topic+'.jsonl')).open('w') for topic in ['meshes','bodies','placements','volumes','lights','special']}
 def emit(which,item):
  logs[which].write(json.dumps(item,separators=(',',':'),ensure_ascii=False)+'\n');count[which]+=1
 for ix,p in enumerate(fs):
  group=p.parent.name;root=p.relative_to(rr/kin).with_suffix('').as_posix().replace('Content/','/Game/');key=p.stem
  try:q=pkg(p)
  except Exception as ex:
   print(kin,'failed',p.stem,type(ex),ex,flush=True);stats['read failed']+=1;continue
  for r in q.imports:
   if r['cls'] in ('StaticMesh','PhysXSerialBodySetup','MaterialInstanceConstant','SkeletalMesh','Texture2D','LandscapeOccluder') and r['outer']<0:
    name=q.obj(r['outer'])
    if name.startswith('/Game/'):asset[(r['cls'],name)][root]+=1
  stats['map']+=1;stats['exports']+=len(q.exports)
  byid={};get=byid.get
  for i,r in enumerate(q.exports):
   if 'error' in r:stats['no props']+=1
   a=r.get('props',{})
   if r['class'].endswith('Component') and not a.get('AttachParent'):
    byid[(r['outer'],r['name'])]=r
  for i,r in enumerate(q.exports):
   a=r.get('props',{});cl=r['class'];name=r['name'];idx=r['outer']-1
   kinds[cl]+=1
   if idx<0:continue
   parent=q.exports[idx]
   owner=parent['name'];g=parent.get('props',{});actor=parent['class']
   if not cl.endswith('Component') or 'Component' in actor:continue
   pos=loc(a);rs=rot(a);s=scal(a)
   if not all(isinstance(b,(tuple,list)) and len(b)==3 for b in (pos,rs,s)):stats['unknown loc']+=1;continue
   link=a.get('AttachParent')
   if link:
    pr=get((r['outer'],link))
    if not pr:stats['no direct root']+=1;continue
    rt=pr['props'];base=loc(rt)
    if not isinstance(base,tuple):continue
    rrot=rot(rt);rsca=scal(rt)
    if rrot!=(0,0,0) or rsca!=(1,1,1):
     stats['rotated parent']+=1
     if not (isinstance(rrot,tuple) and isinstance(rsca,tuple)):continue
     from scipy.spatial.transform import Rotation
     mat=Rotation.from_euler('ZYX',[rrot[1],-rrot[0],-rrot[2]],degrees=True)
     tpos=mat.apply([b*c for b,c in zip(pos,rsca)])
     pos=tuple(a+b for a,b in zip(base,tpos))
     s=tuple(a*b for a,b in zip(rsca,s))
     yaw,pitch,roll=(mat*Rotation.from_euler('ZYX',[rs[1],-rs[0],-rs[2]],degrees=True)).as_euler('ZYX',degrees=True)
     rs=(-pitch,yaw,-roll)
    else:pos=tuple(a+b for a,b in zip(base,pos))
   if t.spacing(*pos[:2]) is None:
    stats['outside']+=1;continue
   z=t.height(*pos[:2]);h=(pos[2]-z)*.01
   if cl=='PhysXSerialComponent':
    for b in a.get('SerialBodyInstances',[]):
     if not isinstance(b,dict) or 'Location' not in b:continue
     v=tuple(x+y for x,y in zip(pos,b['Location']))
     if t.spacing(*v[:2]) is None:continue
     emit('bodies',[group,key,b['BodySetup'],[round(x,3) for x in t.local(*v)],b['Rotation'],b['Scaling'],round((v[2]-t.height(*v[:2]))*.01,3),b.get('SourceInfo',''),b.get('Flag')])
   elif cl in ['StaticMeshComponent','InstancedStaticMeshComponent','HierarchicalInstancedStaticMeshComponent','SplineMeshComponent'] and a.get('StaticMesh'):
    emit('meshes',[group,key,a.get('StaticMesh'),[round(v,3) for v in t.local(*pos)],[round(v,3) for v in rs],[round(v,4) for v in s],round(h,3),a.get('BodyInstance',{}).get('CollisionProfileName',''),bool(a.get('bVisible',True)),owner])
   elif cl in ['BoxComponent','BrushComponent','CapsuleComponent','SplineAreaComponent']:
    emit('volumes',[group,key,actor,owner,t.local(*pos),rs,s,round(h,3),a.get('BoxExtent'),a.get('Box3D')])
   elif cl in ['RectLightComponent','SpotLightComponent','PointLightComponent','DecalComponent']:
    emit('lights',[group,key,actor,owner,t.local(*pos),rs,s,round(h,3),a.get('DecalSize'),a.get('DecalMaterial','')])
   elif not link and (cl=='SceneComponent' or g.get('RootComponent')==name):
    emit('placements',[group,key,actor,owner,t.local(*pos),rs,s,round(h,3),g.get('SpawnerID'),g.get('VehicleType')])
   if (g.get('SpawnerID') or 'Flag_Point' in owner) and not link:
    emit('special',[group,key,owner,actor,t.local(*pos),rs,s,round(h,3),g.get('SpawnerID'),g.get('VehicleType')])
  if ix%300==0:print(kin,ix,stats,count,flush=True)
 for f in logs.values():f.close()
 with (out/(kin+'-dependencies.csv')).open('w',encoding='utf-8-sig',newline='') as f:
  wr=csv.writer(f);wr.writerow(['类型','外部对象','首次引用的场景','引用关卡数'])
  for (kind,path),a in sorted(asset.items(),key=lambda r:-len(r[1])):wr.writerow([kind,path,next(iter(a)),len(a)])
 (out/(kin+'-stat.json')).write_text(json.dumps([stats,count,kinds],indent=2))
 print(kin,stats,count,Counter(z[0] for z in asset),flush=True)
