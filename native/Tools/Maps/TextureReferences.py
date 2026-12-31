"""Audit material imports from supplied loose assets. No game archive access."""
from Static import *
from collections import defaultdict,Counter
import csv,json,hashlib,os,zipfile
def rows(p):
 with p.open(encoding='utf-8-sig',newline='') as f:yield from csv.DictReader(f)
def game(p):return '/Game/'+str(p.relative_to(next(p for p in p.parents if p.name=='Content')).with_suffix('')).replace('\\','/')
def refs(q):
 for a in q.imports:
  if a['outer']>=0:continue
  root=q.imports[-a['outer']-1]
  if root['cls']=='Package' and root['name'].startswith('/Game/'):yield a['cls'],root['name'],a['name']
def joined(c):return ' | '.join(sorted(set(str(a)for a in c if a)))
def save(name,header,body):
 with (here/name).open('w',encoding='utf-8-sig',newline='')as f:
  w=csv.writer(f);w.writerow(header);w.writerows(body)
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
here=out/'TextureRefs';here.mkdir(exist_ok=True)
current=rr/'spacecenterHD'/'Content'
prior=Path(os.environ.get('AIRSHIFT_SOURCE_SCENES',str(rr)))
index=rr/'index'
assets=list(sorted(current.rglob('*.uasset')))
local={game(p).casefold()for p in assets}
for d in ('spacecenter','spacecenter2','iceland','iceland2','common','airdrop','airdrop2'):
 for p in (prior/d/'Content').rglob('*.uasset'):local.add(game(p).casefold())
installed=Counter()
for record in rows(out/'Baked'/'spacecenter-detail.csv'):
 key='/Game/'+record['来源'].removeprefix('Content/').removesuffix('.uasset')
 installed[key.casefold()]+=int(record['实例数'])
visibility=defaultdict(Counter)
for p in assets:
 key=game(p)
 if key.casefold() in installed:
  for cls,v,label in refs(pkg(p)):
   if 'Material'in cls:visibility[v.casefold()][key]=installed[key.casefold()]
known=defaultdict(set)
if (prior/'delivery/reference-only.csv').is_file():
 for r in rows(prior/'delivery/reference-only.csv'):
  known[r['exactObject'].casefold()].add((r['pak'],r['suffix'],r['historyLine']))
base={r['exactObject'].casefold():r for r in rows(index/'manifest.csv')}
active={r['材质实例']for r in rows(out/'Baked'/'SpaceCenter.materials.csv')}
tokens=defaultdict(list);parents=defaultdict(set);params=Counter();count=Counter()
for p in assets:
 if p.stem.lower().startswith('sm_'):continue
 q=pkg(p);owner=game(p);key=owner.casefold()
 count.update(e['class']for e in q.exports)
 if not any('Material'in e['class'] for e in q.exports):continue
 used=visibility[key]
 slot=p.stem.lower()in active
 tags=defaultdict(set)
 for e in q.exports:
  for r in e.get('props',{}).get('TextureParameterValues',[]):
   if isinstance(r,dict) and isinstance(r.get('ParameterValue'),str):
    t=r.get('ParameterInfo',{}).get('Name','')
    tags[r['ParameterValue']].add(t);params[t]+=1
 for cls,v,label in refs(q):
  if v.casefold() in local:continue
  if 'Texture' in cls:
   tokens[v].append((owner,cls,joined(tags[label]),slot,used))
  if 'Material' in cls:parents[v].add((owner,cls,slot))
print('Classes',count.most_common(14),'Parameters',params.most_common(9),flush=True)
print('Texture links',len(tokens),'unavailable parents',len(parents),'active',len(active),'with pak',sum(bool(known[v.casefold()]) for v in tokens),flush=True)
priority=[];sources=[];flags={}
for obj,links in tokens.items():
 codes=joined(tag for x in links for tag in x[2].split(" | "))
 used={k:v for m,cl,t,s,d in links for k,v in d.items()}
 direct=sum(1 for m,cl,t,s,d in links if s or d)
 refs0=known[obj.casefold()]
 score=sum(used.values())
 sign=(obj+' '+codes).lower()
 fav=any(k in sign for k in ('exterwall','spacecenter','concrete','asphalt','roadfacility','building','roof','t_gen_metal','detailn_04','tarmac','wallpanel','rocket'))
 key=0 if direct and (score>=240 or (fav and score>=36) or direct>=10) else 1 if direct else 2
 row=[obj,'Content/'+obj[6:]+'.uasset',joined(x[1]for x in links),codes,len(links),direct,score,joined(x[0] for x in refs0),joined(x[2]for x in refs0 if x[1]=='uasset'),links[0][0],joined(list(sorted(used))[:2])]
 priority.append((key,-score,-direct,row))
priority.sort(key=lambda r:(r[0],r[1],r[2],r[3][0]))
lst=[];numbers=Counter()
for i,(group,score,direct,row) in enumerate(priority,1):
 tag='ABC'[group];numbers[tag]+=1
 obj=row[0];lst.append([i,tag]+row)
 for owner,cls,t,slot,d in tokens[obj]:
  b=base.get(owner.casefold(),{})
  sources.append([i,tag,obj,owner,cls,t,'是' if slot or d else '',sum(d.values()),b.get('package',''),b.get('localIndexLine','')])
head=['序号','批次','exactObject','content','资源类型','参数名','引用文件数','与场景关联的材质数','关联摆放次数估计','目标PAK证据','历史行号','来源材质举例','关联模型举例']
save('01-优先外墙路面和高覆盖贴图.csv',head,[r for r in lst if r[1]=='A'])
save('02-全部缺失纹理去重.csv',head,lst)
save('03-材质到纹理完整证据.csv',['序号','批次','exactObject','引用该贴图的材质','对象类型','纹理参数','场景关联','关联摆放次数估计','材质所在包（非目标贴图）','材质在本批索引行号'],sources)
save('04-父材质与关联项.csv',['exactObject','content','资源类型','材质引用数','场景材质引用数','原始引用举例'],[
 [obj,'Content/'+obj[6:]+'.uasset',joined(r[1]for r in values),len(values),sum(int(r[2])for r in values),min(values)[0]]
 for obj,values in sorted(parents.items(),key=lambda r:(-len(r[1]),r[0]))])
for n,n2 in [('missing.csv','05-地表未命中.csv'),('same-name-candidates.csv','06-仅同名候选.csv')]:
 (here/n2).write_bytes((index/'index-source'/n).read_bytes())
print('priority',numbers, 'links',len(sources),'expected slots',len(visibility),flush=True)
print([v[2]for v in lst[:5]],flush=True)
(out/'texture-ref-summary.json').write_text(json.dumps(dict(numbers=numbers,total=len(lst),refs=len(sources),parents=len(parents),classes=count),ensure_ascii=False,indent=2))
