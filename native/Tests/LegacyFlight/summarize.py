from base import *
from collections import defaultdict
def load(p):
    bycase=defaultdict(list)
    for row in load_csv(TEMP/p):
        tag=row.pop('id')
        bycase[tag].append({k:float(v) if v else None for k,v in row.items()})
    return bycase
A=load('legacy.csv');B=load('native.csv');cases=jsonf(TEMP/'scenarios.json')
num=lambda x:format(x,'.10g') if x is not None else ''
def xyz(r,p=''):return [r[p+k] for k in 'xyz']
def dist(a,b,p=''):return math.dist(xyz(a,p),xyz(b,p))
def speed(r):return math.hypot(*xyz(r,'v'))
def angle(a,b):
    p=dist(a,b,'n')**2+dist(a,b,'u')**2
    def cross(r):
        (x,y,z),(i,j,k)=xyz(r,'n'),xyz(r,'u')
        return (y*k-z*j,z*i-x*k,x*j-y*i)
    p+=math.dist(cross(a),cross(b))**2
    return math.degrees(2*math.asin(min(1,math.sqrt(p/8))))
def pair(a,b):
    return {'末点位置差m':num(dist(a,b)),'末点速度矢量差m每s':num(dist(a,b,'v')),'末点姿态差度':num(angle(a,b)),
        '旧速m每s':num(speed(a)),'现速m每s':num(speed(b)),'旧高m':num(a['z']),'现高m':num(b['z']),
        '旧垂速m每s':num(a['vz']),'现垂速m每s':num(b['vz']),'旧模式混合':num(a['blend']),'现模式混合':num(b['blend']),
        '旧热量':num(a['heat']),'现热量':num(b['heat']),'旧RPM':num(a['rpm']),'现RPM':num(b['rpm'])}
KEYS={'w':'W','s':'S','a':'A','d':'D','l':'Q','r':'E','p':'抬头','n':'压头','z':'Z','space':'空格','boost':'加力','analog':'模拟横滚+0.35','level':'平衡'}
results=[];sample=[]
for r in cases:
    k=r['id'];a,b=A[k],B[k]
    assert len(a)==len(b)==r['n']
    matches=[(x,y) for x,y in zip(a,b)]
    assert all(x['t']==y['t']==i for i,(x,y) in enumerate(matches,1))
    positions=[dist(x,y) for x,y in matches]
    angles=[angle(x,y) for x,y in matches]
    vel=[dist(x,y,'v') for x,y in matches]
    first=next((i+1 for i,(d,v,q) in enumerate(zip(positions,vel,angles)) if max(d,v,q)>1.e-7),'')
    out={'编号':k,'机型':names[r['model']],'条件':r['title'],'旧方案':r['opt'],'模拟步':r['n'],'初高m':r['alt'],
      '初速XYZm每s':','.join(num(r['v'+s]) for s in 'xyz'),'初始俯仰滚转偏航度':','.join(num(r[s]) for s in ('pitch','roll','yaw')),
      '指令及半开步区间': ' '.join(f'{KEYS[k]}[{lo},{hi})' for k,lo,hi in r['keys']) or '松键',
      '首个差异步':first,'最大位置差m':num(max(positions)),'最大速度矢量差m每s':num(max(vel)),'最大姿态差度':num(max(angles)),
      **pair(*matches[-1]),'旧调用':'ASUE/Project/src/flight.js:707-936,973-1173','现调用':'AirshiftUE/Source/Airshift/Sim/Jet.cpp:931-954'}
    results.append(out)
    for n in sorted({1,30,60,120,180,186,240,300,360,480,600,720,1080,r['n'],*(t for act,lo,hi in r['keys'] for t in (lo,lo+1,hi,hi+1))}):
        if n<1 or n>r['n']:continue
        x,y=matches[n-1]
        sample.append({'编号':k,'步数':n,'秒':num(n/120),**pair(x,y)})
    if __name__=='__main__': print(f"{k} {str(first):>3} {max(positions):.6g}m {max(angles):.6g}deg {a[-1]['z']-r['alt']:+.3f}/{b[-1]['z']-r['alt']:+.3f}m {speed(a[-1]):.3f}/{speed(b[-1]):.3f}m/s")
if __name__=='__main__':
    print('no difference',sum(not x['首个差异步'] for x in results))
    write(OUT/'飞行数值对照.csv',results)
    write(OUT/'飞行分步观测.csv',sample)
