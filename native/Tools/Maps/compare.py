"""Make an offline two-map slider from the Metal preset verification frames."""
import argparse,base64,hashlib,json,struct
from pathlib import Path

scenes=(
    ('SpaceCenter','航天基地',[
        ('tarmac','主楼与屋顶','看主楼边缘、雷达罩和红白天线。高模补上了建筑轮廓和设备，部分墙面仍使用替代材质。'),
        ('assembly','装配楼外墙','放大楼顶护栏与通风口，再向下看墙体分缝。这一带还缺少部分外墙的原始贴图。'),
        ('throat','内场与出入口','沿楼顶的散热设备向右看门岗和原有车道。训练用的三段附加道路已移除，巡逻车改走外场出口。'),
        ('factory','装配区水道','沿水岸比较桥面、房顶和码头。远处设施仍会切换为合并模型。'),
        ('towerDeck','发射架近景','从右侧圆形平台向左看，比较塔底的斜梁、楼梯、栏杆和平台边缘。'),
        ('tower','发射塔全景','把分界线拖过塔身，观察竖向钢梁、检修平台和底座的轮廓。')
    ]),
    ('Iceland','攀升',[
        ('platform','通信平台','看雷达台下的支架、平台外沿和塔身接缝。部分支架按原位置补接。'),
        ('relay','通信塔身','靠近塔身时，分段的面板、环形结构和灯具会更清楚。'),
        ('plateau','山脊全景','从塔顶往山口看。两档使用同一个地形高度场，切换模型不会移动训练目标。'),
        ('rim','火山洞口','对照洞缘的岩石和地表纹理。摘车时从正上方接近，尽量让目标留在开口中央。'),
        ('throat','洞内落点','落点在山体内部。注意洞壁对斜射的遮挡，以及平台和车辆的相对位置。')
    ])
)
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('shots',type=Path,help='Output folder of livery_check.py --map --presets')
    p.add_argument('output',type=Path)
    a=p.parse_args()
    root=Path(__file__).resolve().parent
    rows=[];images=[];proof={}
    for key,label,items in scenes:
        folder=a.shots/key
        reports=root.parents[1]/'Reports/Maps'
        close=json.loads((reports/(key+'.details.json')).read_text())
        low=json.loads((reports/(key+'.stats.json')).read_text())
        units=json.loads((root.parents[1]/'Examples/地图'/(key+'.json')).read_text())
        views=[]
        for name,title,note in items:
            tag=key+'-'+name;prev=None
            for tier in ['low','high']:
                file=folder/(name+'-'+tier+'.png');data=file.read_bytes()
                if data[:8]!=b'\x89PNG\r\n\x1a\n' or struct.unpack('>II',data[16:24])!=(1920,1080):raise ValueError(file)
                if data==prev:raise ValueError(f'no change: {file}')
                proof[file.relative_to(a.shots).as_posix()]=hashlib.sha256(data).hexdigest()
                images.append('<script type="text/plain" id="'+tag+'-'+tier+'">'+base64.b64encode(data).decode('ascii')+'</script>')
                prev=data
            views.append(dict(id=tag,name=title,desc=note))
        rows.append(dict(label=label,shots=views,base=low['faces'],near=close['near_triangles'],mid=close['middle_triangles'],units=len(units['routes'])))
    s=(root/'compare.html').read_text().replace('__META__',json.dumps(rows,ensure_ascii=False)).replace('__IMAGES__','\n'.join(images))
    a.output.write_text(s,encoding='utf-8')
    print(len(images),'full-resolution embedded PNG files',a.output.stat().st_size,'bytes')
    print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
