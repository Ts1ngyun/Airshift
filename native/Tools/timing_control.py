"""Stage an isolated 0.2.0 editor control with only the archived timing probes added."""
from measure_win64 import P,read,sha
import json
import shutil
import argparse
import difflib


def stage(check):
    versions=P/'Saved/Versions'
    clean=versions/'Airshift-0.2.0'
    probes=versions/'Timing-0.2.0'
    dest=versions/'Control020'
    metadata=read(P/'Builds'/clean.name/'project-checksums.json')
    original=metadata['files']
    changes={'Source/Airshift/'+n for n in ('FlightAudit.cpp','FlightInputChecks.cpp','FlightRun.h')}
    if not changes<=original.keys() or sha(probes/'FlightRun.cpp')!=original['Source/Airshift/FlightRun.cpp']:
        raise ValueError('The actual input and display loop must remain unchanged')
    if not check:dest.mkdir()
    diff=[]
    inventory={}
    for key,digest in sorted(original.items()):
        source=clean/key
        if not source.is_file() or sha(source)!=digest:raise ValueError(key)
        if key in changes:
            newer=probes/source.name
            diff.extend(difflib.unified_diff(source.read_text('utf8').splitlines(True),
                        newer.read_text('utf8').splitlines(True),fromfile=key,tofile=key))
            source=newer
        target=dest/key
        if not target.resolve().is_relative_to(dest):raise ValueError(key)
        if not check:
            target.parent.mkdir(exist_ok=True,parents=True)
            shutil.copyfile(source,target)
        if sha(source)!=sha(target):raise ValueError(key)
        inventory[key]=sha(target)
    # Reuse only local derived shader data. The test project and the packaged
    # program keep their own Binaries, Intermediate and Saved directories.
    where=dest/'Tools/UE.ps1'
    raw=where.read_text(encoding='utf8')
    cache=str(P/'Saved/Zen')
    launcher=raw.replace(r'"$P\Saved\Zen"',"'"+cache+"'")
    if launcher==raw:raise ValueError('Local cache path not found')
    for name,text in [('Tools/Control.ps1',launcher),('probes.diff',''.join(diff)),('inventory.json',json.dumps(inventory,indent=2))]:
        path=dest/name
        if check:
            if path.read_text(encoding='utf8')!=text:raise ValueError(name)
        else:
            with path.open('x',encoding='utf8') as f:f.write(text)
    print('PASS',len(original)-len(changes),'identical files,',len(changes),'probe files',dest)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    stage(parser.parse_args().check)
