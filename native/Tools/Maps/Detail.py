"""Bake the MTL renderer's optional visual mesh layers from exported static meshes.
The collision model and the editable .airmap are not modified by these layers.
"""
from Static import *
from Native import sformat
from Finished import shaft
from math import floor, ceil, sqrt
from collections import defaultdict,Counter
import hashlib,zlib,tempfile,time

def records(k):
    dest=out/'Baked'
    name='Iceland' if k=='iceland' else 'SpaceCenter'
    model=json.loads((dest/(name+'.json')).read_text())['geometry']
    with open(dest/(k+'-sources.csv'),encoding='utf-8-sig') as f:
        return dest,name,model,list(csv.DictReader(f))

def albedo(k):
    dest,name,model,rows=records(k)
    rows=[r for r in rows if r['类型']=='远景' and int(r['颜色贴图边长'])]
    counts=Counter()
    with open(dest/(name+'.hdtex'),'wb')as output:
        output.write(struct.pack('<8s64sI',b'ASMTEX01',model.encode(),len(rows)))
        for r in rows:
            p=rr/(k+'2')/r['原始对象']
            src=textureio.Package(p)
            images={t.name.rsplit('_',1)[-1]:t for t in src.textures()}
            assert len(images['Diffuse'].mips)>=11
            tag=('World.'+r['地块或关卡']).encode()
            assert len(tag)<64
            output.write(struct.pack('<64sI',tag,int('Normal'in images)))
            for role,fmt,b in [('Diffuse','PF_DXT1',8),('Normal','PF_BC5',16)]:
                if role not in images:continue
                t=images[role]
                assert t.format==fmt and t.width==1024 and t.height==1024
                counts[role]+=1
                for i in range(11):
                    blocks=max(1,256>>i)
                    buf=t.payload(i)
                    assert len(buf)==blocks**2*b
                    output.write(buf)
        print(name,counts,round(output.tell()/2**20,2),'MiB',flush=True)

def base_colour(key,mt):
    # IDs are presentation classes (smooth metal, rock, glass, cladding, etc.).
    # A material name alone does not identify its missing source colours.
    m=(mt or '').lower()
    n=m+' '+key
    def shade(col,s):return (*col,s)
    if any(x in m for x in ('glass','window')) or 'glass' in key:
        return shade((54,85,99),3)
    if any(x in m for x in ('rock','cliff','cave','boulder'))or 'nature_rock'in key:
        return shade((121,116,106),2)
    if 'glass'in key:return shade((44,70,92),3)
    if any(x in m for x in ('rubber','wire','cable','hose','tyre')):return shade((40,44,43),4)
    if 'yellow' in m or 'caution'in m:return shade((216,158,53),5)
    if 'red'in m or 'warn'in m:return shade((167,65,44),5)
    if 'grate'in m or 'grille'in m or 'net'in m:return shade((68,78,82),6)
    # These external slots currently have no material instances. Provide
    # contrasting steel, cladding, service platform and exhaust finishes;
    # preserve slot boundaries for an eventual author-provided replacement.
    if 'iss_launchlauncher'in key:
        if 'burnt'in m:return shade((48,56,60),4)
        if 'walkway'in m:return shade((82,96,100),6)
        if 'lighting'in m:return shade((251,183,71),7)
        if 'painting'in m:return shade((195,125,38),5)
        if 'trim_05' in m:return shade((109,119,124),10)
        if '_launchlauncher_01_' in m:
            i=int(m.split('_launchlauncher_01_')[-1][:2])
            rgb,material={1:((121,130,131),8),2:((210,145,49),5),3:((66,79,83),10),
                    4:((68,81,84),10),5:((111,122,123),10),6:((223,147,46),5),
                    7:((185,188,177),8),8:((86,102,107),4),9:((185,183,171),8)}.get(i,((134,141,141),8))
            return shade(rgb,material)
    if 'rocket'in key or 'launcher'in key:
        if any(x in m for x in ('decal','engine','burn')):return shade((70,85,89),4)
        if 'rocket_01_01'in key and ('rocket'in m or 'painting'in m or 'light'in m):
            return shade((217,222,216),9)
        if 'light'in m:return shade((222,227,199),7)
        if 'painting'in m and ('_02'in m or '_04'in m):return shade((202,129,57),5)
        if 'floor'in m or 'steel'in m or 'base' in m:return shade((96,113,118),4)
        return shade((170,181,178),8)
    if 'light' in m and not 'hlight'in m:return shade((224,235,203),7)
    if 'concrete'in m or 'cement' in m or 'asphalt'in m:return shade((134,136,134),1)
    if 'trim'in m and 'spacecenter'in m:
        return shade([(106,131,135),(157,164,158),(183,184,172),(95,120,116),(107,125,135),(139,145,144)][zlib.crc32(m.encode())%6],8)
    if 'pipe'in n:
        if ('_02b' in m or '_02d'in m or 'runner'in m):return shade((130,104,72),4)
        return shade((140,150,149),4)
    if 'wire' in key:return shade((57,61,60),4)
    if 'hanger'in m or 'steel'in n or 'metal'in m or 'balustrade'in n:return shade((104,117,118),4)
    if 'floor'in n or 'platform'in n:return shade((137,141,140),1)
    if 'door'in n:return shade((96,112,116),8)
    if 'hlight'in n and 'decal'in m:return shade((89,134,98),5)
    return shade([(148,153,153),(114,129,131),(166,172,166),(110,123,118),(144,147,146)][zlib.crc32(m.encode())%5],8)

