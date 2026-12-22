import {f35Instance} from './f35n.js'
import {viewerInstance} from './viewer-fleet.js'
import {Box3,Group,LoadingManager,Vector3} from 'three'
import {clone as cloneTree} from 'three/addons/utils/SkeletonUtils.js'
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js'

// The largest visual dimension of each built-in model, in scene units.
const size={scout:12.7,heavy:17.6,transport:33,jet:15,standard:11.45,runner:8.67,hauler:11.79,aa:9.2,tank:12.38,lightTank:9.88}
const pavement={standard:-2.35,runner:-2.35,hauler:-2.35,tank:-2.35,lightTank:-2.35,aa:-4}
const turn={'-Z':0,'+Z':Math.PI,'+X':Math.PI/2,'-X':-Math.PI/2}
const slots=new Map()
let revision=0
export const modelRevision=()=>revision
const maxBytes=20*1024*1024,maxFaces=200000
class ModelError extends Error{}
function check(ok,reason='请使用带内嵌数据的标准 GLB 2.0 文件。'){
 if(!ok)throw new ModelError(reason)
}

// Bound decoded pixels too. A small compressed texture need not be a small image.
function imagePixels(data,type){
 let w=0,h=0
 if(type==='image/png'&&data.getUint32(0)===0x89504e47){
  w=data.getUint32(16);h=data.getUint32(20)
 }else if(type==='image/jpeg'&&data.getUint16(0)===0xffd8){
  for(let i=2;i+9<data.byteLength;){
   if(data.getUint8(i++)!==255)break
   while(i<data.byteLength&&data.getUint8(i)===255)i++
   const tag=data.getUint8(i++),length=data.getUint16(i)
   if(length<2||tag===0xda)break
   if([0xc0,0xc1,0xc2].includes(tag)){
    h=data.getUint16(i+3);w=data.getUint16(i+5);break
   }
   i+=length
  }
 }
 check(w&&h&&w<=4096&&h<=4096,'纹理须为内嵌 PNG 或 JPEG，单边不超过 4096 像素。')
 return w*h
}

function inspect(buffer){
 const view=new DataView(buffer),u32=offset=>view.getUint32(offset,true)
 check(view.byteLength>=28&&view.byteLength<=maxBytes&&u32(0)===0x46546c67&&u32(4)===2&&u32(8)===view.byteLength)
 const length=u32(12),bin=28+length
 check(length<=2*1024*1024&&length%4===0&&bin<=view.byteLength&&u32(16)===0x4e4f534a)
 check(u32(bin-4)===0x004e4942&&bin+u32(bin-8)===view.byteLength)
 const json=JSON.parse(new TextDecoder().decode(new Uint8Array(buffer,20,length)),(key,v)=>{
  check(key!=='uri','不支持外链或 URI，请把所有数据嵌入 GLB 的二进制块。')
  check(!['__proto__','EXT_mesh_gpu_instancing','KHR_draco_mesh_compression','EXT_meshopt_compression'].includes(key),
   '请导出未压缩、无实例扩展的 GLB。')
  return v
 })
 check(json.asset?.version==='2.0'&&json.buffers?.length===1&&json.buffers[0].byteLength<=view.byteLength-bin)
 const {bufferViews,accessors,meshes,nodes,images=[]}=json
 check(nodes?.length<=2048&&meshes?.length<=512&&images.length<=32&&accessors?.length<=4096,'模型层级、网格或贴图数量过多。')
 let bytes=0,pixels=0
 for(const b of bufferViews){
  const offset=b.byteOffset??0
  check(b.buffer===0&&Number.isInteger(offset)&&offset>=0&&Number.isInteger(b.byteLength)&&b.byteLength>0&&
   offset+b.byteLength<=json.buffers[0].byteLength)
  bytes+=b.byteLength
 }
 check(bytes<=maxBytes*2)
 for(const image of images){
  const b=bufferViews[image.bufferView]
  check(b)
  pixels+=imagePixels(new DataView(buffer,bin+(b.byteOffset??0),b.byteLength),image.mimeType)
  check(pixels<=4096**2,'全部纹理合计最多约 1678 万像素。')
 }
 for(const a of accessors){
  check(Number.isInteger(a.count)&&a.count>0&&a.count<=maxFaces*3&&bufferViews[a.bufferView],
   '模型数据量过大或格式不受支持，最多 20 万个三角形。')
 }
 // Count every mesh instance. Require a finite scene tree before parsing.
 const visited=new Set()
 let faces=0,draws=0,vertices=0
 function visit(index,depth){
  check(Number.isInteger(index)&&nodes[index]&&!visited.has(index)&&depth<96)
  visited.add(index)
  const node=nodes[index]
  if(node.mesh!==undefined){
   for(const p of meshes[node.mesh].primitives){
    const position=accessors[p.attributes.POSITION],n=p.indices==null?position.count:accessors[p.indices].count
    const mode=p.mode??4
    check([4,5,6].includes(mode)&&n>=3&&position.type==='VEC3','请将网格导出为三角形。')
    faces+=mode===4?n/3:n-2
    vertices+=position.count
    check(++draws<=512&&faces<=maxFaces&&vertices<=maxFaces*3,'模型过于复杂，最多 20 万个三角形和 512 个网格批次。')
   }
  }
  for(const child of node.children||[])visit(child,depth+1)
 }
 for(const scene of json.scenes)for(const index of scene.nodes||[])visit(index,0)
 check(faces>0&&Number.isInteger(faces),'文件中没有有效的三角形网格。')
}

