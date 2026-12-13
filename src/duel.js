import {MathUtils,Vector3} from 'three'
import {floorAt,region} from './region.js'
import {craft,flightBand} from './tuning.js'

const {smoothstep,clamp}=MathUtils
const fleet=['jet','heavy','scout']
const wrap=a=>Math.atan2(Math.sin(a),Math.cos(a))

// An opening straight blends into a banked oval. Keep the centre inside the
// map with room for the whole loop, instead of clipping the aircraft at a wall.
function anchor(s,t,dt){
 const blend=dt?1-Math.exp(-dt/.65):1
 for(const axis of ['x','z']){
  let goal=s.pos[axis]+(dt?(s.vel?.[axis]??0)*.36:0)
  const edge=region[axis]-332
  goal=clamp(goal,-edge,edge)
  t.center[axis]+=blend*(goal-t.center[axis])
 }
}
function place(t,dt=0){
 const phase=t.age*t.rate,c=Math.cos(phase),v=Math.sin(phase)
 const turn=smoothstep(t.age,t.intro,6.3)
 const forward=t.lead*c-80*v
 const side=t.width*v*turn*(1+.08*Math.sin(1.3*phase))
 const x=t.center.x+forward*t.fx-side*t.fz
 const z=t.center.z+forward*t.fz+side*t.fx
 const floor=floorAt(x,z)
 const height=flightBand[t.airframe]+turn*(10*Math.sin(2*phase)+5*Math.sin(2.6*phase))
 const y=dt?t.pos.y+clamp(floor+height-t.pos.y,-36*dt,36*dt):floor+height
 t.pos.set(x,Math.max(y,floor+115),z)
}
function enter(s,index){
 const level=s.difficulty
 const rate=2*Math.PI/([32,26,21][level]+[0,4,2][index%3])
 const fx=Math.sin(s.yaw),fz=-Math.cos(s.yaw)
 const vx=(s.vel?.x??0)-80*rate*fx,vz=(s.vel?.z??0)-80*rate*fz
 const t={
  i:0,category:'air',kind:'air',airframe:fleet[index%fleet.length],
  hp:100,full:100,respawn:0,flash:0,
  pos:new Vector3(),center:s.pos.clone(),yaw:Math.atan2(vx,-vz),pitch:0,bank:0,
  age:0,index,rate,fx,fz,lead:290+Math.random()*20,intro:level===0?3.25:1.5,width:(Math.random()<.5?-1:1)*(188+level*12+8*Math.random())
 }
 anchor(s,t,0)
 place(t)
 if(s.targets?.[0])s.targets[0].respawn=3
 s.targets=[t]
 return t
}
export function spawnRival(s){
 return enter(s,0)
}
export function moveRival(s,dt){
 if(!(dt>0))return
 const t=s.targets[0]
 t.flash=Math.max(0,t.flash-dt)
 if(t.respawn>0){
  const remaining=Math.min(t.respawn,3)-dt
  if(remaining>1e-9)t.respawn=remaining
  else{
   // Old effects can still hold this reference. Never reactivate it.
   const next=enter(s,t.index+1)
   s.event('message',craft[next.airframe].name+' 入场')
  }
  return
 }
 const {x,y,z}=t.pos
 t.age+=dt
 anchor(s,t,dt)
 place(t,dt)
 const dx=t.pos.x-x,dz=t.pos.z-z,speed=Math.hypot(dx,dz)
 const delta=speed>dt?wrap(Math.atan2(dx,-dz)-t.yaw):0
 const turn=clamp(delta*(1-Math.exp(-dt*8)),-dt*2,dt*2)
 const pitch=clamp(Math.atan2(t.pos.y-y,speed),-.55,.55)
 t.yaw+=turn
 t.pitch+=(pitch-t.pitch)*(1-Math.exp(-dt*5))
 t.bank+=(clamp(turn*.94/dt,-.86,.86)-t.bank)*(1-Math.exp(-dt*4))
}
