import {Vector3} from 'three'
import {distanceAt,steer,turnRate} from './client210.js'
import {visible} from './exercise.js'
import {concealed} from './stage.js'
import {inRadarPatch} from './tuning.js'

// Each marker spends the integral of its own speed ramp. The fixed-step
// caller sweeps the player's changing silhouette and caps the final segment.
export function advanceClientWave(s,o,dt,floor){
 const {spec,dir,pos,age}=o
 const {style,row}=spec
 const step=distanceAt(o.motor,age)-distanceAt(o.motor,age-dt)
 const offset=s.pos.clone().sub(pos),gap=offset.length()
 const rate=turnRate(row,s.airframe)*dt*o.strength
 const tilt=Math.cos(s.bank)*Math.cos(s.pitch)
 if(o.diverted||o.passed||o.outrun){
  if(o.bend){
   const {from,exit,at}=o.bend
   const u=Math.min(1,(age-at)/.09)
   dir.lerpVectors(from,exit,u*u*(3-2*u)).normalize()
   if(u>=1)o.bend=null
  }
 }else if(spec.silent){
  const fall=d=>.5*row.gravity*(Math.max(0,d-row.flat)/o.speed)**2
  const displacement=o.launch.clone().multiplyScalar(step)
  displacement.y-=fall(o.traveled+step)-fall(o.traveled)
  dir.copy(displacement).normalize()
 }else if(spec.terminal){
  // Keep the pilot's short warning radius and narrow search cap. No
  // warning, contact tracking or turn before the seeker is active.
  if(!o.radarCue&&age>=row.seekAfter&&gap<=spec.terminal&&!s.lockProtected&&
   !concealed(s,floor)&&inRadarPatch(offset,dir,row.cone)&&visible(s,pos,s.pos)){
   o.radarCue={entry:pos.clone(),at:age}
   s.event('warning',o.type)
  }
  if(o.radarCue)steer(dir,offset.normalize(),rate)
 }else if(style==='loft'&&age<row.loft){
  const up=Math.min(row.ascent,row.up*age)
  const elevation=Math.min(row.tilt*Math.PI/180,Math.atan2(up,row.speed)+o.initialPitch)
  dir.copy(o.horizontal).multiplyScalar(Math.cos(elevation))
  dir.y=Math.sin(elevation)
 }else{
  if(style==='loft'&&s.vel.length()>o.speed&&s.vel.dot(offset)>0)o.outrun=true
  if(style==='drift'&&s.airframe==='jet'&&s.boost&&!s.vertical&&s.vel.length()>o.speed&&s.vel.dot(offset)>0)o.outrun=true
  if(style==='chase'&&['scout','heavy'].includes(s.airframe)&&tilt<=Math.cos(Math.PI/4*o.strength))o.slipped=true
  if(style==='float'){
   o.cursor.lerp(s.pos,1-Math.exp(-dt*1.72))
   offset.subVectors(o.cursor,pos)
  }
  if(style==='pair'){
   const side=o.member?1:-1
   offset.addScaledVector(o.across,side*Math.min(6,gap*.05)*Math.min(1,age*3,gap/100))
  }
  if(!o.slipped&&!o.outrun){
   const fixed=style==='chase'||s.airframe==='jet'&&[1,2,3].includes(o.type)||
    style==='drift'&&s.airframe==='transport'&&s.vertical&&tilt>=.34
   if(fixed)dir.copy(offset.normalize())
   else steer(dir,offset.normalize(),rate)
  }
 }
 pos.addScaledVector(dir,step)
 // Don't retire an alert on the upward part of the high arc. Once a
 // marker has crossed behind, coast until contact or its path ends.
 if((style!=='loft'||o.outrun||o.diverted)&&s.pos.clone().sub(pos).dot(dir)<=0)o.passed=true
 if((o.diverted||o.slipped)&&pos.distanceToSquared(s.pos)>=(o.lastDistanceSq??Infinity))o.passed=true
}
export function startClientWave(o){
 o.launch=o.dir.clone()
 if(o.spec.style!=='loft')return
 o.initialPitch=Math.asin(o.dir.y)
 o.horizontal=new Vector3(o.dir.x,0,o.dir.z).normalize()
 if(!o.horizontal.lengthSq())o.horizontal.set(0,0,-1)
}
