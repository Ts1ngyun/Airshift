// Persistent cast for AIRSHIFT's valley. These anchors are part of the map,
// independent of the camera, the current warning and the player's altitude.
import {Vector3} from 'three'
import {floorAt,stalls,glintSite,glintDistricts} from './region.js'
import {incoming} from './tuning.js'
import {heat,takeRound,advanceMagazine} from './magazine.js'
import {groundCost} from './scoring.js'
export {stalls,glintSite}
const gap=(a,b)=>Math.hypot(a.x-b.x,a.z-b.z)
const at=([x,z])=>new Vector3(x,floorAt(x,z)+4,z)
export const concealed=(t,floor=floorAt)=>!!t.airframe&&t.airframe!=='transport'&&t.pos.y-floor(t.pos.x,t.pos.z)<=30+1e-8
export function withinSector(unit,point){
 const height=point.y-unit.pos.y
 return height<=0||Math.atan2(height,gap(unit.pos,point))<=(unit.kind==='aa'?80:30)*Math.PI/180+1e-8
}
export const aaLoadout=roll=>roll<.75?3:5
const drawCard=s=>s.variant===3||s.variant===5?s.variant:aaLoadout(Math.random())
export function initStage(s){
 if(s.stage||!(s.mode===1||s.mode===2))return
 s.stage=true
 const actor=(kind,category,pos,full)=>({
  kind,category,pos,full,hp:full,stationary:true,respawn:0,flash:0,yaw:Math.atan2(-pos.x,pos.z-355),pitch:0,bank:0
 })
 const loadouts=[drawCard(s),drawCard(s)]
 const available=stalls.map(at)
 // Keep a participant in reach of the opening exercise, even if the
 // selected starting band or vehicle changes. Roll once per session.
 const pick=list=>list[Math.floor((Math.random()||0)*list.length)]
 const near=available.filter(p=>gap(p,s.pos)<(s.airframe==='jet'?395:360))
 const first=pick(near.length?near:available)
 const other=available.filter(p=>gap(p,first)>500)
 const side=other.filter(p=>gap(p,s.pos)<870&&gap(p,s.pos)>gap(first,s.pos))
 s.aa=[first,pick(side.length?side:other)].map((pos,i)=>({
  ...actor('aa','armor',pos,100),secondary:loadouts[i]
 }))
 s.lasers=glintDistricts.map(district=>{
  const pos=at(pick(district))
  pos.y-=2.45
  return actor('laser','dummy',pos,s.opt.scoring==='classic'?40:30)
 })
 s.laser=s.lasers[0]
 s.groundUnits=[...s.aa,...s.lasers]
 if(s.mode===2&&s.armed)s.targets.push(...s.groundUnits)
 s.returns=0
}
export function laserReady(s,unit=s.laser){
 return !!unit&&unit.respawn===0&&unit.pos.distanceToSquared(s.pos)<=500**2
}
export function closestLaser(s){
 let best=null,d=Infinity
 for(const unit of s.lasers||[s.laser]){
  if(!laserReady(s,unit))continue
  const dist=unit.pos.distanceToSquared(s.pos)
  if(dist<d){best=unit;d=dist}
 }
 return best
}
// Every glint owns its own continuation flag. Entering a low band
// preserves only links which were already present above it.
export function laserLinked(s,unit=s.laser){
 return (s.variant===0||incoming[s.variant]?.laser===true)&&
  !s.lockProtected&&laserReady(s,unit)&&(unit.linked||!concealed(s))
}
export function clearLasers(s){
 for(const unit of s.lasers||[])unit.linked=false
 s.laserLatched=false;s.laserAt=null
}
// A more distant radar car can still be eligible when a nearer pair car is not.
export function activeAA(s,type){
 let best=null,limit=Infinity
 for(const t of s.aa){
  if(t.respawn||type&&t.secondary!==type)continue
  const spec=incoming[t.secondary],d=t.pos.distanceToSquared(s.pos)
  if(d<=limit&&d<=(spec.lock||spec.range)**2+1e-6&&withinSector(t,s.pos)){best=t;limit=d}
 }
 return best
}
function replace(s,t){
 const places=stalls.map(at).filter(pos=>gap(pos,s.pos)>=600&&gap(pos,t.pos)>100&&
  s.aa.every(other=>other===t||other.respawn||gap(pos,other.pos)>500)&&!s.collide?.(pos))
 if(!places.length){t.respawn=1;return}
 const pos=places[Math.floor(Math.random()*places.length)]
 s.returns++
 t.secondary=drawCard(s);t.pos.copy(pos);t.hp=t.full;t.respawn=0;t.flash=0;t.sceneTurn=null
 t.yaw=Math.atan2(-pos.x,pos.z-355)
}
// Short pre-authored arcade animations. A card determines the beat, number
// of pulses and curve shape. The scene does not simulate external ballistics.
export const cards={
 tank:     {detail:'钢针弹',beat:3,   duration:.55,curve:1.5,reach:1000},
 hauler:   {detail:'尾翼穿甲弹',beat:.5,  duration:.68,curve:4,  reach:850},
 lightTank:{detail:'多用途弹',beat:3,   duration:1.1,curve:16, reach:800},
 runner:   {detail:'20 mm 近炸',beat:.17, duration:.72,curve:3,  reach:650, count:5},
 aa:       {detail:'30 mm 机炮',beat:.17, speed:800,curve:2,reach:1000,burst:4,coolTime:6.5,label:'LAV-AA · 30 mm 机炮'}
}
export function gameChance(kind,d,opt){
 if(kind==='aa')return Math.max(0,1-d/1100)*(opt.aaAccuracy??55)/100
 return Math.max(0,1-d/1100)*(kind==='runner'?.30:.16)
}
function nextEffect(s,source){
 const card=cards[source.kind],d=source.pos.distanceTo(s.pos)
 if(!card||source.respawn>0||d>card.reach+1e-8||(source.kind!=='aa'&&d>400+1e-8)||!withinSector(source,s.pos))return false
 if(s.blocked?.(source.pos,s.pos.clone().sub(source.pos).normalize(),d))return false
 if(card.burst&&!takeRound(source.sceneTurn.mag))return false
 const end=s.pos.clone()
 const onBeat=Math.random()<gameChance(source.kind,d,s.opt)
 if(!onBeat){
  const side=Math.random()*Math.PI*2
  end.x+=Math.cos(side)*16;end.z+=Math.sin(side)*16;end.y+=5
 }
 s.effects.push({source,onBeat,start:source.pos.clone(),end,age:0,duration:card.speed?Math.max(.001,d/card.speed):card.duration*(.5+d/1000),curve:card.curve})
 return true
}
function turn(s,t,dt){
 if(!cards[t.kind]||t.respawn>0)return
 const card=cards[t.kind]
 const phase=t.sceneTurn??={left:0,time:dt,mag:card.burst?heat(card.burst,card.coolTime):null}
 if(phase.mag){
  advanceMagazine(phase.mag,dt)
  phase.time-=dt
  if(phase.mag.hot){phase.time=Math.max(0,phase.time);return}
 }else phase.time-=dt
 if(phase.time>1e-8)return
 if(!nextEffect(s,t)){phase.left=0;phase.time=.55;return}
 if(!card.count){phase.time+=card.beat;return}
 if(!phase.left)phase.left=card.count
 phase.left--
 phase.time+=phase.left?card.beat:4+Math.random()*5
}
export function advanceStage(s,dt){
 initStage(s)
 s.laserLatched=false
 for(const marker of s.lasers){
  marker.linked=laserLinked(s,marker)
  if(marker.linked)s.laserLatched=true
 }
 s.laserAt=s.laserLatched?(s.laserAt??s.time):null
 for(const t of s.groundUnits){
  t.flash=Math.max(0,t.flash-dt)
  if(t.respawn>0&&t.kind==='aa'){
   t.respawn-=dt
   if(t.respawn<1e-8)replace(s,t)
  }
 }
 for(let i=s.footmen.length-1;i>=0;i--)if(s.footmen[i].leaveAt<=s.time+1e-8)s.footmen.splice(i,1)
 if(s.mode!==2)return
 // Stagger the opening. Actors have separate animation clocks from then on.
 if((s.aaTime-=dt)<=0)for(const t of s.aa)turn(s,t,dt)
 if((s.roadTime-=dt)<=0)for(const t of s.targets)if(!t.stationary)turn(s,t,dt)
 for(let i=s.effects.length-1;i>=0;i--){
  const o=s.effects[i]
  if((o.age+=dt)<o.duration)continue
  s.effects.splice(i,1)
  const proximity=o.source.kind==='runner'
  if(proximity)s.event('burst',o.end.clone())
  if(o.onBeat&&s.pos.distanceToSquared(o.end)<=(proximity?100:25)){
   // A single parked vehicle also appears in the separate warning queue.
   // Label only hits from this animation, never the vehicle itself.
   const card=cards[o.source.kind]
   s.damagePlayer(groundCost(s,o.source),o.source,card.label,card.detail)
  }
  if(!s.effects.length)break
 }
}
