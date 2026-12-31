"""Produce original, small map-loader fixtures in a new temporary directory."""
from pathlib import Path
import base64,json,math,os,struct,sys,zlib
where=Path(sys.argv[1]).resolve()
where.mkdir(parents=True,exist_ok=False)
def text(file,content):
    (where/file).write_text(content,encoding="utf-8")
def chunk(tag,data):
    return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',2,2,8,2,0,0,0))
png+=chunk(b'IDAT',zlib.compress(bytes.fromhex('00 ff0000 00ff00 00 0000ff ffffff')))+chunk(b'IEND',b'')
(where/'着色.png').write_bytes(png)
text('场地.mtl','newmtl Coast\nKd 1 1 1\nmap_Kd 着色.png\n')
obj='''mtllib 场地.mtl
o Apron
usemtl Coast
v 0 0 0
v 300 0 0
v 300 80 10
v 0 80 10
vt 0 0
vt 1 0
vt 1 1
vt 0 1
f 1/1 2/2 3/3 4/4
'''
text('场地.obj',obj)
text('flat.obj',obj.split('usemtl Coast\n')[1].replace("80 10","80 0"))
text('traversal.obj',obj.replace('mtllib 场地.mtl','mtllib ../never.mtl'))
text('invalid.obj','nothing\n')
parts=[]
def add(data):
    offset=sum(len(d[0]) for d in parts)
    parts.append((data+b'\0'*(-len(data)%4),{'buffer':0,'byteOffset':offset,'byteLength':len(data)}))
    return len(parts)-1
add(struct.pack('<12f',0,0,0,300,0,0,300,10,-80,0,10,-80))
add(struct.pack('<6H',0,1,2,0,2,3))
add(struct.pack('<8f',0,1,1,1,1,0,0,0));add(png)
binary=b''.join(d[0] for d in parts)
obj={'asset':{'version':'2.0'},'scene':0,'scenes':[{'nodes':[0]}],
     'nodes':[{'children':[1],'translation':[12,45,67]},{'mesh':0,'scale':[1,1,1]}],
     'meshes':[{'primitives':[{'material':0,'attributes':{'POSITION':0,'TEXCOORD_0':2},'indices':1}]}],
     'materials':[{'pbrMetallicRoughness':{'baseColorTexture':{'index':0}}}],'textures':[{'source':0}],
     'bufferViews':[x[1] for x in parts],'images':[{'mimeType':'image/png','bufferView':3}],
     'accessors':[{'componentType':c,'type':t,'count':n,'bufferView':i} for i,(c,t,n) in enumerate(
            [(5126,'VEC3',4),(5123,'SCALAR',6),(5126,'VEC2',4)])],
     'buffers':[{'byteLength':len(binary)}]}
js=json.dumps(obj).encode()
js+=b' '*(-len(js)%4)
glb=struct.pack('<4sIII4s',b'glTF',2,28+len(js)+len(binary),len(js),b'JSON')+js+struct.pack('<I4s',len(binary),b'BIN\0')+binary
(where/'场地.glb').write_bytes(glb)
(where/'bad.glb').write_bytes(glb[:-4])
(where/'mesh.bin').write_bytes(binary)
def ref(name,data):
    obj['buffers'][0]['uri']=data
    text(name,json.dumps(obj))
ref('场地.gltf','mesh.bin')
ref('inline.gltf','data:application/octet-stream;base64,'+base64.b64encode(binary).decode())
ref('escape.gltf','..%2Fmesh.bin')
ref('url.gltf','https://example.invalid/test.bin')
os.symlink(where/'mesh.bin',where/'alias.bin')
ref('alias.gltf','alias.bin')
obj['accessors'][1]['byteOffset']=200
ref('overflow.gltf','mesh.bin')
del obj['accessors'][1]['byteOffset']
obj['nodes'][1]['children']=[0]
ref('cycle.gltf','mesh.bin')
