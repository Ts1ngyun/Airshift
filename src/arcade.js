import {available} from './magazine.js'
import {startClientWave,advanceClientWave} from './wave210.js'
import {visible} from './exercise.js'
import {initStage,activeAA,laserReady,closestLaser,concealed,withinSector} from './stage.js'
// Animated arcade hazards. All distances refer to the original AIRSHIFT
// meshes, and all timing comes from the game's fixed time steps.
import {Vector3,Quaternion,Euler} from 'three'
import {waveCost} from './scoring.js'
import {incoming,incomingFor,flightBand,inRadarPatch} from './tuning.js'
import {region,ground,floorAt} from './region.js'

const v=(...coords)=>new Vector3(...coords)
const smooth=t=>t<=0?0:t>=1?1:t*t*(3-2*t)
// Local centre and radii for each solid silhouette. Thin wings are separate
// and the transparent rotor discs never count as solid player geometry.
const mirrored=(x,...rest)=>[[x,...rest],[-x,...rest]]
const hulls={
 scout:[[0,.07,-.65,1.48,1.55,3.45],[0,.63,4.65,.54,.56,3.82],[0,1.4,8.25,.38,1.32,.57]],
 heavy:[[0,.05,-1.02,1.73,1.62,5.22],[0,.55,5.14,.75,.71,3.6],
  [0,-.16,.55,5.03,.39,1.32],...mirrored(4.78,-.34,.7,.47,.48,1.21),[0,.83,7.5,2.6,.29,1.04]],
 jet:[[0,.08,-1.47,1.44,1.11,7.15],...mirrored(1,.04,.55,.98,.97,4.29),
  [0,-.08,1.82,6.86,.37,1.75],...mirrored(3.22,0,.08,1.86,.38,1.51),
  ...mirrored(2.45,.03,4.25,1.59,.36,1.13),...mirrored(2.25,1.1,3.55,.54,1.31,1.3)],
 transport:[[0,.03,-.32,2.18,2.09,6.98],[0,1.33,-.22,6.98,.48,1.59],
  ...mirrored(6.57,1.37,-.21,1.03,1.21,1.59),[0,.9,5.55,1.55,1.37,3.16],[0,3.18,7.91,3.3,.26,1.07],[0,2.35,7.1,.36,1.15,1.3]]
}
// Match the updated art scale only once. Rotor discs are still cosmetic.
for(const [frame,scale] of [['scout',.8],['transport',1.5]])
 hulls[frame]=hulls[frame].map(part=>part.map(n=>n*scale))
// Body-space ellipsoids fitted to the supplied F35N exterior, in metres.
// In particular leave the space between wing and stabilizer empty.
const jet210=[[0,-.04,-.83,1.13,1.02,7.05],[0,.68,-4.76,.63,.55,1.15],
 ...mirrored(1.03,-.14,.47,.96,.8,4.15),[0,.01,2.78,5.45,.21,1.26],
 ...mirrored(2.54,-.09,1.6,1.53,.23,1.68),...mirrored(5.12,-.12,2.83,.26,.2,1.05),
 ...mirrored(2.03,-.04,6.37,1.36,.24,1.52),...mirrored(1.53,.77,5.73,.49,1.03,1.16)]
const inverseRotation=s=>new Quaternion().setFromEuler(new Euler(s.pitch,-s.yaw,-s.bank,'YXZ')).invert()
export function rememberPose(s){
 if(!s.threats.length){s.previousPose=null;return}
 s.previousPose={centre:s.pos.clone(),inverse:inverseRotation(s)}
}
// Sweep the whole interval in body space so that motion of either object
// counts. A near miss in empty space between the wings must stay a miss.
export function touchesHull(s,start,end,prior=s.previousPose,opt=s.opt){
 const inverse=inverseRotation(s)
 const a=start.clone().sub(prior?.centre||s.pos).applyQuaternion(prior?.inverse||inverse)
 const b=end.clone().sub(s.pos).applyQuaternion(inverse)
 const parts=s.airframe==='jet'&&opt?.data210&&opt.modelDetail==='viewer'?jet210:hulls[s.airframe]
 for(const [x,y,z,rx,ry,rz] of parts){
  const ax=(a.x-x)/rx,ay=(a.y-y)/ry,az=(a.z-z)/rz
  const dx=(b.x-a.x)/rx,dy=(b.y-a.y)/ry,dz=(b.z-a.z)/rz
  const denom=dx*dx+dy*dy+dz*dz
  const t=denom?Math.min(1,Math.max(0,-(ax*dx+ay*dy+az*dz)/denom)):0
  if((ax+t*dx)**2+(ay+t*dy)**2+(az+t*dz)**2<=1)return true
 }
 return false
}

