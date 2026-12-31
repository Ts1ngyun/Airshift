"""Bake the hangar deck with the game's own Metal asset renderer.
The original meshes, map and materials follow NOTICE.md. No network inputs.
Use after core_check.py. --from-dir reuses renders without touching the renderer.
"""
from pathlib import Path
import argparse, shutil, subprocess, sys, struct
root=Path(__file__).resolve().parents[2]
views=[
 'miniaturehigh','miniaturehighscout','miniaturehighheavy','miniaturehightransport',
 'postermediumswarmelitesquadfirstlowangletick759','postermediumcoastpursuit','postermediumblockcage',
 'postermediumbay','postermediumswarmeliterushtick855',
 'postermediumjet','postermediumscout','postermediumheavy',
 'posterhighpackstriketankmoving','posterhighpackcargoheavycliffrover','posterhighpackdefence',
 *[f'miniaturehighroster{i}' for i in range(6)],
]
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--from-dir',type=Path)
    parser.add_argument('--build-dir',type=Path,default=root/'Saved/Portable')
    parser.add_argument('--practice-only',action='store_true',help='Render just Deck12 through Deck20')
    args=parser.parse_args()
    first=12 if args.practice_only else 0
    src=args.from_dir or root/'Saved/Artwork'
    if not args.from_dir:
        subprocess.run([sys.executable,'-B',Path(__file__).with_name('preview.py'),'--build-dir',args.build_dir,
                        '--out',src,*views[first:]],check=True)
    for i,name in enumerate(views[first:],first):
        file=src/(name+'.png')
        raw=file.read_bytes()
        if raw[:4]!=b'\x89PNG' or struct.unpack('>II',raw[16:24])!=((440,176) if i<4 or i>=15 else (750,300)):
            sys.exit('Unexpected capture size '+name)
        shutil.copyfile(file,root/f'Content/Flight/Textures/Deck{i:02}.png')
    print('Packaged',len(views)-first,'native renders')
