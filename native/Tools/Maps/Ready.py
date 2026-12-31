from Finished import *

class Ready(Finished):
 def build(self):
  if self.island:
   self.sea(22.762832,18)
   self.gap(2,272.82,None,(109,104,94))
   self.gap(1,lambda x,y:min(273.,202.+max(0.,-408.-y)*.92),None,(113,106,97))
   self.gap(4,273.,DARK,TAR)
  else:
   self.sea(89.66174,12)
   self.gap(1,92.25,DARK,TAR)
  self.hmerge();self.variants();self.detail()
  if self.island:self.iceland()
  else:self.spacecenter()
  self.attachChart()
 def variants(self):
  # These are additive cells, not replacements of the equally named parent
  # tile. The intact tower and the quiet transport channel are active.
  # Never combine with the damaged event or alternate combat variant.
  branch='Iceland_Tower' if self.island else 'SpaceCenter_DynamicRequest/SpaceCenter_WithoutEvent_Ma1'
  end='Tower' if self.island else 'Quay'
  files=sorted((rr/(self.tag+'2')/'Content/Maps/BuildMaps_HD'/branch/'Runtime/HLOD/MergedAssets').glob('HLOD*.uasset'))
  assert len(files)==(2 if self.island else 3)
  if self.island:
   files+=sorted((rr/'iceland2'/'Content/Maps/BuildMaps_HD/Iceland_TowerB/Runtime/HLOD/MergedAssets').glob('HLOD*.uasset'))
   assert len(files)==3
  for p in files:
   if 'Iceland_TowerB' in p.parts:branch='Iceland_TowerB';end='Mast'
   vv,nn,uv,faces,cols=lods(p)[0]
   v=(vv-self.worldBase)*.01
   img=textureio.hlod(p,512)
   assert img is not None
   name=p.stem+'_'+end
   result=self.m.add_texture(*img.size,img.convert('RGBA').tobytes())
   B=self.new('World.'+name,result)
   emit(B,v,nn,uv[:,0],faces,(255,255,255))
   self.features['原始动态子关卡部件']+=1
   self.provenance.append(['远景',p.relative_to(rr/(self.tag+'2')).as_posix(),name,0,len(faces),512,*np.round(v.mean(axis=0),3),branch])
 def attachChart(self):
  path=site/'maps'/self.tag/'north.png'
  if not path.exists():return
  img=Image.open(path).convert('RGBA')
  assert img.size in [(2048,2048),(4096,4096)]
  key='MapLab_Chart_'+('Iceland' if self.island else 'SpaceCenter')+'_v1'
  self.m.add_texture(*img.size,img.tobytes())
  self.m.images[-1][0]['name']=key
  self.features['北向战术底图像素宽']=img.width
 def antennae(self):
  # The export contains the four receivers and the two equipment rooms, but
  # separate levels leave an air gap around their pivots and outriggers.
  # Reconnect each axis using the named component transforms. Retain native
  # enclosures, head covers and dishes. This bridgework is training geometry.
  B=self.new('Antenna pivots')
  spindle=[r for r in self.ms if r[8] and r[2].lower().endswith('industrial_communiradar_02a')]
  assert len(spindle)==2
  for record in spindle:
   anchor=record[3];x,y,z=anchor
   spin=next(r[4][1]for r in self.ms if r[8] and r[2].lower().endswith('industrial_communiradar_02c')and hypot(x-r[3][0],y-r[3][1])<1.)
   at=lambda u,v,h:off(anchor,u,v,h,spin)
   # Narrower than the original equipment-room silhouette.
   cyl(B,at(0,0,-11.5),3.05,12.5,STEEL,20,2.18)
   cyl(B,at(0,0,.96),2.18,6.95,(80,95,101),24,1.78)
   for a in (1.5,5.82,7.50,10.22):
    cyl(B,at(0,0,a),2.25,.31,YELLOW if a==7.50 else STEEL,24)
   cyl(B,at(0,0,7.7),1.92,2.92,NAVY,24)
   for s in (-1.,1.):
    cyl(B,at(s*12.55,0.,10.56),1.12,1.12,STEEL,18)
    for t in (-1.,1.):
     pole(B,at(s*.94,t,7.28),at(s*12.6,t*.67,11.31),.205,STEEL,8)
     pole(B,at(s*1.09,t,11.1),at(s*12.6,t*.71,11.1),.195,LIGHT,8)
     for j in range(6):
      u=1.2+j*1.83
      pole(B,at(s*u,t*.86,7.54+(u-1.2)*.315),at(s*(u+1.73),t*.78,11.1),.084,TAR,6)
    for j in (4.,9.,11.6):
     pole(B,at(s*j,-.94,11.12),at(s*j,.94,11.12),.106,STEEL,6)
  self.features['天线支架补接']=len(spindle)
 def iceland(self):
  self.antennae()
  def match(name):
   r=next(r for r in self.sites if r[2]==name)
   return r[4][0],r[4][1],r[5][1]%360
  def use(key,name):
   x,y,a=match(name)
   self.place(key,x,y,deg=a)
   self.features['原始部署位置']+=1
  x,y,a=match('Heli_S1_Attack1_6');self.start(x,y,a,365.)
  for key,name in [('aa','AntiAirTank_S1_Defend_5'),('tank','Tank_S1_Attack1'),('ifv','Camp_LAV25_S2_Attack'),('lightTank','wheeltank_S2_Attack'),('assault','Camp_ORV_S1_Attack2'),('light','ATV_S4_Attack2'),('light','Camp_ORV_S3_Attack_3')]:
   use(key,name)
  for u,x,y in [('laser',-71.,264.),('laser',165.,-38.),('laser',364.,-479.),('infantry',-88.,337.),('infantry',-25.,217.),('infantry',149.,-452.),('infantry',31.,78.),('infantry',-157.,182.)]:
   self.place(u,x,y,deg=54.,delay=9)
  # Reconstruct the centreline by intersecting each original road triangle
  # with the northing station. Height uses the final surface, not the UV ribbon.
  cas=[]
  for p in self.startRoads:
   for row in p:cas.append(row)
  cas=np.asarray(cas)
  bands=np.arange(-432.,431.,3.)
  centers=[]
  for a in bands:
   q=cas[abs(cas[:,0]-a)<5.25,1]
   if len(q)>1:centers.append((a,.5*(np.min(q)+np.max(q))))
  xx,yy=np.array(centers).T
  smooth=nd.gaussian_filter1d(np.interp(bands,xx,yy),1.65,mode='nearest')
  for u,a,b,speed in [('tank',-403,-166,32),('assault',-126,164,44),('ifv',221,403,36)]:
   path=np.arange(a,b,9.)
   pts=np.column_stack([path,np.interp(path,bands,smooth)])
   ang=degrees(atan2(*(pts[1]-pts[0])[::-1]))
   self.place(u,*pts[0],deg=ang,points=pts.tolist(),kph=speed)
  # Retained service plate at the call-in. A low kerb leaves clearance over the body.
  x,y,a=match('ATV_S4_Attack2')
  box(self.body,(x,y,272.39),9.7,6.25,.91,TAR,a,top=(127,132,129))
  for sign in [-1,1]:
   p=(x,y,273.33)
   strip(self.trim,off(p,-4.65,2.88*sign,0,a),off(p,4.65,2.88*sign,0,a),.144,YELLOW)
 def spacecenter(self):
  self.start(-530.,590.,310.,356.)
  # No paved strips, centre markings, support blocks or ramps in SpaceCenter.
  # Place the three practice patrols on three different, existing exit roads.
  # Intersect each station with the original asphalt triangles (metres).
  v=np.frombuffer(self.blacktop.vertices,dtype='<f4').reshape((-1,9))[:,:3]
  tri=v[np.frombuffer(self.blacktop.indices,dtype='<u4').reshape(-1,3)].astype('f8')
  def patrol(kind,speed,axis,first,last):
   j=1-axis
   lo,hi=tri[:,:,axis].min(1),tri[:,:,axis].max(1)
   def station(where):
    seg=tri[(lo<=where)&(hi>where)]
    nxt=np.roll(seg,-1,axis=1)
    mask=(seg[:,:,axis]<=where)!=(nxt[:,:,axis]<=where)
    m,n=seg[mask],nxt[mask]
    t=(where-m[:,axis])/(n[:,axis]-m[:,axis])
    pts=m[:,j]+t*(n[:,j]-m[:,j])
    lanes=[]
    for u,w in sorted(tuple(r) for r in np.sort(pts.reshape((-1,2)),axis=1)):
     if lanes and u<lanes[-1][1]+.18:lanes[-1][1]=max(w,lanes[-1][1])
     else:lanes.append([u,w])
    segments=[.5*(u+w)for u,w in lanes if w-u>8.]
    assert segments,(kind,axis,where)
    return segments[-1]
   stations=np.linspace(first,last,int(abs(last-first))+1)
   offset=nd.gaussian_filter1d([station(s)for s in stations],2.25,mode='nearest')
   xy=np.column_stack((stations,offset))[:,::1 if not axis else -1]
   dist=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(xy,axis=0),axis=1))]
   metres=np.linspace(0.,dist[-1],1+int(math.ceil(dist[-1]/6.)))
   points=np.column_stack([np.interp(metres,dist,x)for x in xy.T])
   heading=degrees(atan2(*(points[1]-points[0])[::-1]))
   self.place(kind,*points[0],deg=heading,points=points.tolist(),kph=speed)
   self.features['原图外场巡逻路线']+=1
  for u,x,y,a in [('aa',-109.,-111.,-54.),('tank',64.,148.,215.),('ifv',-72.,-179.,147.),('light',-28.,54.,118.),('lightTank',-90.,228.,155.),('assault',11.,-239.,161.),
                 ('laser',-57.,-107.,0.),('laser',80.,86.,44.),('laser',-175.,-198.,124.),
                 ('infantry',-91.,-128.,147.),('infantry',21.,-79.,213.),('infantry',105.,69.,78.),('infantry',-124.,288.,223.),('infantry',225.,-203.,127.)]:
   self.place(u,x,y,deg=a,delay=9 if u in ('laser','infantry')else 12)
  patrol('ifv',22.,0,272.,511.)
  patrol('tank',29.,0,-497.,-322.)
  patrol('assault',42.,1,-582.,-386.)
  assert self.roads.count==0 and self.trim.count==0
  self.features['内场新增公路面数']=0
if __name__=='__main__':
 for k in sys.argv[1:]or ('iceland','spacecenter'):
  z=Ready(k);z.build();z.pack(out/'Baked')
