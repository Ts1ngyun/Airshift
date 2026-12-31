"""Decode ordinary loose UE texture exports and embedded HLOD material maps.

No package archives, engine sessions or external references are opened. This
reader accepts the unprotected UE4-style export layouts in the supplied files.
"""
from pathlib import Path
from functools import lru_cache
import struct
from PIL import Image

def _read(data,fmt,at):
    return struct.unpack_from('<'+fmt,data,at)

def _string(d,pos):
    n,=_read(d,'i',pos);pos+=4
    size=n if n>=0 else -n*2
    if not 0<=size<=65536 or pos+size>len(d):raise ValueError('Invalid string range')
    return d[pos:pos+size].decode('utf8' if n>=0 else 'utf-16le').rstrip('\0'),pos+size

class Package:
    def __init__(self,path):
        path=self.path=Path(path)
        if path.suffix.lower() not in ('.uasset','.umap'):raise ValueError('Loose export header required')
        h=path.read_bytes()
        self.data=path.with_suffix('.uexp').read_bytes()
        if h[:4]!=b'\xc1\x83\x2a\x9e' or self.data[-4:]!=h[:4]:raise ValueError('Invalid UE header')
        self.start=len(h)+len(self.data)-4
        p=24+20*_read(h,'I',20)[0]
        if _read(h,'I',p)[0]!=len(h):raise ValueError('Invalid header length')
        folder,p=_string(h,p+4)
        flags,names,strings,_,_,count,table,imports,links,end=_read(h,'10I',p)
        if count*104!=end-table or imports*28!=table-links:raise ValueError('Unsupported tables')
        self.names=[]
        for _ in range(names):
            a,strings=_string(h,strings)
            self.names.append(a);strings+=4
        def fname(k):
            n,m=_read(h,'2I',k)
            return self.names[n]+('_'+str(m-1) if m else '')
        self.imports=[fname(links+28*j+20)for j in range(imports)]
        self.exports=[]
        for j in range(count):
            at=table+104*j
            kind,_,_,outer=_read(h,'4i',at)
            n,start=_read(h,'2q',at+28)
            start-=len(h)
            if not (0<=start<=start+n<=len(self.data)-4):raise ValueError('Invalid object range')
            self.exports.append(dict(name=fname(at+16),kind=kind,offset=start,size=n,outer=outer))
        for e in self.exports:e['class']=self.object(e['kind'])

    def object(self,i):
        return self.imports[-1-i] if i<0 else self.exports[i-1]['name'] if i else None

    def textures(self):
        for e in self.exports:
            if e['class']=='Texture2D':yield Texture(self,e)

class Texture:
    def __init__(self,package,export):
        self.package=package;self.name=export['name']
        d=package.data;start=export['offset'];end=start+export['size']
        p=d.index(b'PF_',start,end)
        w,h,depth,n=_read(d,'4I',p-16)
        if not (1<=w<=16384 and 1<=h<=16384 and depth==1 and 3<n<40 and d[p+n-1]==0):
            raise ValueError('Unsupported texture descriptor')
        self.format=d[p:p+n-1].decode('ascii')
        self.width=w;self.height=h
        p+=n
        first,count=_read(d,'2I',p);p+=8
        if first!=0 or not 1<=count<=16:raise ValueError('Unexpected mip range')
        self.mips=[]
        for i in range(count):
            cooked,flags,n,sz,stored=_read(d,'4Iq',p);p+=24
            if cooked!=1 or n!=sz:raise ValueError('Unsupported mip serialization')
            if flags==0x48:
                extension='.uexp';off=p
                p+=n
                if p>end:raise ValueError('Mip extends outside object')
            elif flags in (0x501,0xd01):
                extension='.uptnl' if flags==0xd01 else '.ubulk'
                off=stored+package.start
            else:raise ValueError(f'Unsupported bulk flags {flags:x}')
            mw,mh,ms=_read(d,'3I',p);p+=12
            bw,bh=max(1,w>>i),max(1,h>>i)
            if not (mw in (bw,max(4,bw)) and mh in (bh,max(4,bh)) and ms==1):raise ValueError('Invalid mip dimensions')
            if self.format in ('PF_DXT1','PF_DXT5','PF_BC5','PF_BC7'):
                expected=((bw+3)//4)*((bh+3)//4)*(8 if self.format=='PF_DXT1' else 16)
                if expected!=n:raise ValueError('Block-size mismatch')
            self.mips.append(dict(width=bw,height=bh,offset=off,size=n,extension=extension))
    def payload(self,mip=0):
        row=self.mips[mip]
        offset,n,ext=(row[k]for k in ('offset','size','extension'))
        if offset<0:raise ValueError('Negative source position')
        if ext=='.uexp':
            data=self.package.data[offset:offset+n]
        else:
            with self.package.path.with_suffix(ext).open('rb') as f:
                f.seek(offset);data=f.read(n)
        if len(data)!=n:raise ValueError('Incomplete texture payload')
        return data
    def image(self,mip=0):
        info=self.mips[mip]
        w,h=info['width'],info['height']
        buf=self.payload(mip)
        fmt=self.format
        if fmt=='PF_BC5':
            # Decoded XY channels are authoritative; Z is the positive
            # unit-normal reconstruction, not an independently stored channel.
            im=Image.frombytes('RGB',(w,h),buf,'bcn',5)
            import numpy as np
            a=np.array(im)
            xy=a[:,:,:2].astype('f4')/127.5-1.
            a[:,:,2]=np.rint(127.5+127.5*np.sqrt(np.maximum(0.,1.-(xy**2).sum(axis=2)))).astype('u1')
            return Image.fromarray(a)
        if fmt in ('PF_DXT1','PF_DXT5','PF_BC7'):
            return Image.frombytes('RGBA',(w,h),buf,'bcn',{'PF_DXT1':1,'PF_DXT5':3,'PF_BC7':7}[fmt])
        if fmt=='PF_B8G8R8A8':return Image.frombytes('RGBA',(w,h),buf,'raw','BGRA')
        raise ValueError('Unknown texture format '+fmt)

def hlod(path,side=256,normal=False):
    """Return Pillow RGBA diffuse or RGB normal, None if that texture is absent.

    Prefer a native source mip. A non-power-of-two side is resampled from
    the next larger original level. No vertical flip is applied to the UVs.
    """
    if not isinstance(side,int) or not 1<=side<=1024:raise ValueError('side must be 1…1024')
    package=Package(Path(path).with_suffix('.uasset'))
    key='_Normal' if normal else '_Diffuse'
    match=[t for t in package.textures()if t.name.endswith(key)]
    if not match:return None
    if len(match)!=1:raise ValueError('Ambiguous HLOD texture')
    tex=match[0]
    mip=max((i for i,r in enumerate(tex.mips)if r['width']>=side),default=0)
    im=tex.image(mip)
    if im.width!=side:im=im.resize((side,side),Image.Resampling.LANCZOS)
    return im