// Body space matters here: the chase camera is behind the actual pilot.
export function inFront(body,point){
 const nose=v(0,0,-1).applyEuler(new Euler(body.pitch,-body.yaw,-body.bank,'YXZ'))
 return nose.dot(point.clone().sub(body.pos))>1e-6
}
const isAir=source=>['jet','heavy','rival'].includes(source.kind)
const toward=(pos,target)=>Math.atan2(target.x-pos.x,pos.z-target.z)
export function mayRelease(s,source,spec){
 if(source.respawn>0||source.kind==='aa'&&!withinSector(source,s.pos))return false
 const limit=spec.terminal?spec.range:spec.lock
 if(limit&&source.pos.distanceToSquared(s.pos)>limit**2+1e-6)return false
 if(isAir(source)&&!inFront(source,s.pos))return false
 return visible(s,source.pos,s.pos)
}
function sourceFor(s,type,floor=s.floor??floorAt){
 let spec=incomingFor(s.opt,type)
 if(s.duel){
  const t=s.targets[0]
  if(t.respawn>0||!(type===9&&['jet','heavy'].includes(t.airframe)||type===8&&t.airframe==='jet'))return null
  return {kind:'rival',airframe:t.airframe,pos:t.pos,yaw:t.yaw,pitch:t.pitch,bank:t.bank}
 }
 if((s.mode===1||s.exercise)&&(type===8||type===9)){
  // Only the actors already visible on this course can start an air event.
  const eligible=kind=>{
   const card=incomingFor(s.opt,type,kind)
   return s.airPatrol.find(a=>a.kind===kind&&mayRelease(s,a,card)&&available(s,a,card))
  }
  if(type===8)return eligible('jet')
  return s.wave%2?eligible('jet')||eligible('heavy'):eligible('heavy')||eligible('jet')
 }
 if(spec.source==='aa'&&s.aa&&floor===(s.floor??floorAt))return activeAA(s,type)
 const side=s.wave%2?1:-1
 const pattern=[.49,.78,1.2,2.16,.23,2.66,.94]
 const angle=s.yaw+side*pattern[s.wave%pattern.length]+(s.castAngle||0)*(s.wave||s.mode===2?1:.14)
 const playerHeight=s.pos.y-floor(s.pos.x,s.pos.z)
 const kind=type===9&&playerHeight>=270&&(s.wave%2||playerHeight>730)?'jet':spec.source
 spec=incomingFor(s.opt,type,kind)
 const airborne=kind==='heavy'||kind==='jet'
 const radius=airborne?11:kind==='aa'?5.5:.65
 // Check the whole footprint. On the valley map the
 // collision floor also covers water and bridges, which cannot hold props.
 function clear(pos){
  if(!Number.isFinite(pos.y)||Math.abs(pos.x)+radius>region.x||Math.abs(pos.z)+radius>region.z||s.collide?.(pos))return false
  if(airborne)return true
  const base=pos.y-4,probe=v()
  for(let i=-1;i<12;i++){
   const r=i<0?0:radius,a=Math.PI*i/6
   const x=pos.x+r*Math.sin(a),z=pos.z+r*Math.cos(a),h=floor(x,z)
   if(!Number.isFinite(h)||Math.abs(h-base)>(kind==='aa'?.35:.09))return false
   if(floor===(s.floor??floorAt)&&(h<=0||(s.field?.ground??ground)(x,z)!==h))return false
   if(s.collide?.(probe.set(x,base+(kind==='aa'?2:1),z)))return false
  }
  return true
 }
 // Prefer the intended bearing and distance. Search the same sector
 // before looking in other directions around a blocked or coastal spawn.
 const shifts=[0,-.08,.12,.22,.30,.4,.5,.6,-.3,-.6,.9,-.9,1.5,-1.5,2.25,-2.25,Math.PI]
 for(const scale of [1,.76,.55])for(const shift of shifts){
  const a=angle+side*shift
  const point=d=>v(s.pos.x+Math.sin(a)*d,0,s.pos.z-Math.cos(a)*d)
  let pos=point(spec.span*scale)
  if(airborne){
   // An isolated low-altitude lesson can bring the helicopter slightly below its band.
   const band=kind==='heavy'?Math.min(flightBand.heavy,playerHeight+330):flightBand[kind]
   pos.y=floor(pos.x,pos.z)+band
   if(spec.lock&&pos.distanceTo(s.pos)>spec.lock){
    const horizontal=Math.sqrt(Math.max(0,spec.lock**2-(pos.y-s.pos.y)**2))
    if(horizontal<25)continue
    pos=point(horizontal*.88)
    pos.y=floor(pos.x,pos.z)+band
   }
  }else{
   pos.y=floor(pos.x,pos.z)+4
   if(spec.lock&&pos.distanceTo(s.pos)>spec.lock){
    const lateral=Math.sqrt(Math.max(0,spec.lock**2-(s.pos.y-pos.y)**2))
    if(lateral<25)continue
    pos=point(.93*lateral)
    pos.y=floor(pos.x,pos.z)+4
   }
  }
  const source={kind,pos,yaw:toward(pos,s.pos),pitch:0,bank:0}
  if(!mayRelease(s,source,spec)||!clear(pos))continue
  if(airborne){
   source.airframe=kind
   source.velocity=v(Math.sin(source.yaw),0,-Math.cos(source.yaw)).multiplyScalar(kind==='jet'?48:17)
  }
  return source
 }
 return null
}