def components(k,extra=True):
    dest,name,model,rows=records(k)
    # Preserve the original order used by the low detail bake. Include
    # additional fine props; exclude decals without their opacity textures.
    expected=Counter()
    for r in rows:
        if r['类型'] not in ('远景','土路','沥青路'):
            expected[(Path(r['原始对象']).stem.lower(),r['地块或关卡'])]+=1
    chosen={p[0]for p in expected}
    allRows=defaultdict(list)
    for r in allrows(k):
        group,layer,key,origin,angle,scale,alt,profile,active,owner=r
        if not active or group in ('LightMapBakeLevel','Decorations_SQ','Decorations_SSQ','GenericConfig','Distant') or min(abs(j)for j in scale)<.00001:continue
        allRows[key.lower()].append(r)
    seen=set()
    for p,g,n,sizes,o,d,mt,secs in json.load(open(out/(k+'-decoded.json'))):
        tag=Path(p).stem.lower()
        if tag not in allRows or g in ('Road','ProxyMesh'):continue
        if any(x in tag for x in ('collision','volume','pillaroffire','_ruin','decal','water','sound')):continue
        if tag not in chosen and not extra:continue
        placements=[]
        for r in allRows[tag]:
            group,layer,key,origin,angle,scale,alt,profile,active,owner=r
            sig=(tag,tuple(round(v*10.)for v in origin),tuple(round(v)%360 for v in angle),tuple(round(v*100.)for v in scale))
            if sig in seen:continue
            seen.add(sig)
            # Match the limits of the playable surface.
            if abs(origin[0])>1970 or abs(origin[1])>2000 or origin[2]<-15 or origin[2]>480:continue
            placements.append(r)
        if placements:yield tag,rr/p,sizes,mt,secs,placements,tag not in chosen


def classify(key,mesh,mt,sections,source=False):
    V,N,U,F,C=mesh
    assert len(V)<8e6 and len(F)and len(sections)
    fill=np.full((len(V),4),[139,146,148,8],dtype='u1')
    for mat,start,count in sections:
        slot=(mt[mat] if mat<len(mt) else '') or ''
        color=base_colour(key,slot)
        if source:
            from District import color as colored
            color=colored(key,slot,color)
        fill[F[start:start+count].ravel()]=color
    # Gray-only channels on the provided components carry weathering/paint
    # masks. Use modest local variation, never tint by the RGB masks directly.
    if C is not None:
        gray=np.ptp(C[:,:3],axis=1)<5
        if gray.mean()>.8 and C[:,0].std()>6.:
            mask=1.+(C[:,0].astype('f')-np.mean(C[:,0]))[:,None]/1700.
            fill[:,:3]=np.rint(np.clip(fill[:,:3]*mask,0,255))
    return fill

