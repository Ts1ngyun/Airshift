"""Build lightweight practice scenery on the two contributed landscape fields.
Coordinates, distances and Z always use metres in Airshift local space.
Physical proportions of replacement meshes are artist choices.
"""
from groundBake import *
import random,struct,itertools
from math import sqrt,sin,cos,radians,degrees,hypot,atan2,pi,tau,floor,ceil,exp
import shapely as shp
from shapely.geometry import Polygon, MultiPolygon, Point, LineString, box as rect
import mapbox_earcut as earcut
from scipy.interpolate import PchipInterpolator
from AirshiftMap import rgb
def unit(v):
 n=sqrt(sum(i*i for i in v)) or 1
 return tuple(a/n for a in v)
def cross(a,b):
 x,y,z=a;u,v,w=b
 return (y*w-z*v,z*u-x*w,x*v-y*u)
def delta(a,b):return (a[0]-b[0],a[1]-b[1],a[2]-b[2])
def tint(color,k):
 a,b,c=color
 return (min(255,round(a*k)),min(255,round(b*k)),min(255,round(c*k)))
def mix(a,b,f):return tuple(x+(y-x)*f for x,y in zip(a,b))
def packed(color,a=255):
 r,g,b=color;return int(r)|(int(g)<<8)|(int(b)<<16)|(int(a)<<24)
def pathpoly(region):
 for sub in shp.get_parts(region):
  if sub.geom_type=='Polygon' and sub.area>.04:yield sub
  elif sub.geom_type in ('MultiPolygon','GeometryCollection'):yield from pathpoly(sub)
LIGHT=(196,202,195);ROAD=(88,93,92);DARK=(51,64,64);ASPHALT=(81,86,87)
PAINT=(232,222,185);YELLOW=(230,165,54);RUST=(183,81,45);ORANGE=(207,96,49)
JADE=(32,105,111);NAVY=(42,65,82);GLASS=(54,84,101);ROOF=(144,152,151)
STEEL=(118,133,135);STONE=(113,111,101);TAR=(63,72,72);WALL=(162,162,149)
SLAB=(127,132,132);IVORY=(225,225,213);SAND=(170,154,128)
class Batch:
 def __init__(self,key,texture='Scenery'):
  self.name=key;self.tex=texture;self.vertices=bytearray();self.indices=bytearray();self.count=0
 def face(self,pts,color,norm=None,uv=None,colors=None):
  if len(pts)<3:return
  if norm is None:
   norm=unit(cross(delta(pts[1],pts[0]),delta(pts[2],pts[0])))
   if sum(abs(x) for x in norm)<.1:return
  color=packed(color)
  start=self.count
  for j,p in enumerate(pts):
   t=uv[j] if uv else (0,0)
   self.vertices+=struct.pack('<8fI',p[0],p[1],max(p[2],0.),*norm,*t,colors[j] if colors is not None else color)
  for j in range(1,len(pts)-1):self.indices+=struct.pack('<III',start,start+j,start+j+1)
  self.count+=len(pts)
 def add(self,m):
  if self.count:m.add_surface(self.name,self.vertices,self.indices,self.tex)
 def quad(self,p,q,r,s,col):self.face([p,q,r,s],col)
def axes(theta):
 t=radians(theta)
 return (cos(t),sin(t))
def off(center,x=0,y=0,z=0,yaw=0):
 c,s=axes(yaw)
 return (center[0]+c*x-s*y,center[1]+s*x+c*y,center[2]+z)
def corners(p,l,w,yaw):
 x,y,z=p;dx,dy=axes(yaw);a,b=dx*l*.5,dy*l*.5;u,v=-dy*w*.5,dx*w*.5
 return [(x-a-u,y-b-v,z),(x+a-u,y+b-v,z),(x+a+u,y+b+v,z),(x-a+u,y-b+v,z)]
