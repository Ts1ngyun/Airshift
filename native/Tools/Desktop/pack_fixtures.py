"""Small offline ZIP interoperability and rejection fixtures for TestPacks.cpp."""
from pathlib import Path
import warnings,sys,zipfile,struct
base=Path(sys.argv[1])
fail=base/'fail'
fail.mkdir(parents=True)
sample=(Path(__file__).resolve().parents[2]/'Examples/地图/霁岚机场.airmap').read_bytes()
def build(name,items,method=zipfile.ZIP_DEFLATED):
    with zipfile.ZipFile(name,'w',compression=method,compresslevel=1 if method==8 else None) as out:
        with warnings.catch_warnings():
            warnings.simplefilter('ignore')
            for item,content in items:out.writestr(item,content)
build(base/'stored.zip',[('霁岚机场.airmap',sample)],zipfile.ZIP_STORED)
build(base/'deflate.zip',[('机场/',b''),('机场/.DS_Store',b'cache'),('机场/一张图.AIRMAP',sample),('__MACOSX/机场/._foo',b'finder')])
for i,items in enumerate([
    [('../escaped.airmap',b'x')],[('/absolute.airmap',b'y')],[('C:\\temp.airmap',b'x')],
    [('x.airmap',b'corrupt')],[('a/map.airmap',b'1'),('b/map.airmap',b'2')],
    [('a.airmap',b'1'),('b.airmap',b'2')],[('map.airmap',b'1'),('payload.exe',b'junk')],
    [('map.airmap',b'')],[('map.umap',b'UE resource')],[('AirshiftMap.json',b'{}')],
    [('my.airmap',sample[:2048])],[('dir/../map.airmap',b'bad')]]):
    build(fail/f'bad{i}.zip',items)
ln=zipfile.ZipInfo('fake.airmap');ln.create_system=3;ln.external_attr=0o120777<<16
build(fail/'link.zip',[(ln,b'../x')])
src=(base/'stored.zip').read_bytes()
central=src.rfind(b'PK\x01\x02')
for n,off in [('crc',512),('forged-name',30),('encrypted',6),('unknown-method',8),('trailer',len(src)-2),('cd',central+16)]:
    b=bytearray(src);b[off]^=1
    if n in ('encrypted','unknown-method'): b[central+off+2]^=1
    (fail/(n+'.zip')).write_bytes(b)
(fail/'partial.zip').write_bytes(src[:20480])
