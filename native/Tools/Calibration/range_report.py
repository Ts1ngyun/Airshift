"""Build a pilot-facing table from the shipped source subset and the C++ trace."""
from pathlib import Path
import csv, json, argparse
import range_fields as fields

LABELS = {
    'Stinger':'毒刺', 'LaserAT4':'镭射 AT4','Javelin':'标枪','AAPair':'AA 防空双发',
    'AARadar':'AA 雷达','JetRadar':'固定翼雷达','AirMissile':'武直空空','JetAir':'固定翼空空',
    'Ground':'小鸟空对地','HeavyGround':'武直空对地','JetGround':'固定翼空对地','AA20':'AA 20 mm 机炮','AT4':'直射 AT4','FootWire':'步兵线控','Wire':'武直线控',
    'Infantry':'反步兵火箭弹','Vehicle':'反载具火箭弹','Rocket70':'70 mm 火箭弹',
    'MG762':'7.62 mm 机枪','Cannon20':'20 mm 机炮','Cannon25':'25 mm 机炮','Cannon30':'30 mm 机炮',
    'AA30':'AA 30 mm 机炮','Runner20':'突击车 20 mm 近炸','Tank':'主战坦克钢针弹',
    'LightTank':'轻型坦克多用途弹','Hauler':'步战车尾翼穿甲弹'}
SIDES={'gunner':'玩家 AA','player':'机载','incoming':'来袭','ground':'地面','duel':'对练敌机'}
def summary(path):
    doc = fields.read(fields.SUBSET)
    fields.check_flights(doc,path)
    with path.open(encoding='utf-8-sig',newline='') as f:
        flights = list(csv.DictReader(f))
    raw = doc['weapons']
    keys = dict(fields.ORDER)
    extra=fields.drill_sources()
    assert set(keys)|set(extra)==set(LABELS)
    result = []
    for name,label in LABELS.items():
        source=extra[name] if name in extra else raw[keys[name]]
        rows=[r for r in flights if r['weapon']==name]
        rec=rows[0]
        manual=name in ('FootWire','AT4','Wire')
        lock=int(rec['prelock_m'])
        detect=int(rec['detect_m'])
        terminal=int(rec['terminal_m'])
        bonus=int(rec['laser_bonus_m']) if name in ('Javelin','LaserAT4') else 0
        note={
            'Stinger':'800 米内能探测，进入 450 米才开始锁定。弹体脱锁后依然可能发生碰撞。',
            'Javelin':'仅在有有效镭射指示时发射。基础锁距 250 米，加上 150 米后按 400 米判定。',
            'LaserAT4':'需要有效镭射指示。此行的额外锁距为零，指示器本身的 500 米有效距离单独判定。',
            'AT4':'和镭射 AT4 共用弹体记录。直射模式不启用锁定，也不产生来袭告警。',
            'AARadar':'免预锁。AA 弹体没有单列末段距离，暂用其制导表锁距 400 米。原客户端的继承值待核实。',
            'JetRadar':'免预锁。固定翼弹体单列了 300 米的末段捕获距离。制导表中的 400 米不用于发射前锁定。',
            'Wire':'手动引导，可在飞行中反复切换。弹体转弯时按路径累计，起点到终点的直线距离可能短得多。',
            'FootWire':'步兵手动引导，不产生锁定和来袭告警。',
            'AAPair':'AA 可连续发射两枚。保持准星后第二发不需要重新读条。这种导弹可以在 30 米以下获得新锁定。',
            'HeavyGround':'武直可选副武器。两发弹仓，初速 50 m/s，上限 100 m/s，15 秒自动补一发。发射后自动重新锁定。',
            'JetGround':'固定翼可选副武器。两发弹仓，初速 100 m/s，上限 200 m/s，16 秒自动补一发。发射后自动重新锁定。具体挂点按模型适配。',
            'AirMissile':'武直空空可以锁定近地目标。发射平台重新读条，已发射的弹继续追击。',
            'JetAir':'固定翼空空可以锁定近地目标，第二发保留瞄准锁定。',
            'AA20':'装在玩家 AA 的驾驶位。900 m/s，发射间隔 0.025 秒，持续开火会过热。',
            'AA30':'玩家 AA 和还击靶车的弹速均为 800 m/s。前 500 米保持满伤，700 米按 90%，1000 米按 70%。',
        }.get(name,'')
        if not note and name in ('Hauler','Tank','LightTank','Runner20'):
            note='普通地面车的训练开火条件仍为 400 米内、仰角不超过 30°。打偏后弹体可以继续飞行。'
        if not note:
            note='发射后独立累计飞行路程。碰撞目标或地形会提前结束。' if lock else '无需锁定。没有独立的制导探测字段。'
        result.append(dict(id=name,label=label,rec=source['RecId'],bullet=source['BulletFlyingId'],
            detect=0 if manual else detect,lock=lock,extra=bonus,terminal=terminal,
            range=int(rec['limit_m']),rawDetect=detect,rawLock=int(rec['source_lock_m']),
            rawBonus=int(rec['laser_bonus_m']),note=note,valid=source['ValidDistance']/100,
            flights=[[SIDES[r['side']],round(float(r['measured_m']),6),round(float(r['displacement_m']),3)] for r in rows]))
    return result
def export(path,dest):
    rows=summary(path)
    with dest.open('w',encoding='utf-8-sig',newline='') as f:
        out=csv.writer(f)
        out.writerow(['武器','探测 m','基础预锁 m','启用的镭射加距 m','末段 m','最大行程 m','实射累计 m','实射来源','备注',
                      'RecId','BulletId','MaxDetectDistance m','MaxLockDistance m','LaserPointerAddRange m','ValidDistance m'])
        for r in rows:
            out.writerow([r['label'],r['detect'] or '',r['lock'] or '',r['extra'] or '',r['terminal'] or '',r['range'],
                r['flights'][0][1],' / '.join(s for s,_,_ in r['flights']),r['note'],r['rec'],r['bullet'],
                r['rawDetect'] or '',r['rawLock'] or '',r['rawBonus'],r['valid']])
    print(f'Wrote {len(rows)} distance records to {dest.name}')
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('paths',type=Path)
    parser.add_argument('csv',type=Path)
    a=parser.parse_args()
    export(a.paths,a.csv)
