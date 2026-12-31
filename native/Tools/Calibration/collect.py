"""Build a standalone, offline edition from the portable tests' real CSVs.
Run after Tools/core_check.py, or pass a Tools/check_core.py results directory.
"""
import argparse,csv,math,json
import range_report
from pathlib import Path
here=Path(__file__).resolve().parent
def build(tests,out):
    def records(group,name):
        sources=sorted([p for p in tests.glob(group+'*') if p.is_dir() and (p/name).is_file()],key=lambda p:(p/name).stat().st_mtime_ns)
        if not sources: raise FileNotFoundError(f"Run {group} first")
        with (sources[-1]/name).open(encoding="utf-8-sig",newline="") as stream:
            yield from csv.DictReader(stream)
    def data(row,fields,places=3):
        return [round(float(row[k]),places) for k in fields.split()]
    keys={}
    for row in records('Plans','sensitivity.csv'):
        key='/'.join(row[k] for k in 'aircraft profile view input mouse_scale'.split())
        keys[key]=data(row,'pitch_deg yaw_deg roll_deg peak_deg_s half_peak_ms held_deg coast_deg',5)
    assert len(keys)==520
    motors={r['weapon']:data(r,'initial_mps cap_mps delay_s accel_mps2 limit_m request_m end_s')
            for r in records('FlightCurves','motor.csv') if r['profile']=='training'}
    assert len(motors)==10
    def tag(r):
        return '/'.join([r['aircraft'],r['weapon'],r['path'],'0' if r['profile']=='0.2.2' else '1'])
    groups={}
    for r in records('FlightCurves','curves.csv'):
        x,y,z,tx,ty,tz=data(r,"x_m y_m z_m target_x target_y target_z",5)
        line=[round(math.dist([x,y,z],[tx,ty,tz]),2),round(x,2),round(y,2),round(z-320,2),
              int(r['alert'])+2*int(r['capture'])+4*int(r['slip'])+8*int(r['pass'])+16*int(r['escape'])+32*int(r['decoy'])]
        groups.setdefault(tag(r),[]).append(line)
    assert len(groups)==160
    series={}
    for r in records('FlightCurves','summary.csv'):
        if float(r['pace'])!=1 or int(r['strength'])!=100 or r['profile']=='practice-old' or tag(r) not in groups:continue
        arr=groups[tag(r)]
        # First frame at 1/120s and one sample every .05 s. Keep the original
        # 20 Hz timing for terminal acquisition. Never extrapolate on exit.
        series[tag(r)]=[data(r,"first_end_s travel_m radar_s alert_end_s impacts launches"),arr]
    assert len(series)==len(groups)
    launch={}
    for r in records('Launch','dispersion.csv'):
        key=r['weapon']+'/'+r['version']
        launch[key]=[data(r,'first_max_deg second_max_deg ports_span_m plane_m first_offset_rms_m second_offset_rms_m',5),[],[]]
    for r in records('Launch','impacts.csv'):
        key=r['weapon']+'/'+r['version']
        cloud=launch[key][int(r['shot'])]
        cloud.append(data(r,'plane_y plane_z',5))
    assert len(launch)==24
    for item in launch.values():
        # Repeated zero-cone shots have identical coordinates. Keep a multiplicity
        # count; don't add jitter to make deterministic trajectories look random.
        for k in (1,2):
            a=item[k]
            assert len(a)==128
            item[k]=[a[0]] if all(p==a[0] for p in a) else a
    wall={}
    for r in records('Launch','retarget.csv'):
        wall[r['wall_m']+'/'+r['profile']]=data(r,'sight_shift_m slew_deg_s miss_m flight_s path_m',7)
    assert len(wall)==8
    wire=[[],[]]
    for r in records('Launch','tracking.csv'):
        wire[int(r['profile'])].append(data(r,'time_s y_m crosshair_y_m heading_deg path_m',5))
    assert len(wire[0])==len(wire[1]) and len(wire[1])>90
    lift={}
    for r in records('Jet','rotor-support.csv'):
        key='/'.join(r[k] for k in 'aircraft initial_pitch_deg source_lift'.split())
        lift.setdefault(key,[]).append(data(r,'secs z_mps rise_m',5))
    assert len(lift)==52 and all(len(v)==10 for v in lift.values())
    path=max((p/'actual-paths.csv' for p in tests.glob('Ranges*') if (p/'actual-paths.csv').is_file()),key=lambda f:f.stat().st_mtime_ns)
    doc={'reach':range_report.summary(path),'sens':keys,'rows':motors,'series':series,'clouds':launch,'wall':wall,'wire':wire,'lift':lift}
    txt=json.dumps(doc,ensure_ascii=False,allow_nan=False,separators=(',',':')).replace('<',r'\u003c')
    out.parent.mkdir(exist_ok=True,parents=True)
    out.write_text((here/'report.html').read_text(encoding='utf8').replace('/*MEASUREMENTS*/{}',txt),encoding='utf8')
    print('Read',len(keys),'response rows,',len(series),'paths,',len(launch)*256,'shot planes,',len(wall),'wall and',len(lift),'rotor runs.',out.stat().st_size,'bytes')
if __name__=='__main__':
    cmd=argparse.ArgumentParser()
    cmd.add_argument('tests',type=Path)
    cmd.add_argument('output',type=Path)
    args=cmd.parse_args()
    build(args.tests,args.output)