export function queueWave(s,type,delay,floor=s.floor??floorAt){
 let spec=incomingFor(s.opt,type)
 const side=s.wave%2?1:-1
 initStage(s)
 const designator=spec.laser?closestLaser(s):null
 if((spec.lock&&(s.lockProtected||concealed(s,floor)))||(spec.laser&&!designator))return false
 const source=sourceFor(s,type,floor)
 if(!source)return false
 spec=incomingFor(s.opt,type,source.airframe||source.kind)
 if(!mayRelease(s,source,spec)||!available(s,source,spec))return false
 const pace=[.85,1,1.16][s.difficulty]*(s.opt.waveScale/100)*((s.opt.waveSpeeds?.[type]??100)/100)
 const duration=spec.seconds/pace
 for(let i=0;i<(spec.gap?2:1);i++){
  const extra=i*(spec.gap||0),pos=(designator&&delay>0?designator:source).pos.clone()
  s.threats.push({type,side,source,designator,pos,spec,motor:spec.row?{...spec,speed:spec.speed*pace}:null,duel:s.duel,wave:s.wave,member:i,origin:pos.clone(),cursor:s.pos.clone(),age:0,
   dir:s.pos.clone().sub(pos).normalize(),speed:spec.span/duration,duration,
   strength:(s.opt.lockStrength??100)/100,traveled:0,lead:spec.wait+extra,delay:delay+extra,started:false,diverted:false,passed:false})
 }
 return true
}