def detail(k):
    dest,name,model,rows=records(k)
    make_buffers=lambda:dict(v=bytearray(),f=bytearray(),runs=[])
    blocks=defaultdict(lambda:[make_buffers(),make_buffers()])
    counts=Counter()
    log=[]
    step=160.
    def add(tile,idx,P,N,U,F,paint,sections=None):
        lay=blocks[tile][idx]
        if k=='spacecenter':
            # Keep face order: a material index applies to a whole triangle.
            # Distinct sections may share vertices. This side table never edits
            # positions, collision data, indices or the existing AO channels.
            runs=lay['runs'];cursor=0
            def record(n,name=''):
                if n<=0:return
                if runs and runs[-1][1]==name:runs[-1][0]+=int(n)
                else:runs.append([int(n),name])
            if sections:
                slots,sec,filtered=sections
                for part,at,n in sec if filtered else sorted(sec,key=lambda v:v[1]):
                    if not filtered:
                        assert at>=cursor or n==0
                        if n==0:continue
                        record(at-cursor);cursor=at
                    record(n,str(slots[part] or '').lower() if 0<=part<len(slots) else '')
                    cursor+=n
            assert cursor<=len(F)
            record(len(F)-cursor)
        v=np.empty(len(P),dtype=sformat)
        v['p']=P
        v['n']=N
        v['uv']=U[:,0] if U.shape[1] else P[:,:2]*.05
        v['paint']=np.ascontiguousarray(paint).view('<u4').ravel()
        assert np.isfinite(P).all() and np.isfinite(N).all() and np.isfinite(v['uv']).all()
        lay['f']+=(F.astype('<u4')+np.uint32(len(lay['v'])//36)).tobytes()
        lay['v']+=v.tobytes()
        counts['near_triangles' if idx==0 else 'middle_triangles']+=len(F)
        counts['near_vertices' if idx==0 else 'middle_vertices']+=len(P)
    for key,p,sizes,mt,secs,locations,extra in components(k):
        mesh=lods(p)
        assert [len(t[3]) for t in mesh]==sizes
        mid=next((i for i,n in enumerate(sizes) if n<=max(90.,sizes[0]*.36)),len(sizes)-1)
        if mid and sizes[mid]<sizes[0]*.12 and sizes[mid-1]<sizes[0]*.74:mid-=1
        stages=[0,mid]
        paint={idx:classify(key,mesh[idx],mt,secs[idx],k=="spacecenter") for idx in set(stages)}
        used=0
        for group,level,tag,origin,angle,scale,_,_,_,_ in locations:
            rot=Rotation.from_euler('ZYX',[angle[1],-angle[0],-angle[2]],degrees=True)
            invert=np.prod(scale)<0.
            pos=rot.apply(mesh[0][0]*(.01*np.array(scale)))+origin
            mn=pos.min(axis=0);mx=pos.max(axis=0)
            if mx[2]<.02 or mn[2]>480.:continue
            tile=tuple(int(floor((a+b)*.5/step))for a,b in zip(mn[:2],mx[:2]))
            for tier,idx in enumerate(stages):
                V,N,U,F,C=mesh[idx]
                P=pos if idx==0 else rot.apply(V*(.01*np.array(scale)))+origin
                normal=rot.apply(N/scale)
                normal[np.linalg.norm(normal,axis=1)<1.e-5]=[0.,0.,1.]
                normal/=np.linalg.norm(normal,axis=1)[:,None]
                faces=F[:,::-1] if invert else F
                if k=='iceland' and 'coastalcliff'in key and mn[0]<142. and mx[0]>111. and mn[1]<-544. and mx[1]>-577.:
                    # Both the collision model and the new visual tier must
                    # leave the same straight shaft for the called vehicle.
                    P,normal,uv,faces=shaft(P,normal,U[:,0],faces)
                    C0=np.tile(paint[idx][0],(len(P),1))
                    add(tile,tier,P,normal,uv[:,None,:],faces,C0)
                else:
                    add(tile,tier,P,normal,U,faces,paint[idx],(mt,secs[idx],False))
            used+=1
        counts['added' if extra else 'replaced']+=used
        counts['added_near_faces' if extra else 'replaced_near_faces']+=used*sizes[0]
        counts['included_unique']+=int(used!=0)
        log.append([p.relative_to(rr/(k+'2')).as_posix(),used,0,sizes[0],mid,sizes[mid],'额外部件' if extra else '已有部件'])
    if k=='spacecenter':
        from District import pack
        stats,logged=pack(add,lambda key,mesh,mt,sec:classify(key,mesh,mt,sec,True))
        counts.update(stats);log.extend(logged)
    from Fittings import fittings
    counts.update(fittings(k,add))
    with (dest/(name+'.hdmesh')).open('wb')as f:
        f.write(struct.pack('<8s64sI',b'ASMMESH1',model.encode(),len(blocks)))
        ranges=[]
        for group,layers in sorted(blocks.items()):
            ranges.append(group[0] if len(group)==3 else 0)
            P=np.concatenate([np.frombuffer(layer['v'],dtype=sformat)['p'] for layer in layers]) if k=='spacecenter' else np.frombuffer(layers[0]['v'],dtype=sformat)['p']
            center=.5*(P.max(axis=0)+P.min(axis=0))
            radius=max(1.,float(np.linalg.norm(P-center,axis=1).max())+1.)
            f.write(struct.pack('<4f',*center,radius))
            for b in layers:
                f.write(struct.pack('<2I',len(b['v'])//36,len(b['f'])//4))
                f.write(b['v']);f.write(b['f'])
        counts['blocks']=len(blocks);counts['bytes']=f.tell()
    if k=='spacecenter':
        (out/'SpaceCenter.bands').write_bytes(bytes(ranges))
        queue=[lay['runs'] for group,layers in sorted(blocks.items()) for lay in layers]
        (out/'SpaceCenter.sections.json').write_text(json.dumps(queue,separators=(',',':')))
    print(k,counts,flush=True)
    with open(dest/(k+'-detail.csv'),'w',newline='',encoding='utf-8-sig')as f:
        w=csv.writer(f)
        w.writerow(['来源','实例数','近景LOD','近景单件三角面','中景LOD','中景单件三角面','用途'])
        w.writerows(log)
    (dest/(name+'.details.json')).write_text(json.dumps(counts,indent=2)+'\n')
if __name__=='__main__':
    for k in (('spacecenter',) if 'spacecenter' in sys.argv else ('iceland','spacecenter')):
        if 'mesh'not in sys.argv:albedo(k)
        if 'tex'not in sys.argv:detail(k)
