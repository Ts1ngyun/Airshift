import art from '../assets/seats213.json' with {type:'json'}
import {attackDisplay} from './attack-display.js'
import * as T from 'three'
import cabins from '../assets/cabins.json' with {type:'json'}
import fleet from '../assets/fleet.json' with {type:'json'}
import {geometry} from './viewer-fleet.js'
import {primaryAlert} from './alert-state.js'
import {enhanced} from './client212.js'

export const rotorCabinActive=s=>enhanced(s.opt)&&s.opt.modelDetail==='viewer'&&
 (s.airframe==='scout'||s.airframe==='transport'||s.airframe==='heavy')&&s.pilot&&!s.rear&&!s.overview&&s.opt.cockpit!==false

function load(data){
 const tex=new T.TextureLoader().load('data:image/webp;base64,'+data)
 tex.flipY=false;tex.colorSpace=T.SRGBColorSpace;tex.anisotropy=4
 return tex
}
function panel(map,overlay=false){
 return new T.MeshBasicMaterial({map,side:T.DoubleSide,transparent:overlay,
  blending:overlay?T.AdditiveBlending:T.NormalBlending,depthWrite:!overlay,
  polygonOffset:true,polygonOffsetFactor:overlay?-3:-1,polygonOffsetUnits:overlay?-3:-1})
}
// Six separate digit quads use a material-driven atlas in the export.
// Generate glyph UVs once, then change only the canvas when values change.
function digits(geo){
 const canvas=document.createElement('canvas')
 canvas.width=384;canvas.height=168
 const ctx=canvas.getContext('2d'),map=new T.CanvasTexture(canvas)
 map.flipY=false;map.colorSpace=T.SRGBColorSpace
 const p=geo.attributes.position,uv=new T.BufferAttribute(new Float32Array(p.count*2),2)
 geo.computeBoundingBox()
 const {min,max}=geo.boundingBox
 for(let i=0;i<p.count;i++){
  uv.setXY(i,(p.getX(i)-min.x)/(max.x-min.x),(max.y-p.getY(i))/(max.y-min.y))
 }
 geo.setAttribute('uv',uv)
 let last=''
 return {material:panel(map,true),update(value,danger){
  const label=String(Math.max(0,Math.round(value))).padStart(3,'0')
  if(last===label+danger)return
  last=label+danger
  ctx.clearRect(0,0,384,168)
  ctx.font='bold 155px monospace';ctx.textAlign='center'
  ctx.fillStyle=danger?'#ff5343':'#65ffe6'
  ctx.fillText(label,192,140,382);map.needsUpdate=true
 }}
}
function consoles(scene,parts){
 const screens=Object.fromEntries(Object.entries(cabins.screens).map(([k,v])=>[k,load(v)]))
 const faces=[],bars=[],readouts=[]
 let alarm
 for(const part of parts){
  if(part.slot<2)continue
  const geo=geometry(part),slot=part.slot
  let mat
  if(slot===2){
   mat=panel(screens.Warning_In,true)
  }else if(slot<=4){
   const d=digits(geo);readouts.push(d);mat=d.material
  }else if(slot<=8){
   mat=panel(slot===6||slot===7?screens.Arrow:null,true)
   mat.color.set(0x50cdbc)
  }else{
   const side=part.material.split('_').at(-2)
   mat=panel(screens[side+'_Green'])
   faces.push({side,mat})
  }
  const m=new T.Mesh(geo,mat)
  m.name=part.material;m.renderOrder=slot<9?3:1
  if(slot===2)alarm=m
  if(slot>=5&&slot<=8)bars.push(m)
  scene.add(m)
 }
 return s=>{
  const cue=primaryAlert(s)?.stage
  const danger=cue==='incoming'||cue==='locked'||s.energy<=25
  alarm.visible=danger
  alarm.material.map=cue==='incoming'?screens.Warning:screens.Warning_In
  alarm.material.opacity=.55+.45*Math.cos(s.time*7)**2
  for(const {side,mat} of faces)mat.map=screens[side+(danger?'_Red':'_Green')]
  const speed=s.vel.length()*3.6,agl=s.pos.y-s.floor(s.pos.x,s.pos.z)
  readouts[0].update(speed,danger);readouts[1].update(agl,danger)
  for(const [i,m] of bars.entries()){
   const level=T.MathUtils.clamp(i<2?speed/(s.frame.top*3.6):agl/s.frame.ceiling,0,1)
   const arrow=i===1||i===2
   m.material.color.set(danger?0xf84439:0x48d6be)
   m.material.opacity=arrow?.88:.52
   if(arrow)m.position.y=(level-.5)*.054
   else{m.scale.y=Math.max(.001,level);m.position.y=.8897*(1-m.scale.y)}
  }
 }
}
export function positionEye(eye,s,world){
 const bird=s.airframe==='scout',heavy=s.airframe==='heavy',v=s.seatMotion
 const k=s.opt.follow*.01*(1-s.zoom*.78)*(1-Math.min(1,Math.hypot(s.lookPitch,s.lookYaw)*2))
 eye.position.set((bird?.265:heavy?0:-.51)+(v?.dx||0)*k,(bird?.205:heavy?.79:1.203)+(v?.dy||0)*k,
  (bird?.155:heavy?.737:.102)-(v?.dz||0)*k)
 eye.rotation.set(s.lookPitch-.021+(v?.angle||0)*k,-s.lookYaw+(v?.yaw||0)*k,(v?.roll||0)*k,'YXZ')
 eye.fov=Math.min(108,world.fov+(bird?13:12)*(1-s.zoom));eye.aspect=world.aspect
 eye.updateProjectionMatrix()
}
// A second depth pass avoids competition with terrain at high altitude.
export function makeRotorCabin(id){
 const scene=new T.Scene(),eye=new T.PerspectiveCamera(78,1,.015,4)
 const bird=id==='scout',heavy=id==='heavy',parts=heavy?art.heavy:cabins[id]
 for(const part of parts){
  if(part.slot>(bird?1:0))continue
  const mat=new T.MeshPhongMaterial({side:T.DoubleSide,color:heavy?0x434c50:0xffffff,
   shininess:17,specular:0x293438})
  if(bird)mat.map=load(fleet.textures[part.slot?6:5])
  if(!heavy){
   if(!bird)mat.map=load(art.surface.transport)
   mat.map.wrapS=mat.map.wrapT=T.RepeatWrapping
   const normals=load(art.surface[bird?'bird'+part.slot:'transportNormal'])
   normals.colorSpace=T.NoColorSpace
   normals.wrapS=normals.wrapT=T.RepeatWrapping
   mat.normalMap=normals
   mat.normalScale.set(.43,-.43)
  }
  const geo=geometry(part)
  if(part.sky){
   const values=atob(part.sky),colors=new Uint8Array(part.count*3)
   for(let i=0;i<values.length;i++){
    const light=values.charCodeAt(i)
    colors.set([light,light,light],i*3)
   }
   geo.setAttribute('color',new T.BufferAttribute(colors,3,true))
   mat.vertexColors=true
  }
  const shell=new T.Mesh(geo,mat)
  shell.name=part.material
  scene.add(shell)
 }
 let update=null
 if(heavy){
  const panel=attackDisplay()
  const readouts=[]
  for(const part of parts){
   if(part.slot<2)continue
   const geo=geometry(part)
   const readout=part.slot===2?panel:digits(geo)
   if(part.slot>2)readouts.push(readout)
   const mesh=new T.Mesh(geo,readout.material)
   mesh.renderOrder=part.slot
   scene.add(mesh)
  }
  update=s=>{
   panel.update(s)
   readouts[0].update(s.vel.length()*3.6,s.energy<25)
   readouts[1].update(s.pos.y-s.floor(s.pos.x,s.pos.z),s.energy<25)
  }
 }else if(!bird)update=consoles(scene,parts)
 const sun=new T.DirectionalLight(0xfff5d8,2.1)
 sun.position.set(-1,3,1)
 scene.add(sun,new T.HemisphereLight(0xd6ecff,0x8d959d,2.3))
 return (renderer,s,world)=>{
  update?.(s)
  positionEye(eye,s,world)
  const auto=renderer.autoClear
  renderer.autoClear=false
  renderer.clearDepth()
  renderer.render(scene,eye)
  renderer.autoClear=auto
 }
}