// X changes only the state of the current game pieces. Pending rings
// disappear. A released, attached piece gets one random bend, then coasts.
// It keeps its normal model, remaining travel budget and collision checks.
export function breakLocks(s){
 for(let i=s.threats.length-1;i>=0;i--){
  const o=s.threats[i],spec=o.spec??incoming[o.type]
  if(o.started&&(!spec.terminal||o.radarCue))o.dismissed=true
  if(o.diverted||o.passed||o.outrun||!(spec.lock||o.radarCue))continue
  if(!o.started){
   s.threats.splice(i,1)
   if(o.wave===s.wave)s.warned=false
   continue
  }
  o.diverted=true
  if(o.radarCue){o.wasSignalled=true;o.radarCue=null}
  const tilt=(.15+Math.random()*.08)*(Math.random()<.5?-1:1)
  const bend=v(1,0,0).applyQuaternion(new Quaternion().setFromUnitVectors(v(0,0,1),o.dir))
  bend.applyAxisAngle(o.dir,Math.random()*Math.PI*2)
  // Pick an exit pose just once, independent of all subsequent movement.
  const exit=o.dir.clone().applyAxisAngle(bend,tilt).normalize()
  o.bend={from:o.dir.clone(),exit,at:o.age}
 }
}

// Radar exercises have a straight opening and a short, separate closing
// animation. The marker, HUD and sound all change state on the same tick.
function radarAnimation(s,o,dt,floor,spec){
 if(!o.radarCue){
  o.pos.addScaledVector(o.dir,o.speed*dt)
  if(s.lockProtected||o.pos.distanceToSquared(s.pos)>spec.terminal**2||concealed(s,floor))return
  if(!visible(s,o.pos,s.pos)||!inRadarPatch(s.pos.clone().sub(o.pos),o.dir))return
  // The short red beat in the supplied clips starts only at the final
  // animation. Preserve the slower entry, including on the aircraft card.
  const tempo=spec.span/spec.seconds/o.speed
  const beat=(spec.style==='banked'?.43:.54)*tempo
  o.radarCue={entry:o.pos.clone(),at:o.age,beat:Math.min(beat,o.pos.distanceTo(s.pos)/o.speed)}
  s.event('warning',o.type)
  return
 }
 const {entry,at}=o.radarCue
 const span=o.radarCue.beat??spec.terminal/o.speed
 const progress=Math.min(1,(o.age-at)/Math.max(span,.001))
 const u=progress*(.45+.55*progress)
 const arc=Math.sin(Math.PI*u)
 const marker=o.radarCue.marker??=s.pos.clone()
 marker.lerp(s.pos,1-Math.exp(-dt*17*(o.strength??1)))
 o.pos.lerpVectors(entry,marker,u)
 if(spec.style==='banked'){
  const sideways=o.radarCue.across??=v(-o.dir.z,0,o.dir.x).normalize()
  o.pos.y+=4*arc;o.pos.addScaledVector(sideways,o.side*6*arc)
 }
 else o.pos.y+=arc
 if(u>=1)o.passed=true
}

// Both sides play the same chase card. A large tilt of a light helicopter
// freezes the marker's direction. The ordinary overlap test still decides
// whether the model actually got clear, even after levelling out.
export function chaseDirection(o,actor){
 if(o.slipped)return
 o.dir.subVectors(actor.pos,o.pos).normalize()
 if((actor.airframe==='scout'||actor.airframe==='heavy')&&
   Math.cos(actor.bank??0)*Math.cos(actor.pitch??0)<=Math.cos(Math.PI/4*(o.strength??1)))o.slipped=true
}

