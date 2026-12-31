"""Check the complete rigid meshes against independent Win64 camera telemetry.
No image is edited. Retains the original 0.2.1 pixel verdict in a separate column.
"""
import argparse
import csv
import json
import math
import struct
from datetime import datetime
from pathlib import Path

import numpy as np
from scipy.spatial.transform import Rotation
from measure_win64 import rows, read, sha, P

FILES=('jet','Viewer_scout','Viewer_heavy','Viewer_transport')
HEADER=struct.Struct('<32s32sII3f3f2f')

def hull(f):
    # Consume the runtime geometry, including exactly the body pieces
    # selected by FlightWorld.cpp. Do not fit a silhouette or estimate scale.
    data=f.read_bytes()
    magic,count=struct.unpack_from('<4sI',data)
    if magic!=b'ASM1':
        raise ValueError('mesh header')
    at=8
    points=[]
    for _ in range(count):
        name,_,nv,ni,*hinge=HEADER.unpack_from(data,at)
        name=name.rstrip(b'\0')
        at+=HEADER.size
        if name==b'body' or name.startswith(b'body_'):
            if any(hinge[-2:]):
                raise ValueError('unexpected actuator')
            points.append(np.frombuffer(data,'<f4',8*nv,at).reshape(nv,8)[:,:3].astype(float))
        at+=nv*32+ni*4
    if not points or at!=len(data):
        raise ValueError('rigid mesh')
    return np.vstack(points)

def block(rr,names):
    v=np.array([[float(r[k]) for k in names] for r in rr])
    if not np.isfinite(v).all():
        raise ValueError('Nonfinite pose')
    return v

