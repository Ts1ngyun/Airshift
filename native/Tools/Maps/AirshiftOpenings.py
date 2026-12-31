"""Selective one-metre reconstruction of landscape cutouts for MapLab."""
import math
from array import array
import struct

def refine(t,m,raw,faces,selection,paint):
    """Subdivide affected cells plus one guard row and stitch their neighbours.

    On the outer border of the guard row, heights linearly follow the coarse
    mesh. A face fan on the coarse side shares each added boundary vertex.
    This avoids both open cracks and T-junctions at the change of resolution.
    """
    if selection is True:ids={g['id'] for g in t.openings}
    else:ids=set(selection)
    if ids-{g['id'] for g in t.openings}:raise ValueError('Unknown opening ID')
    x0,y0,x1,y1=m.bounds_cm
    left,bottom,step,nx,ny,z=m._grid
    stride=nx+1
    ox=(x0-t.limits_cm[0])//100;oy=(y0-t.limits_cm[1])//100
    cut={}
    for (gx,gy,part),gid in t._mask.items():
        if gid in ids and ox<=gx<ox+step*nx and oy<=gy<oy+step*ny:
            cut[(gx-ox,gy-oy,part)]=gid
    m._cut=cut
    if not cut:return faces
    core={(x//step,y//step)for x,y,p in cut}
    def inside(i,j):return 0<=i<nx and 0<=j<ny
    fine={(i+di,j+dj)for i,j in core for di in (-1,0,1)for dj in (-1,0,1) if inside(i+di,j+dj)}
    stitch={(i+di,j+dj)for i,j in fine for di,dj in ((0,-1),(1,0),(0,1),(-1,0)) if inside(i+di,j+dj)}-fine
    if step==1:stitch=set()
    verts={}
    pending={}
    def native(gx,gy):
        return (t.height(x0+100*gx,y0+100*gy)-t.z_min_cm)*.01
    def add(gx,gy,h):
        x=left+gx;y=bottom+gy
        dx=(native(max(0,gx-1),gy)-native(min(nx*step,gx+1),gy))*.5
        dy=(native(gx,max(0,gy-1))-native(gx,min(ny*step,gy+1)))*.5
        nz=(1.+dx*dx+dy*dy)**-.5
        normal=(dx*nz,dy*nz,nz)
        c=paint(x,y,h,*normal)
        raw.extend(struct.pack('<8fI',x,y,h,*normal,gx/(nx*step),gy/(ny*step),c))
        z.append(h)
        return len(z)-1
    def vertex(gx,gy):
        if gx%step==0 and gy%step==0:return (gy//step)*stride+gx//step
        k=(gx,gy)
        if k in verts:return verts[k]
        i=gx//step;j=gy//step
        if gx%step==0 and ((i-1,j) not in fine or (i,j) not in fine):
            p=j*stride+i;q=p+stride;f=(gy-j*step)/step
            h=z[p]*(1.-f)+z[q]*f
        elif gy%step==0 and ((i,j-1) not in fine or (i,j) not in fine):
            p=j*stride+i;q=p+1;f=(gx-i*step)/step
            h=z[p]*(1.-f)+z[q]*f
        else:h=native(gx,gy)
        v=verts[k]=add(gx,gy,h)
        return v
    out=array('I')
    # First copy all unchanged slices for a stable, compact index stream.
    start=0
    for i,j in sorted(fine|stitch,key=lambda ij:(ij[1],ij[0])):
        offset=(j*nx+i)*6
        out.extend(faces[start:offset]);start=offset+6
        x=i*step;y=j*step
        if (i,j) in fine:
            block=[[vertex(x+u,y+v)for u in range(step+1)]for v in range(step+1)]
            pending[i,j]=block
            for v in range(step):
                for u in range(step):
                    a,b=block[v][u:u+2];d,c=block[v+1][u:u+2]
                    if (x+u,y+v,0) not in cut:out.extend((a,b,c))
                    if (x+u,y+v,1) not in cut:out.extend((a,c,d))
        else:
            ring=[]
            for (u,v),(dx,dy),(ni,nj) in [
                ((x,y),(1,0),(i,j-1)),
                ((x+step,y),(0,1),(i+1,j)),
                ((x+step,y+step),(-1,0),(i,j+1)),
                ((x,y+step),(0,-1),(i-1,j))]:
                count=step if (ni,nj) in fine else 1
                ring.extend(vertex(u+dx*k,v+dy*k) for k in range(count))
            a=j*stride+i;c=a+stride+1
            mid=add(x+step*.5,y+step*.5,.5*(z[a]+z[c]))
            for a,b in zip(ring,ring[1:]+ring[:1]):out.extend((a,b,mid))
    out.extend(faces[start:])
    m._fine=pending
    return out
