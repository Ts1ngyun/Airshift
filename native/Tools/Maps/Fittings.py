"""Small visual components placed using the archived level transforms.
Only decorate a positively identified support surface. Material and shape
choices here are Airshift's own. No new gameplay obstacles are introduced.
"""
from Native import *
from collections import Counter
class Anchor:
 def __init__(self,k):
  dest=out/'Baked'
  p=dest/('Iceland.airmap' if k=='iceland' else 'SpaceCenter.airmap')
  self.pieces=[]
  with p.open('rb')as f:
   f.seek(8);self.header=json.loads(f.read(struct.unpack('<I',f.read(4))[0]))
   keep=set()
   for r in self.header['surfaces']:
    vv=np.frombuffer(f.read(r['vertices']*36),dtype=sformat)
    ii=np.frombuffer(f.read(r['indices']*4),dtype='<u4').reshape(-1,3)
    if not (r['name'].startswith('World.') or r['name'] in ('Structures','Walls')):continue
    face=vv[ii]
    p=face['p'].astype(float);a=p.min(1);b=p.max(1)
    # A point on a wall is not evidence of an underlying deck.
    n=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0]);I=np.nonzero(abs(n[:,2])>.60*np.linalg.norm(n,axis=1))[0]
    if not len(I):continue
    self.pieces.append((a[I].min(0),b[I].max(0),a[I],b[I],p[I],face['uv'][I],r['texture']))
    keep.add(r['texture'])
   self.textures={}
   for im in self.header['images']:
    nx,ny=im['width'],im['height']
    if im['name'] not in keep:f.seek(nx*ny*4,1);continue
    self.textures[im['name']]=np.frombuffer(f.read(nx*ny*4),'u1').reshape(ny,nx,4)
  self.paths=[]
  for route in self.header['routes']:
   q=np.array(route['points'])
   if len(q)==1:self.paths.append(q[0])
   else:
    for a,b in zip(q,q[1:]):self.paths.extend(np.linspace(a,b,ceil(np.linalg.norm(a-b))+1))
  self.paths=np.array(self.paths)
 def contact(self,x,y,z,lo=-.5,hi=.45):
  best=None
  for mn,mx,a,b,P,T,img in self.pieces:
   if x<mn[0] or x>mx[0]or y<mn[1] or y>mx[1]or z+lo>mx[2]or z+hi<mn[2]:continue
   I=np.nonzero((a[:,0]<=x)&(a[:,1]<=y)&(b[:,0]>=x)&(b[:,1]>=y)&(b[:,2]>=z+lo)&(a[:,2]<=z+hi))[0]
   for i in I:
    u,v,w=P[i]-[x,y,0.]
    def prod(l,r):return l[0]*r[1]-r[0]*l[1]
    A=prod(v,w);B=prod(w,u);C=prod(u,v)
    if min(A,B,C)<-1.e-8 and max(A,B,C)>1.e-8:continue
    weights=np.array([A,B,C])/(A+B+C)
    height=np.dot(weights,P[i,:,2])
    if not z+lo<=height<=z+hi:continue
    tex=self.textures.get(img)
    col=None
    if tex is not None:
     tx,ty=weights@T[i];h,w,_=tex.shape
     col=tex[int(ty*h)%h,int(tx*w)%w,:3]
    if best is None or abs(best[0]-z)>abs(height-z):best=(height,col)
  return best
 def at(self,q,lo=-.5,hi=.45):
  return self.contact(*q,lo,hi)
def candidates(k):
 seen=set()
 for group,level,key,origin,angle,scale,alt,profile,active,owner in allrows(k):
  if not active or group not in ('BigMeshGroup','MidMeshGroup','LA_Meshs','Landmark'):continue
  x,y,z=origin;pitch,yaw,bank=angle
  if not all(.25<abs(s)<2.6 for s in scale)or abs(pitch)+abs(bank)>2.:continue
  key=key.lower()
  typ=None
  if k=='iceland':
   if min(hypot(x-c,y-d) for c,d in [(126.69,-560.83),(299.56,-469.2),(480.3,117.7)])<27:continue
   if key.endswith('industrialrailingplate_01'):typ='deckRail'
   if key.endswith('helidecklighting_01'):typ='lamp'
   if key.endswith('industrialantenna_02b'):typ='post'
   if key.endswith('industrial_container_01a'):typ='freight'
   if key.endswith('transportationplatforms_01_container'):typ='cases'
  else:
   if key.endswith('paintingrailing_256_01'):typ='rail256'
   if key.endswith('paintingrailing_192_01b'):typ='rail192'
   if key.endswith('industrial_container_02'):typ='freight'
   if key.endswith('guardrail_02'):typ='beam'
  if not typ:continue
  sig=typ,round(x*4),round(y*4),round(z*4)
  if sig in seen:continue
  seen.add(sig)
  yield typ,origin,yaw,scale,key,level

