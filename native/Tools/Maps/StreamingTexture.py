"""Read the supplied split Texture2D exports, including the single-layer
128+4 streaming VT layout. Returns the original GPU blocks. Bounds, per-page
decompression and pixel formats are checked before any decoded data are used.
"""
import struct,zlib,functools,collections,csv,os,hashlib,math
from pathlib import Path
import numpy as np
import ChartTextures as tx

def require(test,msg):
    if not test:raise ValueError(msg)

def morton(x,y):
    val=0
    for i in range(7):
        val|=((x>>i)&1)<<(2*i)
        val|=((y>>i)&1)<<(2*i+1)
    return val

def layout(fmt):
    if fmt=='PF_B8G8R8A8':return 1,4
    if fmt=='PF_FloatRGBA':return 1,8
    if fmt in ('PF_BC5','PF_BC7','PF_DXT5'):return 4,16
    if fmt=='PF_DXT1':return 4,8
    raise ValueError('Unsupported texture '+fmt)

class VirtualTexture(tx.Texture):
    tiled=True
    def __init__(self,pkg,entry):
        self.package=pkg;self.name=entry['name']
        data=pkg.data
        end=entry['offset']+entry['size']
        off=data.index(b'PF_',entry['offset'],end)
        w,h,layers,n=struct.unpack_from('<4I',data,off-16)
        require(0<w<=8192 and 0<h<=8192 and layers==1 and 4<=n<40,'VT descriptor')
        self.format=data[off:off+n-1].decode('ascii')
        self.width,self.height=w,h
        self.block,self.stride=layout(self.format)
        p=off+n
        v=struct.unpack_from('<12I',data,p);p+=48
        require(v[:9]==(0,0,1,1,1,1,1,128,4) and v[-2:]==(w,h),'VT layout')
        count=v[9]
        require(1<=count<=max(w,h).bit_length(),'VT mip count')
        def array(maxcount):
            nonlocal p
            qty=struct.unpack_from('<I',data,p)[0];p+=4
            require(1<=qty<=maxcount and p+qty*4<=end,'VT offset count')
            result=struct.unpack_from('<%dI'%qty,data,p);p+=qty*4
            return result
        chunks=array(32);levels=array(20);pos=array(32768)
        require(chunks[0]==levels[0]==0 and chunks[-1]==levels[-1]==len(pos)
                and len(levels)==count+1 and set(chunks)<=set(levels),'VT page table')
        require(all(a<b for a,b in zip(levels,levels[1:])) and all(a<b for a,b in zip(chunks,chunks[1:])),'VT order')
        label,p=tx._string(data,p)
        require(label==self.format and struct.unpack_from('<I',data,p)[0]==len(chunks)-1,'VT layers')
        p+=4
        segments={};self.first=0
        self.streams=[]
        for lo,hi in zip(chunks,chunks[1:]):
            size,header,codec,offset,flags,n,sz,where=struct.unpack_from('<IIBHIIIq',data,p);p+=31
            require(size==n==sz and n>0 and codec==5 and not header and not offset and flags in (0xd01,0x501,0x80d01),'VT chunk flags')
            # Optional top pages flagged as separate high-resolution data
            # have no backing file in this export. Keep the next original mip.
            if flags==0x80d01:
                require(lo==0 and hi in levels,'non-leading optional VT tier')
                self.first=levels.index(hi)
                continue
            file=pkg.path.with_suffix('.uptnl' if flags==0xd01 else '.ubulk')
            where+=pkg.start
            require(0<=where and where+n<=file.stat().st_size and p<=end,'VT chunk size')
            edges=pos[lo:hi]+(n,)
            require(not edges[0] and all(a<=b for a,b in zip(edges,edges[1:])),'VT tile offsets')
            for j in range(lo,hi):
                segments[j]=(len(self.streams),edges[j-lo],edges[j-lo+1])
            self.streams.append((file,where,n))
        self.mips=[];self.pages=[]
        for i in range(self.first,count):
            x,y=max(1,w>>i),max(1,h>>i)
            nx,ny=(x+127)//128,(y+127)//128
            a,b=levels[i:i+2]
            require(morton(nx-1,ny-1)==b-a-1,'VT Morton dimensions')
            places=[(tx0,ty0,*segments[a+morton(tx0,ty0)])for ty0 in range(ny)for tx0 in range(nx)]
            require(len(places)==sum(segments[j][2]>segments[j][1] for j in range(a,b)) and all(s<t for _,_,_,s,t in places),'VT empty page')
            self.pages.append(places)
            self.mips.append({'width':x,'height':y})
        self.width>>=self.first;self.height>>=self.first
        self.loaded=-1;self.bytes=None
    def payload(self,mip=0):
        m=self.mips[mip];bs=self.block;stride=self.stride
        bw,bh=(m['width']+bs-1)//bs,(m['height']+bs-1)//bs
        tile=128//bs;pad=4//bs;full=tile+2*pad
        amount=full*full*stride
        result=np.empty((bh,bw,stride),dtype=np.uint8)
        for x,y,k,start,stop in self.pages[mip]:
            if k!=self.loaded:
                file,off,size=self.streams[k]
                with file.open('rb') as f:
                    f.seek(off);self.bytes=f.read(size)
                require(len(self.bytes)==size,'VT incomplete segment')
                self.loaded=k
            stream=zlib.decompressobj()
            frame=stream.decompress(self.bytes[start:stop],amount+1)
            require(stream.eof and not stream.unused_data and not stream.unconsumed_tail and len(frame)==amount,'VT invalid page')
            blocks=np.frombuffer(frame,dtype=np.uint8).reshape(full,full,stride)
            width,height=min(tile,bw-tile*x),min(tile,bh-tile*y)
            result[tile*y:tile*y+height,tile*x:tile*x+width]=blocks[pad:pad+height,pad:pad+width]
        return result.tobytes()

