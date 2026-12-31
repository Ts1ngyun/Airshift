"""Report the framing of TestJet's two lower instrument-envelope points."""
import argparse
import csv
import datetime
import json
import math
from pathlib import Path
from run import p, sha

jobs=p/'Saved/Restore/20261227/camera'
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--verify',type=Path)
options=parser.parse_args()
source=options.verify or next(f for f in sorted(jobs.glob('verify-*'),reverse=True)
                              if (f/'manifest.json').is_file() and json.loads((f/'manifest.json').read_text('utf8')).get('passed'))
dest=jobs/('panel-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f'))
dest.mkdir(parents=True)
metrics={}
with (source/'native.csv').open() as handle:
    for row in csv.DictReader(handle):
        if not row['id'].startswith('jet-') or row['pilot']!='1' or row['rear']!='0':continue
        if max(abs(float(row[k])) for k in ('zoom','headYaw','headPitch'))>1e-6:continue
        def get(pre):
            return [float(row[pre+k]) for k in 'XYZ']
        a,u,shift=get('cabinNose'),get('cabinUp'),get('cabin')
        right=[u[(i+1)%3]*a[(i+2)%3]-u[(i+2)%3]*a[(i+1)%3] for i in (0,1,2)]
        for side in (-.256497,.256497):
            # Same local proxy points as the static instrument check in TestJet.
            x,y,h=[shift[i]+.459874*a[i]+side*right[i]-.415654*u[i] for i in (0,1,2)]
            focal=540/math.tan(math.radians(.5*float(row['vfov'])))
            px=960+1080*float(row['offsetX'])+focal*y/x
            py=540-1080*float(row['offsetY'])-focal*h/x
            metrics.setdefault(row['id'],[]).append((px,py))
with (dest/'panel.csv').open('w',newline='') as out:
    table=csv.writer(out)
    table.writerow(['id','samples','min_x','max_x','min_y','max_y','offscreen'])
    for name,records in metrics.items():
        xx,yy=zip(*records)
        table.writerow([name,len(records),min(xx),max(xx),min(yy),max(yy),
                        sum(not (0<x<1920 and 0<y<1080) for x,y in records)])
(dest/'inputs.json').write_text(json.dumps({'source':str(source),'native':sha(source/'native.csv'),
                                              'probe':sha(Path(__file__))},indent=2),encoding='utf8')
print(dest)
