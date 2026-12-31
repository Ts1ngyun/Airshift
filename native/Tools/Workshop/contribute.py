"""Prepare or explicitly publish a personal Airshift workshop submission.

This tool never reads a token. GitHub CLI authenticates only the publish step.
It never pushes the source checkout, player profile, contact details or a ZIP.
"""
from __future__ import annotations
import argparse, hashlib, json, re, shutil, subprocess as sp, unicodedata, urllib.parse
from pathlib import Path

REPO='Ts1ngyun/Airshift'
LICENSES=('Airshift-NC-1.0','CC-BY-NC-4.0','CC-BY-4.0','CC0-1.0')
POLICY='请只提交有权公开的作品。投稿人对内容、许可和隐私负责。作品可能被下载、保存和转交。作者及维护者在法律允许的最大范围内免责。法定权利和不可免除的责任不受影响。'
VER=r'(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}'
AUTHOR=r'[A-Za-z0-9](?:[A-Za-z0-9-]{0,37}[A-Za-z0-9])?'
def need(ok,reason):
    if not ok:raise ValueError(reason)
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read_json(p):
    need(p.is_file() and not p.is_symlink() and 0<p.stat().st_size<16*1024,'无效的投稿说明。')
    def unique(pairs):
        result=dict(pairs)
        need(len(result)==len(pairs),'说明中含有重复字段。')
        return result
    return json.loads(p.read_text(encoding='utf-8'),object_pairs_hook=unique)
def check_info(d):
    need(set(d)=={'id','title','author','type','version','license','modes','file','bytes','sha256','tag'},'字段不完整。')
    kind=d['type'];ident=d['id'];version=d['version'];author=d['author'];title=d['title']
    need(kind in ('map','paint') and re.fullmatch(kind+r'-[a-z0-9]+(?:-[a-z0-9]+)*',ident)
        and len(ident)<=48 and not ident.startswith(kind+'-local-'),'作品 ID 请用小写字母、数字和单个短横线。')
    need(re.fullmatch(VER,version) and re.fullmatch(AUTHOR,author),'版本号或作者账号无效。')
    need(0<len(title.encode())<=96 and title.strip()==title and
         all(not unicodedata.category(c).startswith('C') and c not in '<>[]`@' for c in title),'标题包含特殊字符或过长。')
    need(d['license'] in LICENSES and d['modes']==['custom' if kind=='map' else 'livery'],'请核对使用许可和适用模式。')
    need(d['file']==ident+'-'+version+('.airmap' if kind=='map' else '.airpaint') and
         d['tag']=='community-'+ident+'-'+version,'路径或版本不符。')
    need(re.fullmatch('[a-f0-9]{64}',d['sha256']) and type(d['bytes']) is int and
         0<d['bytes']<=(488 if kind=='map' else 27)*(1<<20),'文件大小或摘要无效。')
def validate(app,path):
    need(path.is_file() and not path.is_symlink() and path.suffix in ('.airmap','.airpaint'),'只支持独立地图或涂装文件。')
    exe=app/'Contents/MacOS/Airshift' if app.suffix=='.app' else app
    result=json.loads(sp.check_output([str(exe.resolve()),'--workshop','validate',str(path.absolute())]))
    need(result['sha256']==sha(path) and result['bytes']==path.stat().st_size,'校验期间文件有变化。')
    return result
def inspect(app,bundle):
    need(bundle.is_dir() and not bundle.is_symlink(),'投稿目录无效。')
    d=read_json(bundle/'submission.json');check_info(d)
    source=bundle/d['file']
    result=validate(app,source)
    need(all(d[k]==result[k] for k in ['type','bytes','sha256']),'内容和投稿说明不符。')
    return d
