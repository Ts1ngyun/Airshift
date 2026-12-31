"""Package a signed player with an allow-listed release resource tree.

No signing material, SDK, shell commands or editable simulation tables are
copied. The NSIS manifest and the portable ZIP use the exact same payload.
"""
from pathlib import Path
import argparse,hashlib,shutil,zipfile,subprocess as sp,re,sys,os
from deck_files import copy_deck
here=Path(__file__).resolve().parent
project=here.parents[1]
name='Airshift-0.2.16-Windows-x64'
def check(ok,message):
    if not ok:raise ValueError(message)
def digest(p):
    with p.open('rb') as f:
        h=hashlib.sha256()
        for data in iter(lambda:f.read(1024*1024),b''):h.update(data)
        return h.hexdigest()
def files(folder):
    paths=[]
    for p in folder.rglob('*'):
        rel=p.relative_to(folder)
        check(not p.is_symlink() and not any(i.startswith('.') for i in rel.parts),'unsupported entry '+str(rel))
        if not p.is_file():continue
        check(not re.search(r'[\x00-\x1f"$:*?<>|\\]',rel.as_posix()),'unsafe path')
        check(p.stat().st_size>0 and len(rel.as_posix())<160,'invalid payload file '+str(rel))
        paths.append(rel)
    check(len(paths)==len({str(p).casefold() for p in paths}),'Windows case collision')
    return sorted(paths,key=lambda p:p.as_posix())
def cp(src,dst):
    check(src.is_file() and not src.is_symlink(),src.name)
    dst.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(src,dst)
def copytree(src,dst,suffixes):
    for f in files(src):
        check(f.suffix.lower() in suffixes,'unexpected resource '+str(f))
        cp(src/f,dst/f)
def packaged_text(filename):
    # Relocate repository links to the root of the installed player.
    return ((here/filename).read_text('utf-8').replace('](../../','](')
            .replace('](Workshop-Windows.md)','](Workshop.md)')
            .replace('/LLVM-WinPlayer-LICENSE.txt)','/LLVM-MinGW-LICENSE.txt)'))
def docs(src,dst):
    original=(src/'Play-0216.txt').read_text('utf-8-sig').splitlines()
    check(len(original)>=220 and 'Mac' in original[4] and 'Mac' in original[211],'refresh player guide')
    updates={
        5:'Windows x64 试飞版，建议使用已更新的 Windows 10 或 11、支持 Direct3D 11 功能级别 11.0 的显卡和正式版显卡驱动。',
        6:'安装版从开始菜单打开。免安装版请先解压全部内容，再运行 Airshift.exe。请不要只复制 EXE，两个版本不要同时开。',
        7:'主程序由 Ts1ngyun 自签名，可能显示未知发布者。与交付清单核对 SHA-256。不要关闭系统防护或导入根证书。',
        16:'机库使用本地 WebView2，场景由 Direct3D 11 绘制。系统缺少 WebView2 Runtime 时显示原生菜单。新版机库和完整工坊需要微软提供的 WebView2 Runtime。训练无需外置引擎、浏览器标签页或 GitHub 登录。',
        24:original[23].replace('，也可把文件拖进机库',''),
        63:original[62].replace('，或直接把 ZIP 拖进机库',''),
        67:original[66].split('可沿用')[0]+'请安装工坊的当前地图版本。不会自动读取历史工程和其他系统的存档。',
        116:original[115].replace('⌘S 应用','Ctrl + S 保存。预览时滚轮改变视距，图案大小用缩放滑杆调整'),
        117:'M 地图工坊　可编辑已安装地图的部署，或从 Examples 文件夹打开霁岚机场.airmap。单击放点，拖动调整，滚轮缩放。保存并启用后进入自定义训练。',
        118:'可导入从 UE 导出的静态 FBX、GLB、glTF 和 OBJ。请将依赖放在模型文件夹内。无法直接读取 .umap 或 .uasset。详见 Workshop.md。',
        167:original[166].replace('Mac 低画质','低画质'),
        191:'Alt + Enter 切换窗口与无边框全屏。诊断机库问题时可使用 Airshift.exe --native-menu 打开原生菜单。',
        212:r'Windows　%LOCALAPPDATA%\Airshift\Native-0216',
        213:'安装版和免安装版共用一个存档目录，卸载保留配置、回放和工坊作品。旧平台文件请先备份，跨端回放兼容性仍待验收。',
        214:'启动记录保存在 startup.log。重启前请将需要反馈的记录另存，不要公开个人路径或账号信息。',
        215:original[214].replace('整个 0216 目录','整个 Native-0216 目录'),
    }
    for i,s in updates.items():original[i-1]=s
    (dst/'Play-Windows.txt').write_text('\n'.join(original)+'\n',encoding='utf-8-sig',newline='\r\n')
    (dst/'Workshop.md').write_text(packaged_text('Workshop-Windows.md'),encoding='utf-8',newline='\n')
    for n in ['LICENSE','DISCLAIMER.md','assets/THREE-LICENSE.txt','WorkshopCatalog.json']:cp(src/n,dst/n)
    notice=(src/'NOTICE.md').read_text('utf-8')
    notice=notice.replace('## 自有代码',packaged_text('Windows-Notice.md')+'\n'+'\n## 自有代码',1)
    notice=notice.replace('Mac 试飞版启动时','本版启动时').replace('Mac 地图工坊','地图工坊').replace('Mac 地图编辑器','地图编辑器')
    notice=notice.replace('当前 0.2.16 Mac 试飞版使用系统 Metal、WebKit 和 CryptoKit 框架，无需安装 Node.js、Electron 或 Three.js。本次没有发布 Windows 运行包。','本版运行无需 Node.js、Electron 或 Three.js。')
    notice=notice.replace('Windows 封包时还需保留引擎附带的 NOTICES.txt。macOS 试飞应用中的副本位于 Airshift.app/Contents/Resources。','使用虚幻引擎封包时另需保留引擎声明。本次独立 Windows 程序不包含该引擎。')
    (dst/'NOTICE.md').write_text(notice,encoding='utf-8')
