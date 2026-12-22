import * as T from 'three'
import {rotorCabinActive,makeRotorCabin} from './rotor-cabin.js'
import {enhanced,glintVisible,lensFov} from './client212.js'
import {hitMotion} from './camera212.js'
import {cabinActive,makeCabin} from './f35n.js'
import {wingWake} from './jet-effects.js'
import {repaint} from './paintwork.js'
import {recordedJet,shoulderView,animateHull,boostShake} from './jet-motion.js'
import {vec,cameraView,ground} from './flight.js'
import {instanceFor,modelRevision} from './local-model.js'
import {modelQuality} from './units.js'
import {makeAirframe} from './airframes.js'
import {makeTarget} from './targets.js'
import {SourceModels} from './source-models.js'
import {mesh} from './models.js'
import {contactEffects} from './contact-fx.js'
import {makeSupplyModels} from './supply-models.js'
import {nearAt} from './pavement.js'
import {valley} from './valley.js'
import {seaCliffs} from './coast-scene.js'
import {Hud} from './hud.js'
import {incoming} from './tuning.js'
import {incomingModels,groundLights,playerStyles,projectilePool} from './trail-styles.js'

function starTexture(){
 const canvas=document.createElement('canvas')
 canvas.width=canvas.height=96
 const c=canvas.getContext('2d'),g=c.createRadialGradient(48,48,0,48,48,48)
 g.addColorStop(0,'#fff');g.addColorStop(.12,'#fffffff0')
 g.addColorStop(.29,'#ffffff58');g.addColorStop(1,'#ffffff00')
 c.fillStyle=g;c.fillRect(0,0,96,96)
 c.translate(48,48);c.fillStyle='#ffffffcb'
 for(let j=0;j<4;j++){
  c.beginPath();c.moveTo(-4,0);c.lineTo(0,-43);c.lineTo(4,0)
  c.fill();c.rotate(Math.PI/2)
 }
 return new T.CanvasTexture(canvas)
}

// Reuse each strip and its point of light across waves. Depth-tested
// ribbons let the colours travel behind terrain and into the rear view.
function makeStreak(scene,map){
 const count=64,geo=new T.BufferGeometry(),indices=[]
 const points=new T.BufferAttribute(new Float32Array(count*6),3).setUsage(T.DynamicDrawUsage)
 for(let j=2;j<count*2;j+=2)indices.push(j-2,j-1,j,j,j-1,j+1)
 const tint=new T.BufferAttribute(new Float32Array(count*8).fill(1),4).setUsage(T.DynamicDrawUsage)
 geo.setAttribute('position',points);geo.setAttribute('color',tint);geo.setIndex(indices)
 const strip=mesh(scene,geo,new T.MeshBasicMaterial({
  transparent:true,depthWrite:false,vertexColors:true,side:T.DoubleSide,forceSinglePass:true
 }))
 strip.frustumCulled=false
 const tip=new T.Sprite(new T.SpriteMaterial({map,depthWrite:false}))
 scene.add(tip)
 const side=vec()
 return {strip,tip,paint(view,head,trail,colour,width,opacity,size){
  strip.visible=tip.visible=true
  tip.position.copy(head);tip.scale.setScalar(size)
  tip.material.color.set(colour).lerp(white,.36);tip.material.opacity=opacity
  strip.material.color.set(colour);strip.material.opacity=opacity
  const n=Math.min(count-1,trail.length)
  geo.setDrawRange(0,n*6)
  if(!n)return
  for(let i=0;i<=n;i++){
   const p=i?trail[i-1]:head
   const fade=1-i/n
   if(i<n)side.subVectors(p,trail[i]).cross(view).normalize()
   for(let j=0;j<2;j++){
    const k=i*2+j,w=(j?1:-1)*width*fade
    points.setXYZ(k,p.x+w*side.x,p.y+w*side.y,p.z+w*side.z)
    tint.setW(k,fade)
   }
  }
  points.needsUpdate=tint.needsUpdate=true
 }}
}
const white=new T.Color(0xffffff)