def load(file):
    q=tx.Package(file)
    entries=[e for e in q.exports if e['class']=='Texture2D']
    require(len(entries)==1,'Expected a single Texture2D')
    e=entries[0]
    pos=q.data.index(b'PF_',e['offset'],e['offset']+e['size'])
    n=struct.unpack_from('<I',q.data,pos-4)[0]
    levels=struct.unpack_from('<I',q.data,pos+n+4)[0]
    if levels:return tx.Texture(q,e)
    return VirtualTexture(q,e)

def audit(root,dest):
    counters=collections.Counter()
    log=[]
    for p in sorted(root.rglob('*.uasset')):
        kind=tx.Package(p).exports[0]['class']
        if kind!='Texture2D':continue
        tex=load(p);hashes=hashlib.sha256();amount=0
        for j,mip in enumerate(tex.mips):
            raw=tex.payload(j);hashes.update(raw)
            b,n=layout(tex.format)
            require(len(raw)==((mip['width']+b-1)//b)*((mip['height']+b-1)//b)*n,'wrong mip bytes')
            amount+=len(raw)
        mode='VT' if isinstance(tex,VirtualTexture) else '2D'
        counters[mode]+=1;counters['mips']+=len(tex.mips);counters['bytes']+=amount
        if mode=='VT':counters['pages']+=sum(len(places)for places in tex.pages)
        log.append([str(p.relative_to(root)),mode,getattr(tex,'first',0),tex.format,tex.width,tex.height,len(tex.mips),amount,hashes.hexdigest()])
    dest.parent.mkdir(exist_ok=True,parents=True)
    with dest.open('w',encoding='utf-8-sig',newline='')as out:
        w=csv.writer(out);w.writerow('source type topMip format width height mipCount rawBytes rawSHA256'.split());w.writerows(log)
    print('Verified loose textures',counters,flush=True)
if __name__=='__main__':
    audit(Path(os.environ['AIRSHIFT_SCENES'])/'spacecenterTextures',Path(os.environ['AIRSHIFT_OUTPUT'])/'Texture2D.csv')
