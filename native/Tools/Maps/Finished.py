from Native import *
import zlib
from PIL import ImageDraw
# Small fit corrections only. The reference mesh of a distant cliff can
# cross an intentional opening in the 1m landscape used by the game.
def shaft(v,nn,uv,faces):
 a,b=126.69515625,-560.8290625
 d=np.asarray(v[:,0]-a);e=np.asarray(v[:,1]-b)
 keep=(d.min()>=22 or d.max()<=-22 or e.min()>=22 or e.max()<=-22 or v[:,2].max()<=274.)
 if keep:return v,nn,uv,faces
 tri=v[faces]
 near=((tri[:,:,0].min(1)<a+10.)&(tri[:,:,0].max(1)>a-10.)&(tri[:,:,1].min(1)<b+10.)&(tri[:,:,1].max(1)>b-10.)&(tri[:,:,2].max(1)>274.))
 if not np.count_nonzero(near):return v,nn,uv,faces
 # Clip crossing triangles, carrying original vertex normals and texture coordinates.
 attr=np.column_stack([v,nn,uv]);piece=[];indices=[]
 cut=6.85
 hs=np.column_stack((np.cos(np.arange(16)*tau/16),np.sin(np.arange(16)*tau/16)))
 for t in faces[near]:
  poly=list(attr[t])
  for m,n in hs:
   if len(poly)<3:break
   inside=[];outside=[]
   g=[m*(k[0]-a)+n*(k[1]-b)-cut for k in poly]
   for j,r in enumerate(poly):
    if (g[j-1]<0)!=(g[j]<0):
     vtx=poly[j-1]+(r-poly[j-1])*(g[j-1]/(g[j-1]-g[j]))
     inside.append(vtx);outside.append(vtx)
    (inside if g[j]<0 else outside).append(r)
   if len(outside)>=3:
    start=len(v)+len(piece);piece.extend(outside)
    indices.extend((start,start+i,start+i+1) for i in range(1,len(outside)-1))
   poly=inside
 if not piece:return v,nn,uv,faces[~near]
 arr=np.vstack([attr,np.array(piece)])
 return arr[:,:3],arr[:,3:6],arr[:,6:],np.vstack([faces[~near],np.asarray(indices,'<u4')])
def groundpatch(k):
 # Non-repeating dirt detail comes from the uploaded landscape. Use a single
 # nearby stone sample for the handful of absent external cliff instances.
 im=Image.open(site/'maps'/k/'albedo.png').convert('RGB')
 a=np.array(im);h,w,_=a.shape
 T=load(k);ux,uy,uz=T.world(118.,-525.,300.)
 x0,y0,x1,y1=T.limits_cm
 x=round((ux-x0)*w/(x1-x0));y=round((uy-y0)*h/(y1-y0))
 q=a[y-56:y+56,x-56:x+56].astype(float)
 value=q.mean(axis=2)
 g=nd.gaussian_filter(value,3.)
 grain=np.clip((value-g)*1.1, -41.,48.)
 t=np.array([125.,119.,105.])+(.5*(value-value.mean())+grain)[:,:,None]
 a=np.vstack([t,t[::-1]])
 a=np.hstack([a,a[:,::-1]])
 tile=Image.fromarray(np.clip(a,0,255).astype('u1')).convert('RGBA')
 return *tile.size,tile.tobytes()
