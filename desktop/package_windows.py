"""Build the portable x64 player from the official Electron zip and built HTML."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import zipfile

ROOT = Path(__file__).resolve().parents[1]
HERE = Path(__file__).resolve().parent
VERSION = json.loads((ROOT / 'package.json').read_text(encoding='utf8'))['version']
RUNTIME = '45.7.0'
# https://github.com/electron/electron/releases/download/v45.7.0/SHASUMS256.txt
SHA = '911cf1d9f6f0af55971f53a3e316b5c22706eaba6c54095f976446932c3cfd82'
LANGS = {'locales/en-US.pak', 'locales/zh-CN.pak', 'locales/zh-TW.pak'}
NAME = 'Airshift-' + VERSION + '/'
APP = NAME + 'resources/app/'

def digest(stream):
    h = hashlib.sha256()
    for chunk in iter(lambda:stream.read(1048576), b''):
        h.update(chunk)
    return h.hexdigest()

def make(runtime, output):
    with runtime.open('rb') as src:
        if digest(src) != SHA:
            raise ValueError('Expected the official electron-v'+RUNTIME+'-win32-x64.zip')
    with zipfile.ZipFile(runtime) as source:
        assert source.read('version').decode().strip() == RUNTIME
        with zipfile.ZipFile(output, 'w', zipfile.ZIP_DEFLATED, compresslevel=7) as z:
            z.writestr(NAME+'README.txt', (HERE/'README.txt').read_text(encoding='utf8').replace('\n','\r\n').encode('utf-8-sig'))
            notice_text = '\n'.join(line.lstrip('# ') for line in (ROOT/'DISCLAIMER.md').read_text(encoding='utf8').splitlines())
            notice_bytes = notice_text.replace('\n','\r\n').encode('utf-8-sig')
            z.writestr(NAME+'游玩须知与免责声明.txt', notice_bytes)
            notices = [ROOT/'LICENSE', ROOT/'NOTICE.md', ROOT/'DISCLAIMER.md', ROOT/'2.1.0-数据对照.md', ROOT/'2.1.2-资料合并.md', ROOT/'2.1.3-双端更新.md', ROOT/'assets'/'THREE-LICENSE.txt',
                       ROOT/'assets'/'audio'/'README.md', ROOT/'数据与靶标.md', *sorted((ROOT/'LICENSES').glob('*.txt'))]
            for notice in notices:
                z.write(notice, NAME+'Airshift-Licenses/'+notice.relative_to(ROOT).as_posix())
            for item in sorted(source.namelist(), key=lambda s:(s!='electron.exe',s)):
                if item == 'resources/default_app.asar' or item.startswith('locales/') and item not in LANGS:
                    continue
                filename = 'Airshift.exe' if item=='electron.exe' else item
                with source.open(item) as src, z.open(NAME+filename,'w') as dest:
                    shutil.copyfileobj(src, dest, 1048576)
            z.writestr(APP+'package.json', json.dumps(dict(name='airshift',productName='Airshift',
                version=VERSION,main='main.cjs',private=True)))
            for path in (HERE/'main.cjs', HERE/'mark.png', ROOT/'Airshift.html'):
                z.write(path, APP+path.name)
    with zipfile.ZipFile(output) as z:
        assert z.testzip() is None
        assert z.read(NAME+'游玩须知与免责声明.txt') == notice_bytes
        assert 'GitHub @Ts1ngyun' in notice_text
        assert 'AIRSHIFT '+VERSION in z.read(NAME+'README.txt').decode('utf-8-sig')
        html = z.read(APP+'Airshift.html').decode('utf8')
        assert 'AIRSHIFT '+VERSION in html and 'id="pilotNotice"' in html
        for notice in notices:
            assert z.read(NAME+'Airshift-Licenses/'+notice.relative_to(ROOT).as_posix()) == notice.read_bytes()
        assert json.loads(z.read(APP+'package.json'))['version'] == VERSION
        assert z.read(APP+'Airshift.html') == (ROOT/'Airshift.html').read_bytes()
        assert z.read(APP+'main.cjs') == (HERE/'main.cjs').read_bytes()
        assert all(NAME+f in z.namelist() for f in LANGS | {'LICENSE','LICENSES.chromium.html','icudtl.dat','resources.pak','ffmpeg.dll','v8_context_snapshot.bin'})
        assert not any('default_app.asar' in item or '.work' in item for item in z.namelist())
        with z.open(NAME+'Airshift.exe') as exe:
            head=exe.read(4096)
            offset=struct.unpack_from('<I',head,60)[0]
            assert head[:2]==b'MZ' and head[offset:offset+6]==b'PE\0\0\x64\x86'
        with zipfile.ZipFile(runtime) as src:
            for item in src.namelist():
                if item=='resources/default_app.asar' or item.startswith('locales/') and item not in LANGS:
                    continue
                with src.open(item) as a, z.open(NAME+('Airshift.exe' if item=='electron.exe' else item)) as b:
                    assert digest(a)==digest(b)
    with output.open('rb') as result:
        print('Windows x64 build verified:',output,output.stat().st_size,'bytes',digest(result))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('runtime',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    if args.runtime.resolve()==args.output.resolve() or args.output.suffix.lower()!='.zip':
        parser.error('Use a separate .zip file for the output')
    make(args.runtime,args.output)
