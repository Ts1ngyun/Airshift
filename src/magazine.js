import {rowFor} from './client210.js'
// Each AIRSHIFT slot has one clock. Both slots advance on simulation time.
export const heat=(burst,coolTime)=>({mode:'heat',burst,coolTime,heat:0,hot:false,coolDelay:0})
const ammo=(capacity,reloadTime)=>({mode:'ammo',capacity,reloadTime,rounds:capacity,reload:0})
const profiles={
 mg762:heat(34,2.6),cannon20:heat(20,2.8),cannon25:heat(26,2.7),cannon30:heat(16,3.1),
 infantry:ammo(10,1),vehicle:ammo(10,1),rocket70:ammo(16,1.5),
 ground:ammo(2,30),wire:ammo(2,30),airMissile:ammo(2,30),jetRadar:ammo(2,30)
}
const epsilon=1e-9

export function magazineMode(id){return Object.hasOwn(profiles,id)?profiles[id].mode:null}

export function clientMagazine(row){
 if(row.heat)return {...heat(Math.ceil(100/row.heat),row.overheat),perShot:row.heat/100,normalTime:100/row.cool}
 return ammo(row.capacity,row.reload)
}

export function makeMagazine(id,opt){
 if(!magazineMode(id))return null
 const row=rowFor(opt,id)
 const mag={id,...(row?clientMagazine(row):profiles[id])}
 retimeMagazine(mag,opt)
 return mag
}

// A live edit preserves the spent fraction of the current reload or cooling cycle.
export function retimeMagazine(mag,opt){
 const row=rowFor(opt,mag.id)
 const p=row?clientMagazine(row):profiles[mag.id],feel=opt?.feel?.[opt.airframe]?.[mag.id]
 if(p.mode==='ammo'){
  const duration=p.reloadTime*100/(feel?.reload??100)
  if(duration!==mag.reloadTime)mag.reload*=duration/mag.reloadTime
  mag.reloadTime=duration
 }else{
  const factor=100/(feel?.cooling??100)
  mag.coolTime=p.coolTime*factor
  if(row)mag.normalTime=p.normalTime*factor
 }
}

export function takeRound(mag){
 if(!mag)return false
 if(mag.mode==='ammo'){
  if(!mag.rounds)return false
  mag.rounds--
  if(!mag.reload)mag.reload=mag.reloadTime
  return true
 }
 if(mag.hot)return false
 mag.heat+=mag.perShot??1/mag.burst
 mag.hot=mag.heat>=1-epsilon
 if(mag.hot)mag.heat=1
 // A full bar starts cooling at once and stays locked until empty.
 mag.coolDelay=mag.hot?0:.4
 return true
}

export function advanceMagazine(mag,dt){
 if(!mag||!Number.isFinite(dt)||dt<=0)return
 if(mag.mode==='ammo'){
  if(!mag.reload)return
  mag.reload-=dt
  // Carry fractional progress into the next empty slot, never past a full one.
  while(mag.reload<=epsilon&&mag.rounds<mag.capacity){
   mag.rounds++
   mag.reload=mag.rounds===mag.capacity?0:mag.reload+mag.reloadTime
  }
  return
 }
 if(!mag.heat)return
 const cooling=Math.max(0,dt-mag.coolDelay)
 mag.coolDelay=mag.coolDelay<=dt+epsilon?0:mag.coolDelay-dt
 mag.heat=Math.max(0,mag.heat-cooling/(mag.hot?mag.coolTime:mag.normalTime??mag.coolTime))
 if(mag.heat<=epsilon){
  mag.heat=0
  mag.hot=false
 }
}

// Persistent vehicles have one clock per launcher. Advance on access so
// that no UI reads or pause frames can charge it twice. A queued lock
// costs nothing until the instant of release.
export function available(s,source,spec,release=false){
 const row=spec.row
 if(!row?.capacity)return true
 const actor=source.kind==='rival'?s.targets[0]:source
 const racks=actor.missileRacks??={}
 const rack=racks[row.rec]??={mag:clientMagazine(row),at:s.time,ready:0}
 advanceMagazine(rack.mag,s.time-rack.at)
 rack.at=s.time
 if(s.time+1e-8<rack.ready||!rack.mag.rounds)return false
 if(!release)return !spec.gap||rack.mag.rounds>=2
 if(!takeRound(rack.mag))return false
 rack.ready=s.time+row.interval
 return true
}
