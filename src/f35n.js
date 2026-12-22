import {jetScreen} from './seat-art.js'
import * as T from 'three'
import layers from '../assets/finishes.json' with {type:'json'}
import {enhanced} from './client212.js'
import {primaryAlert} from './alert-state.js'
import model from '../assets/f35n.json' with {type:'json'}
import {geometry} from './viewer-fleet.js'
import {driveExhaust,exhaustCone} from './jet-effects.js'
import {airframeFinish} from './paintwork.js'

const materials=new Map()
const clamp=(x,limit)=>Math.max(-limit,Math.min(limit,x))
function coating(slot,detail){
 const key=slot+(detail?10:0)
 if(materials.has(key))return materials.get(key)
 const glass=slot===1
 const mat=new T.MeshPhongMaterial(glass?
  {color:0x477186,specular:0xb3eafa,transparent:true,opacity:.32,depthWrite:false,side:T.DoubleSide,forceSinglePass:true}:
  {color:slot===2?0xbec5ca:0xa7b2bb,specular:0x31363b,shininess:19})
 if(!glass&&typeof document!=='undefined'){
  const map=new T.TextureLoader().load('data:image/webp;base64,'+model.textures[slot])
  map.colorSpace=T.SRGBColorSpace;map.flipY=false;map.anisotropy=4
  map.wrapS=map.wrapT=T.RepeatWrapping
  if(detail&&layers[slot]){
   for(const [type,base64] of Object.entries(layers[slot])){
    const tex=new T.TextureLoader().load('data:image/webp;base64,'+base64)
    tex.flipY=false;tex.anisotropy=4;tex.wrapS=tex.wrapT=T.RepeatWrapping
    mat[type+'Map']=tex
   }
   mat.normalScale.set(.53,-.53)
  }
  mat.map=map
  mat.color.set(0xffffff)
 }
 const finish=slot===2?mat:airframeFinish(mat)
 materials.set(key,finish)
 return finish
}
const templates=new Map()
function exterior(detail){
 const root=new T.Group(),shell=new T.Group()
 root.name='viewer:jet'
 root.userData.asset='F35N'
 shell.position.y=-1.98
 root.add(shell)
 for(const part of model.parts){
  const geo=geometry(part),mesh=new T.Mesh(geo,coating(part.slot,detail))
  mesh.castShadow=mesh.receiveShadow=part.slot!==1
  mesh.name=part.joint
  if(part.joint!=='shell'){
   geo.computeBoundingBox()
   geo.boundingBox.getCenter(mesh.position)
   mesh.position.z=geo.boundingBox.min.z+.12
   geo.translate(...mesh.position.toArray().map(n=>-n))
  }
  shell.add(mesh)
 }
 const exhaust=new T.Group()
 exhaust.name='exhaust'
 exhaust.position.set(0,1.989,5.59)
 const nozzle=new T.Mesh(geometry(model.nozzle),coating(0,detail))
 nozzle.castShadow=true
 const plume=exhaustCone(24)
 plume.position.z=.6;plume.name='plume'
 exhaust.add(nozzle,plume)
 shell.add(exhaust)
 return root
}
export function f35Instance(opt){
 const detail=enhanced(opt)
 if(!templates.has(detail))templates.set(detail,exterior(detail))
 const group=templates.get(detail).clone()
 const exhaust=group.getObjectByName('exhaust'),plume=group.getObjectByName('plume')
 const fins=[9,10,11,12,13,14].map(i=>group.getObjectByName('control'+i))
 plume.material=plume.material.clone()
 return {group,animate(s){
  const roll=clamp((s.appliedRoll||0)*.14,.29),pitch=clamp((s.appliedPitch||0)*.3,.25)
  const yaw=clamp((s.headingRate||0)*.21,.18)
  for(let i=0;i<2;i++){
   const sign=i?1:-1
   fins[i].rotation.x=sign*roll
   fins[i+2].rotation.x=pitch+sign*roll*.34
   fins[i+4].rotation.y=yaw
  }
  exhaust.rotation.x=(s.vtolBlend||0)*Math.PI/2
  driveExhaust(plume,s)
 }}
}
export const cabinActive=s=>s.opt.data210&&s.opt.modelDetail==='viewer'&&s.airframe==='jet'&&
 s.pilot&&!s.rear&&!s.overview&&s.opt.cockpit!==false

