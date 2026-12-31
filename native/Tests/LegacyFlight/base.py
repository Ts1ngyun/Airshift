from pathlib import Path
import json,struct,csv,zlib,math,statistics,hashlib,re,sys
TEMP=Path(__file__).resolve().parent
ROOT=TEMP.parents[5]
AS=ROOT/'ASUE'
UE=ROOT/'AirshiftUE'
OUT=TEMP/'results'
assert OUT.is_dir() and TEMP==Path.cwd()
def jsonf(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def write(path,rows,fields=None):
    assert rows
    with path.open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=fields or list(rows[0]),extrasaction='ignore')
        writer.writeheader();writer.writerows(rows)
def load_csv(p):
    with p.open(encoding='utf-8-sig') as f:return list(csv.DictReader(f))
FLIGHT=UE/'Content'/'Flight'
DAT=FLIGHT/'curves.dat'
models=['jet','scout','heavy','transport']
names=['F-45A','小鸟','武直','CSV-35']
def read_dat():
    b=DAT.read_bytes()
    magic,size,ad=struct.unpack_from('<8sII',b)
    assert magic==b'ASCF0004' and size+16==len(b) and ad==zlib.adler32(b[16:])
    offset=16
    def get(fmt):
        nonlocal offset
        data=struct.unpack_from('<'+fmt,b,offset)
        offset+=struct.calcsize('<'+fmt)
        return data
    d={};loc={}
    for id in models:
        n,=get('I');d[id]={}
        for _ in range(n):
            start=offset
            k,c=get('BB');key=get(str(k)+'s')[0].decode('ascii')
            assert key not in d[id]
            d[id][key]=get('d')[0] if not c else [list(get('5d')) for j in range(c)]
            loc[id,key]=(start,offset-start)
    assert offset==len(b)
    return d,loc
D,L=read_dat()
src=AS/'Project'/'src'
motion=AS/'Project'/'assets'/'motion'
raw=AS/'Data'/'Flight16'/'F45A'
jet=jsonf(motion/'jet-cruise16.json')
rot=jsonf(motion/'rotor64.json')['frames']
shared=jsonf(motion/'client210.json')['curves']
craft=jsonf(AS/'Ready/Flight/Practice.json')['craft']