def stage(a):
    src=a.resources;dst=a.payload
    dst.mkdir(parents=True,exist_ok=False)
    docs(src,dst)
    copytree(src/'Content',dst/'Content',{'.asdata','.grid','.txt','.png','.dat','.tga','.asmesh','.aspose','.jpg'})
    copytree(src/'LICENSES',dst/'LICENSES',{'.md','.txt','.csv'})
    for n,file in [('WebView2-LICENSE.txt',a.webview/'LICENSE.txt'),('WebView2-NOTICE.txt',a.webview/'NOTICE.txt'),
                   ('NSIS-COPYING.txt',a.nsis/'COPYING'),('LLVM-MinGW-LICENSE.txt',a.llvm/'LICENSE.TXT'),
                   ('libsodium-LICENSE.txt',a.sodium/'LICENSE.txt')]:
        cp(file,dst/'LICENSES'/n)
    copy_deck(src/'Deck',dst/'Deck')
    for n in ['地图/霁岚机场.airmap','地图/霁岚机场.json','地图/霁岚机场-镭射.json','涂装/027.png']:
        cp(project/'Examples'/n,dst/'Examples'/n)
    bins=sorted(a.shader.glob('*.cso'));check(len(bins)==33,'expected 33 compiled D3D shaders')
    for p in bins:
        data=p.read_bytes()
        check(data.startswith(b'DXBC') and int.from_bytes(data[24:28],'little')==len(data),'bad shader '+p.name)
        cp(p,dst/'Shaders'/p.name)
    dll=a.webview/'build/native/x64/WebView2Loader.dll'
    check(digest(dll)=='2f965e10aed3b356a408978a0e6d74eb86e3e722dd008fa9ad39f68884479e85','SDK loader changed')
    cp(dll,dst/dll.name)
    check(not (dst/'Content/Flight/panel.dat').exists(),'unexpected old panel')
    check({p.name for p in (dst/'Content/Flight').iterdir()}=={'Flight.asdata','audio.dat','coast.grid','gunnery.dat','impacts.dat','range.txt','Lighting','Models','Textures'},'unexpected flight data')
    cp(a.exe,dst/'Airshift.exe')
    paths=files(dst)
    for p in paths:
        check(p.suffix.lower() not in {'.pem','.key','.pfx','.p12','.h','.cpp','.py','.asdata.txt','.log','.flight','.cfg'},'private file')
    manifest=''.join(digest(dst/f)+'  '+f.as_posix()+'\n' for f in paths)
    (dst/'SHA256SUMS.txt').write_text(manifest,encoding='utf-8',newline='\n')
    print('Staged',len(paths)+1,'files',sum((dst/f).stat().st_size for f in files(dst)),'bytes',flush=True)
