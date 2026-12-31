"""Assemble the Windows WebView2 deck without mutating the macOS application."""
from pathlib import Path
import shutil,sys
here=Path(__file__).resolve().parent
def copy_deck(src,dest):
    if dest.exists():raise FileExistsError(dest)
    for p in src.rglob('*'):
        rel=p.relative_to(src)
        if p.is_symlink() or any(x.startswith('.') for x in rel.parts):raise ValueError(rel)
        if p.is_dir():continue
        if p.suffix.lower() not in ('.css','.js','.svg','.png','.html','.json'):raise ValueError(p.name)
        out=dest/rel;out.parent.mkdir(exist_ok=True,parents=True)
        shutil.copyfile(p,out)
    def edit(p,a,b):
        data=p.read_text('utf-8')
        if data.count(a)!=1:raise RuntimeError('Deck source changed: '+p.name)
        p.write_text(data.replace(a,b),encoding='utf-8',newline='\n')
    html=dest/'index.html'
    edit(html,'</head>','<link rel="stylesheet" href="src/studio.css">\n</head>')
    edit(html,'<script src="src/dom.js">','<script src="src/bridge.js"></script>\n<script src="src/dom.js">')
    edit(html,'<script src="src/app.js">','<script src="src/studio.js"></script>\n<script src="src/app.js">')
    edit(dest/'src/app.js','Mac deck','local desktop deck')
    edit(dest/'src/workshop.js','在访达中显示','打开所在文件夹')
    for file in ['bridge.js','studio.js','studio.css']:shutil.copyfile(here/file,dest/'src'/file)
if __name__=='__main__':copy_deck(*(Path(p) for p in sys.argv[1:]))