// Animation keyframes for the three close fly-by exercises. The first two
// values shape the movement of the on-screen marker. The last two set how
// strongly the player's banking pose can affect the end of the animation.
// They are game feel controls, independent of mesh dimensions and damage.
const flyby={
 drift:{ease:8.8,follow:.89,begin:.23,full:.82},
 rush: {ease:5.5,follow:.81,begin:.20,full:.75},
 pair: {ease:12,follow:.928,begin:.29,full:.96}
}
function followPose(s,o,dt,t,card){
 const strength=o.strength??1
 // Smoothly blend between a held marker and a trailing marker. A keypress
 // alone never grants a dodge. The two meshes still have to pass clear.
 const up=Math.cos(s.bank)*Math.cos(s.pitch)
 const lean=Math.acos(Math.max(-1,Math.min(1,up)))
 const pose=smooth((lean-card.begin*strength)/(card.full-card.begin))
 const hold=card.follow+(strength-1)*.106
 const trail=1-smooth((t-hold+.035)/.07)
 const easing=(1-pose)*43+pose*card.ease
 const follow=(1-pose)+pose*trail
 o.cursor.lerp(s.pos,1-Math.exp(-dt*easing*follow*strength))
 // Stay attached through level flight, including a steady climb. An
 // inverted frame or a large change in height can still pull clear.
 const steady=(1-pose)*(1-smooth((Math.abs(s.vel.y)-10)/6))
 if(steady>0)o.cursor.lerp(s.pos,1-Math.exp(-dt*steady*125))
}

function animate(s,o,dt,floor){
 if(o.motor)return advanceClientWave(s,o,dt,floor)
 const t=Math.min(1,o.age/(o.playTime??o.duration)),spec=o.spec??incoming[o.type],style=spec.style
 if(o.passed||o.diverted){
  if(o.bend){
   const {from,exit,at}=o.bend
   const u=(o.age-at)/.09
   o.dir.lerpVectors(from,exit,smooth(u)).normalize()
   if(u>=1)o.bend=null
  }
  o.pos.addScaledVector(o.dir,o.speed*dt)
  if(o.diverted&&o.pos.distanceToSquared(s.pos)>=(o.lastDistanceSq??Infinity))o.passed=true
  return
 }
 if(spec.terminal)return radarAnimation(s,o,dt,floor,spec)
 if(style==='chase'){
  // Fixed animation speed across short and long starts. The range budget
  // and X interruption are handled by the same code as the other cards.
  chaseDirection(o,s)
  o.pos.addScaledVector(o.dir,o.speed*dt)
  if(o.slipped&&o.pos.distanceToSquared(s.pos)>=(o.lastDistanceSq??Infinity))o.passed=true
  return
 }
 // The high-arc card always follows the player until its speed check,
 // an X action, or the travel limit ends the attachment.
 // A hovering transport only gets a chance to slip this card after a
 // large tilt. The enlarged silhouette still has to clear it physically.
 if(style==='drift'&&s.airframe==='transport'&&s.vertical&&!o.tilted&&
   Math.cos(s.bank)*Math.cos(s.pitch)<.34)o.tilted=true
 const fixed=style==='loft'||s.airframe==='jet'&&[1,2,3].includes(o.type)||
  style==='drift'&&s.airframe==='transport'&&s.vertical&&!o.tilted
 const canEscape=style==='loft'||o.type===1&&s.airframe==='jet'&&s.boost&&!s.vertical
 // The boosted game bonus follows the new jet speed band.
 if(canEscape&&s.vel.length()>(style==='loft'?o.speed:Math.min(o.speed,s.frame.top*s.speedFactor+8)))o.outrun=true
 if(!o.outrun){
  if(fixed)o.cursor.copy(s.pos)
  else if(flyby[style])followPose(s,o,dt,t,flyby[style])
  else if(style==='float'&&t<.93)o.cursor.lerp(s.pos,1-Math.exp(-dt*1.72))
 }
 o.pos.lerpVectors(o.origin,o.cursor,t)
 const arc=Math.sin(t*Math.PI)
 if(style==='drop')o.pos.y+=16*t*(1-t)
 if(style==='loft')o.pos.y+=76*arc
 // Each trail is relative to the approach pictured in this playthrough.
 // Avoid a hard-coded world-east split when the camera faces sideways.
 if(style==='pair')o.pos.addScaledVector(o.across,(o.member?1:-1)*arc*(5+3*t))
 if(style==='float')o.pos.addScaledVector(o.across,Math.sin(t*Math.PI*4)*1.55*arc)
 if(style==='drift')o.pos.y+=arc*2.2
 if(t>=1)o.passed=true
}