export class World{
 constructor(view,canvas,quality,terrain='valley'){
  const renderer=new T.WebGLRenderer({canvas:view,antialias:true,powerPreference:'high-performance'})
  renderer.shadowMap.type=T.PCFShadowMap
  this.renderer=renderer
  this.scene=new T.Scene()
  this.camera=new T.PerspectiveCamera(65,1,.35,5200)
  this.hud=new Hud(canvas)
  this.fields=new Map()
  this.switchField(terrain,quality)
  this.supplies=makeSupplyModels(this.scene)
  this.sources=new SourceModels(this.scene)
  this.fleet=new Map()
  this.cars=[]
  this.prototypes=new Map()
  this.overrides=new Map()
  this.contacts=contactEffects(this.scene)
  this.streaks=[];this.sparks=[];this.star=starTexture();this.glints=[]
  this.stageLights=Array.from({length:2},()=>{
   const light=new T.Sprite(new T.SpriteMaterial({map:this.star,color:0xffb451,depthWrite:false,blending:T.AdditiveBlending}))
   light.visible=false;this.scene.add(light)
   return light
  })
  this.projectiles=projectilePool(this.scene)
  this.playerWake=wingWake(this.scene)
  this.lightPosition=vec();this.lightDirection=vec()
 }
 actor(id,opt,role){
  const key=role+':'+id
  if(opt.modelDetail==='viewer'&&id!=='dummy'){
   const k=(id==='jet'&&opt.data210?(enhanced(opt)?'merged:':'client:'):'viewer:')+key
   if(!this.fleet.has(k)){
    const model=instanceFor(id,opt)
    if(model){
     this.scene.add(model.group)
     this.fleet.set(k,model)
    }
   }
   if(this.fleet.get(k))return this.fleet.get(k)
  }
  if(opt.modelDetail==='local'){
   if(!this.overrides.has(key)){
    const skin=instanceFor(id,opt)
    if(skin)this.scene.add(skin.group)
    this.overrides.set(key,skin)
   }
   const skin=this.overrides.get(key)
   if(skin)return skin
  }
  const q=modelQuality(opt),cacheKey=key+':'+q
  if(!this.fleet.has(cacheKey)){
   let actor
   if(['standard','runner','hauler','tank','lightTank','dummy'].includes(id)){
    const k=id+':'+q
    if(!this.prototypes.has(k))this.prototypes.set(k,makeTarget(id,q))
    actor={group:this.prototypes.get(k).clone(),road:true}
   }else actor=makeAirframe(id,q)
   this.scene.add(actor.group)
   this.fleet.set(cacheKey,actor)
  }
  return this.fleet.get(cacheKey)
 }
 switchField(id,quality){
  if(this.mapId===id)return
  let field=this.fields.get(id)
  if(!field){
   const root=new T.Group()
   const groundMap=id==='coast'?seaCliffs:valley
   field={root,map:groundMap(root,quality)}
   this.fields.set(id,field)
  }
  this.fields.get(this.mapId)?.root.removeFromParent()
  this.map=field.map;this.mapId=id
  this.scene.fog=field.root.fog;this.scene.background=field.root.background
  this.scene.add(field.root)
 }
 attach(s){
  this.switchField(s.field?.id??'valley',s.opt.quality)
  s.collide=this.map.collide;s.blocked=this.map.blocked
  this.sources.reset()
  this.contacts.clear();this.sparks=[];this.hud.reset(s);this.resize(s)
 }
 resize(s){
  const q=s.opt.quality
  this.map.setQuality(q)
  if(this.revision!==modelRevision()){
   for(const skin of this.overrides.values())skin?.group.removeFromParent()
   this.overrides.clear()
   this.revision=modelRevision()
  }
  for(const actor of this.fleet.values())actor.group.visible=false
  for(const actor of this.overrides.values())if(actor)actor.group.visible=false
  this.heli=this.actor(s.airframe,s.opt,'player')
  this.cars=s.duel?[]:s.targets.map(t=>t.stationary?null:this.actor(t.airframe||t.kind,s.opt,'patrol'+t.i))
  this.cars.forEach((actor,i)=>{if(actor)repaint(actor.group,s.targets[i].kind,s.opt.groundSkin)})
  // Keep fine geometry legible on normal screens. Bound the low setting
  // on large displays independently of macOS/Windows display scaling.
  const ratio=q==='low'?Math.min(1,Math.sqrt(1640000/(innerWidth*innerHeight))):
   q==='high'?Math.min(Math.max(1.22,devicePixelRatio),1.65):Math.min(Math.max(1.05,devicePixelRatio),1.25)
  this.renderer.setPixelRatio(ratio)
  this.renderer.setSize(innerWidth,innerHeight,false)
  const shadows=q!=='low'
  if(this.renderer.shadowMap.enabled!==shadows){
   this.renderer.shadowMap.enabled=shadows
   // The shader for a material first shown on low omits the shadow sampler.
   this.scene.traverse(o=>{if(o.receiveShadow&&o.material){
    for(const mat of [o.material].flat())mat.needsUpdate=true
   }})
  }
  this.camera.aspect=innerWidth/innerHeight
  this.hud.resize()
 }
 event(name,p,s){
  this.hud.event(name,p,s)
  if(name==='shift'){
   for(let i=0;i<10;i++)for(const side of [-1,1]){
    this.sparks.push({start:s.time+.46*i,side,i,head:vec(),trail:Array.from({length:10},()=>vec())})
   }
  }
  if(name==='hit'&&s.lastHit?.fatal)return
  if(name==='dust'&&p)p.y=Math.max(p.y,s.floor(p.x,p.z)+.35)
  this.contacts.play(name,p,s.time)
 }
 drawStreaks(s,{cam,dir}){
  let used=0
  const next=()=>{
   if(used===this.streaks.length)this.streaks.push(makeStreak(this.scene,this.star))
   return this.streaks[used++]
  }
  // Two short wing ribbons distinguish the moving rival from the pilot.
  // Sample in simulation time, discard on replacement and never join rounds.
  const rival=s.duel?s.targets[0]:null
  if(!rival||rival.respawn>0)this.wake=null
  else{
   if(this.wake?.rival!==rival)this.wake={rival,last:-1,left:[],right:[]}
   const wake=this.wake
   const supplied=rival.airframe==='jet'&&s.opt.data210&&s.opt.modelDetail==='viewer'
   const span=supplied?5.2:{jet:6.25,heavy:4.55,scout:1.25}[rival.airframe]
   const attitude=new T.Euler(rival.pitch,-rival.yaw,-rival.bank,'YXZ')
   const sample=s.time-wake.last>=.034
   for(const side of [-1,1]){
    const trail=side===1?wake.right:wake.left
    const head=vec(span*side,0,supplied?3.67:1.75).applyEuler(attitude).add(rival.pos)
    const effect=next()
    effect.paint(dir,head,trail,'#75f6ee',T.MathUtils.clamp(cam.distanceTo(head)*.0018,.18,.72),.72,0)
    effect.tip.visible=false
    if(sample){trail.unshift(head);if(trail.length>19)trail.pop()}
   }
   if(sample)wake.last=s.time
  }
  for(const o of s.threats){
   if(o.delay>0)continue
   const style=incomingModels[incoming[o.type].style]
   this.projectiles.paint(style,o.pos,o.dir,cam.distanceTo(o.pos),o.traveled,cam,o,s.time,s.opt)
  }
  // The starburst is a short visual accent independent of the effect timer.
  if(!s.phase)this.sparks.length=0
  for(let j=this.sparks.length-1;j>=0;j--){
   const f=this.sparks[j],age=s.time-f.start
   if(age<0)continue
   if(age>1.12){this.sparks.splice(j,1);continue}
   if(!f.origin){
    const q=this.heli.group.quaternion
    f.origin=vec(1.6*f.side,-.46,s.frame.vtol?4.6:2.2).applyQuaternion(q).add(s.pos)
    f.drift=vec(f.side*(19-2.4*(f.i%4)),1-(f.i%4)*1.5,6+f.i).applyQuaternion(q)
    f.motion=s.vel.clone()
   }
   const travel=age*Math.exp(-age*.95)
   const point=(v,t)=>{
    v.copy(f.origin).addScaledVector(f.motion,travel).addScaledVector(f.drift,t)
    v.y-=9*t*t
    return v
   }
   f.trail.forEach((v,i)=>point(v,Math.max(0,age-.026*(i+1))))
   const fade=1-(age/1.12)**2
   const size=1.7*fade*(1+.14*Math.cos(47*age))*(s.frame.vtol?1.42:1)
   next().paint(dir,point(f.head,age),f.trail,f.i%2?0xffbe66:0xff7723,.19*fade,.95*fade,size*1.65)
  }
  for(let i=used;i<this.streaks.length;i++){
   const {tip,strip}=this.streaks[i]
   tip.visible=strip.visible=false
  }
 }
 drawGlints(s,cam){
  const markers=s.lasers??(s.laser?[s.laser]:[])
  for(let i=0;i<Math.max(markers.length,this.glints.length);i++){
   if(!this.glints[i]){
    const sprite=new T.Sprite(new T.SpriteMaterial({map:this.star,color:0xffe47e,depthWrite:false,blending:T.AdditiveBlending}))
    this.scene.add(sprite)
    this.glints.push(sprite)
    if(i===0)this.glint=sprite
   }
   const glint=this.glints[i],marker=markers[i]
   // The prop persists, but only its own active link lights it up.
   glint.visible=glintVisible(s,marker,cam)
   if(!glint.visible)continue
   glint.position.copy(marker.pos)
   const pulse=Math.max(0,Math.cos(s.time*3.6+i*2.4))**8
   glint.scale.setScalar(T.MathUtils.clamp(cam.distanceTo(marker.pos)*.055,1.5,44)*(.58+pulse))
   glint.material.opacity=.68+.32*pulse
  }
 }
 draw(s,dt){
  const {camera,heli}=this
  const look=s.lessonView?.(s)??cameraView(s),{cam,rot,offset,offsetX}=look
  camera.position.copy(cam);camera.quaternion.copy(rot)
  camera.fov=look.fov??lensFov(s)
  const floor=(s.field?.ground??ground)(cam.x,cam.z)
  camera.near=shoulderView(s)&&s.zoom>.1?Math.min(nearAt(cam.y-floor),.22):nearAt(cam.y-floor)
  camera.setViewOffset(camera.aspect,1,-offsetX,offset,camera.aspect,1)
  if(cam.y<floor+1)camera.position.y=floor+1
  if(s.jetMotion)boostShake(s,camera)
  if(s.opt.shake&&(!recordedJet(s)||s.pilot)){
   const a=(recordedJet(s)?0:.014)+(enhanced(s.opt)?0:.32*s.flash)
   camera.position.y+=Math.cos(s.time*42)*a
   camera.position.x+=Math.sin(s.time*35)*a
  }
  hitMotion(s,camera)
  heli.group.position.copy(s.pos)
  if(!recordedJet(s)&&s.opt.shake)heli.group.position.y+=Math.sin(s.time*2.6)*.06
  heli.group.rotation.set(s.pitch,-s.yaw,-s.bank,'YXZ')
  heli.group.visible=s.rear||(!s.pilot&&(s.zoom<.16||shoulderView(s)||s.overview))
  if(recordedJet(s))animateHull(s,heli.group,look)
  heli.animate(s)
  this.playerWake(s,camera,heli.group)
  this.sources.draw(s)
  this.supplies.tick(s,camera)
  this.drawGlints(s,cam)
  const head=this.lightPosition,tangent=this.lightDirection
  for(let i=0;i<this.stageLights.length;i++){
   const light=this.stageLights[i],t=s.aa?.[i]
   light.visible=!!t&&t.aaFlash>0&&t.respawn<=0
   if(!light.visible)continue
   light.position.copy(t.pos).addScaledVector(tangent.subVectors(s.pos,t.pos).normalize(),2.6)
   light.scale.setScalar(4+t.aaFlash*40)
   light.material.opacity=.5+t.aaFlash*5
  }
  for(const effect of s.effects){
   const t=effect.age/effect.duration
   head.lerpVectors(effect.start,effect.end,t)
   head.y+=effect.curve*4*t*(1-t)
   tangent.subVectors(effect.end,effect.start)
   tangent.y+=effect.curve*4*(1-2*t)
   this.projectiles.paint(effect.duel?playerStyles.cannon25:groundLights[effect.source.kind],head,tangent.normalize(),cam.distanceTo(head),head.distanceTo(effect.start),cam,null,s.time,s.opt)
  }
  this.drawStreaks(s,look)
  for(const o of s.pulses){
   tangent.copy(o.dir).multiplyScalar(o.p.speed)
   tangent.y-=Math.max(0,o.time-(o.p.flat||0)/o.p.speed)*o.p.drop;tangent.normalize()
   this.projectiles.paint(playerStyles[o.p.id],o.pos,tangent,cam.distanceTo(o.pos),o.travel,cam,o,s.time,s.opt)
  }
  this.projectiles.finish()
  if(this.rival)this.rival.group.visible=false
  if(s.trainingPeer||s.duel&&s.targets[0].respawn<=0){
   const t=s.trainingPeer||s.targets[0]
   const rival=this.rival=this.actor(t.airframe,s.opt,'rival')
   rival.group.visible=true
   rival.group.position.copy(t.pos)
   rival.group.rotation.set(t.pitch,-t.yaw,-t.bank,'YXZ')
   rival.animate({time:s.time,throttle:.62,boost:!!t.boost,vtolBlend:t.airframe==='jet'?0:1})
  }
  for(let i=0;i<this.cars.length;i++){
   const t=s.targets[i],actor=this.cars[i]
   if(!actor)continue
   const m=actor.group
   m.visible=!s.duel&&!!t&&t.respawn<=0
   if(!m.visible)continue
   m.position.copy(t.pos)
   m.rotation.set((t.grade||0)*(actor.road?-1:1),t.angle+(actor.road?0:Math.PI),0,'YXZ')
   actor.animate?.({time:s.time,throttle:.45,vtolBlend:t.airframe==='jet'?0:1})
  }
  this.contacts.tick(s.time)
  this.map.tick(camera,s)
  this.renderer.render(this.scene,camera)
  if(cabinActive(s)){
   const detail=enhanced(s.opt)
   this.jetSeats??={}
   this.jetSeats[detail]??=makeCabin(detail)
   this.jetSeats[detail](this.renderer,s,camera)
  }else if(rotorCabinActive(s)){
   this.rotorSeats??={}
   this.rotorSeats[s.airframe]??=makeRotorCabin(s.airframe)
   this.rotorSeats[s.airframe](this.renderer,s,camera)
  }
  this.hud.draw(s,camera,look)
 }
}
