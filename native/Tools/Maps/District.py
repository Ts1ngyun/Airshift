"""Visual-only close geometry from the 2026-12-30 readable SpaceCenter exports.
The base training, route and collision file is never changed by this baker.
The two dense detail tiers are selected by exterior size, use and repetition.
"""
from Static import *
from collections import defaultdict,Counter
from functools import lru_cache
import zlib

root=rr/'spacecenterHD'/'Content'
def survey():
    if not root.is_dir():raise FileNotFoundError('missing spacecenterHD/Content')
    info('spacecenterHD',root)
    params={};ambiguous=set()
    for p in sorted(root.rglob('*.uasset')):
        if p.name.lower().startswith('sm_'):continue
        q=pkg(p)
        for e in q.exports:
            if not e['class'].endswith('MaterialInstanceConstant'):continue
            key=e['name'].lower()
            if key in params:ambiguous.add(key)
            values={}
            for x in e.get('props',{}).get('VectorParameterValues',[]):
                if isinstance(x,dict)and isinstance(x.get('ParameterValue'),(list,tuple)):
                    values[x['ParameterInfo']['Name']]=x['ParameterValue'][:3]
            params[key]=values
    for key in ambiguous:params.pop(key,None)
    (out/'spacecenter-vectors.json').write_text(json.dumps(params,ensure_ascii=False,sort_keys=True))
    print('SpaceCenter material instances:',len(params),'with vectors:',sum(bool(v)for v in params.values()),flush=True)

@lru_cache(None)
def vectors():
    return json.loads((out/'spacecenter-vectors.json').read_text())
tinted=set();linked=set()
@lru_cache(None)
def color(key,slot,fallback):
    m=(slot or '').lower()
    params=vectors()
    if m in params:linked.add(m)
    values=params.get(m,{})
    def pick(*names):
        return next((values[k] for k in names if k in values),None)
    base=np.asarray(fallback[:3],dtype=float);style=fallback[3]
    # The export contains material parameters but not their virtual texture
    # pages. Preserve authored colours; never confuse scale/tint with albedo.
    if any(s in m for s in ('glass','window','curtainwall')):base=[39,66,77];style=3
    elif 'dome' in key:base=[186,198,201] if 'trim' not in m else [87,107,116];style=8
    elif 'basestation' in key:
        base=[171,62,34] if '_01_b' in m or '_03_b' in m else ([193,198,189] if '_a_' in m else [66,76,79]);style=4
    elif 'metal_base' in m or 'steel' in m:base=[111,124,127];style=4
    elif 'asphalt' in m or 'road_base' in m:base=[66,69,70];style=5
    elif 'grass' in m:base=[92,109,73];style=5
    elif 'gravel' in m or 'dirt' in m or 'sand' in m:base=[159,139,112];style=2
    elif 'roadcurb' in m or 'concrete' in m:base=[157,154,143];style=1
    elif 'lighting' in m or 'emissive' in m:base=[226,219,175];style=7
    elif 'meshfloor' in m or 'metalfloor' in m:base=[90,107,113];style=6
    elif 'black' in m or 'rubber' in m:base=[47,55,58];style=4
    elif 'horange' in m:
        base=[190,135,58] if 'exterwall_01_01b' in m else [173,174,162];style=8
    elif 'yellow' in m or 'orange' in m or 'warning' in m:base=[200,125,45];style=8
    elif 'red_' in m:base=[161,65,44];style=8
    elif 'white' in m:base=[203,200,187];style=8
    elif 'blue' in m:base=[38,88,116];style=8
    elif 'container' in key:
        base=[80,122,129] if '02' in key else [161,113,72];style=8
    elif 'roadfacility' in key or 'ground' in m:
        base=[128,129,122] if 'trim' not in m else [102,106,102];style=1
    elif 'fence' in key:base=[106,116,116];style=6
    elif 'pipeline' in key:base=[160,163,151] if 'ring' not in key else [77,85,85];style=4
    elif 'trim_05' in m:base=[82,100,106];style=10
    elif 'trim_06' in m:base=[145,153,151];style=8
    elif 'building' in key and 'industrial' not in key:
        # Separate cladding, soffit, service panels and secondary structure.
        if '_02_' in m[-9:] or m.endswith('_02'):base=[85,103,110];style=10
        elif '_03_' in m[-9:] or m.endswith('_03'):base=[122,136,144];style=10
        else:base=[190,193,187];style=8
    v=pick('BaseColor','BaseColorScaler','BaseColorScaler_01_R','Layer01Tint')
    if v is not None and style not in (2,3,7):
        a=np.array(v)
        if np.isfinite(a).all() and max(a)>.015 and max(a)<3.:
            light=np.minimum(1.,np.maximum(0.,a))**(1/2.2)
            amount=.87 if 'BaseColor'in values else .61 if np.ptp(light)>.15 else .36
            base=np.array(base)*(1.-amount)+np.clip(light*248.,28,229)*amount
            tinted.add(m)
    return (*np.rint(base).clip(0,255).astype(int),style)