export function advanceWave(s,dt,floor=s.floor??floorAt){
 if(s.phase>0)breakLocks(s)
 for(let i=s.threats.length-1;i>=0;i--){
  const o=s.threats[i]
  if(!o)continue
  const spec=o.spec??incoming[o.type],source=o.source
  if(source.velocity)source.pos.addScaledVector(source.velocity,dt)
  if(!o.started){
   if(o.designator&&!laserReady(s,o.designator)){s.threats.splice(i,1);continue}
   if(o.duel){
    const rival=s.targets[0]
    if(!rival||rival.pos!==source.pos||rival.respawn>0){s.threats.splice(i,1);continue}
    source.yaw=rival.yaw;source.pitch=rival.pitch;source.bank=rival.bank
   }
   if(!mayRelease(s,source,spec)){s.threats.splice(i,1);continue}
   o.pos.copy((o.designator||source).pos);o.origin.copy(source.pos)
   o.delay=o.delay<=dt+1e-9?0:o.delay-dt
   if(o.delay>0)continue
   if(!available(s,source,spec,true)){s.threats.splice(i,1);continue}
   if(spec.row&&spec.gap&&!o.member){
    const follow=s.threats.find(t=>t.member&&t.wave===o.wave&&t.source===source&&!t.started)
    if(follow)follow.delay=spec.gap
   }
   o.started=true;o.cursor.copy(s.pos);o.pos.copy(source.pos)
   // Anchor to the source at the instant the animation starts, including
   // the second member, without retiming an already running exercise.
   if(flyby[spec.style]){
    const ratio=o.origin.distanceTo(s.pos)/spec.span
    o.playTime=o.duration*Math.min(1.34,Math.max(.90,ratio))
   }
   if(spec.style==='pair'||spec.style==='float'){
    const dx=s.pos.x-o.origin.x,dz=s.pos.z-o.origin.z
    o.across=Math.hypot(dx,dz)>.01?v(-dz,0,dx).normalize():v(1,0,0)
   }
   if(o.type===1){source.leaveAt=s.time+5;s.footmen.push(source)}
   s.releasedWave=o.wave
   o.dir.subVectors(s.pos,o.pos).normalize()
   if(o.motor)startClientWave(o)
  }
  const before=o.pos.clone()
  o.age+=dt
  animate(s,o,dt,floor)
  if(o.passed||o.outrun)o.clearTime=(o.clearTime||0)+dt
  const delta=o.pos.clone().sub(before),length=delta.length()
  const step=Math.min(length,Math.max(0,spec.range-o.traveled))
  if(length>1e-6)o.dir.copy(delta).normalize()
  if(step<length)o.pos.copy(before).addScaledVector(o.dir,step)
  o.traveled+=step
  const expired=o.traveled>=spec.range-1e-7
  const blocked=(step>1e-6&&s.blocked?.(before,o.dir,step,0))||o.pos.y<floor(o.pos.x,o.pos.z)
  const collision=!blocked&&touchesHull(s,before,o.pos)
  // A fly-by changes motion only. Keep checking the entire remaining
  // route, even if the object has already left the camera's field of view.
  o.lastDistanceSq=o.pos.distanceToSquared(s.pos)
  if(!collision&&!blocked&&!expired)continue
  s.threats.splice(i,1)
  if(collision){
   s.damagePlayer(waveCost(s,o),o.source,undefined,spec.name,!!(spec.lock||o.radarCue||o.wasSignalled))
   if(!s.threats.length)break
  }else{
   if(o.diverted)s.shields++
   s.dodges++;s.streak++;s.score+=250
   s.lastEvade=o.diverted?'热诱脱锁':blocked?'场景阻挡':o.outrun?(o.type===4?'速度脱离':'加力脱离'):o.passed?'机动避开':'超出射程'
   if(!o.dismissed&&!spec.silent&&(!spec.terminal||o.radarCue||o.wasSignalled))s.event('evade',o.pos.clone())
  }
 }
}
