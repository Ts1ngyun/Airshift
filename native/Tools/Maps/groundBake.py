from pathlib import Path
import os,re,sys,json,math,struct,collections,csv
site=Path(__file__).resolve().parent
rr=Path(os.environ["AIRSHIFT_SCENES"]).resolve()
out=Path(os.environ["AIRSHIFT_OUTPUT"]).resolve()
import worldUE as loose
from AirshiftTerrain import load
def pkg(p):
 loose.assets['_']=p
 return loose.Package('_')
def maps(kin,mask='*.umap'):
 return (rr/kin).rglob(mask)
def ccount(a,n=18):return collections.Counter(a).most_common(n)
def brief(v,n=340):return str(v)[:n]

def val(x):
 if type(x)==dict and x.get('kind') in ('EncVector','EncRotator','EncVector3','EncVector3D','EncQuat') and x.get('size') in (12,16):
  return struct.unpack('<'+str(x['size']//4)+'f',bytes.fromhex(x['data']))
 return x
def rot(x):return val(x.get('RelativeRotation',(0.,0.,0.)))
def loc(x):return val(x.get('RelativeLocation',(0.,0.,0.)))
def scal(x):return val(x.get('RelativeScale3D',(1.,1.,1.)))


def cleanname(s):
 return re.sub(r'_[0-9]+$','',s)
def allrows(kin,topic='meshes'):
 with (out/(kin+'_'+topic+'.jsonl')).open() as src:
  for l in src:yield json.loads(l)

import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree
def ranges(k,s):return [(a,len(list(v))) for a,v in []]

from AirshiftMap import create,bounds_for,Project
from AirshiftMaterial import texture
def field(k):
 t=load(k)
 step=6 if k=='iceland' else 4
 b=bounds_for(t,step=step,padding=900,symmetric=True)
 m=create(t,step=step,bounds=b,image=texture(t,b,size=4096),cut_openings=[1,2,4] if k=='iceland' else [1])
 # Original intermediate grid used float32. Match it directly without deserializing a cache.
 m._grid=(*m._grid[:5],np.asarray(m._grid[5],dtype='f4').astype('d'))
 return t,m
