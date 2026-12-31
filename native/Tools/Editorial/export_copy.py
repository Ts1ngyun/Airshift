"""Export strings from the game to an editable, non-executable copy deck.
No player profiles or scene files are read. Run against the release being reviewed.
"""
import argparse, ast, re, collections, hashlib, json
from pathlib import Path
import bisect
LEX=re.compile(r'''//[^\n]*|/\*.*?\*/|'(?:\\.|[^'\\\n])*'|"(?P<literal>(?:\\.|[^"\\\n])*)"''',re.S)
CJK=re.compile('[\u3400-\u9fff]')
PH=re.compile(r'%(?:[-+#0 ]?\d*(?:\.\d+)?(?:ll|[hlzt])?[diufgsSc@xX]|%)|\{\w+\}')
def section(f,n):
 name=f.name
 if 'Workshop' in f.parts or 'Desktop' in f.parts:return '12-工坊服务与文件导入'
 if name=='FlightMenu.cpp':
  return '08-须知与安全' if 212<=n<259 else '04-结算与复盘' if 798<=n<1264 else '05-操作指南与辅助' if n<212 or 638<=n<798 else '06-设置与方案'
 if name in ['Hangar.cpp','Hangar.h','FlightHangar.cpp']:
  return '02-飞行教学' if name=='Hangar.cpp' and 76<=n<146 else '01-机库与配装'
 if name in ['CoachText.inl','CombatSchool.inl','BasicLessons.inl']:return '02-飞行教学'
 if name in ['Course.h','Courses.h','Arcade.cpp','RivalMind.inl','GunnerControl.inl','Training.h','Drills.cpp']:return '07-对练与挑战'
 if name in ['Controls.cpp','FlightName.cpp','PilotPlans.inl','Settings.cpp','Host.h']:return '06-设置与方案'
 if 'Livery' in name:return '09-涂装工坊'
 if 'MapLab' in f.parts or name=='MapLayout.cpp':return '10-地图工坊'
 if name in ['FlightRun.cpp','Player.mm']:return '11-操作反馈与系统'
 if name=='FlightHUD.cpp' or 'Sim' in f.parts or name=='HUDPaint.h':return '03-局内与提示'
 return '11-操作反馈与系统'
def unit(f):
 if f.suffix not in ('.h','.inl','.cpp','.mm'):return False
 if {'Vendor','Film','Checks','Tests','__pycache__'}&set(f.parts):return False
 if f.name.startswith(('Test','Verify','Reel','FlightAudit','FlightInputChecks','FlightAudioChecks','Preview','Script','Badge')) or 'Reel' in f.name:return False
 return True
