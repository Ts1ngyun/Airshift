"""Build *local* distribution files. Does not upload or read login credentials.

Requires cryptography (requirements.txt). Keep the private directory outside
the working tree. Only the verification key is meant for publication.
"""
from __future__ import annotations
import argparse, hashlib, json, os, secrets, stat, struct, sys, tempfile, zipfile
from pathlib import Path
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

ROOT=Path(__file__).resolve().parents[2]
OWNER='Ts1ngyun'
BLOCK=1<<20
TABLES=('curves.dat','ordnance.dat','profile.dat','keys.dat')
PRESETS={
    'iceland':('Iceland','攀升',['custom','delivery'],18,'3258d66d5f70831aa53823ad88203b920da8738d105ed52eb2cde6423c38ee80'),
    'spacecenter':('SpaceCenter','航天基地',['custom','stinger'],17,'0bf39c3d2eb679b5ac23d5131098241c86c9c71b5fa0e8879f72eb76d309bea1')}
VERSION='0.2.15'
TAG='workshop-0.2.15'
NOTICE='''掠空 AIRSHIFT · {title} · 工坊地图
整理与练习部署  @{author}   https://github.com/Ts1ngyun/Airshift

这是玩家制作的独立练习资源。地图模型、纹理及名称来源于《三角洲行动》，归相应权利人所有。与其开发商、发行商无隶属关系，未获官方背书。请勿将本包当作原游戏的完整地图。场景经过训练用途的转换、裁切和优化。
作者仅对自己有权许可的原创部署配置适用 Airshift 非商业资源许可。保留署名、来源及许可，限非商业使用。该许可不授予使用第三方模型、图像或商标的任何额外权利。不得将本整合包用于商业用途。转交前请自行确认权限。
工坊内容由提交者负责。请核实来源并备份个人作品。在法律允许的最大范围内，作者及维护者不对工坊内容、可用性、安全性或使用引起的损失承担责任。法律不可排除的责任和用户法定权利不受影响。
侵权反馈与下架申请请通过 https://github.com/Ts1ngyun/Airshift/issues 提供条目编号和权属线索。收到有效通知后将核实并处理，包括必要时下架或删除。请勿在公开帖子中上传证件、密钥或个人隐私。
'''
def canonical(x):
    return json.dumps(x,sort_keys=True,separators=(',',':'),ensure_ascii=False,allow_nan=False).encode()
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def fail_if(condition,reason):
    if condition:raise ValueError(reason)
def secret(directory,name,create=False):
    directory=directory.expanduser().resolve()
    fail_if(directory.is_relative_to(ROOT),'Store credentials outside the project')
    if create:directory.mkdir(mode=0o700,parents=True,exist_ok=True)
    if os.name=='posix':
        fail_if(directory.stat().st_mode & 0o077,'Use a private directory with mode 0700')
    p=directory/name
    if create and not p.exists():
        data=Ed25519PrivateKey.generate().private_bytes_raw() if name=='catalog.ed25519' else AESGCM.generate_key(bit_length=256)
        with os.fdopen(os.open(p,os.O_CREAT|os.O_WRONLY|os.O_EXCL,0o600),'wb') as f:f.write(data)
    fail_if(not stat.S_ISREG(p.lstat().st_mode) or p.stat().st_size!=32,'Missing or invalid '+name)
    if os.name=='posix':fail_if(p.stat().st_mode & 0o077,'Keep key files private')
    return p.read_bytes()
def sign_dir(keydir):
    return Ed25519PrivateKey.from_private_bytes(secret(keydir,'catalog.ed25519'))
def init(keydir):
    for name in ['flight.aes','maps.aes','catalog.ed25519']:secret(keydir,name,True)
    print('Verification key',sign_dir(keydir).public_key().public_bytes_raw().hex())
def key_header(keydir,path):
    fail_if(path.resolve().is_relative_to(ROOT) and not path.resolve().is_relative_to(ROOT/'Saved'),
            'Build outside the checkout or under Saved/')
    keys={'flightKey':secret(keydir,'flight.aes'),'mapKey':secret(keydir,'maps.aes'),
          'verifyKey':sign_dir(keydir).public_key().public_bytes_raw()}
    path.parent.mkdir(exist_ok=True,parents=True)
    with os.fdopen(os.open(path,os.O_CREAT|os.O_WRONLY|os.O_TRUNC|getattr(os,'O_NOFOLLOW',0),0o600),'w') as f:
        f.write('// Generated for a local build. Never publish this file.\n#pragma once\n#include <array>\nnamespace air_seal {\n')
        for name,data in keys.items():
            f.write('inline constexpr std::array<unsigned char,32> '+name+'={'+','.join(map(str,data))+'};\n')
        f.write('}\n')
