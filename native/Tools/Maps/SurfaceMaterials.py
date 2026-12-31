"""Airshift SpaceCenter. Append native BC texture chains and material bindings
to a checked ASMTEX01 stream. The collision mesh and its UVs stay immutable.
Only reads the user's loose, readable exports. Run after the AO and shell bake.
"""
import os,sys,math,struct,shutil,hashlib,json,csv
from collections import Counter,defaultdict
from pathlib import Path
import numpy as np
from StreamingTexture import load,require,layout
from Static import pkg

scenes=Path(os.environ['AIRSHIFT_SCENES'])
work=Path(os.environ['AIRSHIFT_OUTPUT'])
objects=scenes/'spacecenterTextures'
MIB=1024*1024
# A single 1536-entry tier-2 Metal argument buffer. Entry zero is a neutral
# fallback. The selected texture chains are bounded by the existing ZIP limit.
BUDGET=430*MIB
formats=['PF_DXT1','PF_DXT5','PF_BC5','PF_BC7','PF_B8G8R8A8']
def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read_instances():
    table={}
    for p in sorted((scenes/'spacecenterHD/Content').rglob('*.uasset')):
        if p.stem.lower().startswith('sm_'):continue
        q=pkg(p)
        for exp in q.exports:
            if not exp['class'].endswith('MaterialInstanceConstant'):continue
            props=exp['props']
            def read(k):
                return {a.get('ParameterInfo',{}).get('Name','?'):a.get('ParameterValue')
                        for a in props.get(k+'ParameterValues',[]) if isinstance(a,dict)}
            refs={a['name']:q.imports[-a['outer']-1]['name'] for a in q.imports if a['outer']<0 and 'Texture' in a['cls']}
            key=p.stem.lower()
            table[key]=dict(name=p.stem,parent=props.get('Parent',''),t=read('Texture'),
                            v=read('Vector'),s=read('Scalar'),sub=refs)
    return table

def summarize(mesh,unlit,sections):
    """Compare every attribute and generate one independent ambient-light
    coefficient per vertex. Estimate area only for mip-budget distribution."""
    faces=Counter();area=Counter();extra=work/'SpaceCenter.ambient'
    with mesh.open('rb') as a,unlit.open('rb') as b,extra.open('wb') as y:
        def same(n):
            h=a.read(n)
            require(len(h)==n and b.read(n)==h,'surface mesh changed')
            return h
        mark,identity,count=struct.unpack('<8s64sI',same(76))
        require(mark==b'ASMMESH1' and len(sections)==count*2,'material bake identity')
        for slot,runs in enumerate(sections):
            if slot%2==0:same(16)
            nv,ni=struct.unpack('<II',same(8))
            require(nv and ni%3==0 and sum(n*3 for n,k in runs)==ni,'surface face count')
            u,v=(np.frombuffer(f.read(36*nv),'u1').reshape(nv,36) for f in (a,b))
            require(np.array_equal(u[:,:32],v[:,:32]) and np.array_equal(u[:,35],v[:,35]),'uv or vertex order')
            lit=u[:,32:35].sum(1,dtype=np.float32)
            orig=v[:,32:35].sum(1,dtype=np.float32)
            ao=np.rint(255.*np.where(orig<2.,1.,lit/np.maximum(orig,1.))).clip(0,255).astype('u1')
            y.write(struct.pack('<I',nv));y.write(ao.tobytes())
            idx=np.frombuffer(same(ni*4),'<u4').reshape(-1,3)
            if slot%2:continue
            pos=u.view('<f4')[:,:3]
            surface=np.zeros(ni//3,np.float32)
            for at in range(0,len(idx),160000):
                sl=slice(at,at+160000)
                p=pos[idx[sl]]
                surface[sl]=.5*np.linalg.norm(np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0]),axis=1)
            lengths=[n for n,_ in runs]
            parts=np.add.reduceat(surface,np.cumsum([0]+lengths[:-1],dtype='i8'),dtype=np.float64)
            for (n,key),m in zip(runs,parts):faces[key]+=n;area[key]+=float(m)
        require(not b.read(1),'unexpected extra tiers')
    return faces,area,identity

