"""Exercise actual workshop code offline with disposable, isolated signing keys.

Run after core_check.py. Supplying --packs also tests both complete map envelopes.
The test never uses the production signing key or an existing player profile.
"""
import argparse, os, sys, struct, plistlib, zlib, shutil, zipfile, tempfile, subprocess as sp
from pathlib import Path
import release as r
HERE=Path(__file__).resolve().parent

def pixel(v,private=False):
    def pack(kind,raw):
        return struct.pack('>I',len(raw))+kind+raw+struct.pack('>I',zlib.crc32(kind+raw))
    return (b'\x89PNG\r\n\x1a\n'+pack(b'IHDR',struct.pack('>IIBBBBB',1,1,8,6,0,0,0))+
        (pack(b'tEXt',b'Test\x00text') if private is True else pack(b'eXIf',private) if private else b'')+
        pack(b'IDAT',zlib.compress(bytes([0,v,90,124,255])))+pack(b'IEND',b''))
def paint(v):
    return dict(format='Airshift Paint',version=1,body='jet',image=pixel(v),
      faces=[[0.,.1,.62,15.,1.,False,True,True] for _ in range(6)],linked=False)
def fixtures(work,keys,packs):
    bad=work/'invalid';bad.mkdir()
    def plist(path,obj):path.write_bytes(plistlib.dumps(obj,fmt=plistlib.FMT_BINARY))
    for i,name in enumerate(('own','paint-amber-1.0.0','paint-amber-1.0.1')):
        plist(work/(name+'.airpaint'),paint(i))
    for i,changes in enumerate([{'body':'bad'},{'image':b'abc'},{'version':True},{'linked':'no'},
         {'additional':'no'},{'faces':[]},{'image':pixel(3,True)},{'image':pixel(4)+b'!'}]):
        plist(bad/f'bad{i}.airpaint',paint(8)|changes)
    sizes=bytes.fromhex('4d4d002a00000008000187690004000000010000001a000000000003a00100030000000100010000a00200040000000100000001a0030004000000010000000100000000')
    plist(work/'sizes.airpaint',paint(4)|{'image':pixel(4,sizes)})
    plist(bad/'hidden.airpaint',paint(4)|{'image':pixel(4,sizes[:-1]+b'!')})
    for j,n in enumerate((float('nan'),10.,-2.,-181.,1.2,2,1,0)):
        a=paint(j);a['faces'][5][j]=n;plist(bad/f'param{j}.airpaint',a)
    sample=work/'sample.airmap';shutil.copyfile(r.ROOT/'Examples/地图/霁岚机场.airmap',sample)
    (bad/'bad.airmap').write_bytes(b'AIRMAP01bad')
    (bad/'plugin.dll').write_bytes(b'not a plugin')
    (bad/'bad.zip').write_bytes(b'Not a zip')
    with zipfile.ZipFile(work/'solo.zip','w',zipfile.ZIP_DEFLATED) as z:z.write(sample,'Solo.airmap')
    with zipfile.ZipFile(bad/'escape.zip','w') as z:z.write(sample,'../Solo.airmap')
    os.symlink(sample,bad/'link.airmap')
    shutil.copyfile(sample,work/'map-field-1.0.0.airmap')
    def entry(ident,ver='1.0.0'):
        ismap=ident.startswith('map-')
        f=work/(ident+'-'+ver+('.airmap' if ismap else '.airpaint'))
        return {'id':ident,'version':ver,'type':'map' if ismap else 'paint',
            'title':'审核示例','author':'AirshiftTester','file':f.name,'tag':'community-review',
            'modes':['custom' if ismap else 'livery'],'license':'CC0-1.0','bytes':f.stat().st_size,'sha256':r.digest(f)}
    presets=[]
    if packs:
        for slug,details in r.PRESETS.items():
            presets.append(r.pack_preset(keys,packs/f'Airshift-地图-{details[1]}-0.2.12.zip',slug,work))
        corrupt=work/'tampered.zip'
        shutil.copyfile(work/presets[0]['file'],corrupt)
        with corrupt.open('r+b') as f:
            f.seek(-1024,2);c=f.read(1)[0];f.seek(-1,1);f.write(bytes([c^1]))
    item=entry('paint-amber');other=entry('map-field')
    def record(name,items,serial=1):
        doc=r.sign({'schema':1,'revision':serial,'items':items},keys)
        (work/name).write_bytes(r.canonical(doc))
    record('r1.json',[item,other,*presets]);record('r2.json',[entry('paint-amber','1.0.1'),other,*presets],2)
    record('same.json',[other])
    record('repeat.json',[item,item]);record('invalid.json',[item|{'id':'../path'}])
    record('badtype.json',[item|{'type':'exe'}]);record('reversed.json',[item|{'title':'bad\u202ename'}])
    (work/'fake.json').write_bytes((work/'r1.json').read_bytes().replace(b'1.0.0',b'4.0.0'))

def check(build,packs):
    binaries=sorted((build/'obj').glob('*.o'))
    if not binaries:raise RuntimeError('run core_check.py first')
    with tempfile.TemporaryDirectory(prefix='airshift-tests-') as path:
        w=Path(path);keys=w/'keys';r.init(keys)
        r.key_header(keys,w/'AirshiftKeys.h');r.tables(keys,r.ROOT/'Content/Flight',w/'Flight.asdata')
        sdk=Path(sp.check_output(['xcrun','--show-sdk-path'],text=True).strip())
        swift=Path(sp.check_output(['xcrun','--find','swiftc'],text=True).strip())
        sp.run([swift,'-sdk',sdk,'-O','-target','arm64-apple-macosx14.0','-parse-as-library','-emit-object',
                HERE/'Seal.swift','-o',w/'Seal.o'],check=True)
        sp.run(['clang++','-std=c++20','-O2','-Wall','-Wextra','-Wno-unused-parameter','-Wno-deprecated-declarations',
            '-fobjc-arc','-mmacosx-version-min=14.0','-ISource/Airshift/Sim','-I'+str(w),
            HERE/'TestWorkshop.mm',HERE/'Paint.mm',HERE/'Transport.mm',HERE/'Apple.mm',
            w/'Seal.o',*binaries,'-L'+str(sdk/'usr/lib/swift'),'-L'+str(swift.parent.parent/'lib/swift/macosx'),
            '-framework','CryptoKit','-framework','ImageIO','-framework','CoreGraphics','-framework','Foundation',
            '-lz','-o',w/'verify'],cwd=r.ROOT,check=True)
        fixtures(w,keys,packs)
        sp.run([w/'verify',w]+(['maps'] if packs else []),check=True,cwd=r.ROOT)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir',type=Path,required=True)
    parser.add_argument('--packs',type=Path)
    args=parser.parse_args()
    check(args.build_dir.resolve(),args.packs.resolve() if args.packs else None)