def seal(src,dst,key,context,size):
    # One random file identifier, one independently generated GCM nonce
    # per record. The identity, order and total length are authenticated.
    header=struct.pack('<8sQI16s',b'ASGCM001',size,BLOCK,secrets.token_bytes(16))
    prefix=header+hashlib.sha256(context).digest()
    dst.write(header)
    aes=AESGCM(key)
    for i in range((size+BLOCK-1)//BLOCK):
        n=min(BLOCK,size-i*BLOCK)
        raw=src.read(n)
        fail_if(len(raw)!=n,'Input changed while packaging')
        nonce=secrets.token_bytes(12)
        dst.write(nonce+aes.encrypt(nonce,raw,prefix+struct.pack('<I',i)))
    fail_if(bool(src.read(1)),'Input grew while packaging')
def tables(keydir,flight,out):
    import io
    data=bytearray(b'ASTABLE1')
    for name in TABLES:
        b=(flight/name).read_bytes()
        fail_if(not 0<len(b)<=2*BLOCK,name+' is not a small table')
        data+=struct.pack('<I',len(b))+b
    out.parent.mkdir(parents=True,exist_ok=True)
    with out.open('wb') as dst:seal(io.BytesIO(data),dst,secret(keydir,'flight.aes'),b'Airshift/Flight/v1',len(data))
    print('Tables',len(data),'->',out.stat().st_size)
def sign(obj,keydir):
    return {'data':obj,'ed25519':sign_dir(keydir).sign(canonical(obj)).hex()}
def pack_preset(keydir,zpath,slug,directory):
    key,title,modes,routes,check=PRESETS[slug]
    fail_if(digest(zpath)!=check,'Unexpected map archive for '+slug)
    with zipfile.ZipFile(zpath) as z:
        fail_if(len(z.infolist())!=5,'Unexpected ZIP member count')
        expanded=sum(i.file_size for i in z.infolist())
    size=zpath.stat().st_size
    notice=NOTICE.format(title=title,author=OWNER)+'\n'+(ROOT/'LICENSES/Airshift-NC.md').read_text()
    manifest={'schema':1,'id':slug,'type':'preset','version':VERSION,'author':OWNER,
        'title':title,'base':key,'modes':modes,'routes':routes,'bytes':size,
        'expanded':expanded,'sha256':check,'license':'Airshift-NC-1.0+third-party',
        'notice':hashlib.sha256(notice.encode()).hexdigest()}
    meta=canonical(sign(manifest,keydir))
    filename=f'Airshift-{key}-{VERSION}.zip'
    path=directory/filename
    with zipfile.ZipFile(path,'x',compression=zipfile.ZIP_STORED) as out:
        out.writestr('AirshiftWorkshop.json',meta)
        out.writestr('NOTICE.txt',notice.encode())
        with zpath.open('rb') as src,out.open('Map.asg','w') as dst:
            seal(src,dst,secret(keydir,'maps.aes'),meta,size)
    print(path.name,path.stat().st_size,flush=True)
    return {k:manifest[k] for k in ['id','type','version','author','title','modes','license']} | {
       'tag':TAG,'file':filename,'bytes':path.stat().st_size,'sha256':digest(path)}
def sign_catalog(keydir,items,revision,directory):
    fail_if(len(items)>512 or revision<1 or len(set(i['id'] for i in items))!=len(items),'Bad catalog')
    payload={'schema':1,'revision':revision,'items':items}
    path=directory/'catalog.json'
    fail_if(path.exists() or path.is_symlink(),'Use a new output directory')
    path.write_text(json.dumps(sign(payload,keydir),indent=2,ensure_ascii=False)+'\n')
    print('Catalog',len(items),digest(path))
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('job',choices=['init','header','tables','maps','catalog'])
    parser.add_argument('--private-dir',required=True,type=Path)
    parser.add_argument('--input',type=Path)
    parser.add_argument('--output',type=Path)
    parser.add_argument('--revision',type=int,default=1)
    a=parser.parse_args()
    if a.job=='init':init(a.private_dir);return
    if not a.output:parser.error('--output required')
    if a.job=='header':key_header(a.private_dir,a.output);return
    if a.job=='tables':tables(a.private_dir,a.input or ROOT/'Content/Flight',a.output);return
    if not a.input:parser.error('--input required')
    a.output.mkdir(exist_ok=True,parents=True)
    if a.job=='maps':
        items=[pack_preset(a.private_dir,a.input/f'Airshift-地图-{x[1]}-0.2.12.zip',id,a.output) for id,x in PRESETS.items()]
    else:
        raw=json.loads(a.input.read_text())
        items=raw.get('data',raw)['items']
        import catalog_tool
        catalog_tool.check({'schema':1,'revision':a.revision,'items':items})
    sign_catalog(a.private_dir,items,a.revision,a.output)
if __name__=='__main__':main()
