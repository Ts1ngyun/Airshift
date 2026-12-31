"""Isolated flight table read trace, old audit crosswalk, sensitivity summary.
The trace is accepted only when the normal TestCurveUse output is identical."""
import argparse
from collections import Counter,defaultdict
import csv
from datetime import datetime
import json
from pathlib import Path
import re
import subprocess
from compare import GAME,HERE,ROOT,SIM,DATA,FRAMES,records,msvc,sha

def read(f):
    with f.open(encoding='utf-8-sig',newline='') as stream:
        return list(csv.DictReader(stream))

def emit(f,rows):
    with f.open('x',encoding='utf-8-sig',newline='') as out:
        csvout=csv.DictWriter(out,fieldnames=list(rows[0]))
        csvout.writeheader()
        csvout.writerows(rows)

def trace(out,core):
    # Each substitution occupies one line. Keep the compiler's original
    # source coordinates in the trace. Neither the curve nor the lookup
    # argument is modified. The instrumentation is absent from the game.
    src=(SIM/'Jet.cpp').read_text('utf8')
    loc='std::source_location where=std::source_location::current()'
    for a,b in [
        ('mutable Counters seen{};', 'mutable Counters seen{}; mutable std::set<std::pair<const char*,unsigned>> sites;'),
        ('double operator()(double x=0) const {','double operator()(double x=0,'+loc+') const {'),
        ('seen.sample(x,points.front().x,points.back().x);',
         'sites.emplace(where.file_name(),where.line()); seen.sample(x,points.front().x,points.back().x);'),
        ('std::string_view name,double x=0) const { return curve(name)(x); }',
         'std::string_view name,double x=0,'+loc+') const { return curve(name)(x,where); }'),
        ('const char* tags[]={"jet","scout","heavy","transport"};',
         'const char* tags[]={"jet","scout","heavy","transport"}; static std::ofstream paths("sites.csv");'),
        ('            c={};','            for(auto where:curve.sites){paths<<phase<<","<<tags[i]<<","<<key<<","<<'
         'std::filesystem::path(where.first).filename().string()<<","<<where.second<<"\\n";} curve.sites.clear(); c={};')
    ]:
        if src.count(a)!=1:
            raise ValueError('check instrumentation marker '+a)
        src=src.replace(a,b)
    cpp=out/'trace.cpp'
    cpp.write_text('#include <set>\n#include <source_location>\n#line 1 "Jet.cpp"\n'+src,encoding='utf8',newline='\n')
    env=msvc()
    exe=out/'sites.exe'
    cl=Path(env['VCToolsInstallDir'])/'bin/Hostx64/x64/cl.exe'
    with (out/'build.log').open('xb') as log:
        subprocess.run([cl,'/nologo','/W4','/WX','/O2','/EHsc','/permissive-','/utf-8','/std:c++20','/DAIRSHIFT_LOOKUP_TEST=1',
                        '/I',SIM,GAME/'Tests/TestCurveUse.cpp',cpp,'/Fe:'+str(exe)],env=env,cwd=out,stdout=log,
                       stderr=subprocess.STDOUT,check=True)
    subprocess.run([exe,DATA.parent,out/'trace'],cwd=out,check=True)
    for file in ('samples.csv','path.csv'):
        if sha(out/'trace'/file)!=sha(core/'CurveUse'/file):
            raise ValueError('trace changed production test '+file)
    sites=defaultdict(set)
    with (out/'sites.csv').open(encoding='utf8',newline='') as f:
        for phase,frame,key,file,line in csv.reader(f):
            sites[frame,key].add((file,int(line)))
    return sites