def prepare(a):
    src=a.file
    entry=validate(a.app,src);kind=entry['type']
    ident=kind+'-'+a.slug
    d={k:entry[k] for k in ('type','bytes','sha256')}
    d.update(id=ident,version=a.version,author=a.author,license=a.license,title=a.title,
             file=ident+'-'+a.version+src.suffix,modes=['custom' if kind=='map' else 'livery'],
             tag='community-'+ident+'-'+a.version)
    check_info(d)
    a.out.mkdir(mode=0o700,exist_ok=False)
    with src.open('rb') as source,(a.out/d['file']).open('xb') as f:shutil.copyfileobj(source,f)
    need(sha(a.out/d['file'])==d['sha256'],'复制时内容改变，请重新导出。')
    (a.out/'submission.json').write_text(json.dumps(d,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    print(json.dumps(inspect(a.app,a.out),indent=2,ensure_ascii=False))
    print('只生成了本地投稿文件。请确认预览内容和许可。')
def publish(a):
    item=inspect(a.app,a.bundle);repo=a.repository;tag=item['tag']
    need(a.confirm_sha==item['sha256'] and a.confirm_public and a.confirm_rights and a.accept_notice,
        '需要逐项确认公开发布、作品权利和文件摘要。')
    need(re.fullmatch(AUTHOR+r'/[a-zA-Z0-9][a-zA-Z0-9_.-]{0,80}',repo) and repo.casefold()!=REPO.casefold(),
        '仅支持发布到本人已有的公开作品仓库。')
    def gh(*args):return sp.check_output(['gh',*args],text=True).strip()
    login=gh('api','user','--jq','.login')
    need(repo.split('/')[0]==login==item['author'],'发布账号、投稿作者和作品仓库所有者必须一致。')
    remote=json.loads(gh('api','repos/'+repo))
    need(remote.get('visibility')=='public' and remote['full_name']==repo and remote['permissions']['push'],'仓库不可用。')
    # Draft first, verify the bytes that GitHub received, then publish. An
    # interrupted transfer is recoverable as a draft in the owner's repository.
    names=(item['file'],'submission.json')
    gh('release','create',tag,*[str((a.bundle/n).absolute()) for n in names],'--repo',repo,
       '--draft','--title',item['title']+' '+item['version'],'--notes',POLICY+'\n\n'+item['license']+' · '+item['sha256'])
    draft=json.loads(gh('release','view',tag,'-R',repo,'--json','assets,isDraft,url'))
    need(draft['isDraft'] and {x['name']:x['digest'] for x in draft['assets']}==
         {n:'sha256:'+sha(a.bundle/n) for n in names},'GitHub 回读不符，已保留草稿。')
    need(inspect(a.app,a.bundle)==item,'文件已变化，已保留草稿。')
    gh('release','edit',tag,'-R',repo,'--draft=false','--latest=false')
    link=f'https://github.com/{repo}/releases/tag/{tag}'
    print('作品已在你的仓库发布。',link)
    print('还未提交审核。请在下面的页面核对并手动提交。')
    print(f'https://github.com/{REPO}/issues/new?'+urllib.parse.urlencode(
        {'title':'[工坊投稿] '+item['id'],'body':link+'\n\nSHA-256 '+item['sha256']+'\n\n'+item['license']+
         '\n\n我确认拥有公开、分发和授权工坊收录所需的权利，接受工坊声明并对我的作品负责。'}))
def main():
    p=argparse.ArgumentParser(description=__doc__)
    jobs=p.add_subparsers(dest='command',required=True)
    for op in ('prepare','inspect','publish'):
        q=jobs.add_parser(op);q.add_argument('--app',type=Path,required=True)
        if op=='prepare':
            q.add_argument('--file',type=Path,required=True);q.add_argument('--out',type=Path,required=True)
            for key in ('slug','title','author','version'):q.add_argument('--'+key,required=True)
            q.add_argument('--license',choices=LICENSES,required=True)
        else:q.add_argument('--bundle',required=True,type=Path)
        if op=='publish':
            q.add_argument('--repository',required=True)
            q.add_argument('--confirm-sha',required=True)
            for key in ['confirm-public','confirm-rights','accept-notice']:q.add_argument('--'+key,action='store_true')
    a=p.parse_args();print(POLICY,flush=True)
    if a.command=='prepare':prepare(a)
    elif a.command=='inspect':print(json.dumps(inspect(a.app,a.bundle),ensure_ascii=False,indent=2))
    else:publish(a)
if __name__=='__main__':
    try:main()
    except (ValueError,TypeError,KeyError,AttributeError,sp.CalledProcessError,OSError) as e:raise SystemExit(str(e))