def roadpaint(dry):
 # A short asphalt tile in UV coordinates. Lines follow the original road
 # surface continuously, including turns and cuts between streamed segments.
 w,h=1024,512
 rng=np.random.default_rng(17111)
 a=np.zeros((h,w,4),dtype='f4');a[:,:,3]=255
 y,x=np.mgrid[:h,:w]
 a[:,:,:3]=np.array((97,94,89) if dry else (84,86,85))
 seam=np.maximum(0.,1.-np.minimum((x%231),231-(x%231))*.95)
 grain=rng.normal(0,6,(h,w))
 g=grain+nd.gaussian_filter(rng.normal(0,27,(h,w)),[2.7,6.7],mode='wrap')+8*np.cos(y/25.)-seam*12.
 a[:,:,:3]+=g[:,:,None]
 for j in [0,256]:
  for y0 in [j+21,j+232]:a[y0:y0+4,:,:3]=[211,205,185]
  for y0 in [j+125,j+131]:
   a[y0:y0+3,:(w*47)//100,:3]=[216,171,74]
   a[y0:y0+3,w*58//100:w*91//100,:3]=[204,163,90]
 a[:,:,:3]+=grain[:,:,None]*.8
 return w,h,np.clip(a,0,255).astype('u1').tobytes()
def colformat(tag,name,part,matid):
 n=part.lower();kt=name.lower()
 if any(t in n for t in ('rock','cliff','cave')):return (130,125,112)
 if 'glass'in n or 'glass'in kt:return (54,88,108)
 if 'rubber'in n or 'wire' in n:return (46,53,54)
 if 'asphalt' in n:return ASPHALT
 if 'light' in n and 'high' not in n:return (178,186,182)
 if 'pipe' in n:return (108,113,110)
 if 'launch' in kt or 'rocket' in kt:
  if 'decal'in n:return (72,104,112)
  return [(212,213,201),(118,143,155),(60,75,88),(191,115,65),(155,164,163),(85,115,127)][matid%6]
 if 'hlight' in kt and matid%4==1:return (74,118,78)
 if 'metal'in n or 'balustrade'in n or 'beam' in n:return (104,112,114)
 if 'concrete' in n:return (136,140,135)
 if 'wall' in n or 'floor' in n:return (147,151,148)
 palette=[(152,164,163),(103,114,120),(172,170,156),(88,106,110),(180,184,177)]
 return palette[zlib.crc32(part.encode())%len(palette)]
class Finished(Inputs):
 def __init__(self,k):
  super().__init__(k)
  self.island=k=='iceland';self.paths=[]
  if self.island:self.bed=self.new('RockClad',self.m.add_texture(*groundpatch(k)))
  self.blacktop=self.new('Highway',self.m.add_texture(*roadpaint(not self.island)))
  self.startRoads=[]
 def detail(self):
  # Use one actual placement per physical component, suppressing the bake-level
  # duplicates and graphics-quality alternatives present in the source archive.
  tally=collections.Counter();dedup=set()
  for lower,items in self.addresses.items():
   p,g,num,sizes,origin,ext,mt,secs=items[0]
   if g=='ProxyMesh' or lower not in self.registry:continue
   if 'water'in lower or 'decal'in lower or 'collision'in lower or 'volume'in lower:continue
   road=g=='Road'
   if road and not any(t in lower for t in ('asphalt_mesh','soil_mesh','soil_pcgramp_mesh')):continue
   if not road and any(t in lower for t in ('macadam_','metal_edging','barrel','controller','console','enclosure','meshenc','tarmacpipeline_01i','_ruin','sound','pillaroffire')):continue
   if not road and self.island and not any(t in lower for t in ('cave_road','tunner_','tarmac','mechanicalstruc','door','industrial_plate')):continue
   important='cave_road' in lower or 'rocket_01_01'in lower or 'launchlauncher'in lower
   if not road and not self.island and not any(t in lower for t in ('launchlauncher','rocket','bridge','ctcontrol','hlight','assemblyarea','productionarea','walkway')):continue
   if important and 'cave_road' in lower:goal=19400
   elif 'rocket_01_01'in lower:goal=11800
   elif important:goal=3300
   elif 'bridge'in lower:goal=4700
   elif road:goal=max(sizes)
   elif 'tunner'in lower:goal=157
   elif 'tarmac' in lower:goal=730
   elif 'glass'in lower:goal=250
   elif 'interwall'in lower:goal=130
   else:goal=360
   lod=next((i for i,f in enumerate(sizes)if f<=goal),num-1)
   # Choose one level for each object before transforming it into the common metre frame.
   q,h=sm(p);V,N,U,F,C=lods(p,(q,h))[lod]
   base=np.array([*self.worldBase])
   colors=np.full(len(V),packed(STEEL),dtype='<u4')
   for mid,begin,count in secs[lod]:
    name=(mt[mid]or '')if mid<len(mt) else ''
    colors[F[begin:begin+count].ravel()]=packed(colformat(self.tag,lower,name,mid))
   uv=U[:,0]
   for group,layer,key,origin,angle,scale,alt,profile,active,owner in self.registry[lower]:
    if not active or group in ('LightMapBakeLevel','Decorations_SQ','Decorations_SSQ','GenericConfig','Distant')or min(abs(j)for j in scale)<.00001:continue
    sig=(lower,tuple(round(r*10.)for r in origin),tuple(round(r) %360 for r in angle),tuple(round(r*100.)for r in scale))
    if sig in dedup:continue
    dedup.add(sig)
    rot=Rotation.from_euler('ZYX',[angle[1],-angle[0],-angle[2]],degrees=True)
    xyz=rot.apply(V*(.01*np.array(scale)))+origin
    if xyz[:,0].max()>self.x1 or xyz[:,0].min()<self.x0 or xyz[:,1].max()>self.y1 or xyz[:,1].min()<self.y0 or xyz[:,2].max()<=0 or xyz[:,2].max()>480:continue
    normals=rot.apply(N/scale)
    faces=F
    if np.prod(scale)<0.:faces=F[:,::-1].copy()
    faceUV=uv
    original=len(faces)
    kind='地标'
    if road:
     if 'asphalt_mesh' in lower:
      kind='沥青路'
      self.startRoads.append(np.copy(xyz))
      albedo=(252,252,251);batch=self.blacktop
     else:
      kind='土路'
      albedo=(120,101,84);batch=self.roads
     base=np.array([self.h(x,y)for x,y in xyz[:,:2]])
     # Retain the supplied deck where possible. Interpolated terrain can stand
     # higher than a road at native resolution. Seat the top just above it.
     xyz[:,2]=np.maximum(base+.095,xyz[:,2]+.056)+(.071 if kind=='沥青路' else 0.)
     emit(batch,xyz,normals,faceUV,faces,albedo)
    else:
     kind='隧道' if 'tunner'in lower else '机坪' if 'tarmac'in lower else '洞底' if 'cave_road'in lower else '发射设施' if important else '建筑'
     if kind=='洞底':
      emit(self.bed,xyz,normals,xyz[:,:2]*.054,faces,(217,220,218))
     else:emit(self.static,xyz,normals,faceUV,faces,colors)
    tally[kind]+=original
    self.features[kind+'构件数']+=1
    self.provenance.append([kind,p.relative_to(rr/(self.tag+'2')).as_posix(),layer,lod,original,0,*origin,key])
  print(self.tag,'detail',tally,flush=True)

 def trimShaft(self,v,n,coord,f):return shaft(v,n,coord,f)