def encode_instances(table,links,sections,faces,area):
    slots={};materials=[];usage=Counter();refcount=Counter()
    empty=(1.,1.,1.,1.)
    for key in sorted({k for runs in sections for n,k in runs}):
        if key not in table:continue
        p=table[key]
        t=p['t'];name=p['parent'].lower()
        def getval(d,k,default):
            v=d.get(k,default)
            return default if v is None else v
        def scalar(k,default=0.):
            v=getval(p['s'],k,default)
            return float(v) if isinstance(v,(int,float)) and math.isfinite(v) else default
        def vector(k,default=empty):
            v=getval(p['v'],k,default)
            if not isinstance(v,(list,tuple)) or len(v)!=4:return default
            return tuple(float(x) for x in v)
        def tex(*params,colour=False):
            for param in params:
                ref=p['sub'].get(t.get(param),'')
                if not ref.startswith('/Game/'):continue
                path=('Content/'+ref[6:]+'.uasset').lower()
                if path in links:return (path,colour)
            return None
        first=tex('01_R_Base','01_Base','BaseColorMap','BaseColorMap_SVT','BaseColor','BaseColorMap - Glass','T_Frame',colour=True)
        if not first:continue
        second=tex('02_G_Base','02_Base',colour=True)
        third=tex('03_B_Base','03_Base',colour=True)
        mask=tex('BlendMask','TwoLayerMaskMap')
        nr=tex('NRMap','NRMap_SVT')
        mra=tex('01_R_MRA','MRAMap','MRAMap_SVT','Metalic_Roughness_Alpha_Map')
        red=(first,tex('01_R_Normal','01_Normal','NormalMap','NormalMap_SVT','T_Frame_Normal') or nr,mra,
             tex('DetailNormalMap','DetailNormal'))
        green=(second,tex('02_G_Normal','02_Normal'),tex('02_G_MRA'),mask)
        blue=(third,tex('03_B_Normal','03_Normal'),tex('03_B_MRA'),tex('EmissiveMap','EmissiveMap_SVT'))
        overlay=tex('Overlay_ColorMap','Overlay_ColorMap_SVT',colour=True)
        flags=int(bool(nr))+2*int('glass'in name)+4*int('opacitymask'in name)+8*int('decal'in name)
        ids=(*red,*green,*blue,overlay,tex('MACMap','MACMap_SVT'),tex('NormalMap') if second else None)
        # Retain the original order and relative priority of all linked layers.
        # A small sticker must not displace the only sheet of an entire gantry.
        weight=math.sqrt(1.+min(area[key],2.e5))+.16*math.sqrt(faces[key]+1)
        for i,source in enumerate(ids):
            if source:
                quality=(1.,.51,.32,.28,.86,.44,.3,.83,.75,.38,.25,.48,.28,.24,.55)[i]
                usage[source]+=quality*weight;refcount[source]+=1
        tint=vector('BaseColorScaler_01_R',vector('BaseColorScaler'))
        trim=vector('BaseColorScaler_02_G',vector('SecondLayerBaseColor_Roughness'))
        last=vector('BaseColorScaler_03_B')
        uv=vector('UVScale_Offset',(1.,1.,0.,0.))
        freq=tuple(scalar(k,1.) for k in ('Texcoord_01_R','Texcoord_02_G','Texcoord_03_B','DetailNormalTiling'))
        props=(scalar('Overlay_Opcaity',.17),scalar('DetailNormalScale',.15),scalar('OverlayUseRoughness'),scalar('Heightblend Hardness',.42))
        emission=vector('EmissionColor_Bright',(1.,1.,1.,1.))
        params=(*tint,*trim,*last,*uv,*freq,*props,*emission)
        require(len(params)==28 and all(math.isfinite(n) for n in params),'material values')
        materials.append((key,ids,flags,params))
        slots[key]=len(materials)
    require(0<len(usage)<1536 and 0<len(slots)<=2047,'material table size')
    return materials,slots,usage,refcount

