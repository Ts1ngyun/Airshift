"""Separate a stopped simulation from an offline mixer that continues through the debrief."""
import argparse
import hashlib
import json
from datetime import datetime
from pathlib import Path
import wave
import numpy as np

P=Path(__file__).resolve().parents[2]
def sha(f):
    with f.open("rb") as stream:
        return hashlib.file_digest(stream,'sha256').hexdigest()

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('runs',type=Path)
    args=ap.parse_args()
    now=datetime.now()
    target=P/'Saved/Restore'/now.strftime('%Y%m%d')/'ordnance'/now.strftime('termination-%H%M%S-%f')
    target.mkdir(parents=True)
    print(target)
    result=[]
    for item in json.loads(args.runs.read_text('utf-8-sig')):
        event=item['deaths'][0]
        assert item['scenario']=='stinger' and event[1]==12 and item['hp']==0 and not item['runtime_errors']
        assert item['ticks']==round(120*event[0])
        directory=P/item['folder']
        tallies=item['master']
        wav=directory/'master.wav'
        pcm=directory/'stereo-s16le-48000.pcm'
        assert sha(wav)==tallies['sha256'] and sha(pcm)==item['pcm']['sha256']
        with wave.open(str(wav),'rb') as source:
            assert (source.getframerate(),source.getnchannels(),source.getsampwidth())==(48000,2,2)
            raw=np.frombuffer(source.readframes(source.getnframes()),'<i2').reshape(-1,2)
        sample=np.fromfile(pcm,'<i2').reshape(-1,2)
        assert len(sample)==400*item['ticks']==tallies['input_frames']
        expected=round(item['render_frames']*48000/item['rate'])
        lag=tallies['offset_frames']
        assert lag>=0 and lag+len(sample)<len(raw)
        # Neither recording is changed. Report the end of the actual nonzero output
        # and the independent wall-clock and simulation lengths, as recorded.
        last=int(np.flatnonzero(raw.any(axis=1))[-1])
        tail=raw[lag+len(sample):].astype('float64')
        corr=[float(np.corrcoef(raw[lag:lag+len(sample),c],sample[:,c])[0,1]) for c in range(2)]
        entry=dict(job=item['run'],seconds_to_death=event[0],simulation_frames=len(sample),expected_mixer_frames=expected,
            recorded_frames=len(raw),lag=lag,last_nonzero=last,tail_frames=len(tail),peak_after_input=float(abs(tail).max()),
            tail_rms=float(np.sqrt(np.mean(tail*tail))),corr=corr,exact_silence_seconds=(len(raw)-last-1)/48000,
            original_duration_ok=abs(len(sample)-len(raw))<=1024,original_pass=tallies['ok'],
            duration_matches_render=abs(len(raw)-expected)<=1024,active_correlated=min(corr)>.96)
        result.append(entry)
        print(entry)
    (target/'report.json').write_text(json.dumps(dict(data=sha(args.runs),tool=sha(Path(__file__)),observations=result),
        indent=2),encoding='utf8')
    if len(result)!=3 or any(not (r['duration_matches_render'] and r['active_correlated']) for r in result):
        raise SystemExit(1)
if __name__=='__main__': main()
