import {floorAt,region} from './region.js'

export const supplyHeight=350, supplyRadius=105, supplyDelay=.5, supplyHeal=12, supplyHitPause=3
const site=(name,x,z)=>({name,x,y:floorAt(x,z)+supplyHeight,z})
// Leave a little room before automatic return starts near the map boundary.
export const supplySites=[
 site('中央',0,0),
 site('北湾',0,300-region.z), site('南谷',0,region.z-300),
 site('东部机场',region.x-300,-200), site('西岭',300-region.x,-200)
]

export function updateSupply(s,dt){
 if(!(dt>0&&Number.isFinite(dt)))return
 const pause=s.supplyPause||0
 s.supplyPause=pause<=dt+1e-9?0:pause-dt
 let current=null
 for(const spot of supplySites){
  if(s.pos.distanceToSquared(spot)<=supplyRadius**2){current=spot;break}
 }
 if(!current||s.supplySite!==current){
  s.supplyTime=0
  s.supplyReady=false
  s.supplySite=current
 }
 if(!current)return
 const wait=supplyDelay-s.supplyTime
 s.supplyTime+=dt
 if(s.supplyTime+1e-9<supplyDelay)return
 s.supplyTime=supplyDelay
 if(!s.supplyReady){
  // Supply once per visit. Neither the heat gauges nor ability timers reset.
  s.supplyReady=true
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
