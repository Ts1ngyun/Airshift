"""Validate a proposed delta against the exported originals without editing the game."""
from pathlib import Path
import json, argparse, re
from export_copy import PH
def check(source,patch):
 if not isinstance(patch,list):raise ValueError('Expected a JSON array of edits')
 ref={row['id']:row for row in source}
 if len(ref)!=len(source):raise ValueError('Duplicate ID in source')
 seen=set();edited=0;issues=[]
 for r in patch:
  if not isinstance(r,dict) or not isinstance(r.get('id'),str) or not isinstance(r.get('original'),str):raise ValueError('Each entry needs id and original')
  i=r['id']
  if set(r)-{'id','original','note','revision'} or not isinstance(r.get('note',''),str) or not isinstance(r.get('revision',''),str):raise ValueError('Unexpected field or value '+i)
  if i not in ref or i in seen:raise ValueError('Unknown or duplicate ID '+i)
  seen.add(i)
  t=ref[i]
  old=t['original']
  if r['original']!=old:raise ValueError('Original changed '+i)
  new=r.get('revision','')
  if not new or new==old:continue
  if not new.strip() or any((ord(ch)<32 and ch!='\n') or 0xd800<=ord(ch)<=0xdfff or ord(ch)==127 for ch in new):raise ValueError('Invalid text '+i)
  if PH.findall(old)!=PH.findall(new) or old.count('%')!=new.count('%'):raise ValueError('Format changed '+i)
  edited+=1
  if re.findall(r'\d+(?:\.\d+)?|^\s+|\s+$|\n|\b[A-Za-z]+\b|[°↑↓←→]',old)!=re.findall(r'\d+(?:\.\d+)?|^\s+|\s+$|\n|\b[A-Za-z]+\b|[°↑↓←→]',new) or len(new)>len(old)*1.25+1 or '标识或比较值，先保留' in t['flags'] or i.startswith('08-'):issues.append(i)
 return edited,issues
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('edits',type=Path)
 a=p.parse_args();print(check(*(json.loads(f.read_text(encoding='utf-8-sig')) for f in (a.source,a.edits))))
