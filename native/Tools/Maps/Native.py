from Architecture import *
from Static import *
from functools import cached_property
from collections import defaultdict
sformat=np.dtype([('p','<f4',3),('n','<f4',3),('uv','<f4',2),('paint','<u4')])
def emit(B,v,n,uv,f,c):
 if not len(v) or not len(f):return
 assert np.isfinite(v).all() and np.isfinite(uv).all()
 n=np.asarray(n).copy();m=np.linalg.norm(n,axis=1);bad=(m<.25)
 n[bad]=[0.,0.,1.];n/=np.maximum(.01,np.linalg.norm(n,axis=1))[:,None]
 values=np.zeros(len(v),dtype=sformat)
 values['p']=v;values['p'][:,2]=np.maximum(v[:,2],0.)
 values['n']=n;values['uv']=uv
 if isinstance(c,tuple):values['paint']=packed(c)
 else:values['paint']=c
 B.vertices+=values.tobytes()
 B.indices+=(np.asarray(f,dtype='<u4')+B.count).tobytes()
 B.count+=len(v)
def ascolor(v):
 h=np.rint(v).clip(0,255).astype('<u4')
 return h[:,0]|(h[:,1]<<8)|(h[:,2]<<16)|(255<<24)
class Inputs(Zone):
 def __init__(self,k):
  super().__init__(k)
  self.worldBase=np.array([*self.t.origin_xy_cm,self.t.z_min_cm])
  self.registry={};self.provenance=[];self.origBounds=[];self.chart=None
  self.static=self.new('Structures')
  self.addresses=defaultdict(list)
  for p,grp,num,sizes,origin,ext,material,groups in json.loads((out/(k+'-decoded.json')).read_text()):
   self.addresses[Path(p).stem.casefold()].append((rr/p,grp,num,sizes,origin,ext,material,groups))
  for r in self.ms:self.registry.setdefault(r[2].casefold(),[]).append(r)
 def pack(self,dest):
  super().pack(dest)
  with (dest/(self.tag+'-sources.csv')).open('w',encoding='utf-8-sig')as src:
   w=csv.writer(src)
   w.writerow(['类型','原始对象','地块或关卡','LOD','输出面','颜色贴图边长','X','Y','Z','说明'])
   w.writerows(self.provenance)
 def hmerge(self,raw=True,masked=None):
  # Original cooked merged meshes have a baked world origin and share a world basis.
  records=[];origin=self.worldBase
  for p in primary(self.tag):
   q,h=sm(p)
   vv,nn,uv,faces,cols=lods(p,(q,h))[0]
   v=(vv-origin)*.01
   if v[:,2].max()<self.wet-3.:continue
   center=v.mean(axis=0)
   score=math.sqrt(len(faces))*(1.+.65*exp(-hypot(center[0],center[1])/570.))*(.90 if 'NM_Rock' in p.stem else 1.1)
   records.append((score,p,v,nn,uv,faces,center))
  records.sort(key=lambda e:(-e[0],e[1].name))
  for j,(score,p,v,nn,uv,faces,center)in enumerate(records):
   if masked is not None:
    faces=masked(p,v,faces)
    if len(faces)==0:continue
   coord=uv[:,0]
   if self.tag=='iceland' and hasattr(self,'trimShaft'):
    v,nn,coord,faces=self.trimShaft(v,nn,coord,faces)
   size=1024 if j<8 else 512 if j<70 else 256
   img=textureio.hlod(p,size)
   if img is not None:
    result=self.m.add_texture(*img.size,img.convert('RGBA').tobytes())
    B=self.new('World.'+p.stem,result)
    emit(B,v,nn,coord,faces,(255,255,255))
    self.features['远景网格原色图']+=1
   else:
    if hasattr(self,'bed'):
     emit(self.bed,v,nn,(v[:,:2]+v[:,2:3]*np.array([.67,.53]))*.045,faces,(255,251,248))
    else:emit(self.rock if 'Rock' in p.stem else self.static,v,nn,coord,faces,STONE)
   self.features['原始远景合并模型']+=1;self.features['远景合并面数']+=len(faces)
   self.provenance.append(['远景',p.relative_to(rr/(self.tag+'2')).as_posix(),p.stem,0,len(faces),size if img else 0,*np.round(center,3),'世界坐标对应本地米'])
