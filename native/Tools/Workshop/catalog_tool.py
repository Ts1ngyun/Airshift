"""Offline catalog verification and manual, reviewed changes. No GitHub writes."""
from pathlib import Path
import argparse, hashlib, json, re, zipfile
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
from cryptography.exceptions import InvalidSignature
import contribute as c
import release as r

def signed(text,key):
    def unique(pairs):
        obj=dict(pairs);c.need(len(obj)==len(pairs),'duplicate field')
        return obj
    c.need(0<len(text)<=2*r.BLOCK,'bad registry size')
    row=json.loads(text,object_pairs_hook=unique)
    c.need(set(row)=={'data','ed25519'} and re.fullmatch('[a-f0-9]{128}',row['ed25519']),'bad envelope')
    key.verify(bytes.fromhex(row['ed25519']),r.canonical(row['data']))
    return row['data']
def check(data):
    c.need(set(data)=={'schema','revision','items'} and data['schema']==1,'unsupported schema')
    items=data['items'];revision=data['revision']
    c.need(isinstance(items,list) and 0<=len(items)<=512 and type(revision) is int and 0<revision<=0x7fffffff,'unsupported revision')
    c.need(len({i['id'] for i in items})==len(items),'duplicate id')
    for item in items:
        if item['id'] not in r.PRESETS:
            c.check_info(item);continue
        stem,title,modes,count,checksum=r.PRESETS[item['id']]
        ver=item['version']
        c.need(re.fullmatch(c.VER,ver) and item==dict(id=item['id'],type='preset',title=title,
            author=r.OWNER,modes=modes,license='Airshift-NC-1.0+third-party',version=ver,
            file=f'Airshift-{stem}-{ver}.zip',tag='workshop-'+ver,bytes=item['bytes'],sha256=item['sha256']),
            'invalid preset entry')
        c.need(re.fullmatch('[a-f0-9]{64}',item['sha256']) and type(item['bytes']) is int and
               0<item['bytes']<1000*r.BLOCK,'invalid preset size or hash')
def verify_files(data,folder,key):
    for row in data['items']:
        p=folder/row['file']
        c.need(not p.is_symlink() and p.is_file() and p.stat().st_size==row['bytes'] and
               r.digest(p)==row['sha256'],'mismatched asset '+row['id'])
        if row['type']!='preset':continue
        with zipfile.ZipFile(p) as z:
            c.need(sorted(z.namelist())==['AirshiftWorkshop.json','Map.asg','NOTICE.txt'] and
                   all(i.compress_type==zipfile.ZIP_STORED for i in z.infolist()) and
                   z.getinfo('NOTICE.txt').file_size<=65536 and z.getinfo('AirshiftWorkshop.json').file_size<=32768,
                   'unexpected package members')
            meta=signed(z.read('AirshiftWorkshop.json'),key)
            stem,title,modes,routes,source=r.PRESETS[row['id']]
            c.need(all(meta[k]==row[k] for k in ['id','author','title','type','modes','license','version']) and
                   meta['base']==stem and meta['routes']==routes and meta['sha256']==source and
                   meta['notice']==hashlib.sha256(z.read('NOTICE.txt')).hexdigest(),'manifest or notice mismatch')
        print('OK',row['file'],row['sha256'])
def change(a,current,key):
    c.need(a.private_dir and a.out and not a.out.exists() and a.confirm_review,'new output folder and explicit review required')
    c.need(r.sign_dir(a.private_dir).public_key().public_bytes_raw()==key.public_bytes_raw(),'signing identity mismatch')
    content=current['items'][:]
    if a.remove:
        c.need(any(i['id']==a.remove for i in content),'unknown item')
        content=[i for i in content if i['id']!=a.remove]
    else:
        c.need(a.app and a.approve,'reviewed file and validator required')
        d=c.inspect(a.app,a.approve)
        for before in content:
            if before['id']!=d['id']:continue
            v=lambda s:tuple(map(int,s.split('.')))
            c.need(d['type']==before['type'] and d['author']==before['author'] and
                   v(d['version'])>v(before['version']),'invalid ownership or version')
        content=[i for i in content if i['id']!=d['id']]+[d]
    new={'schema':1,'revision':current['revision']+1,'items':content}
    check(new);a.out.mkdir(mode=0o700,parents=True,exist_ok=False)
    if not a.remove:
        import shutil
        src=a.approve/d['file'];dest=a.out/d['file']
        shutil.copyfile(src,dest);c.need(r.digest(dest)==d['sha256'],'asset changed')
    r.sign_catalog(a.private_dir,content,new['revision'],a.out)
    c.need(signed((a.out/'catalog.json').read_bytes(),key)==new,'signed revision did not round-trip')
    print('Local staging only. Publish the reviewed release asset before updating the catalog.')
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('catalog',type=Path)
    p.add_argument('--public-key',type=Path)
    p.add_argument('--assets',type=Path)
    op=p.add_mutually_exclusive_group();op.add_argument('--approve',type=Path);op.add_argument('--remove')
    p.add_argument('--app',type=Path);p.add_argument('--out',type=Path);p.add_argument('--private-dir',type=Path)
    p.add_argument('--confirm-review',action='store_true')
    a=p.parse_args()
    keyfile=a.public_key or a.catalog.parent/'verify.pub'
    key=Ed25519PublicKey.from_public_bytes(bytes.fromhex(keyfile.read_text().strip()))
    data=signed(a.catalog.read_bytes(),key);check(data)
    print('Verified revision',data['revision'],'items',len(data['items']))
    if a.assets:verify_files(data,a.assets,key)
    if a.approve or a.remove:change(a,data,key)
if __name__=='__main__':
    try:main()
    except InvalidSignature:raise SystemExit('signature mismatch')
    except (OSError,ValueError,KeyError,TypeError,AttributeError,zipfile.BadZipFile) as e:raise SystemExit(str(e))