def box(B,p,l,w,h,col,yaw=0,top=None,bottom=False):
 # p denotes the base centre. Separate colours across facets keep detail at distance.
 lo=corners(p,l,w,yaw);up=[(x,y,z+h)for x,y,z in lo]
 B.face(up,top or tint(col,1.08))
 for i in range(4):B.quad(lo[i-1],lo[i],up[i],up[i-1],col if i%2 else tint(col,.96))
 if bottom:B.face(lo[::-1],tint(col,.65))
def cyl(B,p,r,h,col,n=12,upper=None,top=None,base=False,axis=(0,0,1),inset=0.):
 axis=unit(axis);u=unit(cross(axis,(0,1,0) if abs(axis[1])<.95 else (0,0,1)));v=cross(axis,u)
 def ring(r,h):
  return [tuple(p[j]+(cos(i*tau/n)*u[j]+sin(i*tau/n)*v[j])*r+axis[j]*h for j in range(3)) for i in range(n)]
 lo=ring(r,0);hi=ring(upper if upper is not None else r,h)
 for i in range(n):B.quad(lo[i-1],lo[i],hi[i],hi[i-1],col)
 if upper!=0 and top is not False:B.face(hi,top or tint(col,1.08))
 if base:B.face(lo[::-1],tint(col,.7))
def pole(B,a,b,r,col,n=5):
 v=delta(b,a);h=math.dist(a,b)
 if h<.01:return
 cyl(B,a,r,h,col,n,axis=v,top=False)
def ring(B,p,r,width,col,n=40):
 for i in range(n):
  def a(t,R):return(p[0]+cos(t*tau/n)*R,p[1]+sin(t*tau/n)*R,p[2])
  B.quad(a(i,r),a(i+1,r),a(i+1,r-width),a(i,r-width),col)
def strip(B,a,b,w,col):
 x,y,z=a;X,Y,Z=b;dx,dy=X-x,Y-y;L=hypot(dx,dy)
 if L<.01:return
 u,v=-dy/L*w*.5,dx/L*w*.5
 B.quad((x-u,y-v,z),(X-u,Y-v,Z),(X+u,Y+v,Z),(x+u,y+v,z),col)
def terrace(B,poly,z,h,col,wall=STEEL,base=False):
 for shape in pathpoly(poly):
  coords=[];end=[]
  for border in (shape.exterior,*shape.interiors):
   seq=list(border.coords)[:-1]
   if len(seq)<3:continue
   for j,(x,y) in enumerate(seq):
    coords.append((x,y))
    if wall and h>.01:
     u,v=seq[j-1]
     n=unit((y-v,u-x,0))
     if (x,y)!=(u,v):B.face([(u,v,z-h),(x,y,z-h),(x,y,z),(u,v,z)],wall,n)
   end.append(len(coords))
  if not coords:continue
  faces=earcut.triangulate_float64(np.array(coords,dtype='<f8'),np.array(end,dtype='<u4'))
  for i in range(0,len(faces),3):
   ps=[(*coords[j],z) for j in faces[i:i+3]]
   B.face(ps,col,(0.,0.,1.))
   if base:B.face([(x,y,z-h) for x,y,_ in ps[::-1]],tint(wall or col,.75),(0.,0.,-1.))