def visible_sections(key,mt,sections):
    for i,first,size in sections:
        slot=str(mt[i] if i<len(mt) else '').lower()
        # Without a mask the full decal plane or foliage card becomes opaque.
        if any(a in slot for a in ('decal','_dcal','projector','_alpha','vfx_','fogbox','occluder','_collision','fx_mask','_sky_','invisible','_leaf','shadowproxy','_hologram','_cloud','_effect_')):continue
        yield i,first,size

def parts():
    data=json.loads((out/'spacecenterHD-decoded.json').read_text())
    unique=Counter(Path(item[0]).stem.lower() for item in data)
    sites=defaultdict(list);seen=set()
    for r in allrows('spacecenter'):
        group,layer,label,pos,angle,scale,h,profile,active,owner=r
        key=label.lower()
        if unique.get(key)!=1 or not active or group not in ('BigMeshGroup','MidMeshGroup','SmallMeshGroup','Decorations','Decorations_HQ','MidDecorations'):continue
        if abs(pos[0])>1550 or abs(pos[1])>1650 or pos[2]<-1 or pos[2]>448 or min(abs(a)for a in scale)<.0001:continue
        sig=(key,tuple(round(v*10)for v in pos),tuple(round(v)%360 for v in angle),tuple(round(v*100.)for v in scale))
        if sig in seen:continue
        seen.add(sig);sites[key].append(r)
    for p,g,n,sizes,o,d,mt,sec in data:
        key=Path(p).stem.lower()
        if not sites.get(key):continue
        if any(w in key for w in ('grassdebris','fogbox','collision','_fog_','_volum','_vfx','_decal','-decal','_sticker','_ivy','_ground_debris','_poster','_trafficcone','_wind','_screenspace','matte','rubbish','_clutter','_palm','_juniper','_tree','_sky','_bush','_foliage','_atmosphere','_shadow','_hologram','_spline','_fountain_water')):continue
        if 'Rocks'==g or 'nature_rock' in key:continue  # already present as coloured proxy cliffs
        major=any(t in key for t in ('building_','roadfacility_ground','walkwaysystem','exterwall','dock_','quay_','_bridge'))
        antenna=any(t in key for t in ('_basestation_','_radar_','_dome_','_bigconditioners','_rockettransporter_'))
        placements=[]
        for r in sites[key]:
            span=np.max(np.abs(np.array(r[5])*np.array(d)))*.02
            if not major and not antenna:
                if span<1.85 or (span<3.6 and r[0]=='Decorations_HQ') or span<4.0 and r[0]=='Decorations' and 'container' not in key:continue
                if any(u in key for u in ('_office_','_desk','_shelf','_books','_cabinet','_char_','_table_','_bench','_chair','_government_','_medical','interior','_sign_')) and span<9.:continue
            if span<.65 or span>260:continue
            placements.append(r)
        if not placements:continue
        amount=len(placements)
        span=max(np.max(np.abs(np.array(r[5])*np.array(d)))*.02 for r in placements)
        typ=0 if antenna or (major and span>16) else 1 if span>=9.5 or major else 2
        if typ==0:
            want=min(sizes[0],int(18000/max(1,amount**.62))) if antenna else min(sizes[0],int(23000/max(1,amount**.46)))
            if 'roadfacility' in key:want=min(want,6100)
            middle=max(130,min(3200,int(want*.23)))
        elif typ==1:
            want=max(210,min(4950,int(11900/max(1,amount**.84))));middle=max(65,int(want*.24))
        else:
            want=max(74,min(1550,int(3230/max(1,amount**.82))));middle=max(22,int(want*.24))
        valid=[j for j in range(len(sizes))if sum(t[2] for t in visible_sections(key,mt,sec[j]))>0]
        if not valid:continue
        def choose(budget,minidx=0):
            candidates=[i for i in valid if i>=minidx]
            return min(candidates,key=lambda i:(abs(math.log(sizes[i]/budget)),i))
        near=choose(max(1,want));mid=choose(middle,near)
        yield key,rr/p,mt,sec,placements,near,mid,typ,sizes

