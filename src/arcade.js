import {initStage,activeAA,laserReady,closestLaser,concealed,withinSector} from './stage.js'
// Animated arcade hazards. All distances refer to the original AIRSHIFT
// meshes, and all timing comes from the game's fixed time steps.
import {Vector3,Quaternion,Euler} from 'three'
import {waveCost} from './scoring.js'
import {incoming,flightBand,inRadarPatch} from './tuning.js'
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
const inverseRotation=s=>new Quaternion().setFromEuler(new Euler(s.pitch,-s.yaw,-s.bank,'YXZ')).invert()
export function rememberPose(s){
 if(!s.threats.length){s.previousPose=null;return}
 s.previousPose={centre:s.pos.clone(),inverse:inverseRotation(s)}
}
// Sweep the whole interval in body space so that motion of either object
// counts. A near miss in empty space between the wings must stay a miss.
export function touchesHull(s,start,end,prior=s.previousPose){
 const inverse=inverseRotation(s)
 const a=start.clone().sub(prior?.centre||s.pos).applyQuaternion(prior?.inverse||inverse)
 const b=end.clone().sub(s.pos).applyQuaternion(inverse)
 for(const [x,y,z,rx,ry,rz] of hulls[s.airframe]){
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
 return true
}
function sourceFor(s,type,floor=floorAt){
 const spec=incoming[type]
 if(s.duel){
  const t=s.targets[0]
  if(t.respawn>0||!(type===9&&['jet','heavy'].includes(t.airframe)||type===8&&t.airframe==='jet'))return null
  return {kind:'rival',airframe:t.airframe,pos:t.pos,yaw:t.yaw,pitch:t.pitch,bank:t.bank}
 }
 if(s.mode===1&&(type===8||type===9)){
  // Only the actors already visible on this course can start an air event.
  const eligible=kind=>s.airPatrol.find(a=>a.kind===kind&&mayRelease(s,a,spec))
  if(type===8)return eligible('jet')
  return s.wave%2?eligible('jet')||eligible('heavy'):eligible('heavy')||eligible('jet')
 }
 if(spec.source==='aa'&&s.aa&&floor===floorAt)return activeAA(s,type)
 const side=s.wave%2?1:-1
 const pattern=[.49,.78,1.2,2.16,.23,2.66,.94]
 const angle=s.yaw+side*pattern[s.wave%pattern.length]+(s.castAngle||0)*(s.wave||s.mode===2?1:.14)
 const playerHeight=s.pos.y-floor(s.pos.x,s.pos.z)
 const kind=type===9&&playerHeight>=270&&(s.wave%2||playerHeight>730)?'jet':spec.source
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
   if(floor===floorAt&&(h<=0||ground(x,z)!==h))return false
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

export function queueWave(s,type,delay,floor){
 const spec=incoming[type],side=s.wave%2?1:-1
 initStage(s)
 const designator=spec.laser?closestLaser(s):null
 if((spec.lock&&(s.lockProtected||concealed(s,floor)))||(spec.laser&&!designator))return false
 const source=sourceFor(s,type,floor)
 if(!source||!mayRelease(s,source,spec))return false
 const pace=[.85,1,1.16][s.difficulty]*(s.opt.waveScale/100)*((s.opt.waveSpeeds?.[type]??100)/100)
 const duration=spec.seconds/pace
 for(let i=0;i<(spec.gap?2:1);i++){
  const extra=i*(spec.gap||0),pos=(designator&&delay>0?designator:source).pos.clone()
  s.threats.push({type,side,source,designator,pos,duel:s.duel,wave:s.wave,member:i,origin:pos.clone(),cursor:s.pos.clone(),age:0,
   dir:s.pos.clone().sub(pos).normalize(),speed:spec.span/duration,duration,
   traveled:0,lead:spec.wait+extra,delay:delay+extra,started:false,diverted:false,passed:false})
 }
 return true
}

// X changes only the state of the current game pieces. Pending rings
// disappear. A released, attached piece gets one random bend, then coasts.
// It keeps its normal model, remaining travel budget and collision checks.
export function breakLocks(s){
 for(let i=s.threats.length-1;i>=0;i--){
  const o=s.threats[i],spec=incoming[o.type]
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
  if(!inRadarPatch(s.pos.clone().sub(o.pos),o.dir))return
  o.radarCue={entry:o.pos.clone(),at:o.age}
  s.event('warning',o.type)
  return
 }
 const {entry,at}=o.radarCue
 const u=Math.min(1,(o.age-at)/(spec.terminal/o.speed))
 const arc=Math.sin(Math.PI*u)
 o.pos.lerpVectors(entry,s.pos,u)
 if(spec.style==='banked'){o.pos.y+=6*arc;o.pos.x+=o.side*9*arc}
 else o.pos.y+=arc
 if(u>=1)o.passed=true
}

// Both sides play the same chase card. A large tilt of a light helicopter
// freezes the marker's direction. The ordinary overlap test still decides
// whether the model actually got clear, even after levelling out.
const tiltLimit=Math.cos(Math.PI/4)
export function chaseDirection(o,actor){
 if(o.slipped)return
 o.dir.subVectors(actor.pos,o.pos).normalize()
 if((actor.airframe==='scout'||actor.airframe==='heavy')&&
   Math.cos(actor.bank??0)*Math.cos(actor.pitch??0)<=tiltLimit)o.slipped=true
}

function animate(s,o,dt,floor){
 const t=Math.min(1,o.age/o.duration),spec=incoming[o.type],style=spec.style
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
 if(canEscape&&s.vel.length()>o.speed)o.outrun=true
 if(!o.outrun){
  if(fixed)o.cursor.copy(s.pos)
  else if(style!=='drop'){
   const [rate,hold]=style==='drift'?[4,.78]:style==='rush'?[3,.77]:style==='pair'?[5,.87]:[1.72,.93]
   if(t<hold)o.cursor.lerp(s.pos,1-Math.exp(-dt*rate))
   const straight=1-smooth(Math.max(Math.abs(s.bank),Math.abs(s.pitch))/.48)
   const steady=straight*(1-smooth((Math.abs(s.vel.y)-10)/6))
   o.cursor.y+=(s.pos.y-o.cursor.y)*.94*steady
   if(!s.vertical){
    o.cursor.x+=(s.pos.x-o.cursor.x)*steady
    o.cursor.z+=(s.pos.z-o.cursor.z)*steady
   }
  }
 }
 o.pos.lerpVectors(o.origin,o.cursor,t)
 const arc=Math.sin(t*Math.PI)
 if(style==='drop')o.pos.y+=16*t*(1-t)
 if(style==='loft')o.pos.y+=76*arc
 if(style==='pair')o.pos.x+=(o.member?7:-7)*arc
 if(style==='float')o.pos.x+=Math.sin(t*Math.PI*4)*2.2*arc
 if(t>=1)o.passed=true
}

export function advanceWave(s,dt,floor){
 if(s.phase>0)breakLocks(s)
 for(let i=s.threats.length-1;i>=0;i--){
  const o=s.threats[i]
  if(!o)continue
  const spec=incoming[o.type],source=o.source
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
   o.started=true;o.cursor.copy(s.pos);o.pos.copy(source.pos)
   if(o.type===1){source.leaveAt=s.time+5;s.footmen.push(source)}
   s.releasedWave=o.wave
   o.dir.subVectors(s.pos,o.pos).normalize()
  }
  const before=o.pos.clone()
  o.age+=dt
  animate(s,o,dt,floor)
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
   s.damagePlayer(waveCost(s,o),o.source,undefined,spec.name)
   if(!s.threats.length)break
  }else{
   if(o.diverted)s.shields++
   s.dodges++;s.streak++;s.score+=250
   s.lastEvade=o.diverted?'热诱脱锁':blocked?'场景阻挡':o.outrun?(o.type===4?'速度脱离':'加力脱离'):o.passed?'机动避开':'超出射程'
   if(!spec.silent&&(!spec.terminal||o.radarCue||o.wasSignalled))s.event('evade',o.pos.clone())
  }
 }
}