def evaluate(z):
    folder=P/z['folder']
    frames=rows(folder/'frames.csv')
    ticks=rows(folder/'ticks.csv')
    if z['rate']!=60 or len(ticks)!=2*len(frames) or len(frames)!=600:
        raise ValueError('Expected 600 x 60 Hz, two 120 Hz steps per draw')
    # A 60 Hz capture has accumulator fraction 0. The interpolator presents
    # the previous sample. Cross-check its orientation independently.
    basis=ticks[::2]
    cam=Rotation.from_quat(block(frames,['q'+i for i in 'xyzw']))
    body=Rotation.from_quat(block(frames,['b'+i for i in 'xyzw']))
    prior=Rotation.from_quat(block(basis,['q'+i for i in 'xyzw']))
    if np.max((body.inv()*prior).magnitude())>1.e-7:
        raise ValueError('Unexpected render interpolation')
    delta=block(frames,['cam_'+i for i in 'xyz'])-block(basis,'xyz')
    arm=body.inv().apply(delta)
    matrix=(cam.inv()*body).as_matrix()
    width,height,vfov,x,y=block(frames,['w','h','vfov','off_x','off_y']).T
    focal=.5*height/np.tan(np.radians(vfov*.5))
    if np.ptp(width) or np.ptp(height) or np.ptp(vfov):
        raise ValueError('Changed lens in unzoomed fixed-size test')
    model=next((int(a.split('=')[1]) for a in z['args'] if a.startswith('-AirshiftCraft=')),0)
    name=FILES[model]+'.asmesh'
    asset=P/'Builds'/z['build']/'Windows/Airshift/Content/Flight/Models'/name
    if sha(asset)!=sha(P/'Content/Flight/Models'/name):
        raise ValueError('Runtime model mismatch')
    vertices=hull(asset)
    moving=[]
    radii=[]
    ideal=None
    boxes=[]
    s=z['silhouette']
    for n,r in enumerate(frames):
        # Camera space is forward/right/up. Evaluate every rigid vertex and
        # both axes before moving the entire image by the measured lens shift.
        raw=(vertices-arm[n])@matrix[n].T
        if np.min(raw[:,0])<=0:
            raise ValueError('Camera plane crossed')
        xy=raw[:,1:]/raw[:,:1]*focal[n]
        if ideal is None:
            ideal=xy
        moving.append(float(np.max(np.abs(xy-ideal))))
        radii.append(np.ptp(xy,axis=0))
        key=f'f{n:05d}.png'
        if key in s['frames']:
            pixel=xy*np.array([1,-1])+[width[n]*.5+x[n]*height[n],height[n]*(.5-y[n])]
            box=np.r_[pixel.min(axis=0),pixel.max(axis=0)]
            bounds=s['frames'][key]['bounds']
            seen=np.array(bounds)+.5
            boxes.append(float(np.max(np.abs(seen-box))))
    stats=dict(job=z['run'],plane=FILES[model],pixels=z['actual_sizes'][0],centered='-AirshiftCentered' in z['args'],
               frames=len(frames),snapshots=len(boxes),vertices=len(vertices),tests=len(frames)*len(vertices),
               mesh_sha256=sha(asset),frames_sha256=sha(folder/'frames.csv'),ticks_sha256=sha(folder/'ticks.csv'),
               fov_span_deg=float(np.ptp(vfov)),arm_drift_m=float(np.max(np.abs(arm-arm[0]))),
               offset_x_span_px=float(np.ptp(x*height)),offset_y_span_px=float(np.ptp(y*height)),
               vertex_delta_px=max(moving),width_delta_px=float(np.ptp(np.array(radii)[:,0])),
               height_delta_px=float(np.ptp(np.array(radii)[:,1])),raster_box_distance_px=max(boxes),
               outside_edge_px=s['outliers'][1],mask_width_span_px=s['width_span'],mask_height_span_px=s['height_span'],
               centroid_x_span_px=s['relative_x_span'],centroid_y_span_px=s['relative_y_span'],
               strict_mask_021=s['ok'],peak_isotropy_px=z['isotropy_px'],peak_reticle_px=z['max_delta_px'])
    stats['geometry_ok']=max(moving)<=1.e-7 and stats['fov_span_deg']==0 and z['isotropy_px']<=.1 and z['max_delta_px']<=.1
    return stats

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('runs',type=Path)
    a=cli.parse_args()
    out=P/'Saved/Restore/20261227/projection'/datetime.now().strftime('%H%M%S-%f')
    out.mkdir(parents=True)
    print(out,flush=True)
    stats=[evaluate(r) for r in read(a.runs) if 'silhouette' in r]
    if len(stats)!=12 or len({(r['plane'],r['pixels'],r['centered']) for r in stats})!=12:
        raise ValueError('Expected six matched pairs')
    for normal in stats:
        if normal['centered']:
            continue
        control=next(r for r in stats if r['centered'] and r['plane']==normal['plane'] and r['pixels']==normal['pixels'])
        if normal['ticks_sha256']!=control['ticks_sha256']:
            raise ValueError('Input trajectories differ')
    with (out/'rigid.csv').open('x',encoding='utf-8-sig',newline='') as stream:
        writer=csv.DictWriter(stream,fieldnames=list(stats[0]))
        writer.writeheader();writer.writerows(stats)
    report=dict(tool_sha256=sha(Path(__file__)),runs_sha256=sha(a.runs),samples=sum(s['tests'] for s in stats),
                frames=sum(s['frames'] for s in stats),snapshots=sum(s['snapshots'] for s in stats),
                max_vertex_delta_px=max(s['vertex_delta_px'] for s in stats),
                max_raster_box_distance_px=max(s['raster_box_distance_px'] for s in stats),
                max_arm_delta_m=max(s['arm_drift_m'] for s in stats),
                legacy_mask_failures=[s['job'] for s in stats if not s['strict_mask_021']],
                geometric_failures=[s['job'] for s in stats if not s['geometry_ok']],
                max_outside_edge_px=max(s['outside_edge_px'] for s in stats))
    (out/'report.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(report)
    if report['geometric_failures']:
        raise SystemExit('Geometry mismatch')

if __name__=='__main__':
    main()
