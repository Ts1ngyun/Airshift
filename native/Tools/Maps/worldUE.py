"""Read only the named loose, already exported Airshift UE4.26 packages."""
from pathlib import Path
import os,struct,csv,json,hashlib,collections,re
assets={}
def u(data,k,p):return struct.unpack_from('<'+k,data,p)
def fstr(d,p):
 n=u(d,'i',p)[0];p+=4
 assert -65536<n<65536
 if n<0:return d[p:p-n*2-2].decode('utf-16le'),p-2*n
 return d[p:p+n-1].decode('utf-8') if n else '',p+n
class Package:
 def __init__(self,name):
  path=self.path=assets[name]
  b=path.read_bytes();self.data=path.with_suffix('.uexp').read_bytes()
  assert b[:4]==bytes.fromhex('c1832a9e')
  self.hashes={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in [path,path.with_suffix('.uexp')]}
  p=24+20*u(b,'i',20)[0];assert u(b,'i',p)[0]==len(b)
  folder,p=fstr(b,p+4)
  flags,n,p,gtc,gt,ec,eo,ic,io,de=u(b,'10i',p)
  assert ec*104==de-eo and ic*28==eo-io
  self.names=[]
  for i in range(n):
   s,p=fstr(b,p);p+=4;self.names.append(s)
  self.imports=[]
  for j in range(ic):
   p=io+28*j
   self.imports.append(dict(cls=self.fn(p+8,b),outer=u(b,'i',p+16)[0],name=self.fn(p+20,b)))
  self.exports=[]
  for j in range(ec):
   p=eo+104*j
   clazz,super_,tmpl,outer=u(b,'4i',p)
   size,offset=u(b,'qq',p+28)
   offset-=len(b)
   assert offset+size<=len(self.data) and offset>=0 and size>=0
   self.exports.append(dict(type=clazz,outer=outer,name=self.fn(p+16,b),offset=offset,size=size))
  for e in self.exports:
   e['class']=self.obj(e['type'])
   p=e['offset']
   try:
    fields,cursor=self.props(p)
    e['props']=fields;e['at']=cursor
   except (ValueError,IndexError,AssertionError,struct.error,UnicodeError,RecursionError) as ex:
    e['error']=repr(ex)
    continue
   if e['class']=='DataTable':
    try:
     n=u(self.data,'i',cursor+4)[0];cursor+=8;assert 0<=n<300000
     rows={}
     for i in range(n):
      key=self.fn(cursor);row,cursor=self.props(cursor+8);rows[key]=row
     assert len(rows)==n and cursor==p+e['size'],(n,len(rows),cursor,p+e['size'])
     e['rows']=rows
    except (ValueError,IndexError,AssertionError,struct.error,UnicodeError,RecursionError) as ex:e['error']=repr(ex)
 def obj(self,idx):
  if idx==0:return None
  return self.imports[-1-idx]['name'] if idx<0 else self.exports[idx-1]['name']
 def fn(self,p,d=None):
  a,b=u(self.data if d is None else d,'ii',p)
  assert 0<=a<len(self.names) and 0<=b<2147483648,(p,a,b)
  return self.names[a]+('_'+str(b-1) if b else '')
 def field(self,p,typ,ex,size):
  d=self.data
  fmt={'IntProperty':'i','FloatProperty':'f','Int64Property':'q','UInt64Property':'Q','UInt32Property':'I','Int16Property':'h','UInt16Property':'H','Int8Property':'b','DoubleProperty':'d'}
  if typ in fmt:return u(d,fmt[typ],p)[0]
  if typ=='BoolProperty':return ex
  if typ=='StrProperty':return fstr(d,p)[0]
  if typ=='ByteProperty' and size==1:return d[p]
  if typ=='ObjectProperty':return self.obj(u(d,'i',p)[0])
  if typ in ('NameProperty','EnumProperty','ByteProperty','SoftObjectProperty'):return self.fn(p)
  if typ=='StructProperty':
   if ex in ("EncVector","EncRotator","EncVector3D","EncQuat","Vector",'Vector2D','Rotator','Quat','LinearColor','Vector4','Plane') and size in (8,12,16):return u(d,str(size//4)+'f',p)
   if ex in ('SoftObjectPath','SoftClassPath'):return self.fn(p)
   if ex=='Guid':return d[p:p+size].hex()
   s,k=self.props(p);assert k==p+size;return s
  if typ=='ArrayProperty':
   n=u(d,'i',p)[0];assert 0<=n<=100000
   q=p+4;v=[]
   if ex=='StructProperty':
    tag=self.fn(q+24);q+=49
    for i in range(n):
     if tag in ('Vector','Rotator','Vector2D','LinearColor'):
      k=2 if tag=='Vector2D' else 4 if tag=='LinearColor' else 3
      val=u(d,str(k)+'f',q);q+=4*k
     else:val,q=self.props(q)
     v.append(val)
   elif ex=='StrProperty':
    for i in range(n):
     val,q=fstr(d,q);v.append(val)
   elif ex=='SoftObjectProperty':
    for i in range(n):
     v.append(self.fn(q));_,q=fstr(d,q+8)
   else:
    if n==0:assert size==4;return []
    stride=(size-4)//n;assert stride*n+4==size
    for i in range(n):
     v.append(self.field(q,ex,None,stride));q+=stride
   assert q==p+size;return v
  raise ValueError(typ)
 def props(self,p):
  d=self.data;result={}
  while True:
   key=self.fn(p);p+=8
   if key=='None':return result,p
   typ=self.fn(p);size,idx=u(d,'ii',p+8);p+=16;ex=None
   assert typ.endswith('Property') and 0<=size<=len(d),(p,key,typ)
   if typ=='StructProperty':ex=self.fn(p);p+=24
   if typ=='BoolProperty':ex=bool(d[p]);p+=1
   if typ in ('ByteProperty','EnumProperty','ArrayProperty','SetProperty'):ex=self.fn(p);p+=8
   if typ=='MapProperty':ex=self.fn(p),self.fn(p+8);p+=16
   assert d[p] in (0,1)
   p+=1+16*d[p]
   if idx:key+=f'[{idx}]'
   try:v=self.field(p,typ,ex,size)
   except (AssertionError,IndexError,ValueError,struct.error,RecursionError,UnicodeError):
    v={'type':typ,'kind':ex,'offset':p,'size':size}
    if size<=40:v['data']=d[p:p+size].hex()
   assert key not in result,(key,p)
   result[key]=v;p+=size
