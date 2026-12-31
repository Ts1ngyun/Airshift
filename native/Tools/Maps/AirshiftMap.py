"""Airshift MapLab v1 landscape and editable geometry export, standard library only.

    from AirshiftTerrain import load
    from AirshiftMap import create
    t = load('iceland')
    m = create(t, step=4)
    x,y,_ = t.local(worldXcm, worldYcm)
    z = m.mesh_height(x,y)
    m.add_route('aa', [(x,y,z)])
    m.write('example.airmap')
"""
from array import array
import hashlib
import json
import math
from pathlib import Path
import struct
import sys
import os
import tempfile
from AirshiftTerrain import load

_VERTEX = struct.Struct('<8fI')
_UNITS = ('infantry','laser','aa','tank','ifv','lightTank','assault','light')
_LABEL = {'iceland':'攀升', 'spacecenter':'航天基地'}

def rgb(r,g,b):
    return 0xff000000 | (int(b)<<16) | (int(g)<<8) | int(r)

def _pack(values,code):
    if isinstance(values,(bytes,bytearray,memoryview)):return bytes(values)
    a=array(code,values)
    if a.itemsize!=4:raise ValueError('32-bit index type required')
    if sys.byteorder!='little':a.byteswap()
    return a.tobytes()

def _check_point(p):
    if len(p)!=3 or not (abs(p[0])<=1.e4 and abs(p[1])<=1.e4 and 0<=p[2]<=2.e3):
        raise ValueError(f'Outside Airshift model: {p}')

