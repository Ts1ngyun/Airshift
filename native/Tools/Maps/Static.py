"""Decode the checked cooked PC static mesh buffers of the contributed maps."""
from groundBake import *
from scipy.spatial.transform import Rotation
from functools import lru_cache

import ChartTextures as textureio
from PIL import Image
def available(kin):
 return sorted((rr/(kin+'2')).rglob('*.uasset'))
def primary(kin):
 # Exact build paths. Exclude events and mutually exclusive level variants.
 root=(rr/(kin+'2'))/'Content/Maps/BuildMaps_HD'/('Iceland' if kin=='iceland' else 'SpaceCenter_Ma1')
 return sorted(root.rglob('HLOD0*.uasset'))
def ordinary(kin):
 return [p for p in available(kin) if not p.stem.startswith('HLOD0')]
def sm(p):
 q=pkg(p);return q,next(a for a in q.exports if a['class']=='StaticMesh')
def rd(b,fmt,i):return struct.unpack_from('<'+fmt,b,i)
def read_lod(b,pos,raw=False):
 stride,n,size,v=rd(b,'4I',pos+2)
 assert stride==size==12 and v==n and 0<n<3_000_000
 p=pos+18
 xyz=np.frombuffer(b,'<f4',3*n,p).reshape(-1,3);p+=12*n
 channels,num,fp,prec,flags,tans,tc=rd(b,'7I',p+2);p+=30
 assert 0<=channels<=8 and num==tc==n and tans in (8,16)
 tangent=np.frombuffer(b,'i1' if tans==8 else '<i2',8*n,p).reshape(-1,8);p+=n*tans
 normals=tangent[:,4:7].astype('f4')/(127. if tans==8 else 32767.)
 uvstride,uc=rd(b,'2I',p);p+=8
 assert uc==channels*n and uvstride==(8 if fp else 4)
 uv=np.frombuffer(b,'<f4' if fp else '<f2',2*uc,p).reshape(-1,channels,2).astype('f4');p+=uvstride*uc
 colorStride,colorCount=rd(b,'2I',p+2);p+=10
 colors=None
 if colorCount>0:
  ck,ct=rd(b,'2I',p);p+=8;assert ck==colorStride==4 and ct==colorCount==n
  colors=np.frombuffer(b,'u1',4*n,p).reshape(-1,4);p+=n*4
 long,els,sz=rd(b,'3I',p);p+=12
 assert long in (0,1) and els==1 and sz%((long+1)*6)==0 and sz>0,(long,els,sz)
 faces=np.frombuffer(b,'<u4' if long else '<u2',sz//(4 if long else 2),p).reshape(-1,3)
 assert faces.max()<n and np.isfinite(xyz).all()
 return xyz,normals,uv,faces,colors
signature=re.compile(b'\x01[\x00-\x0f]\x0c\0\0\0....\x0c\0\0\0',re.S)
def lods(p,meta=None,includeExternal=True):
 q,h=meta or sm(p);d=q.data[h['at']:h['size']+h['offset']]
 data=[]
 if includeExternal and not p.stem.startswith('HLOD0'):
  for suff in ['.uptnl','.ubulk']:
   if p.with_suffix(suff).exists():data.append(p.with_suffix(suff).read_bytes())
 data.append(d)
 vs=[];lst=[]
 for b in data:
  for mt in signature.finditer(b):
   try:lst.append(read_lod(b,mt.start()))
   except (IndexError,struct.error,ValueError,AssertionError)as e:vs.append((mt.start(),repr(e)))
 if not lst:raise ValueError((str(p),vs))
 if len(lst)>1:lst.sort(key=lambda r:-len(r[3]))
 return lst
def sections(q,h,nfaces,nvert):
 d=q.data[h['at']:h['size']+h['offset']]
 # Find the LOD's material sections by their exact cumulative index count
 # and bound. The mapped cooked layout has 36-byte section records.
 for m in re.finditer(b'\x01[\x00-\x0f][\x01-\x40]\0\0\0',d):
  start=m.start();n=d[start+2]
  if n*36+start+6>len(d):continue
  c=0;last=0;parts=[]
  for j in range(n):
   mat,ix,count,lo,hi,*flags=rd(d,'9I',start+6+j*36)
   if ix!=c*3 or (count>0 and hi>=nvert) or mat>=256 or any(k>1 for k in flags):break
   c+=count;last=max(last,hi)
   if count:parts.append((mat,ix//3,count))
  else:
   if c==nfaces and last+1==nvert:return parts
 return []
def info(kin,root=None):
 allC=collections.Counter();o=[]
 for p in (sorted(root.rglob("*.uasset")) if root else available(kin)):
  try:q,h=sm(p)
  except StopIteration:continue
  props=h['props'];d=q.data[h['at']:h['size']+h['offset']]
  try:ls=lods(p,(q,h))
  except Exception as e:print('FAIL',brief(e,180));allC['failed']+=1;continue
  need=rd(d,'i',38)[0]
  group=props.get('MeshGroup','')
  sizes=[len(v[3])for v in ls]
  mats=[v.get('MaterialInterface') for v in props.get('StaticMaterials',[]) if isinstance(v,dict)]
  a=[sections(q,h,len(F),len(V))for V,N,U,F,C in ls]
  allC['unmatched']+=sum(not t for t in a)
  allC['matched']+=sum(bool(t) for t in a)
  allC['mesh']+=1;allC['all-lod']+=len(ls);allC['tot0']+=sizes[0];allC['totLow']+=sizes[-1]
  if need!=len(ls):allC['other-lods']+=1
  o.append([p.relative_to(rr).as_posix(),group,need,sizes,props.get('ExtendedBounds',{}).get('Origin',(0,0,0)),props.get('ExtendedBounds',{}).get('BoxExtent',(0,0,0)),mats,a])
 print(kin,allC,'total',len(o),flush=True)
 (out/f'{kin}-decoded.json').write_text(json.dumps(o))
if __name__=='__main__':
 for kin in ('iceland','spacecenter'):info(kin)