def portable(dst,where):
    paths=files(dst);output=where/(name+'-Portable.zip');temp=where/(name+'-Portable.partial')
    with zipfile.ZipFile(temp,'x',zipfile.ZIP_DEFLATED,compresslevel=7) as z:
        for rel in paths:z.write(dst/rel,(Path(name)/rel).as_posix())
    with zipfile.ZipFile(temp) as z:
        check(len(z.infolist())==len(paths),'ZIP item count')
        for rel in paths:
            n=(Path(name)/rel).as_posix()
            with z.open(n) as f:check(hashlib.sha256(f.read()).hexdigest()==digest(dst/rel),'ZIP readback '+n)
    temp.replace(output)
    print('ZIP readback verified',output.name,len(paths),digest(output),flush=True)
def installer(a):
    folder=a.installer;folder.mkdir(parents=True,exist_ok=False)
    dst=a.payload
    cp(here/'Setup.nsi',folder/'Setup.nsi');cp(project/'Build/Windows/Application.ico',folder/'Application.ico')
    note=(dst/'DISCLAIMER.md').read_text('utf-8')
    note=re.sub(r'\[([^]]+)\]\((https?://[^)]+)\)',r'\1  \2',note)
    note=re.sub(r'\[([^]]+)\]\(([^)]+)\)',r'\1（\2）',note)
    note=re.sub(r'^#+ ','',note,flags=re.M).replace('**','')
    note+='\n\n完整的 MIT、原创非商业许可和第三方声明见安装目录 LICENSE、NOTICE.md、DISCLAIMER.md 与 LICENSES 文件夹。'
    note+='\n\n'+(dst/'LICENSE').read_text('utf-8')
    (folder/'ReadFirst.txt').write_bytes(b'\xff\xfe'+note.replace('\n','\r\n').encode('utf-16-le'))
    ins=[];remove=[];dirs=set();parent=None
    paths=files(dst);size=0
    def target(p):return '$INSTDIR'+(('\\'+'\\'.join(p.parts)) if p.parts else '')
    for p in sorted(paths,key=lambda s:(s.parent.as_posix(),s.name)):
        src=(dst/p).resolve()
        if p.parent!=parent:
            parent=p.parent;ins.append('  SetOutPath "'+target(parent)+'"')
        check(not any(c in str(src) for c in '$"\r\n'),'unsafe source path')
        ins.append('  File "'+str(src)+'"')
        remove.append('  Delete "'+target(p)+'"')
        dirs.update(p.parents);size+=(src.stat().st_size+1023)//1024
    for d in sorted(dirs,key=lambda p:(-len(p.parts),p.as_posix())):
        if d.parts:remove.append('  RMDir "'+target(d)+'"')
    for filename,lines in [('payload.nsh',ins),('remove.nsh',remove)]:
        (folder/filename).write_text('\n'.join(lines)+'\n',encoding='utf-8',newline='\n')
    sp.run([a.makensis,'-V3','-DPYTHON='+sys.executable,'-DSIGN='+str(a.sign),
            '-DSIZEKB='+str(size+256),'-INPUTCHARSET','UTF8','Setup.nsi'],cwd=folder,check=True)
    sp.run([sys.executable,a.sign,folder/'Setup-unsigned.exe','setup',a.output/(name+'-Setup.exe')],check=True)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('job',choices=['stage','installer','portable'])
    for n in ['payload','output','exe','shader','resources','webview','sodium','llvm','nsis','sign','makensis','installer']:
        parser.add_argument('--'+n,type=lambda p:Path(p).resolve(),required=n in ('payload','output'))
    a=parser.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    if a.job=='stage':stage(a)
    if a.job=='installer':installer(a)
    if a.job=='portable':portable(a.payload,a.output)