def band(t,B,offset=0.):
 """Connect a collar to a cross-section of the actual tapered mast."""
 from scipy.spatial import ConvexHull
 P,F=t
 a=P[F.ravel()];b=P[F[:,[1,2,0]].ravel()]
 for i in range(17):
  h=340.14+i*7.75
  k=np.nonzero((a[:,2]-h)*(b[:,2]-h)<0.)[0]
  if len(k)<4:continue
  u=a[k];d=b[k]-u
  c=u+d*((h-u[:,2])/d[:,2])[:,None]
  ring=c[ConvexHull(c[:,:2]).vertices]
  h0=ring.mean(0);pad=ring+(ring-h0)*.027
  for j,v in enumerate(pad):
   s=pad[j-1]
   col=YELLOW if i in (0,5,11,16) else STEEL
   pole(B,s,v,.162 if i%3 else .232,col,6)
   if i in (0,5,11,16):
    p=off(v,z=.69)
    pole(B,v,p,.063,TAR,6)
    pole(B,p,off(s,z=.69),.052,LIGHT,5)
    if j%3==0:cyl(B,p,.156,.19,ORANGE,10)
 # The long vertical edges of the equipment housing carry protective ribs.
 edges=set()
 for l,r in zip(a,b):
  if abs(l[2]-r[2])<30. or hypot(*(l-r)[:2])>2.9:continue
  pair=tuple(sorted((tuple(np.round(l,2)),tuple(np.round(r,2)))))
  if pair not in edges:
   edges.add(pair)
   pole(B,l,r,.116,(82,94,101),7)