def pack(add,shade):
    stats=Counter();log=[]
    for key,p,mt,sec,places,near,mid,tier,sizes in parts():
        models=lods(p)
        baked={}
        for i in set((near,mid)):
            V,N,U,F,C=models[i]
            paint=shade(key,models[i],mt,sec[i])
            F=np.concatenate([F[a:a+b] for _,a,b in visible_sections(key,mt,sec[i])],axis=0)
            # No unused vertices from discarded alpha cards.
            ix,reindex=np.unique(F.ravel(),return_inverse=True)
            baked[i]=(V[ix],N[ix],U[ix],reindex.reshape(-1,3).astype('<u4'),paint[ix])
        used=0
        for group,level,tag,origin,angle,scale,_,_,_,_ in places:
            transform=Rotation.from_euler('ZYX',[angle[1],-angle[0],-angle[2]],degrees=True)
            invert=np.prod(scale)<0.
            pos=transform.apply(baked[near][0]*(.01*np.array(scale)))+origin
            mn=pos.min(axis=0);mx=pos.max(axis=0)
            if mx[2]<.1 or mn[2]>480.:continue
            center=.5*(mn+mx)
            width=(150.,120.,102.)[tier]
            cell=(tier+1,int(math.floor(center[0]/width)),int(math.floor(center[1]/width)))
            for layer,i in enumerate((near,mid)):
                V,N,U,F,paint=baked[i]
                P=pos if i==near else transform.apply(V*(.01*np.array(scale)))+origin
                normal=transform.apply(N/scale)
                normal[np.linalg.norm(normal,axis=1)<1.e-5]=[0.,0.,1.]
                normal/=np.linalg.norm(normal,axis=1)[:,None]
                add(cell,layer,P,normal,U,F[:,::-1] if invert else F,paint,(mt,visible_sections(key,mt,sec[i]),True))
            used+=1
        if used:
            stats['districtMeshes']+=1;stats['districtInstances']+=used
            stats['districtFullModels']+=int(near==0);stats['districtFullPlacements']+=int(near==0)*used
            stats['districtNear']+=used*len(baked[near][3]);stats['districtMid']+=used*len(baked[mid][3])
            log.append([p.relative_to(rr/'spacecenterHD').as_posix(),used,near,len(baked[near][3]),mid,len(baked[mid][3]),('外立面','场区','近处设备')[tier]])
    stats['tintMatches']=len(tinted);stats['parameterMatches']=len(linked)
    record=out/'Baked'/'SpaceCenter.materials.csv'
    with record.open('w',newline='',encoding='utf-8-sig')as f:
        w=csv.writer(f);w.writerow(['材质实例','使用矢量基色或色调','贴图策略'])
        for name in sorted(linked):w.writerow([name,int(name in tinted),'贴图页缺失时使用分区材质'])
    print('SpaceCenter additions',stats,flush=True)
    return stats,log
if __name__=='__main__':survey()