def rows(root):
 deck={}
 for base in ['Source/Airshift','Tools/MacPreview','Tools/Workshop','Tools/Desktop']:
  for f in sorted((root/base).rglob('*')):
   if not unit(f):continue
   raw=f.read_text(encoding='utf-8-sig')
   if f.name=='Apple.mm':raw=re.sub(r'R"\(AIRSHIFT.*?\)"',lambda m:'\n'*m[0].count('\n'),raw,flags=re.S)
   indices=[i for i,x in enumerate(raw) if x=='\n']
   lines=raw.splitlines()
   context='';where={}
   for i,line in enumerate(lines,1):
    visit=re.match(r'^(?:static |inline )?(?:[\w:<>*&]+\s+){1,4}([\w:]+)\([^;]*',line)
    if visit:context=visit[1]
    where[i]=context
   for m in LEX.finditer(raw):
    t=m['literal']
    if not t or not t.strip():continue
    i=bisect.bisect(indices,m.start())+1
    line=lines[i-1]
    if 'Audit.Scenario' in line:continue
    if not CJK.search(t):
     if not (re.search(r'[A-Za-z]',t) and len(t.strip())<=65 and
          (('TEXT("'+t+'")' in line and f.name in ['FlightHUD.cpp','FlightMenu.cpp','FlightHangar.cpp','HUDPaint.h']) or
           (f.name in ['Controls.cpp','Ordnance.cpp','Hangar.cpp','Settings.cpp','Training.h'] and re.match(r'^(?:[A-Z0-9]+[-+ /]?)+[a-zA-Z0-9]*$',t.strip()) and 'return "' in line) or
           ('@"'+t+'"' in line and re.search(r'(?i)title|label|message|tooltip|caption|text',line)))):continue
    if re.search(r'wxid_|/Users/|https?://\S+[?&]',t):continue
    if '\\' in t:
     try:t=ast.literal_eval(m[0])
     except (ValueError,SyntaxError):pass
    group=section(f,i)
    if re.search('免责声明|侵权|许可|不承担|官方产品|光敏|权利人|Ts1ngyun|不提供担保|MIT ',t):group='08-须知与安全'
    code=group[:2]+'-'+hashlib.sha256((group+'\0'+t).encode()).hexdigest()[:10]
    loc=f.name+'#'+str(i)+(' '+where[i] if where[i] else '')
    tags=[]
    if group.startswith('08'):tags.append('需保留含义并复核')
    if t.strip()!=t or re.search(r'\+\s*(?:TEXT\()?"'+re.escape(m['literal']),line) or re.search(re.escape(m['literal'])+r'"\)?\s*\+',line):tags.append('拼接或留白')
    if PH.search(t):tags.append('有占位符')
    if re.search(r'\d|\b[A-Z]{1,3}\b|[↑↓→←]|°|秒|发射|%|倍|公里',t):tags.append('核对参数和按键')
    if t.endswith(('.json','.png','.zip','.airmap','.airpaint','.flight')) or not CJK.search(t) or re.search(r'(==|!=|\.find\()\s*(?:TEXT\()?@?"'+re.escape(m['literal'])+'"',line):tags.append('标识或比较值，先保留')
    key=(group,t)
    r=deck.setdefault(key,dict(id=code,group=group,original=t,revision='',note='',flags=[],placeholders=PH.findall(t),locations=[]))
    r['flags']=list(dict.fromkeys(r['flags']+tags))
    r['locations'].append(loc)
 return sorted(deck.values(),key=lambda r:r['group'])
def emit(out,data):
 out.mkdir(parents=True,exist_ok=True)
 assert len(set(r['id'] for r in data))==len(data)
 parts=out/'按场景分卷';parts.mkdir(exist_ok=True)
 groups=collections.defaultdict(list)
 for record in data:groups[record['group']].append(record)
 index=['# 掠空游戏内文字','',f'共 {len(data)} 条分场景文案，来自 {sum(len(r["locations"]) for r in data)} 处字符串引用。同一场景中相同字串已合并。空格、换行和占位符以 JSON 原文为准。','', '| 场景 | 条数 |','|---|---:|']
 for g,records in groups.items():
  lines=['# '+g[3:],'','按文本出现顺序排列。把需要修改的 ID 和新文案填进回传模板即可。','','| ID | 现有文字 | 注意 |','|---|---|---|']
  for r in records:
   visible=r['original'].replace('|',r'\|').replace('\n','↵').replace('<','&lt;').replace('>','&gt;')
   lines.append('| '+r['id']+' | '+visible+' | '+'，'.join(r['flags'])+' |')
  (parts/(g+'.md')).write_text('\n'.join(lines)+'\n')
  index.append(f'| [{g[3:]}](按场景分卷/{g}.md) | {len(records)} |')
 (out/'02-文字目录.md').write_text('\n'.join(index)+'\n')
 (out/'03-现版文案.json').write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n')
 (out/'04-回传模板.json').write_text(json.dumps([dict(id=r['id'],original=r['original'],revision='',note='') for r in data],ensure_ascii=False,indent=2)+'\n')
 selection=[r for r in data if len(r['original'].strip())>=13 and not r['group'].startswith('08') and CJK.search(r['original'])]
 (out/'05-先改这些长句.md').write_text('# 优先润色的说明和提示\n\n先从完整长句入手。表里也有拼接片段，原有空格请保留。\n\n'+'\n'.join('- '+r['id']+'　'+r['original'].replace('\n','↵') for r in selection)+'\n')
 print(*index,sep='\n')
if __name__=='__main__':
 p=argparse.ArgumentParser()
 p.add_argument('out',type=Path)
 p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[2])
 a=p.parse_args();emit(a.out,rows(a.root))
