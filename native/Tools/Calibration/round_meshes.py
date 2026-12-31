"""Verify the six prebuilt round meshes. Optional rebuild from the six supplied
unpacked, plain geometry files plus the original Airshift 0.2.2 colour samples.
No Unreal installation or third-party Python package required. Never reads PAKs.
"""
from pathlib import Path
import argparse,hashlib,math,json,struct
root=Path(__file__).resolve().parents[2]
models=root/'Content/Flight/Models'
provenance=root.parent/'ASUE/Ready/Flight/RoundMeshes.json'
header=root/'Source/Airshift/Sim/RoundDimensions.inl'
packed=struct.Struct('<4sI32s32sII8f')
keys={
    'wire':('TOWATMissile_01_3P',0),'rocket':('AH_64E_Rocket_3P',0),
    'javelin':('BF_Javelin_001_3P_Static',1),'stinger':('props_tactical_StingerMissile678_LAY',1),
    'shell':('Tankshell_3P',2),'howitzer':('Howitzer_Shell_01_3P',2)}
def sha(data):return hashlib.sha256(data).hexdigest()
def need(ok,label):
    if not ok:raise ValueError(label)
def read(data):
    magic,n,slot,paint,nv,ni,*_=packed.unpack_from(data)
    need((magic,n,slot.rstrip(b'\0'),paint.rstrip(b'\0'))==(b'ASM1',1,b'round',b'Fleet_Paint'),'slot')
    need(ni%3==0 and len(data)==packed.size+32*nv+4*ni,'size')
    points=list(struct.iter_unpack('<8f',data[packed.size:packed.size+32*nv]))
    faces=list(struct.iter_unpack('<3I',data[packed.size+32*nv:]))
    return points,faces
def check(data,high=True):
    vertices,faces=read(data)
    need(min(x[0] for x in vertices)==-1 and max(x[0] for x in vertices)==0,'normalised length')
    for p in vertices:
        need(all(math.isfinite(x) for x in p) and abs(math.hypot(*p[3:6])-1)<1.e-5,'vertex')
        need(0<p[6]<1 and 0<p[7]<1,'paint')
    for ia,ib,ic in faces:
        a,b,c=(vertices[i] for i in (ia,ib,ic))
        x,y,z=(b[i]-a[i] for i in range(3))
        p,q,r=(c[i]-a[i] for i in range(3))
        normal=(y*r-z*q,z*p-x*r,x*q-y*p)
        cos=sum(normal[k]*(a[3+k]+b[3+k]+c[3+k]) for k in range(3))/(3*math.hypot(*normal))
        need(cos>(.70 if high else 0),'face orientation')
    return len(vertices),len(faces)
def build(raw,old,axis):
    # Fixed layout of just the supplied standalone static meshes. No guessing
    # streams by file size or scanning for patterns in unrelated assets.
    stride,n,stride2,n2=struct.unpack_from('<4I',raw,2)
    need(n==n2 and stride==stride2==12 and 0<n<5000,'positions')
    at=18+12*n
    ch,n2=struct.unpack_from('<II',raw,at+2)
    need(ch in (1,2) and n2==n and struct.unpack_from('<II',raw,at+22)==(8,n),'tangents')
    i=at+52+n*(8+ch*4)
    unit,nb=struct.unpack_from('<II',raw,i)
    need(unit==1 and nb%6==0 and 0<nb<len(raw)-i-8,'triangle stream')
    verts=list(struct.iter_unpack('<3f',raw[18:at]))
    order=(axis,(axis+1)%3,(axis+2)%3)
    lo=[min(c) for c in zip(*verts)];hi=[max(c) for c in zip(*verts)]
    origin=[(a+b)*.5 for a,b in zip(lo,hi)];origin[axis]=hi[axis]
    size=hi[axis]-lo[axis]
    need(1<size<500,'length')
    palette,previous=read(old)
    out=bytearray(packed.pack(b'ASM1',1,b'round',b'Fleet_Paint',n,nb//2,0,0,0,0,1,0,0,0))
    for j,v in enumerate(verts):
        point=tuple((v[k]-origin[k])/size for k in order)
        normal=struct.unpack_from('<3b',raw,at+30+8*j+4)
        length=math.hypot(*normal)
        need(125.<length<129.,'normal encoding')
        # The project uses its own three-colour atlas. Keep the old palette
        # by transferring the nearest normalized sample, not the original UV.
        u,w=min(palette,key=lambda a:sum((point[k]-a[k])**2 for k in range(3)))[6:8]
        out.extend(struct.pack('<8f',*point,*(normal[k]/length for k in order),u,w))
    for a,b,c in struct.iter_unpack('<3H',raw[i+8:i+8+nb]):
        out.extend(struct.pack('<3I',a,c,b))
    nv,nf=check(out)
    return bytes(out),dict(input_sha256=sha(raw),palette_sha256=sha(old),mesh_sha256=sha(out),
                            old_faces=len(previous),vertices=nv,triangles=nf,axis=axis,length_m=size/100)
def dimensions(records):
    lines=['// Generated from supplied LOD0 position extents by Tools/Calibration/round_meshes.py']
    for key in keys:lines.append('constexpr double '+key+'Length='+format(records[key]['length_m'],'.13g')+';')
    return ('\n'.join(lines)+'\n').encode()
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input',type=Path,help='Folder of original loose geometry files')
    p.add_argument('--palette',type=Path,help='Unmodified 0.2.2 Models folder')
    p.add_argument('--write',action='store_true')
    args=p.parse_args()
    if bool(args.input)!=bool(args.palette) or (args.write and not args.input):p.error('supply both --input and --palette for a rebuild')
    if args.input:
        entries={};outputs={}
        for key,(name,axis) in keys.items():
            filename=name+'.ubulk';model='Round_'+key+'.asmesh'
            old=(args.palette/model).read_bytes()
            check(old,False)
            product,rec=build((args.input/filename).read_bytes(),old,axis)
            need(rec['triangles']>rec['old_faces'],key)
            entries[key]=dict(input=filename,output=model,**rec);outputs[models/model]=product
        if args.write:
            for filename,product in outputs.items():filename.write_bytes(product)
            provenance.write_text(json.dumps(entries,indent=2)+'\n',encoding='utf8')
            header.write_bytes(dimensions(entries))
        need(entries==json.loads(provenance.read_bytes()),'source drift')
    data=json.loads(provenance.read_bytes())
    need(set(data)==set(keys) and dimensions(data)==header.read_bytes().replace(b'\r\n',b'\n'),'constant drift')
    for key,row in data.items():
        need(row['output']=='Round_'+key+'.asmesh' and row['input']==keys[key][0]+'.ubulk',key)
        blob=(models/row['output']).read_bytes()
        need(sha(blob)==row['mesh_sha256'] and check(blob)==(row['vertices'],row['triangles']),key)
        print(key,row['old_faces'],'->',row['triangles'],'triangles,',round(row['length_m'],6),'m before presentation scaling')
if __name__=='__main__':main()
