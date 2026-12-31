"""Rebuild the desktop marks from the original vector drawing."""
from pathlib import Path
import tempfile,subprocess as sp,struct
here=Path(__file__).resolve().parent
project=here.parents[1]
def build():
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp);icons=root/'Airshift.iconset';icons.mkdir()
        sp.run(['clang++','-fobjc-arc','-std=c++20',here/'Badge.mm','-framework','AppKit','-o',root/'Draw'],check=True)
        sp.run([root/'Draw',icons],check=True)
        mac=project/'Build/Mac/Resources';mac.mkdir(parents=True,exist_ok=True)
        sp.run(['iconutil','-c','icns',icons,'-o',mac/'Airshift.icns'],check=True)
        win=project/'Build/Windows';win.mkdir(parents=True,exist_ok=True)
        frames=[(16,'16x16'),(32,'32x32'),(64,'32x32@2x'),(128,'128x128'),(256,'256x256')]
        header=struct.pack('<HHH',0,1,len(frames));blobs=b''
        for size,name in frames:
            b=(icons/('icon_'+name+'.png')).read_bytes()
            header+=struct.pack('<BBBBHHII',size%256,size%256,0,0,1,32,len(b),6+16*len(frames)+len(blobs))
            blobs+=b
        (win/'Application.ico').write_bytes(header+blobs)
if __name__=='__main__':build()
