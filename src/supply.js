import {station,enhanced} from './client212.js'
import {floorAt,region} from './region.js'
import {coastSites,coastFloor} from './coast.js'

export const supplyCooldown=station.cool
export const supplyHeight=350, supplyRadius=105, supplyDelay=station.delay, supplyHeal=12, supplyHitPause=3
const site=(name,x,z)=>({name,x,y:floorAt(x,z)+supplyHeight,z})
// Leave a little room before automatic return starts near the map boundary.
export const supplySites=[
 site('北湾',0,300-region.z), site('南谷',0,region.z-300),
 site('东部机场',region.x-300,-200), site('西岭',300-region.x,-200)
]

const shoreSites=coastSites.map(([name,x,z])=>({name,x,z,y:coastFloor(x,z)+supplyHeight}))
export const stationsFor=field=>field?.id==='coast'?shoreSites:supplySites

export function inBox(pos,site,half){
 return Math.max(Math.abs(pos.x-site.x),Math.abs(pos.y-site.y),Math.abs(pos.z-site.z))<=half
}
export function updateSupply(s,dt){
 if(!(dt>0&&Number.isFinite(dt)))return
 const pause=s.supplyPause||0,cool=s.supplyCool||0
 s.supplyCool=cool<=dt+1e-9?0:cool-dt
 s.supplyPause=pause<=dt+1e-9?0:pause-dt
 let current=null
 for(const spot of s.supplySites||supplySites){
  if(enhanced(s.opt)?inBox(s.pos,spot,station.half):s.pos.distanceToSquared(spot)<=supplyRadius**2){current=spot;break}
 }
 if(!current||s.supplySite!==current){
  s.supplyTime=0
  s.supplyReady=false
  s.supplySite=current
 }
 if(!current)return
 // Cooldown is per aircraft, not per site. A visit which has already
 // begun healing stays active, but switching sites ends that visit.
 const pending=s.supplyReady?0:cool
 const wait=pending+supplyDelay-s.supplyTime
 s.supplyTime+=Math.max(0,dt-pending)
 if(s.supplyTime+1e-9<supplyDelay)return
 s.supplyTime=supplyDelay
 if(!s.supplyReady||cool>0&&!s.supplyCool){
  // A pilot who stays here keeps healing, but even this same centre
  // cannot fill the magazines again before the shared cooldown expires.
  const elapsed=dt-(s.supplyReady?cool:wait)
  s.supplyReady=true
  s.refilledUntil=(s.time??0)+1.8
  s.supplyCool=supplyCooldown-Math.max(0,elapsed)%supplyCooldown
  for(const mag of s.magazines){
   if(mag.mode!=='ammo')continue
   mag.rounds=mag.capacity
   mag.reload=0
  }
 }
 // Entry and damage timers run concurrently. Only count the part of a tick
 // after both have expired, including when they expire on the same frame.
 const active=dt-Math.max(wait,pause)
 if(active>1e-9&&s.energy>0)s.energy=Math.min(100,s.energy+supplyHeal*active)
}