def mip_budget(links,usage):
    # Start at a conservative floor, then buy original mip levels in order
    # of their value per GPU byte. Preserve the source aspect ratio and all
    # available levels below the chosen one. No upsampling or RGB transcode.
    sizes={};steps={};pool=[];used=0
    for key,benefit in usage.items():
        q=links[key[0]]
        w,h,count=int(q['width']),int(q['height']),int(q['mipCount'])
        block,stride=layout(q['format'])
        require(w>0 and h>0 and w<=8192 and h<=8192 and count<=max(w,h).bit_length(),'mip bounds')
        lengths=[]
        for j in range(count):
            x,y=max(1,w>>j),max(1,h>>j)
            lengths.append(((x+block-1)//block)*((y+block-1)//block)*stride)
        require(sum(lengths)==int(q['rawBytes']),'chain size mismatch')
        sizes[key]=lengths
        lo=next((j for j in range(count) if max(w,h)>>j<=256),count-1)
        steps[key]=lo;used+=sum(lengths[lo:])
        for j in range(lo-1,-1,-1):
            if max(w,h)>>j>4096:continue
            pool.append((benefit**.78/lengths[j],key,j))
    require(used<=BUDGET,'texture budget')
    for score,key,j in sorted(pool,reverse=True):
        if steps[key]==j+1 and used+sizes[key][j]<=BUDGET:
            steps[key]=j;used+=sizes[key][j]
    return steps,used


def build(root,unlit,baseline,destination):
    """Never mutate the previous texture set on failure."""
    sections=json.loads((work/'SpaceCenter.sections.json').read_bytes())
    mesh=root/'SpaceCenter.hdmesh'
    f,a,identity=summarize(mesh,unlit,sections)
    signature=sha(mesh)
    table=read_instances()
    links={q['source'].lower():q for q in csv.DictReader((work/'Texture2D.csv').open(encoding='utf-8-sig'))}
    mat,slots,usage,refs=encode_instances(table,links,sections,f,a)
    steps,used=mip_budget(links,usage)
    keys=sorted(usage)
    order={x:i+1 for i,x in enumerate(keys)}
    summary=dict(mesh=signature,materials=len(mat),textures=len(keys),payload=used,
                 levels=Counter(steps.values()),chains=Counter(links[x[0]]['format'] for x in keys))
    print(summary,flush=True)
    require(baseline.exists() and baseline.stat().st_size<256*MIB,'expected unextended ASMTEX01')
    tmp=destination.with_name(destination.name+'.tmp')
    log=[];lod=[[0,0],[0,0]];native=Counter()
    with baseline.open('rb') as src,tmp.open('wb') as out:
        header=src.read(76)
        require(header[:8]==b'ASMTEX01' and header[8:72]==identity,'different SpaceCenter base model')
        out.write(header);shutil.copyfileobj(src,out,length=MIB)
        out.write(struct.pack('<8s64sIII',b'ASMFAB01',signature.encode(),len(keys),len(mat),len(sections)))
        measured=0
        for ident,source in enumerate(keys,1):
            path,colour=source;q=links[path]
            t=load(objects/q['source'])
            level=steps[source];w,h=(t.mips[level][s]for s in ('width','height'))
            count=len(t.mips)-level;native[max(w,h)]+=1
            require(t.format!='PF_BC5' or not colour,'bad BC5 colour map')
            out.write(struct.pack('<5I',w,h,count,formats.index(t.format)+1,int(colour)))
            payload=0;digest=hashlib.sha256()
            for mip in range(level,len(t.mips)):
                b=t.payload(mip)
                payload+=len(b);digest.update(b);out.write(struct.pack('<I',len(b)));out.write(b)
            measured+=payload
            log.append((ident,q['source'],t.format,colour,w,h,count,level+int(q['topMip']),refs[source],
                        payload,digest.hexdigest()))
        require(measured==used,'mip budget changed')
        with (work/'SpaceCenter.surface-instances.csv').open('w',encoding='utf-8-sig',newline='') as record:
            writer=csv.writer(record)
            writer.writerow(['slot','instance','parent','nearFaces','nearAreaM2','nativeTextureIDs'])
            for index,(key,ids,flags,values) in enumerate(mat,1):
                ref=[order.get(x,0)for x in ids]
                writer.writerow([index,key,table[key]['parent'],f[key],round(a[key],2),' '.join(map(str,ref))])
                out.write(struct.pack('<16I28f',*ref,flags,*values))
        with (work/'SpaceCenter.ambient').open('rb') as ambient:
            for i,runs in enumerate(sections):
                baked=[]
                for n,k in runs:
                    slot=slots.get(k,0)
                    lod[i%2][0]+=n
                    if slot:lod[i%2][1]+=n
                    if baked and baked[-1][1]==slot:baked[-1][0]+=n
                    else:baked.append([n,slot])
                nv,=struct.unpack('<I',ambient.read(4));ao=ambient.read(nv)
                require(nv==len(ao) and nv>0,'ambient vertex mismatch')
                out.write(struct.pack('<II',len(baked),nv));out.write(ao)
                for n,slot in baked:out.write(struct.pack('<II',n,slot))
            require(not ambient.read(1),'unconsumed light coefficients')
    require(tmp.stat().st_size<960*MIB and
            tmp.stat().st_size+mesh.stat().st_size+(root/'SpaceCenter.airmap').stat().st_size<1630*MIB,
            'map file size limit')
    with (work/'SpaceCenter.surface-textures.csv').open('w',encoding='utf-8-sig',newline='') as fp:
        writer=csv.writer(fp)
        writer.writerow('id source format sRGB width height mips firstLevel references payloadBytes sha256'.split())
        writer.writerows(log)
    summary.update(nativeResolution=native,triangles=lod,fileSize=tmp.stat().st_size,sha256=sha(tmp))
    (work/'SpaceCenter.surfaces.json').write_text(json.dumps(summary,indent=2)+'\n')
    tmp.replace(destination)
    print(summary,flush=True)

if __name__=='__main__':
    root=work/'Baked'
    build(root,work/'SpaceCenter.raw',root/'SpaceCenter.hdtex',root/'SpaceCenter.hdtex')