function release(group){
 if(!group)return
 group.removeFromParent()
 const resources=new Set()
 group.traverse(o=>{
  if(o.geometry)resources.add(o.geometry)
  if(o.skeleton)resources.add(o.skeleton)
  for(const material of [o.material].flat()){
   if(!material)continue
   resources.add(material)
   for(const value of Object.values(material))if(value?.isTexture)resources.add(value)
  }
 })
 for(const r of resources){
  r.dispose()
  if(r.isTexture)r.image?.close?.()
 }
}

async function decode(frame,file,heading){
 check(Object.hasOwn(size,frame)&&Object.hasOwn(turn,heading))
 check(/\.glb$/i.test(file.name),'请选择单个 .glb 文件。')
 check(file.size>0&&file.size<=maxBytes,'模型大小须在 20 MB 以内。')
 const buffer=await file.arrayBuffer()
 inspect(buffer)
 // Only GLTFLoader's temporary object URLs for embedded textures are needed.
 const manager=new LoadingManager()
 manager.setURLModifier(url=>{
  check(url.startsWith('blob:'),'禁止加载外部文件。')
  return url
 })
 let failed=false
 manager.onError=()=>{failed=true}
 const {scene}=await new GLTFLoader(manager).parseAsync(buffer,'')
 try{
  check(!failed,'模型包含无法读取的纹理。')
  scene.traverse(o=>{
   if(o.isLight)o.visible=false
   if(o.isMesh)o.castShadow=o.receiveShadow=true
  })
  const bounds=new Box3().setFromObject(scene,true)
  const longest=Math.max(...bounds.getSize(new Vector3()).toArray())
  check(Number.isFinite(longest)&&longest>0,'模型没有可显示的尺寸。')
  scene.position.sub(bounds.getCenter(new Vector3()))
  const group=new Group(),facing=new Group()
  facing.scale.setScalar(size[frame]/longest)
  if(Object.hasOwn(pavement,frame))facing.position.y=pavement[frame]+bounds.getSize(new Vector3()).y*facing.scale.y/2
  facing.rotation.y=turn[heading]
  facing.add(scene);group.add(facing)
  // Use the validated bytes, not a reference to the original disk file.
  return {group,facing,heading,name:file.name,file:new File([buffer],file.name,{type:'model/gltf-binary'}),animate(){}}
 }catch(error){release(scene);throw error}
}