class Project:
    def __init__(self,name):
        self.name=name
        self.routes=[]
        self.player={'ground':[0.,0.,0.],'heightAGL':330.,'headingDegrees':0.}
        self.surfaces=[]
        self.images=[]
        self.triangles=0
        self.vertices=0
        self.image_bytes=0
        self._grid=None
        self._cut={}
        self._fine={}

    def add_texture(self,width,height,rgba):
        """RGBA8 sRGB, top row first. Returns a MapLab_N texture name."""
        if not (1<=width<=4096 and 1<=height<=4096 and len(self.images)<192):
            raise ValueError('Unsupported image count or dimensions')
        data=bytes(rgba)
        if len(data)!=width*height*4 or self.image_bytes+len(data)>256*1024**2:
            raise ValueError('Wrong image payload or texture budget exceeded')
        name='MapLab_'+str(len(self.images))
        self.images.append((dict(name=name,width=width,height=height),data))
        self.image_bytes+=len(data)
        return name

    def add_surface(self,name,vertices,indices,texture='Scenery'):
        """Add local (x,y,z,nx,ny,nz,u,v,0xffBBGGRR) tuples + flat triangle indices.

        Packed little-endian <8fI and <I byte buffers are accepted as well.
        """
        if not name or len(name.encode('utf-8'))>128 or len(self.surfaces)>=2048:
            raise ValueError('Invalid surface name or too many surfaces')
        if texture!='Scenery' and not any(m['name']==texture for m,d in self.images):
            raise ValueError('Unknown texture '+texture)
        if isinstance(vertices,(bytes,bytearray,memoryview)):v=bytes(vertices)
        else:
            out=bytearray()
            for row in vertices:out+=_VERTEX.pack(*row)
            v=bytes(out)
        i=_pack(indices,'I')
        vc,ic=len(v)//36,len(i)//4
        if not (vc and ic and len(v)==vc*36 and len(i)%12==0):
            raise ValueError('Empty surface or incomplete buffers')
        if self.vertices+vc>4500000 or self.triangles+ic//3>1500000:
            raise ValueError(f'Triangle or vertex budget exceeded at {name}')
        if any(n>=vc for (n,) in struct.iter_unpack('<I',i)):raise ValueError('Index overflow')
        for x,y,z,nx,ny,nz,u,w,c in _VERTEX.iter_unpack(v):
            _check_point((x,y,z))
            if not (.01<nx*nx+ny*ny+nz*nz<4. and abs(u)<1.e6 and abs(w)<1.e6):
                raise ValueError(f'Invalid normal or UV in {name}')
        self.triangles+=ic//3;self.vertices+=vc
        self.surfaces.append((dict(name=name,texture=texture,vertices=vc,indices=ic),v,i))

    def add_route(self,unit,points,*,speed=0.,respawn=8.,heading=0.,loop=False):
        self.routes.append(dict(unit=unit,points=[list(p) for p in points],
                                speedKmh=speed,respawnSeconds=respawn,
                                headingDegrees=heading%360.,loop=bool(loop)))
        return self.routes[-1]

    def cut_id(self,x_m,y_m):
        """ID of an actual selected opening, or 0 on rendered terrain."""
        if not self._cut:return 0
        x0,y0,step,nx,ny,z=self._grid
        gx=x_m-x0;gy=y_m-y0
        if abs(gx-round(gx))<1.e-9:gx=round(gx)
        if abs(gy-round(gy))<1.e-9:gy=round(gy)
        i=math.floor(gx);j=math.floor(gy)
        return self._cut.get((i,j,int(gy-j>gx-i+1.e-9)),0)

    def mesh_height(self,x_m,y_m,*,strict=False):
        """Local Z ignoring buildings. Inside a cutout the underlying surface is
        returned for stitching geometry. Pass strict=True to reject a void.
        """
        if strict and self.cut_id(x_m,y_m):raise ValueError("No terrain in this opening")
        if self._grid is None:raise ValueError('No terrain')
        x0,y0,step,nx,ny,z=self._grid
        u=(x_m-x0)/step;v=(y_m-y0)/step
        if not (-.0001<=u<=nx+.0001 and -.0001<=v<=ny+.0001):
            raise ValueError(f'Outside exported grid: ({x_m}, {y_m})')
        u=max(0.,min(float(nx),u));v=max(0.,min(float(ny),v))
        i=min(int(u),nx-1);j=min(int(v),ny-1)
        u-=i;v-=j
        block=self._fine.get((i,j))
        if block is not None:
            u*=step;v*=step
            i=min(int(u),step-1);j=min(int(v),step-1)
            u-=i;v-=j
            a,b=block[j][i:i+2];d,c=block[j+1][i:i+2]
        else:
            a=j*(nx+1)+i;b=a+1;d=a+nx+1;c=d+1
        if u>=v:return z[a]*(1.-u)+z[b]*(u-v)+z[c]*v
        return z[a]*(1.-v)+z[d]*(v-u)+z[c]*u

    def identity(self):
        digest=hashlib.sha256()
        def record(data):
            digest.update(struct.pack('<Q',len(data)))
            digest.update(data)
        for meta,verts,indices in self.surfaces:
            record(verts);record(indices);record(meta['texture'].encode('utf-8'))
        for meta,data in self.images:
            record(meta['name'].encode('utf-8'))
            record(struct.pack('<I',meta['width']));record(struct.pack('<I',meta['height']))
            record(data)
        return hashlib.sha256(digest.digest()).hexdigest()

    def config(self):
        if not self.surfaces:raise ValueError('No surfaces')
        _check_point(self.player['ground'])
        if not (50.<=self.player['heightAGL']<=1100. and abs(self.player['headingDegrees'])<=360.):
            raise ValueError('Invalid player')
        if len(self.routes)>64:raise ValueError('Too many routes')
        for r in self.routes:
            k=r['unit']; speed=r['speedKmh'];delay=r['respawnSeconds']
            limit=0 if k=='laser' else (25 if k=='infantry' else 100)
            pts=r['points']
            if not (k in _UNITS and 1<=len(pts)<=128 and abs(r['headingDegrees'])<=360 and
                    (speed==0 or 1<=speed<=limit) and (delay==0 or 1<=delay<=300)):
                raise ValueError('Invalid deployment')
            if k=='laser' and (len(pts)>1 or r['loop']):raise ValueError('Laser must be stationary')
            for p in pts:_check_point(p)
            if any(math.dist(p,q)<=.20 for p,q in zip(pts,pts[1:])) or (
                   r['loop'] and len(pts)>2 and math.dist(pts[0],pts[-1])<=.20):
                raise ValueError('Route points too close')
        return dict(format='Airshift-MapLab',version=1,mapName=self.name,geometry=self.identity(),
                    axes='X north, Y east, Z up, metres',player=self.player,routes=self.routes)

    def write(self,path,*,config_path=None):
        """Write a complete .airmap and optionally its separate personal deployment JSON."""
        meta=self.config()
        if config_path:json_text=json.dumps(meta,ensure_ascii=False,allow_nan=False,indent=2)+'\n'
        meta.update(surfaces=[m for m,v,i in self.surfaces],images=[m for m,d in self.images])
        header=json.dumps(meta,ensure_ascii=False,allow_nan=False,separators=(',',':')).encode('utf-8')
        length=12+len(header)+self.image_bytes+36*self.vertices+12*self.triangles+32
        if len(header)>4*1024**2 or length>488*1024**2:raise ValueError('MapLab file budget exceeded')
        file=Path(path)
        file.parent.mkdir(parents=True,exist_ok=True)
        temp=None
        try:
            with tempfile.NamedTemporaryFile(dir=file.parent,delete=False) as out:
                temp=Path(out.name)
                digest=hashlib.sha256()
                def write(data):digest.update(data);out.write(data)
                write(b'AIRMAP01'+struct.pack('<I',len(header))+header)
                for m,v,i in self.surfaces:write(v);write(i)
                for m,d in self.images:write(d)
                out.write(digest.digest())
                if out.tell()!=length:raise ValueError('Wrong map length')
            os.replace(temp,file)
        finally:
            if temp is not None:temp.unlink(missing_ok=True)
        if config_path:Path(config_path).write_text(json_text,encoding='utf-8')
        return file

def _color(key,nz,height):
    rock=min(1.,max(0.,(1-nz)*3.4))
    if key=='iceland':base=(114,121,99);cliff=(115,108,104)
    else:base=(156,145,117);cliff=(145,137,123)
    return rgb(*(a+(b-a)*rock for a,b in zip(base,cliff)))

