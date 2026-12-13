// Run from the project root. Only needed to replace the included, baked vehicle art.
import {readFileSync,writeFileSync} from 'node:fs'
import {join} from 'node:path'
import {deflateRawSync} from 'node:zlib'
import assert from 'node:assert/strict'
import * as T from 'three'
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js'
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js'
import {MeshoptSimplifier as reduce} from 'meshoptimizer'
import sharp from 'sharp'
const root=process.argv[2]||'../delta-force-vehicle-viewer/docs'
const read=p=>readFileSync(join(root,p))
const {vehicles,generated}=JSON.parse(read('data/vehicles.json'))
const manifest=JSON.parse(read('models.manifest.json'))
const folders={scout:'LittleBird',heavy:'AH_64E',jet:'F35N',transport:'Tiltrotor',
 standard:'LSOV',runner:'ORV',hauler:'LAV25',aa:'LAVAD',tank:'TankM1',lightTank:'Tank_GTQ35'}
const entries=new Map()
function bytes(url){
 if(!entries.has(url)){
  const archive=manifest[url]
  assert.match(archive||'',/^models[.a-z]+\.mfpk$/,url)
  const data=read(archive)
  assert.equal(data.toString('ascii',0,4),'MFPK')
  const n=data.readUInt32LE(12),index=JSON.parse(data.toString('utf8',16,16+n))
  let start=16+((n+3)&~3)
  for(const e of index.entries){
   assert(e.size>0&&start+e.size<=data.length)
   entries.set(e.name,data.subarray(start,start+e.size))
   start+=(e.size+3)&~3
  }
 }
 assert(entries.has(url),url)
 return entries.get(url)
}
const vector=([x,y,z])=>new T.Vector3(x,z,y).multiplyScalar(.01)
const placement=({loc,quat=[0,0,0,1],scale=[1,1,1]})=>new T.Matrix4().compose(vector(loc),new T.Quaternion(...quat),new T.Vector3(...scale))
const loader=new GLTFLoader()
loader.manager=new T.LoadingManager().setURLModifier(()=>{throw Error('Only self-contained mesh data is supported')})
await reduce.ready
// Remove unused attributes, preserve the base UVs and normals, and compact
// the index before merging equal paint batches. Rotor pivots remain separate.
function trim(source,ratio){
 const {position,normal,uv}=source.attributes
 let idx=new Uint32Array(source.index.array)
 if(idx.length>450&&ratio<1){
  const coords=position.isInterleavedBufferAttribute?Float32Array.from({length:position.count*3},(_,i)=>position.getComponent(Math.floor(i/3),i%3)):position.array
  const [smaller]=reduce.simplify(idx,coords,3,Math.floor(idx.length/3*ratio)*3,.012)
  if(smaller.length)idx=smaller
 }
 const [map,count]=reduce.compactMesh(idx)
 const g=new T.BufferGeometry()
 g.setIndex(new T.BufferAttribute(idx,1))
 for(const [key,a] of Object.entries({position,normal,uv})){
  const dim=key==='uv'?2:3
  const arr=new Float32Array(dim*count)
  if(a)for(let i=0;i<map.length;i++)if(map[i]<count){
   for(let k=0;k<dim;k++)arr[map[i]*dim+k]=a.getComponent(i,k)
  }
  g.setAttribute(key,new T.BufferAttribute(arr,dim))
 }
 return g
}
// Pack centimetre-scale game meshes with sub-millimetre position steps.
// Attributes are separate for better compression. Each batch decodes on demand.
function encode(list){
 const g=mergeGeometries(list),{position:p,normal:n,uv}=g.attributes
 const count=p.count,wide=count>=65536
 const xyz=new Int16Array(count*3),norm=new Int8Array(count*3),st=new Uint16Array(count*2)
 for(let i=0;i<xyz.length;i++){
  const q=Math.round(p.array[i]*2048)
  assert(Math.abs(q)<=32767,'geometry out of bounds: '+q)
  xyz[i]=q
  norm[i]=Math.round(Math.max(-1,Math.min(1,n.array[i]))*127)
 }
 for(let i=0;i<st.length;i++)st[i]=T.DataUtils.toHalfFloat(uv.array[i])
 const indices=wide?new Uint32Array(g.index.array):new Uint16Array(g.index.array)
 const chunks=[indices,xyz,st,norm].map(a=>Buffer.from(a.buffer))
 return {count,faces:indices.length/3,data:deflateRawSync(Buffer.concat(chunks),{level:9}).toString('base64')}
}
const textures=[],textureSlots=new Map()
async function texture(url,air){
 if(textureSlots.has(url))return textureSlots.get(url)
 const max=air?1536:768
 const webp=await sharp(bytes(url)).resize(max,max,{fit:'inside',withoutEnlargement:true}).webp({quality:air?87:81}).toBuffer()
 const slot=textures.push(webp.toString('base64'))-1
 textureSlots.set(url,slot)
 return slot
}
// This particular export lists detached parts in an inspection pose.
// Seat them on the visible sockets of the supplied MH-33D mesh. Both the
// vertices and the animated pivot have to use the corrected translation.
function fitScout(part){
 const [x,y,z]=part.loc
 if(part.name==='LittleBird_propeller_3P')return {...part,loc:[40,0,254]}
 if(part.name==='LittleBird_propeller02_3P')return {...part,loc:[-430.5,-17,149]}
 if(/weapon/i.test(part.name))return {...part,loc:[x,y,z-109]}
 if(/Scanning_Body/i.test(part.name))return {...part,loc:[x+25,y,z-63]}
 return part
}
const frames={}
for(const [id,folder] of Object.entries(folders)){
 const v=vehicles.find(v=>v.folder===folder)
 const active=new Set(v.weaponSlots?.flatMap(s=>(s.options.find(o=>o.default)||s.options[0])?.parts||[]))
 const air=['scout','heavy','jet','transport'].includes(id)
 const batches=new Map()
 let original=0
 async function add(p,transforms,ratio){
  let obj
  if(p.primitive==='cylinder'){
   obj=new T.Mesh(new T.CylinderGeometry(p.radius,p.radius,p.height,12),new T.MeshBasicMaterial())
  }else{
   const b=bytes(p.url)
   obj=(await loader.parseAsync(b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),'')).scene
  }
  obj.updateMatrixWorld(true)
  const joint=/propeller/i.test(p.name)?(/propeller_?02/i.test(p.name)?'tail':'rotor'):'body'
  const pivot=joint==='body'?[0,0,0]:vector(p.loc).toArray()
  const meshes=[]
  obj.traverse(m=>{if(m.isMesh)meshes.push(m)})
  for(const mesh of meshes){
   const name=mesh.material.name,url=p.materials?.[name]
   const glass=/glass|window/i.test(name)
   const map=url&&!glass?await texture(url,air):-1
   const key=[joint,map,glass].join('/')
   if(!batches.has(key))batches.set(key,{joint,pivot,map,glass,list:[]})
   const simple=trim(mesh.geometry,ratio)
   for(const t of transforms){
    const g=simple.clone().applyMatrix4(mesh.matrixWorld).applyMatrix4(t)
    if(t.determinant()<0){
     const ix=g.index.array
     for(let i=0;i<ix.length;i+=3)[ix[i],ix[i+1]]=[ix[i+1],ix[i]]
    }
    original+=mesh.geometry.index.count/3
    batches.get(key).list.push(g)
   }
  }
 }
 for(const part of v.modelParts){
  if(part.unplaced||part.slotId&&!active.has(part.name))continue
  if(id==='transport'&&part.name.includes('weappon'))continue
  if(id==='scout'&&part.name==='LittleBird_Mast')continue
  const posed=id==='scout'?fitScout(part):part
  await add(posed,[placement(posed)],air?(/1P|Weapon|propeller/i.test(part.name)?.43:.82):.32)
 }
 for(const w of v.modelWheels)await add(w,w.transforms.map(placement),.25)
 for(const t of v.modelTracks){
  const curve=new T.CatmullRomCurve3(t.points.map(a=>vector(a).add(vector(t.loc))),false,'catmullrom')
  const count=Math.min(200,Math.round(curve.getLength()*100/t.size))
  const transforms=Array.from({length:count},(_,i)=>{
   const a=i/(count-1),dir=curve.getTangentAt(a)
   return new T.Matrix4().makeRotationZ(Math.atan2(dir.y,dir.x)).setPosition(curve.getPointAt(a))
  })
  await add(t,transforms,.1)
 }
 const parts=[...batches.values()].map(({list,...spec})=>({...spec,...encode(list)}))
 frames[id]={folder,parts}
 console.log(id,original,'->',parts.reduce((n,g)=>n+g.faces,0),'faces',parts.length,'batches')
}
writeFileSync(process.argv[3]||'assets/fleet.json',JSON.stringify({generated,frames,textures}))