function display(){
 const canvas=document.createElement('canvas')
 canvas.width=768;canvas.height=320
 const c=canvas.getContext('2d'),tex=new T.CanvasTexture(canvas)
 tex.flipY=false;tex.colorSpace=T.SRGBColorSpace
 const material=new T.MeshBasicMaterial({map:tex})
 let last=-1
 return {material,update(s){
  if(s.time>=last&&s.time-last<.09)return
  last=s.time
  const hot=enhanced(s.opt)&&['incoming','locked'].includes(primaryAlert(s)?.stage)
  if(enhanced(s.opt)&&jetScreen(c,s,hot)){tex.needsUpdate=true;return}
  const ink=hot?'#ff6251':'#8bffd4',teal=hot?'#c04235':'#539a9a'
  c.fillStyle='#07191b';c.fillRect(0,0,768,320)
  c.strokeStyle=teal;c.lineWidth=2
  for(const x of [6,265,520])c.strokeRect(x,6,242,308)
  c.font='600 18px monospace';c.fillStyle=ink
  c.fillText('NAV   '+Math.round((s.yaw*180/Math.PI%360+360)%360).toString().padStart(3,'0'),24,38)
  c.fillText(s.vertical?'HOVER':'CRUISE',286,38)
  c.fillText('SYS   '+Math.round(s.energy)+'%',541,38)
  c.save();c.translate(127,170)
  for(const r of [34,66,96]){c.beginPath();c.arc(0,0,r,0,Math.PI*2);c.stroke()}
  c.rotate(-s.yaw)
  if(enhanced(s.opt)){
   c.lineWidth=1
   for(let i=0;i<36;i++){
    c.rotate(Math.PI/18)
    c.fillRect(-1,-96,2,i%3===2?11:4)
   }
   c.strokeStyle=ink;c.beginPath();c.moveTo(-8,6);c.lineTo(0,-9);c.lineTo(8,6);c.stroke()
  }
  c.fillText('N',-5,-80)
  c.fillRect(-1,-96,2,192);c.fillRect(-96,-1,192,2)
  c.restore()
  c.save();c.beginPath();c.rect(276,56,220,213);c.clip()
  c.translate(386,164);c.rotate(-s.bank)
  c.translate(0,Math.sin(s.pitch)*86)
  c.fillStyle='#28606a';c.fillRect(-210,-320,420,320)
  c.fillStyle='#35322a';c.fillRect(-210,0,420,320)
  c.fillStyle=ink
  for(let i=-4;i<=4;i++)c.fillRect(i?-30:-210,i*24,i?60:420,2)
  c.restore()
  c.fillStyle=ink;c.fillRect(327,161,118,4)
  c.font='bold 24px monospace'
  c.fillText(Math.round(s.vel.length()*3.6)+' KM/H',540,89)
  c.fillText(Math.round(s.pos.y-s.floor(s.pos.x,s.pos.z))+' M',540,138)
  c.fillText('FLR  '+(s.cool?Math.ceil(s.cool):'RDY'),540,187)
  c.fillText('REP  '+(s.repairCool?Math.ceil(s.repairCool):'RDY'),540,236)
  c.fillStyle=s.boostHot?'#fc8666':ink
  c.fillRect(542,266,194*(1-s.boostHeat),10)
  if(enhanced(s.opt)){
   c.font='bold 18px monospace';c.fillStyle=ink
   c.fillText('HDG '+String(Math.round((s.yaw*180/Math.PI%360+360)%360)%360).padStart(3,'0'),32,292)
   c.fillText(hot?'!  WARNING  !':'PITCH  '+Math.round(s.pitch*180/Math.PI)+'°',302,294)
   c.fillRect(274,164,23,2);c.fillRect(475,164,23,2)
   c.fillStyle='#08191a28'
   for(let y=1;y<320;y+=4)c.fillRect(0,y,768,1)
  }
  tex.needsUpdate=true
 }}
}

// A dedicated depth pass keeps the near plane out of the instrument
// panel, without reducing precision on roads far below the world camera.
export function makeCabin(detail=false){
 const scene=new T.Scene(),eye=new T.PerspectiveCamera(76,1,.018,4)
 const screen=display()
 for(const part of model.cabin){
  // The 6 transparent overlay planes share one live instrument texture
  // on the underlying panel, avoiding coplanar flicker.
  if(part.slot>3)continue
  let mat=part.slot===3?screen.material:coating(part.slot,detail)
  if(part.slot===1){mat=mat.clone();mat.opacity=.036;mat.side=T.FrontSide}
  const press=new T.Mesh(geometry(part),mat)
  scene.add(press)
 }
 scene.add(new T.HemisphereLight(0xe4f5ff,0xb3c4d0,2.25))
 const sun=new T.DirectionalLight(0xfff4d4,2.3)
 sun.position.set(-1,2,1);scene.add(sun)
 return (renderer,s,world)=>{
  screen.update(s)
  const v=s.jetMotion,r=v?.rig
  const k=s.opt.follow*.01*(1-s.zoom*.78)*(1-Math.min(1,Math.hypot(s.lookPitch,s.lookYaw)*2))
  const roll=r?(r.FPPCamRollRotOffset-.55*r.FPPRollTargetRotationOffset*r.FPPRollTargetRotationScalarOffsetWithPitch)*Math.PI/360:
   .061*(v?.roll||0)+.065*(v?.yaw||0)
  const nod=r?(r.FPPPitchTargetRotationOffset+r['FPPPitchVelocityTargetRotationOffset[0]'])*.006:(v?.pitch||0)*.059
  const lean=r?r.FPPRightTargetOffsetWithAngularVelocity*.007:-(v?.yaw||0)*.105
  const shake=s.opt.shake?.001*(v?.burn||0)*Math.sin(s.time*43):0
  eye.position.set(clamp(lean,.05)*k,.69-clamp(nod,.033)*k+shake,.035)
  eye.rotation.set(s.lookPitch-.021,-s.lookYaw,clamp(roll,.08)*k,'YXZ')
  eye.aspect=world.aspect;eye.fov=Math.min(105,world.fov+10*(1-s.zoom))
  eye.updateProjectionMatrix()
  const previous=renderer.autoClear
  renderer.autoClear=false
  renderer.clearDepth()
  renderer.render(scene,eye)
  renderer.autoClear=previous
 }
}