def bounds_for(terrain, *, step=4, padding=0, bounds=None, fine_only=False, symmetric=False):
    """Align outward to the sample lattice and clip inside the known landscape.

    Supply world bounds in cm and padding in metres. Each axis is clipped
    independently. No artificial skirt beyond the uploaded area is created.
    """
    t=load(terrain) if isinstance(terrain,str) else terrain
    if not isinstance(step,int) or step<1:raise ValueError('step must be a whole metre')
    x0,y0,x1,y1=t.play_bounds_cm if bounds is None else bounds
    s=100*step
    f=t.fine if fine_only else t.coarse
    pad=100*padding
    low=lambda q,limit:max(math.floor((q-pad)/s),math.ceil(limit/s))*s
    high=lambda q,limit:min(math.ceil((q+pad)/s),math.floor(limit/s))*s
    x0=low(x0,f.x0);y0=low(y0,f.y0)
    x1=high(x1,f.x1);y1=high(y1,f.y1)
    if symmetric:
        # Keep both sides inside the source if an asymmetric crop would expose
        # empty borders in the editor. For exact equality use t.centered_on(b).
        def trim(a,b,origin):
            r=min(origin-a,b-origin)
            return math.ceil((origin-r)/s)*s,math.floor((origin+r)/s)*s
        x0,x1=trim(x0,x1,t.origin_xy_cm[0])
        y0,y1=trim(y0,y1,t.origin_xy_cm[1])
    if x0>=x1 or y0>=y1:raise ValueError('No vertices inside landscape')
    return (x0,y0,x1,y1)

def create(terrain,*,step=4,bounds=None,name=None,image=None,color=None,padding=0,fine_only=False,cut_openings=False):
    """Map in Airshift local metres. Bounds (xmin,ymin,xmax,ymax) in world cm.

    Sampling extends to enclosing step-aligned grid vertices. Image may be
    (width,height,RGBA8 buffer), covering exactly the resulting mesh bounds.
    Color may be packed sRGB or callable (x_m,y_m,z_m,nx,ny,nz) -> int.
    cut_openings=True cuts all native holes, or supply a list of IDs. Supply
    separate cave geometry before gameplay. A cut is not a playable floor.
    """
    t=load(terrain) if isinstance(terrain,str) else terrain
    x0,y0,x1,y1=bounds_for(t,step=step,padding=padding,bounds=bounds,fine_only=fine_only)
    s=step*100
    nx=(x1-x0)//s;ny=(y1-y0)//s
    if nx<1 or ny<1 or nx*ny*2>1500000:raise ValueError('Choose a coarser step or smaller area')
    stride=nx+1
    m=Project(name or _LABEL[t.key])
    m.bounds_cm=(x0,y0,x1,y1)
    lx,ly,_=t.local(x0,y0)
    z=array('f',((t.height(x,y)-t.z_min_cm)*.01
        for y in range(y0,y1+1,s) for x in range(x0,x1+1,s)))
    m._grid=(lx,ly,step,nx,ny,z)
    raw=bytearray(36*len(z));faces=array('I')
    tex='Scenery'
    if image is not None:
        tex=m.add_texture(*image)
        if color is None:color=0xffffffff
    for j in range(ny+1):
        y=ly+j*step
        for i in range(nx+1):
            x=lx+i*step
            p=j*stride+i
            dx=(z[p-(i>0)]-z[p+(i<nx)])/(step*(1 if i in (0,nx) else 2))
            dy=(z[p-stride*(j>0)]-z[p+stride*(j<ny)])/(step*(1 if j in (0,ny) else 2))
            nz=1./math.sqrt(1.+dx*dx+dy*dy)
            normal=(dx*nz,dy*nz,nz)
            c=_color(t.key,nz,z[p]) if color is None else (
                color(x,y,z[p],*normal) if callable(color) else color)
            _VERTEX.pack_into(raw,p*36,x,y,z[p],*normal,i/nx,j/ny,c)
            if j<ny and i<nx:
                faces.extend((p,p+1,p+stride+1,p,p+stride+1,p+stride))
    if cut_openings:
        from AirshiftOpenings import refine
        def paint(x,y,h,dx,dy,nz):
            if color is None:return _color(t.key,nz,h)
            return color(x,y,h,dx,dy,nz) if callable(color) else color
        faces=refine(t,m,raw,faces,cut_openings,paint)
    m.add_surface('Landscape',raw,faces,tex)
    x=lx+nx*step*.24;y=ly+ny*step*.5
    m.player['ground']=[x,y,m.mesh_height(x,y)]
    return m

if __name__=='__main__':
    for key in ('iceland','spacecenter'):
        t=load(key)
        m=create(t)
        f=m.write(t.base/'terrain_only.airmap')
        print(key,m.triangles,'triangles;',m.bounds_cm,'cm;',f.stat().st_size,'bytes')