def coated_texture(k=0):
 # Architectural material atlas. Recessed windows, rain streaks and metal panel joints.
 s=512;I,J=np.mgrid[:s,:s]
 rnd=np.random.default_rng(1234+k)
 gr=rnd.normal(0,2.5,(s,s));weather=nd.gaussian_filter(rnd.normal(0,26,(s,s)),[11,1.1],mode='wrap')
 v=np.array([[198,202,195],[159,170,168],[181,166,144],[124,135,142]][k],float)
 out=np.broadcast_to(v,(s,s,3)).copy()
 iy=I%128;jx=J%64
 out[(iy==0)|(iy==1)|(jx==0)]*=.66
 out[(iy==3)|(jx==1)]*=1.08
 if k==0 or k==2:
  glass=(iy>25)&(iy<80)&(jx>3)&(jx<62)
  out[(iy>20)&(iy<85)]=[41,54,58]
  for ch,base in enumerate((52,79,93)):
   layer=base*.83+np.sin(iy/110*pi)*11+(J//64%3)*4
   out[:,:,ch][glass]=layer[glass]
  out[(iy==85)|(iy==86)]=[224,223,214];out[glass&(iy<32)]*=.67
  out[(iy>115)&(iy<127)]*=.85
  out[(iy>53)&(iy<55)]=[43,54,58]
 elif k==1:
  out*=1.-((I%16<3)*.09)[:,:,None]
  out[(J%128<3)|(I%128==0)]*=.53
 else:
  out*=1.-((J%10<3)*.085)[:,:,None];out[(I%256<2)|(J%96<2)]*=.75
 out+=(gr+weather+5*np.sin(J/23.+np.sin(I*.022)))[:,:,None]
 a=np.full((s,s,4),255,dtype='u1');a[:,:,:3]=np.clip(out,0,255).astype('u1')
 return s,s,a.tobytes()
class Zone:
 def __init__(self,k):
  self.tag=k;self.t,self.m=field(k)
  self.rng=random.Random(3827494 if k=='iceland' else 76234)
  self.ms=list(allrows(k));self.levels=[r for r in self.ms if r[0] in ('BigMeshGroup','Landmark','MidMeshGroup','ClientConfig') and r[8]]
  self.sites=list(allrows(k,'special'));self.support=[];self.features=collections.Counter()
  self.m.surfaces[0][0]['name']='Airshift.Landscape.v1'
  self.batch={};self.body=self.new('Walls');self.trim=self.new('Markings')
  self.rock=self.new('Airshift.Rock.v1')
  self.roads=self.new('Road surfaces')
  self.skins=[self.new('Cladding'+str(j),self.m.add_texture(*coated_texture(j))) for j in range(4)]
  self.wet=None;self.heights=[];self.blockers=[];self.moves=[]
  x0,y0,s,nx,ny,_=self.m._grid;self.x0=x0;self.x1=x0+s*nx;self.y0=y0;self.y1=y0+s*ny
 def new(self,n,tex='Scenery'):
  B=Batch(n,tex);self.batch[n]=B;return B
 def h(self,x,y):
  x=min(max(x,self.x0),self.x1);y=min(max(y,self.y0),self.y1)
  return float(self.m.mesh_height(x,y))
 def span(self,x,y,dx,dy,angle=0,limit='max'):
  a=[self.h(u,v) for u,v,_ in corners((x,y,0),dx,dy,angle)]
  a.append(self.h(x,y))
  return max(a) if limit=='max' else min(a) if limit=='min' else sum(a)/len(a)
 def pack(self,dest):
  for b in self.batch.values():b.add(self.m)
  self.placeOnGeometry()
  q='Iceland' if self.tag=='iceland' else 'SpaceCenter'
  self.m.write(dest/(q+'.airmap'),config_path=dest/(q+'.json'))
  print(q,self.m.triangles,self.m.vertices,round((dest/(q+'.airmap')).stat().st_size/1048576,1),self.features,[(v.name,len(v.indices)//12) for v in self.batch.values()],flush=True)
  (dest/(q+'.stats.json')).write_text(json.dumps(dict(faces=self.m.triangles,vertices=self.m.vertices,details=self.features,boundsCM=self.m.bounds_cm,batch={v.name:len(v.indices)//12 for v in self.batch.values()}),indent=2))
 def place(self,key,x,y,z=0,deg=0,points=None,kph=0,delay=12,loop=False):
  points=points or [(x,y)]
  pts=[[round(u,5),round(v,5),round(self.h(u,v),4)] if len(p)==2 else p for p in points for u,v in [p[:2]]]
  self.m.add_route(key,pts,speed=kph,respawn=delay,heading=deg,loop=loop)
 def start(self,x,y,a,ag):
  self.m.player=dict(ground=[x,y,self.h(x,y)],heightAGL=ag,headingDegrees=a%360.)
 def cladding(self,p,l,w,h,ang=0,family=0,roof=ROOF):
  lo=corners(p,l,w,ang);up=[(x,y,z+h)for x,y,z in lo]
  B=self.skins[family]
  for j in range(4):
   length=w if j%2==0 else l
   u=max(.25,round(length/3.)*.125);v=max(.25,round(h/3.6)*.25)
   B.face([lo[j-1],lo[j],up[j],up[j-1]],(252,252,252),uv=[(0,v),(u,v),(u,0),(0,0)])
  self.skins[3].face(up,roof,(0,0,1),uv=[(0,0),(l/13,0),(l/13,w/12),(0,w/12)])
 def depot(self,x,y,z,l,w,h,ang=0,color=JADE,family=0,pillars=False,detail=1):
  B=self.body;T=self.trim;rng=self.rng
  at=lambda u,v,q:off((x,y,z),u,v,q,ang)
  self.features['低模建筑']+=1
  self.blockers.append((x,y,hypot(l,w)*.5))
  base=self.span(x,y,l,w,ang,'min')
  if not pillars:
   box(B,(x,y,min(base-1,z-.42)),l+.16,w+.16,z+.17-min(base-1,z-.42),TAR,ang)
  else:
   for dx in (-.42,.42):
    for dy in (-.42,.42):
     pos=at(dx*l,dy*w,0);a=min(self.h(*pos[:2])-1,z-.2)
     box(B,(*pos[:2],a),1.5,1.5,z-a,STEEL,ang)
   box(B,at(0,0,-.6),l+.3,w+.3,.7,DARK,ang,bottom=True)
  self.cladding(at(0,0,0),l,w,h,ang,family,(222,224,221) if family!=2 else (171,160,137))
  box(B,at(0,0,h-.35),l+.61,w+.61,.47,color,ang,top=(164,173,171))
  for u in (-1,1):
   box(T,at(u*(l*.5-.72),0,h+.08),.25,w-1,.28,DARK,ang)
   box(T,at(0,u*(w*.5-.62),h+.09),l-1.,.25,.26,STEEL,ang)
   box(T,at(-l*.499,u*w*.42,.33),.42,min(2,w*.11),h-.44,color,ang)
  if not detail:return
  if l>=11 and w>=10:
   u=.27*l;v=.28*w
   box(B,at(u,-v,h+.13),l*.27,w*.27,.72,STEEL,ang,top=LIGHT)
   for i in range(min(5,round(w/6))):
    loc=at((i%3-1)*2.7,.19*w,h+.18+(.52 if i>=3 else 0))
    if i<3:
     box(T,loc,2.,1.58,.95,(130,139,137),ang,top=LIGHT)
     cyl(T,off(loc,z=.97),.54,.14,(68,76,73),8)
  for sign in (-1,1):
   a=at(sign*(l*.5+.12),.04*w,.12)
   box(B,a,.22,min(7,w*.38),min(4.8,h*.66),DARK,ang)
   box(T,at(sign*(l*.5+.44),.04*w,min(4.8,h*.66)+.08),1.6,min(7,w*.38)+.4,.3,color,ang)
  for k in range(2 if l>31 else 1):
   pos=at(.3*l-k*l*.34,.3*w,h+.14)
   pole(T,pos,off(pos,z=2.7),.08,DARK)
 def platform(self,x,y,z,l,w,angle=0,wall=DARK,color=SLAB,depth=None):
  base=self.span(x,y,l,w,angle,'min') if depth is None else z-depth
  h=max(.35,z-base+1 if depth is None else depth)
  box(self.body,(x,y,z-h),l,w,h,wall,angle,top=color,bottom=depth is not None)
  self.features['平台']+=1
 def pad(self,x,y,z,r,angle=0):
  B=self.trim
  cyl(self.body,(x,y,z-.55),r,.55,DARK,32,top=(91,102,104),base=True)
  ring(B,(x,y,z+.052),.85*r,.34,YELLOW,48)
  ring(B,(x,y,z+.052),.62*r,.42,PAINT,40)
  for side in (-1,1):
   strip(B,off((x,y,z+.057),-.37*r,.205*r*side,0,angle),off((x,y,z+.057),.37*r,.205*r*side,0,angle),.84,PAINT)
   for j in range(4):
    a=side*(15+90*j)
    box(B,off((x,y,z),.95*r,0,.01,a),.52,.85,.26,YELLOW,a)
  strip(B,off((x,y,z+.06),0,-.205*r,0,angle),off((x,y,z+.06),0,.205*r,0,angle),.83,PAINT)
  self.features['机坪']+=1
 def radome(self,x,y,z,r=6):
  B=self.body;T=self.trim
  cyl(B,(x,y,z-1),r*.84,r*.66+1,STEEL,14,top=DARK)
  cyl(T,(x,y,z+r*.6),r*.95,.6,RUST,16)
  for i in range(6):
   a=i*pi/12;b=a+pi/12
   cyl(B,(x,y,z+r*.66+sin(a)*r),r*cos(a),r*(sin(b)-sin(a)),LIGHT if i%2==0 else (185,189,176),14,r*cos(b),top=False)
  self.features['雷达罩']+=1
 def tower(self,x,y,z,h=27,side=4.4,angle=0,comm=True):
  B=self.trim
  u=side/2
  C=RUST if comm else (212,118,50)
  point=lambda i,j,k:off((x,y,z),i*u,j*u,k*h,angle)
  for a,b in [(-1,-1),(1,-1),(-1,1),(1,1)]:
   pole(B,point(a,b,0),point(a,b,1),.23,C,6)
  for i in range(4 if comm else 6):
   n=4 if comm else 6;la=i/n;lb=(i+1)/n
   p=point(0,0,lb)
   box(B,p,side+.65,side+.65,.32,STEEL,angle)
   for a in (-1,1):
    pole(B,point(a,-1,la),point(a,1,lb),.125,C)
    pole(B,point(-1,a,la),point(1,a,lb),.125,DARK)
  if comm:
   cyl(B,point(0,0,.99),3.4,1.3,STEEL,10)
   pole(B,point(0,0,1),point(0,0,1.25),.21,LIGHT)
   cyl(B,point(0,0,1.065),1.55,1.6,PAINT,12,2.25,axis=(.4,.75,.5))
   cyl(B,point(0,0,1.23),.25,.56,RUST,7)
  self.features['塔架']+=1

 def sea(self,level,span=16):
  """Outside of the terrain, taper the four edges to the surrounding apron."""
  W=self.new('Airshift.Water.v1');B=self.new('Perimeter')
  self.wet=level
  x0,y0,step,nx,ny,heights=self.m._grid
  heights=np.array(heights[:(ny+1)*(nx+1)]).reshape(ny+1,nx+1)
  hop=round(span/step)
  rows=np.arange(0,ny+hop,hop).clip(max=ny);cols=np.arange(0,nx+hop,hop).clip(max=nx)
  stencil=nd.minimum_filter(heights,2*hop+1)
  # Water grid uses the same XY knots as the original landscape to avoid a visible gap.
  def sun(x,y,z):
   f=max(0.,min(1.,1.+(z-level)/15.))
   return packed(mix((18,58,78),(72,147,153),f),round(f*255))
  for i,j in np.argwhere(stencil[np.ix_(rows[:-1],cols[:-1])]<level+.56):
   a,b=rows[i],cols[j];c,d=rows[i+1],cols[j+1]
   tile=[(x0+step*x,y0+step*y,heights[y,x])for x,y in [(b,a),(d,a),(d,c),(b,c)]]
   W.face([(x,y,level)for x,y,z in tile],DARK,(0.,0.,1.),colors=[sun(*p)for p in tile])
  self.features['海面高度（米）']=level
  for edge in range(4):
   n=(nx,ny)[edge%2];prev=None
   for i in range(n+1):
    ix,iy=((i,0),(nx,i),(nx-i,ny),(0,ny-i))[edge]
    x=x0+ix*step;y=y0+iy*step;z=heights[iy,ix]
    row=[(x,y,z)]
    for dist in (33,76,148,230,330):
     t=dist/330.;amount=(1.-t*t*(3.-2.*t))
     w=max(0.,(z+min(z,105.)*(.15*sin(x/57.+dist*.01)*cos(y/61.+.011*dist))*t)*amount)
     row.append((x*(1.+dist/((self.x1-self.x0)*.5)),y*(1.+dist/((self.y1-self.y0)*.5)),w))
    if prev:
     for p,q,u,v in zip(row,row[1:],prev,prev[1:]):
      tone=(100,110,101) if self.tag=='iceland' else (141,126,103)
      B.quad(p,u,v,q,tint(tone,.91+.045*cos(x/19)+.045*sin(y/23)))
      if min(p[2],u[2],v[2],q[2])<level+.5:
       ps=[p,u,v,q]
       W.face([(x,y,level)for x,y,z in ps],DARK,(0.,0.,1.),colors=[sun(*s) for s in ps])
    prev=row
 def gap(self,idx,floorZ,wall=None,color=SLAB):
  # Reuse the exact 1 m triangular cut mask. Adjacent floor cells share their edges.
  d=next(q for q in self.t.openings if q['id']==idx)
  shape=Polygon(d['rings_m'][0],d['rings_m'][1:])
  bottom=floorZ if callable(floorZ) else lambda x,y:floorZ
  edges={}
  for (i,j,which),tag in self.m._cut.items():
   if tag!=idx:continue
   x=self.x0+i;y=self.y0+j
   xyz=[(x,y),(x+1,y),(x+1,y+1),(x,y+1)]
   pts=[xyz[k] for k in ((0,2,3)if which else (0,1,2))]
   self.body.face([(x,y,bottom(x,y)) for x,y in pts],color)
   for a,b in zip(pts,pts[1:]+pts[:1]):
    if (b,a) in edges:del edges[b,a]
    else:edges[a,b]=True
  # Keep both original boundaries welded. Ease the mask stair-steps
  # between the top and floor and vary the rock strata along the rim.
  neighbours=collections.defaultdict(list)
  for a,b in edges:
   neighbours[a].append(b);neighbours[b].append(a)
  smooth={p:np.array(p)for p in neighbours}
  for j in range(4):
   smooth={p:.44*q+.56*np.mean([smooth[r] for r in neighbours[p]],axis=0)for p,q in smooth.items()}
  def station(a,t):
   x,y=a
   top=self.h(x,y);base=bottom(x,y)
   z=base+(top-base)*t
   if not 0.<t<1. or wall is not None:return (x,y,z)
   fall=sin(pi*t)**.55
   h=.092*x+.467*y+.33*z
   delta=(smooth[a]-a)*.85
   u=x+fall*(delta[0]+.23*sin(h)+.17*cos(.31*x-.48*z+.21*y))
   v=y+fall*(delta[1]+.19*cos(.41*y-.17*x+.5*z)+.24*sin(.61*y+.24*z))
   if idx==2 and self.island:
    d0=hypot(x-126.69516,y+560.82906);d1=hypot(u-126.69516,v+560.82906)
    if d0<11. and d1<d0:
     u+=((d0-d1)/d1)*(u-126.69516);v+=((d0-d1)/d1)*(v+560.82906)
   return (u,v,z+fall*min(.58,abs(top-base)*.04)*cos(.47*x+.25*y+t*2.8))
  for a,b in edges:
   m=self.rock if wall is None else self.body
   heights=[0.,.07,.16,.25,.34,.46,.53,.65,.77,.86,.92,1.] if wall is None else [0.,1.]
   for ic,(a0,a1) in enumerate(zip(heights,heights[1:])):
    col=tint(wall or (128,122,108),.78+.28*a0+.045*sin(a[0]*.5+a[1]+a0*4.5))
    p,q,r,s=station(a,a0),station(a,a1),station(b,a1),station(b,a0)
    if not self.island and wall is not None:
     # Planar launch facility walls retain shared corners and subtle panel tint.
     m.quad(p,q,r,s,tint(wall,.75+.035*sin(a[0]*.5+a[1])))
    else:
     m.face([p,q,r],col);m.face([p,r,s],col)
  self.features['内部有碰撞的开口']+=1
  return shape
 def highway(self,points,w=12.,z=None,step=2.4,mark=True,center=True):
  p=np.array(points,float)
  D=np.array([0.,*np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))])
  straight=len(points)==2
  curve=PchipInterpolator(D,p,axis=0)
  ds=curve.derivative()
  at=lambda u:curve(u)
  count=ceil(D[-1]/step)
  vs=np.linspace(0,D[-1],count+1)
  base=at(vs);angles=ds(vs);angles/=np.maximum(.001,np.linalg.norm(angles,axis=1))[:,None]
  edges=angles[:,::-1]*[-1.,1.]
  widths=np.array([-.56,-.47,-.23,0.,.23,.47,.56])*w
  mat=base[:,None,:]+edges[:,None,:]*widths[None,:,None]
  g=np.array([[self.h(x,y)for x,y in r]for r in mat])
  if z is None:
   h=nd.gaussian_filter(g,[1.8,1.25],mode='nearest')
   h=np.maximum(h,g+.105)+np.array([0.,.16,.21,.24,.21,.16,0.])
  else:
   h=np.full(g.shape,z)
  def pt(j,t,u=0.):
   x,y=base[j]+t*edges[j]
   return (x,y,float(np.interp(t,widths,h[j]))+u)
  for i in range(1,len(vs)):
   for l,r in zip(widths,widths[1:]):
    col=STONE if abs(l+r)>.95*w else ROAD
    self.roads.quad(pt(i-1,l),pt(i,l),pt(i,r),pt(i-1,r),col)
   for side in [-1,1]:
    t=widths[-1]*side
    if z is None:
     p=pt(i-1,t);q=pt(i,t);self.roads.quad(off(p,z=-1.7),off(q,z=-1.7),q,p,STONE)
    if mark:
     d=side*w*.407
     self.trim.quad(pt(i-1,d-.095,.036),pt(i,d-.095,.036),pt(i,d+.095,.036),pt(i-1,d+.095,.036),PAINT)
   if center and (vs[i]%12.)<6.:
    self.trim.quad(pt(i-1,-.116,.042),pt(i,-.116,.042),pt(i,.116,.042),pt(i-1,.116,.042),YELLOW)
  self.features['道路米数']=self.features['道路米数']+round(D[-1])
  return vs,base,h[:,3]
 def bollards(self,a,b,spacing=6.,color=PAINT):
  n=max(2,round(math.dist(a,b)/spacing))
  angle=degrees(atan2(b[1]-a[1],b[0]-a[0]))
  for i in range(n):
   p=mix(a,b,(i+.5)/n)
   box(self.trim,p,.28,.24,.95,DARK,angle)
   box(self.trim,off(p,z=.67),.32,.28,.18,color,angle)
 def crate(self,x,y,z,angle=0,l=6.,w=2.47,h=2.53,color=None,detail=False):
  col=color or self.rng.choice([JADE,GLASS,RUST,NAVY,(136,134,111),(132,145,131),(160,163,146)])
  t=lambda a,b,c:off((x,y,z),a,b,c,angle)
  box(self.body,(x,y,z),l,w,h,col,angle,top=tint(col,1.18))
  box(self.trim,t(l*.5+.021,0,h*.32),.06,w*.47,h*.48,tint(col,.73),angle)
  if detail:
   for side in [-1,1]:
    for along in (-1,1):box(self.trim,t(l*.5*side,w*.46*along,.01),.125,.16,h-.01,TAR,angle)
    for j in range(-3,4,1):box(self.trim,t(j*l*.115,w*.5*side,.12),.122,.062,h-.24,tint(col,.75),angle)
    box(self.trim,t(l*.25,w*.5*side,h*.56),1.32,.107,.67,PAINT,angle)
  self.features['货箱']+=1
 def patchyRock(self,x,y,z,l,w,h,yaw,large=False):
  R=self.rng;N=R.choice([6,7,8,9])if large else R.choice([4,5,6])
  angles=[tau*(i+R.uniform(-.23,.23))/N for i in range(N)]
  dims=[R.uniform(.79,1.18) for _ in angles]
  c=R.choice([(98,98,89),(112,115,109),(102,102,98),(96,94,83)]) if self.tag=='iceland' else R.choice([(181,155,127),(153,134,103),(118,107,87)])
  shade=R.uniform(.84,1.1)
  prior=[]
  for height,scale in ([(-1.48,.84),(.27,1.),(.78,.78),(1.,.41)] if large else [(-1.4,1.),(.63,.83),(1.,.5)]):
   ring=[off((x,y,z),l*(scale*cos(a)*d+height*.065),w*scale*sin(a)*d,h*(height+R.uniform(-.084,.084)),yaw) for a,d in zip(angles,dims)]
   if prior:
    for j in range(N):
     tone=tint(c,shade*R.uniform(.85,1.08))
     self.rock.face([prior[j-1],prior[j],ring[j]],tone);self.rock.face([prior[j-1],ring[j],ring[j-1]],tone)
   prior=ring
  self.rock.face(prior,tint(c,1.16*shade));self.features['岩体']+=1
 def placeOnGeometry(self):
  # Routes are saved on actual decks and cutout bottoms, never on the hidden terrain.
  xy=[self.m.player['ground']]+[p for a in self.m.routes for p in a['points']]
  for a in xy:a[2]=0.
  for meta,buf,ind in self.m.surfaces:
   verts=np.frombuffer(buf,dtype='<f4').reshape((-1,9))[:,:3]
   tri=verts[np.frombuffer(ind,dtype='<u4').reshape((-1,3))]
   mins=np.minimum(np.minimum(tri[:,0,:2],tri[:,1,:2]),tri[:,2,:2])
   maxs=np.maximum(np.maximum(tri[:,0,:2],tri[:,1,:2]),tri[:,2,:2])
   ix=np.argsort(mins[:,0])
   radii=np.max(maxs[:,0]-mins[:,0])+1.e-4
   ax=mins[ix,0]
   for a in xy:
    x,y,_=a
    lo,hi=np.searchsorted(ax,[x-radii,x+.0001])
    for j in ix[lo:hi][(maxs[ix[lo:hi],0]>=x)&(mins[ix[lo:hi],1]<=y)&(maxs[ix[lo:hi],1]>=y)]:
     p,q,r=tri[j].astype(float);u=q-p;v=r-p;den=u[0]*v[1]-u[1]*v[0]
     if abs(den)<1e-8:continue
     s=((x-p[0])*v[1]-(y-p[1])*v[0])/den;t=((y-p[1])*u[0]-(x-p[0])*u[1])/den
     if s>=-1e-6 and t>=-1e-6 and t+s<=1.000001:a[2]=max(a[2],round(float(p[2]+s*u[2]+t*v[2]),5))
  print('positions',[(r['unit'],tuple(round(v,1) for v in r['points'][0]))for r in self.m.routes],self.m.player,flush=True)
