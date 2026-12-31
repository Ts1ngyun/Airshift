"""Frame-matched side by side from two independent, previously captured Win64 builds."""
from capture_reel import Take,ASS,event
from measure_win64 import P,available,read,rows,sha,quat_dist,euler
import numpy as np
import argparse
import subprocess
import wave
import av
import json
import re
import shutil


def gather(build):
    by_width={}
    for f in available(build):
        entry=read(f)
        if '-AirshiftCapture' in entry['arguments'] and '-AirshiftScenario=flight' in entry['arguments']:
            take=Take(f)
            by_width[take.size[0]]=take
    return by_width


def compare(before,after):
    if before.n!=after.n or before.start or after.start or before.size!=after.size:
        raise ValueError('Camera capture lengths or sizes changed')
    if not np.array_equal(before.sound,after.sound):
        raise ValueError('Soundtrack mismatch')
    pairs=list(zip(before.ticks,after.ticks,strict=True))
    compared=['tick','sim_s','x','y','vx','vy','vz','qw','qx','qy','qz','rpm','thrust','heat','mode','blend',
              'cool','toggle','seat','boost','hp','flare','damage','shots']
    for name in compared:
        if any(x[name]!=y[name] for x,y in pairs):
            raise ValueError('Different state curves '+name)
    dz=np.array([float(y['z'])-float(x['z']) for x,y in pairs])
    if np.ptp(dz)>1e-6:raise ValueError('Relative heights differ')
    for x,y in zip(before.rows,after.rows,strict=True):
        for name in 'sim_s bw bx by bz pitch yaw roll seat pilot look boost fire'.split():
            if x[name]!=y[name]:raise ValueError('Different frame state '+name)
    return dict(source_size=before.size,measured_ticks=len(pairs),same_columns=compared,
                altitude_delta_m=float(dz[0]),altitude_delta_variation_m=float(np.ptp(dz)),
                shots=[dict(run=a.run,ticks=sha(a.root/'ticks.csv'),input=sha(a.root/'frames.csv'),
                            pcm=sha(a.pcm)) for a in [before,after]],
                max_rot_delta_pre_cut_deg=[round(max(quat_dist(q) for q in a.rows[:34]),6) for a in [before,after]],
                frame_count=before.n)


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('name')
    ap.add_argument('--ffmpeg',default=shutil.which('ffmpeg'))
    opt=ap.parse_args()
    if not opt.ffmpeg or not re.fullmatch(r'[A-Za-z0-9_-]+',opt.name):ap.error('Choose ffmpeg and a new job name')
    dest=P/'Reports/Win64'/opt.name
    dest.mkdir(parents=True)
    old,new=gather('Airshift-0.1.0'),gather('Airshift-0.2.0')
    args=[opt.ffmpeg,'-hide_banner','-nostdin','-n','-filter_complex_threads','3']
    filters=[]
    subs=ASS.replace('PlayResX: 1920','PlayResX: 3840').replace('PlayResY: 1200','PlayResY: 1300')
    for a,b in [('YaHei,40','YaHei,56'),('YaHei,27','YaHei,41'),('YaHei,33','YaHei,49'),('YaHei,29','YaHei,46')]:
        subs=subs.replace(a,b)
    records=[]
    n=0
    pcm=[]
    for part,w in enumerate((1920,2520)):
        before,after=old[w],new[w]
        records.append(compare(before,after))
        pcm.append(after.sound)
        last=n+before.n
        for j,take in enumerate((before,after)):
            idx=part*2+j
            x=j*1920
            args+=['-threads','2','-framerate','30','-i',str(take.root/'f%05d.png')]
            filters.append(f'[{idx}:v]scale=1920:-2:flags=lanczos,setsar=1,pad=1920:1300:0:(1080-ih)/2:color=0x081822,setpts=PTS-STARTPTS[v{idx}]')
            subs+=event(n,last,'Accent' if j else 'Main',x+64,1142,
                        ('0.1.0    /    海崖矿区','0.2.0    /    霜湾群岛')[j])
            for i,r in enumerate(take.rows):
                t=n+i
                phase=('机内' if r['pilot']=='1' else '自由观察' if r['look']=='1' else
                       '越肩' if float(r['zoom'])>.01 else '跟随')
                angle=quat_dist(r)
                degree=0. if angle<.005 else angle
                subs+=event(t,t+1,'Right',x+1856,1143,
                            f'垂直视场  {float(r["vfov"]):.1f}°          镜头与机身夹角  {degree:.2f}°')
                bank,pitch=euler(r)
                subs+=event(t,t+1,'Info',x+65,1231,
                    f'{"16∶9" if part==0 else "21∶9"}     ·     {phase}     ·     横滚  {bank:+.1f}°     ·     俯仰  {pitch:+.1f}°')
                subs+=event(t,t+1,'Right',x+1856,1230,
                    f'{float(r["speed"])*3.6:.0f} km/h          {float(r["sim_s"]):.2f} s')
        filters.append(f'[v{part*2}][v{part*2+1}]hstack=inputs=2:shortest=1[ab{part}]')
        n=last
    full=np.concatenate(pcm)
    if len(full)!=n*1600:raise ValueError('Sample duration')
    with wave.open(str(dest/'compare.wav'),'wb') as out:
        out.setnchannels(2);out.setframerate(48000);out.setsampwidth(2);out.writeframes(full.tobytes())
    with wave.open(str(dest/'compare.wav'),'rb') as s:
        decoded=np.frombuffer(s.readframes(s.getnframes()),'<i2').reshape(-1,2)
        if not np.array_equal(decoded,full):raise ValueError('PCM checksum')
    (dest/'compare.ass').write_text(subs,encoding='utf-8-sig')
    filters.append('[ab0][ab1]concat=n=2:v=1:a=0,drawbox=0:1080:1920:4:0x9db7bf:t=fill,'+
        'drawbox=1920:1080:1920:4:0x72eed5:t=fill,drawbox=1919:0:2:1300:0x233e47:t=fill,ass=compare.ass,format=yuv420p[film]')
    args+=['-i','compare.wav','-filter_complex',';'.join(filters),'-map','[film]','-map','4:a','-r','30',
           '-fps_mode','cfr','-c:v','libx264','-threads','4','-preset','fast','-crf','16','-pix_fmt','yuv420p',
           '-c:a','aac','-b:a','192k','-movflags','+faststart','-metadata','artist=Ts1ngyun','compare.mp4']
    with (dest/'encode.log').open('wb') as log:subprocess.run(args,cwd=dest,stdout=log,stderr=subprocess.STDOUT,check=True)
    final=dest/'compare.mp4'
    with av.open(str(final)) as mf:
        vs=mf.streams.video[0]
        if (vs.width,vs.height,vs.average_rate)!=(3840,1300,30) or sum(1 for _ in mf.decode(video=0))!=n:
            raise ValueError('Video timing')
    with av.open(str(final)) as mf:
        sound=np.concatenate([a.to_ndarray() for a in mf.decode(audio=0)],axis=1)
    if abs(sound.shape[1]-len(full))>1024 or np.abs(sound).max()>=1:raise ValueError('Audio mismatch')
    size=min(sound.shape[1],len(full))
    corr=[float(np.corrcoef(sound[i,:size],full[:size,i])[0,1]) for i in (0,1)]
    if min(corr)<.94:raise ValueError('Audio differs')
    meta=dict(clip='compare.mp4',frames=n,duration=n/30,sha256=sha(final),sources=records,aac_correlation=corr,
              peak=float(np.abs(sound).max()),pcm_rms=float(np.sqrt(np.mean(decoded.astype('f')**2))))
    (dest/'compare.json').write_text(json.dumps(meta,indent=2),encoding='utf8')
    print('PASS',final,meta['duration'],corr)

if __name__=='__main__':main()
