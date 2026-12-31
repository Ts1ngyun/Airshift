"""Sample an offline landscape material atlas into a MapLab RGBA8 texture.

Optional Pillow support adds bilinear/Lanczos resampling. A stdlib-only nearest
resampler is available when Pillow isn't installed. The game needs neither.
"""
from functools import lru_cache
import math
from pathlib import Path
import struct
import zlib
from AirshiftTerrain import load

@lru_cache(maxsize=2)
def _atlas(file):
    # The atlas writer emits unfiltered 8-bit RGB with one IDAT block.
    raw=file.read_bytes()
    if raw[:8]!=b'\x89PNG\r\n\x1a\n':raise ValueError('Invalid atlas')
    w,h,depth,kind,compress,filt,interlace=struct.unpack_from('>IIBBBBB',raw,16)
    if (depth,kind,compress,filt,interlace)!=(8,2,0,0,0) or raw[37:41]!=b'IDAT':
        raise ValueError('Need unfiltered terrain-bake RGB8')
    if w*h>4096*4096:raise ValueError('Unexpected raster dimensions')
    data=zlib.decompress(raw[41:-16])
    stride=3*w+1
    if len(data)!=stride*h or any(data[::stride]):raise ValueError('Unexpected PNG filter')
    rgb=b''.join(data[k+1:k+stride] for k in range(0,len(data),stride))
    return w,h,rgb

def texture(terrain,bounds=None,size=4096,*,native=False):
    """Return (width,height,RGBA8 bytes) for create(image=...).

    Bounds are in Unreal centimetres. Call bounds_for() with the same step
    and padding used in create(). Width and height can be passed as a pair.
    Native selects the weighted albedo without the extra terrain relief pass.
    """
    t=load(terrain) if isinstance(terrain,str) else terrain
    cols,rows=(size,size) if isinstance(size,int) else size
    if not (1<=cols<=4096 and 1<=rows<=4096):raise ValueError('Invalid size')
    src=t.base/('albedo.png' if native else 'ground.png')
    w,h,rgb=_atlas(src)
    x0,y0,x1,y1=t.limits_cm
    v=bounds or t.limits_cm
    if not (x0<=v[0]<v[2]<=x1 and y0<=v[1]<v[3]<=y1):
        raise ValueError('Texture extends beyond supplied heightmap')
    u0,v0=(v[0]-x0)*w/(x1-x0),(v[1]-y0)*h/(y1-y0)
    u1,v1=(v[2]-x0)*w/(x1-x0),(v[3]-y0)*h/(y1-y0)
    try:
        from PIL import Image
        im=Image.frombytes('RGB',(w,h),rgb)
        method=Image.Resampling.LANCZOS if cols<u1-u0 else Image.Resampling.BILINEAR
        return cols,rows,im.resize((cols,rows),method,box=(u0,v0,u1,v1)).convert('RGBA').tobytes()
    except ImportError:
        pass
    offsets=[3*int(u0+(i+.5)*(u1-u0)/cols) for i in range(cols)]
    out=bytearray()
    prev=-1
    for j in range(rows):
        y=int(v0+(j+.5)*(v1-v0)/rows)
        if y!=prev:
            line=rgb[y*w*3:(y+1)*w*3]
            result=b'\xff'.join(line[i:i+3] for i in offsets)+b'\xff'
            prev=y
        out.extend(result)
    return cols,rows,bytes(out)
