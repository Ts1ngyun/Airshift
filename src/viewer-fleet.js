// Offline derivatives of the supplied Viewer fleet. Create only the models
// that occur in the current session, sharing geometry and maps across actors.
import * as T from 'three'
import {driveExhaust} from './jet-effects.js'
import {airframeFinish} from './paintwork.js'
import {inflateSync} from 'three/addons/libs/fflate.module.js'
import fleet from '../assets/fleet.json' with {type:'json'}
import {tiltPod,swivel} from './airframes.js'
import {paint,rod,batch} from './models.js'

const templates=new Map(),maps=new Map()
export function geometry({count,faces,data}){
 const bytes=inflateSync(Uint8Array.from(atob(data),c=>c.charCodeAt(0)))
 const Index=count>=65536?Uint32Array:Uint16Array
 const indices=new Index(bytes.buffer,bytes.byteOffset,faces*3)
 const xyz=new Int16Array(bytes.buffer,bytes.byteOffset+indices.byteLength,count*3)
 const uv=new Uint16Array(bytes.buffer,xyz.byteOffset+xyz.byteLength,count*2)
 const normals=new Int8Array(bytes.buffer,uv.byteOffset+uv.byteLength,count*3)
 const g=new T.BufferGeometry()
 g.setIndex(new T.BufferAttribute(indices,1))
 g.setAttribute('position',new T.BufferAttribute(Float32Array.from(xyz,x=>x/2048),3))
 g.setAttribute('normal',new T.BufferAttribute(normals,3,true))
 g.setAttribute('uv',new T.Float16BufferAttribute(uv,2))
 return g
}
function material({map,glass}){
 if(glass)return new T.MeshPhongMaterial({color:0x46768c,specular:0xcbeeff,shininess:65,
  transparent:true,opacity:.46,depthWrite:false,side:T.DoubleSide,forceSinglePass:true})
 if(map<0||typeof document==='undefined')return paint(0x5e707a)
 if(!maps.has(map)){
  const tex=new T.TextureLoader().load('data:image/webp;base64,'+fleet.textures[map])
  tex.flipY=false;tex.colorSpace=T.SRGBColorSpace
  tex.wrapS=tex.wrapT=T.RepeatWrapping;tex.anisotropy=4
  maps.set(map,new T.MeshPhongMaterial({map:tex,specular:0x283339,shininess:18}))
 }
 return maps.get(map)
}
function template(id,size,roadY){
 const root=new T.Group(),shell=new T.Group(),pose=new T.Group()
 root.name='viewer:'+id
 root.add(pose);pose.add(shell)
 for(const batch of fleet.frames[id].parts){
  const paintLayer=material(batch)
  const m=new T.Mesh(geometry(batch),roadY==null?airframeFinish(paintLayer,id==='jet'):paintLayer)
  m.castShadow=m.receiveShadow=!batch.glass
  if(batch.joint!=='body'){
   m.name=batch.joint
   m.position.fromArray(batch.pivot)
   m.geometry.translate(...batch.pivot.map(x=>-x))
  }
  shell.add(m)
 }
 // The viewer faces +X, the Airshift camera and local model slots face -Z.
 shell.rotation.y=Math.PI/2
 const bounds=new T.Box3().setFromObject(shell,true)
 const dim=bounds.getSize(new T.Vector3())
 // These art packs use different rotor diameters. Match the fuselage
 // and tail to the original gameplay pose rather than scaling by blade span.
 const scale=({scout:1.38,heavy:.94,transport:1.41})[id]??size/Math.max(dim.x,dim.z)
 pose.scale.setScalar(scale)
 const offset=bounds.getCenter(new T.Vector3()).negate()
 if(roadY!=null)offset.y=roadY/scale-bounds.min.y
 // Keep the cabin close to the flight origin instead of centering on the tail.
 if(id==='scout'){
  offset.set(0,-1.41,.36)
  // The two animated hubs sit on the original sockets. Use a short
  // bearing at the seam, never a second mast above the fuselage.
  const trim=paint(0x53544e),fittings=new T.Group()
  rod(fittings,trim,[.4,2.475,0],[.4,2.58,0],.055)
  rod(fittings,trim,[-4.305,1.49,-.128],[-4.305,1.49,-.215],.031)
  for(const d of [-1,1]){
   rod(fittings,trim,[.37,1.54,d*.61],[.46,.69,d*1.14],.039)
   rod(fittings,trim,[.27,.65,d*.72],[.4,.65,d*1.5],.063)
  }
  shell.add(batch(fittings))
 }
 if(id==='heavy')offset.set(0,-1.98,-.38)
 if(id==='transport')offset.set(0,-2.75,-1.62)
 shell.position.copy(offset)
 // The supplied transport includes the wing but has no animated engine pods.
 // Adapt the two AIRSHIFT nacelles to the attachment points on this wing.
 if(id==='transport'){
  for(const d of [-1,1]){
   const {pivot,prop}=tiltPod('high',d,true)
   pivot.name='pod'+d;prop.name='blade'+d
   pivot.position.set(6.66*d,4.34,-.47).add(offset)
   pose.add(pivot)
  }
 }
 if(id==='jet'){
  const {group,plume}=swivel(0,paint(0x666e76),paint(0x232b2e),'high')
  group.position.set(0,1.72,6.03).add(offset)
  group.name='exhaust';plume.name='plume'
  pose.add(group)
 }
 return root
}
export function viewerInstance(id,size,roadY){
 if(!Object.hasOwn(fleet.frames,id))return null
 if(!templates.has(id))templates.set(id,template(id,size,roadY))
 const group=templates.get(id).clone()
 const find=name=>group.getObjectByName(name)
 const rotor=find('rotor'),tail=find('tail'),exhaust=find('exhaust'),plume=find('plume')
 const pods=id==='transport'?[-1,1].map(d=>({pod:find('pod'+d),blade:find('blade'+d),d})):[]
 if(plume)plume.material=plume.material.clone()
 return {group,animate(s){
  const {time,vtolBlend}=s
  if(rotor)rotor.rotation.y=time*28
  if(tail)tail.rotation.z=time*41
  for(const {pod,blade,d} of pods){
   pod.rotation.x=(vtolBlend??1)*Math.PI/2
   blade.rotation.y=d*(s.rotorMotion?.blade??time*31)
  }
  if(exhaust){
   exhaust.rotation.x=(vtolBlend??0)*Math.PI/2
   driveExhaust(plume,s)
  }
 }}
}