def fittings(k,add):
 scene=Anchor(k)
 seen=set();stats=Counter();log=[]
 def output(typ,p,b,key,layer,body=10):
  if not b.count:return
  tile=(floor(p[0]/160.),floor(p[1]/160.))
  v=np.frombuffer(b.vertices,dtype=sformat)
  cols=v['paint'].copy().view('u1').reshape(-1,4);cols[:,3]=body
  if typ=='lamp':cols[cols[:,1]>168,3]=7
  f=np.frombuffer(b.indices,dtype='<u4').reshape(-1,3)
  for tier in (0,1):add(tile,tier,v['p'],v['n'],v['uv'][:,None,:],f,cols)
  stats[typ]+=1;stats['detailFaces']+=len(f)
  log.append([typ,*np.round(p,3),len(f),key,layer])
 if k=='iceland':
  with (out/'Baked/Iceland.airmap').open('rb')as src:
   src.seek(8);head=json.loads(src.read(struct.unpack('<I',src.read(4))[0]))
   for r in head['surfaces']:
    vv=np.frombuffer(src.read(r['vertices']*36),dtype=sformat)
    ix=np.frombuffer(src.read(r['indices']*4),dtype='<u4').reshape(-1,3)
    if not r['name'].endswith('_Mast'):continue
    B=Batch('collars')
    band((vv['p'].astype('d'),ix),B)
    output('mast',vv['p'].mean(0),B,r['name'],'Iceland_TowerB')
 # The supplied building and roof assets replace the former handcrafted shells.
 for typ,p,yaw,scale,key,level in candidates(k):
  if np.linalg.norm(scene.paths-np.array(p),axis=1).min()<5.5:continue
  B=Batch('detail')
  if typ.startswith('rail'):yaw+=90.
  if typ=='beam':yaw+=90.
  at=lambda u,v,h=0:off(p,u,v,h,yaw)
  if typ in ('rail256','rail192','deckRail','beam'):
   length={'rail256':2.56,'rail192':1.92,'deckRail':2.56,'beam':4.0}[typ]*abs(scale[1 if typ!='deckRail'else 0])
   edge=.5*length-.06
   feet=[scene.at(at(x,0.),-.48,.29)for x in [-edge,edge]]
   if not all(feet)or abs(feet[0][0]-feet[1][0])>.22:continue
   z0,z1=(val[0]-p[2] for val in feet)
   height=.86 if typ=='beam' else 1.06
   if abs(z0+z1)>.58:continue
   for sign,h in [(-1,z0),(1,z1)]:
    box(B,at(sign*edge,0.,h-.024),.18,.15,.09,TAR,yaw)
    box(B,at(sign*edge,0.,h+.04),.084,.085,height,STEEL,yaw)
   if typ=='beam':
    box(B,at(0,0,.5*(z0+z1)+.47),length,.12,.34,STEEL,yaw,LIGHT,True)
    box(B,at(0,0,.5*(z0+z1)+.805),length,.14,.07,YELLOW,yaw)
   else:
    for h in (.52,1.05):
     pole(B,at(-edge-.056,0.,h+z0),at(edge+.056,0.,h+z1),.05,YELLOW if h>.9 else STEEL,6)
  elif typ in ('lamp','post'):
   hit=scene.at(p,-.42,.36)
   if not hit:continue
   h=hit[0]-p[2]
   cyl(B,at(0,0,h-.06),.184,.117,NAVY,10)
   if typ=='lamp':
    cyl(B,at(0,0,h+.04),.144,.105,(176,232,214),10,.101)
   else:
    cyl(B,at(0,0,h+.03),.115,1.39,TAR,9,.082)
    cyl(B,at(0,0,h+1.37),.118,.21,YELLOW,10)
    cyl(B,at(0,0,h+1.58),.042,.47,STEEL,6)
  elif typ in ('freight','cases'):
   # Only add corrugations, edge channels, roof seams and door hardware to
   # solid, already covered tops. Never invent a crate at a missing location.
   top=2.595 if typ=='freight' else .862
   choices=[]
   for spin in (yaw,yaw+90):
    at2=lambda x,y:off(p,x,y,top,spin)
    for L,W in ([(5.96,2.35),(4.4,2.3)] if typ=='freight'else[(2.04,1.38)]):
     hits=[scene.at(at2(i*L,j*W),-.19,.27)for i,j in [(0,0),(.414,.365),(-.414,.365),(.414,-.365),(-.414,-.365)]]
     if not all(hits):continue
     if np.ptp([a[0]for a in hits])>.23:continue
     choices.append((spin,L,W,hits))
   if not choices:continue
   yaw,L,W,hits=choices[0];Z=max(a[0] for a in hits)-p[2]+.025
   col=[a[1]for a in hits if a[1] is not None]
   rgb=tuple(int(v)for v in np.clip(np.median(col,axis=0)*1.1,45,176)) if col else STEEL
   box(B,at(0,0,Z-.19),L,W,.195,tint(rgb,.77),yaw,rgb,True)
   for j in range(round(L*2.7)):
    box(B,at(-L*.46+.92*L*j/max(1,round(L*2.7)-1),0,Z+.004),.078,W*.91,.064,tint(rgb,.80),yaw,rgb)
   for sign in (-1.,1.):
    box(B,at(0,sign*W*.48,Z),L+.07,.13,.084,tint(rgb,.75),yaw)
    box(B,at(sign*L*.492,0,Z),.086,W,.089,tint(rgb,.65),yaw)
    for side in (-1.,1.):
     box(B,at(sign*L*.47,side*W*.46,Z+.066),.18,.19,.083,STEEL,yaw)
  output(typ,p,B,key,level)
 with (out/'Baked'/(k+'-fittings.csv')).open('w',encoding='utf-8-sig',newline='') as f:
  wr=csv.writer(f);wr.writerow(['自制外观','X','Y','Z','面数','位置参考','关卡']);wr.writerows(log)
 return stats
if __name__=='__main__':
 for k in ('iceland','spacecenter'):print(k,fittings(k,lambda *args:None))
