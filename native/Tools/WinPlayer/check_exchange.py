"""macOS host, portable data only. Use temporary fixtures and no user files."""
from pathlib import Path
import argparse,sys,subprocess as sp,tempfile,plistlib
from model_parts import emit
here=Path(__file__).resolve().parent
root=here.parents[1]
mac=here.parent/'MacPreview'
def part(s,a,b):
    i=s.index(a);return s[i:s.index(b,i+len(a))]
def put(dir,n,s):(dir/n).write_text(s,encoding='utf-8')
def read(n):return (mac/n).read_text(encoding='utf-8')
def work(blender):
    if sys.platform!='darwin':raise SystemExit('The fixture image decoder uses macOS ImageIO.')
    with tempfile.TemporaryDirectory(prefix='airshift-data-') as storage:
        tmp=Path(storage)
        cases=tmp/'fixtures'
        checks=mac/'MapLab/Checks'
        emit(tmp,read,part,put)
        sp.run([sys.executable,checks/'Fixtures.py',cases],check=True)
        if blender:
            sp.run([blender,'--background','--factory-startup','--python-exit-code','1',
                    '--python',checks/'CreateFBX.py','--',cases],check=True)
            if not (cases/'场地.fbx').is_file():raise RuntimeError('FBX fixture missing')
        sample=dict(format='Airshift Paint',version=1,body='jet',linked=True,image=(cases/'着色.png').read_bytes(),
            faces=[[.1,0.,.5,30. if k==0 else -30.,1.,False,True,k<2] for k in range(6)])
        (cases/'sample.airpaint').write_bytes(plistlib.dumps(sample,fmt=plistlib.FMT_BINARY))
        binary=tmp/'check'
        sp.run(['/usr/bin/xcrun','--sdk','macosx','clang++','-std=c++20','-O0','-Wno-deprecated-declarations','-I'+str(here),
                '-I'+str(tmp),'-I'+str(root/'Source/Airshift/Sim'),here/'CheckExchange.cpp',
                mac/'MapLab/ModelFormats.cpp','-lz','-framework','ImageIO','-framework','CoreGraphics',
                '-framework','CoreFoundation','-o',binary],check=True)
        sp.run([binary,cases,tmp/'readback'],check=True)
        if plistlib.loads((tmp/'readback/roundtrip.airpaint').read_bytes())!=sample:
            raise RuntimeError('paint mismatch')
        print('Verified bplist00 fields and image using plistlib.')
if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--blender',type=Path,help='optional Blender executable for a generated FBX case')
    work(cli.parse_args().blender)