// Persistence is opt-in per model. A newer selection or reset cancels
// an earlier decode, including one that came from a background restore.
export const localModel=frame=>slots.get(frame)?.model??null
export const localStatus=frame=>slots.get(frame)?.status||''
export const modelRemembered=frame=>!!slots.get(frame)?.remembered
let db,restoring
export const storageUnavailable=()=>db===null
async function storeModels(mode,operation){
 const tx=db.transaction('models',mode)
 const request=operation(tx.objectStore('models'))
 return new Promise((resolve,reject)=>{
  tx.oncomplete=()=>resolve(request.result)
  tx.onabort=()=>reject(tx.error)
 })
}
async function restore(){
 let records
 try{
  db=await new Promise((resolve,reject)=>{
   const open=indexedDB.open('airshift.models',1)
   open.onupgradeneeded=()=>open.result.createObjectStore('models',{keyPath:'frame'})
   open.onsuccess=()=>resolve(open.result)
   open.onerror=open.onblocked=()=>reject()
  })
  db.onversionchange=()=>{db.close();db=null}
  records=await storeModels('readonly',store=>store.getAll())
 }catch{db?.close();db=null;return}
 for(const {frame,file,heading} of records){
  if(!Object.hasOwn(size,frame)||slots.has(frame))continue
  try{await importLocalModel(frame,file,heading,true)}
  catch{/* Show the validation error for just this slot. */}
 }
}
export function restoreLocalModels(){
 return restoring??=restore()
}
export async function rememberLocalModel(frame,remember){
 const slot=slots.get(frame)
 if(!slot||remember&&!slot.model||!remember&&!slot.remembered)return
 const previous=slot.remembered,update=slot.update={}
 slot.remembered=remember
 slot.status=remember?'正在保存模型…':'正在删除保存的模型…'
 try{
  await restoreLocalModels()
  if(slots.get(frame)!==slot||slot.update!==update)return
  await storeModels('readwrite',store=>remember?
   store.put({frame,file:slot.model.file,heading:slot.model.heading}):store.delete(frame))
  if(slot.update===update)slot.status=''
 }catch{
  if(slot.update!==update)return
  slot.remembered=previous
  slot.status=!remember?'无法删除保存的模型，请检查浏览器存储权限后重试。':
   previous?'无法更新朝向，已保留之前的副本。':'无法保存模型，请检查浏览器本地存储权限或剩余空间。'
 }
}
function changed(frame){
 revision++
 if(typeof window!=='undefined')window.dispatchEvent(new CustomEvent('airshift:model',{detail:frame}))
}
export async function importLocalModel(frame,file,heading='-Z',restore=false){
 const current={model:localModel(frame),remembered:restore||modelRemembered(frame),status:'正在读取本地模型…'}
 slots.set(frame,current)
 let model
 try{model=await decode(frame,file,heading)}
 catch(e){
  if(slots.get(frame)!==current)return null
  current.status=e instanceof ModelError?e.message:'无法读取该模型，请检查 GLB 文件。'
  throw new ModelError(current.status)
 }
 if(slots.get(frame)!==current){release(model.group);return null}
 release(current.model?.group)
 current.model=model;current.status=''
 changed(frame)
 // A newly imported replacement always starts as session-only.
 if(!restore&&current.remembered)await rememberLocalModel(frame,false)
 return model
}
export function orientLocalModel(frame,heading){
 const model=localModel(frame)
 if(!model||!Object.hasOwn(turn,heading))return
 model.heading=heading;model.facing.rotation.y=turn[heading];changed(frame)
 if(modelRemembered(frame))return rememberLocalModel(frame,true)
}
export function clearLocalModel(frame){
 const previous=localModel(frame)
 release(previous?.group)
 slots.set(frame,{model:null,remembered:modelRemembered(frame)})
 changed(frame)
 return rememberLocalModel(frame,false)
}

// Transforms belong to individual scene actors. Geometry and materials are
// shared by the slot and released only once, when its file is replaced.
export function instanceFor(id,opt){
 if(id==='jet'&&opt.data210&&opt.modelDetail==='viewer')return f35Instance(opt)
 if(opt.modelDetail==='viewer')return viewerInstance(id,size[id],pavement[id])
 if(opt.modelDetail!=='local')return null
 const model=localModel(id)
 if(!model)return null
 const group=cloneTree(model.group)
 return {group,animate(){}}
}