def source(key,previous):
    if previous:
        return previous['交接文件行列'],previous['源指针或单元格']
    prefix='ASUE/Project/assets/motion/'
    if key.startswith('gain'):
        return prefix+'client212.json','/zoom/'+key[4]+'/gain/'+str(int(key[-1])-1)+'/0'
    if key.startswith('mdv'):
        return prefix+'client212.json','/zoom/'+key[3:]+'/mdv'
    if key=='seatRatio04':
        return prefix+'flight04.json','/settings/JetAxisSensitivity.FPP{Pitch,Roll,Yaw} ÷ TPP{Pitch,Roll,Yaw}'
    if key=='verticalRatio04':
        return prefix+'flight04.json','/settings/VerticalSensitivity ÷ /settings/HorizontalSensitivity'
    raise KeyError(key)

def removed(key):
    if key.startswith('FPPFreeCam'):
        return '旧版按 flight.js 的 lookLimits 限位，不叠加另一组轴限值。'
    if key.startswith('Susp') and 'Height' not in key:
        return '原版固定翼悬停走 flight.js 自身的垂直动力。另表中的本项不参与该机型。'
    if 'Height' in key:
        return '升限和上升衰减按 flight.js 的本机 ceiling 与地表高度。'
    if 'Friction' in key or 'Ground' in key or key.startswith('Land'):
        return '按 flight.js:1162-1171 统一判断触地，不再额外套地面摩擦、角力或自动扶正。'
    return '旧镜头代码没有该机型的此项消费路径，保持原分支。'

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    for key in ('core','full','camera'):
        cli.add_argument('--'+key,type=Path,required=True)
    cli.add_argument('--audit',type=Path,default=ROOT/'Airshift-Audit-021-20261226/审计')
    cli.add_argument('--out',type=Path)
    args=cli.parse_args()
    now=datetime.now()
    out=(args.out or GAME/'Saved/Restore'/now.strftime('%Y%m%d')/'coverage'/now.strftime('%H%M%S-%f')).resolve()
    out.mkdir(parents=True)
    print(out,flush=True)
    old={(v['机型'],v['记录名']):v for v in read(args.audit/'飞行表接入.csv')}
    sites=trace(out,args.core)
    def ref(name,symbol):
        [line]=[i for i,text in enumerate((SIM/name).read_text('utf-8-sig').splitlines(),1) if symbol in text]
        return name,line
    calls=defaultdict(Counter)
    for item in read(args.core/'CurveUse/samples.csv'):
        calls[item['frame'],item['name']][item['phase']]+=int(item['calls'])
    effects=defaultdict(list)
    for v in read(args.full/'influence.csv'):
        if int(v['first_tick']):
            effects[FRAMES[int(v['frame'])],v['name']].append((v['variant'],v['first_case'],v['first_tick']))
    pure=set(effects)
    for v in read(args.camera/'influence.csv'):
        if int(v['tick'])>0 and v['first'] not in ('','-'):
            effects[FRAMES[int(v['model'])],v['key']].append(('camera-'+v['method'],v['first'],v['tick']))
    report=[]
    seen=set()
    for frame,key,points,at,values in records(DATA.read_bytes()):
        label=FRAMES[frame]
        k=(label,key)
        seen.add(k)
        previous=old.get(k,{})
        counts=calls[k]
        prep,born=counts['preparation'],counts['spawn']
        live=sum(counts.values())-prep-born
        sourcefile,pointer=source(key,previous)
        starts=sorted(sites.get(k,()))
        if key in ('PitchRise','PitchFall','RollRise','RollFall','YawRise','YawFall'):
            starts.append(ref('Jet.cpp','stick=slew(stick,target,' if frame==0 else 'd.press=slew(d.press,raw,'))
        if key=='PropellerRotMaxSpeedWithRPMCurve':
            starts.extend([ref('RangeSession.cpp','const double phase=previousPhase+'),ref('FlightModels.cpp','&&h.bladePhase>=0')])
        grouped=defaultdict(list)
        for file,n in sorted(starts):
            grouped[file].append(str(n))
        note=''
        impact=effects.get(k,[])
        if impact:
            mode='原值响应' if any(e[0] in ('scale','camera-scale') for e in impact) else '条件响应'
            if key=='HighForwardSpeedSubStepCount':
                note='整数子步数取整。由 3 改成 5 才跨过 120 Hz 下的分段，改 1% 不跨段。'
            elif key=='bAllowJetSpeedUp':
                mode='条件响应'
                note='布尔量的测试副本取反。正式表为关，原版运直没有喷气加速。'
            elif points and not any(values[1::5]):
                note='曲线纵坐标原为全零，只在隔离副本写入斜坡时观察到变化。'
            elif mode=='条件响应':
                note='仅附加斜坡扰动或特殊条件试验可观察变化。'
        elif key=='vtol':
            mode='机型约束'
            note='门控模式切换。加载校验要求与机型匹配，不以无效配置跑数值扰动。'
        elif key=='SpeedUpCameraShakeXOffsetCurve':
            mode='防拉伸停用'
            note='沿视线位移会改变透视大小。保留稳定眼位，未采样此轴。'
        else:
            mode='未测到输出差'
            if key=='mdv2':note='2 倍是参考镜。相同分子、分母抵消；倍率表的 gain 仍独立生效。'
            elif key=='PitchBalanceThresholdPC':note='阈值为 150°。当前俯仰角分解不会到达该阈值，上调 1% 不改变分支。'
            elif key=='speed_RightTargetOffsetCurves[0]':note='对应武直偏移曲线的原值均为零，速度没有可见影响。'
            elif key=='extra':note='运直额外推力为 0，原配置不允许加力。隔离扰动未触及该速度上限。'
            elif frame==3:note='原版运直存在中间计算，当前取景没有观察到输出变化。'
            else:note='当前工作点未贯通到量测输出，不能仅凭读取判定生效。'
        report.append({'机型':label,'记录':key,'旧审计分类':previous.get('分类','原清单外'),'本轮证据':mode,
                       '上游路径':sourcefile,'上游指针':pointer,'类型':'曲线' if points else '标量','节点':points,
                       '值起始字节':at,'运行调用位置':' | '.join(file+':'+','.join(lines) for file,lines in grouped.items()),
                       '装表调用':prep,'重置调用':born,'飞行和接地调用':live,
                       '首次反应工况':impact[0][1] if impact else '','首次反应步':impact[0][2] if impact else '',
                       '有响应的试验':' / '.join(dict.fromkeys(x[0] for x in impact)),'说明':note})
    lost=[{'机型':k[0],'记录':k[1],'旧审计分类':v['分类'],'上游路径':v['交接文件行列'],'上游指针':v['源指针或单元格'],
           '处理':'按原 JS 分支不接入','原因':removed(k[1])} for k,v in old.items() if k not in seen]
    if len(seen)!=510 or len(old)!=491 or len(lost)!=66 or not set(effects).issubset(seen):
        raise ValueError('unexpected table inventory')
    emit(out/'records.csv',report)
    emit(out/'omitted.csv',lost)
    counts=dict(total=len(seen),curves=sum(int(i['节点'])>0 for i in report),
                sampled=sum(bool(i['飞行和接地调用']) for i in report),all_reads=sum(bool(v) for v in sites.values()),
                full_responded=len(pure),combined_responded=len(effects),
                evidence=Counter(i['本轮证据'] for i in report),
                crosswalk=Counter(i['旧审计分类'] for i in report),removed=Counter(i['旧审计分类'] for i in lost))
    print(counts)
    inputs=[args.audit/'飞行表接入.csv',args.full/'influence.csv',args.camera/'influence.csv',
            args.core/'CurveUse/samples.csv',args.core/'CurveUse/path.csv',DATA,SIM/'Jet.cpp',SIM/'Jet.h',
            SIM/'JetCamera.inl',GAME/'Tests/TestCurveUse.cpp',HERE/'coverage.py',HERE/'compare.py']
    (out/'coverage.json').write_text(json.dumps(dict(counts,hashes={str(f.resolve().relative_to(ROOT)):sha(f) for f in inputs}),
                                                ensure_ascii=False,indent=2),encoding='utf8')

if __name__=='__main__':
    main()
