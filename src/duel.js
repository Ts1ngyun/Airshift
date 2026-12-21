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
function place(s,t,dt=0){
 const phase=t.age*t.rate,c=Math.cos(phase),v=Math.sin(phase)
 const turn=smoothstep(t.age,t.intro,6.3)
 const forward=t.lead*c-80*v
 const side=t.width*v*turn*(1+.08*Math.sin(1.3*phase))
 const x=t.center.x+forward*t.fx-side*t.fz
 const z=t.center.z+forward*t.fz+side*t.fx
 const floor=(s.floor??floorAt)(x,z)
 const height=flightBand[t.airframe]+turn*(10*Math.sin(2*phase)+5*Math.sin(2.6*phase))
 const y=dt?t.pos.y+clamp(floor+height-t.pos.y,-36*dt,36*dt):floor+height
 t.pos.set(x,Math.max(y,floor+115),z)
}
// The first pass begins at the opposite end of the map. Subsequent arrivals
// also use the far edge, even if the player crossed the centre line.
// Keep the simulated companion within the same game speed bands as the player.
function paceFor(frame,level){
 const top=frame==='jet'?craft.jet.top:frame==='heavy'?61:68
 return top*(.83+.08*level)
}
function edgeEntry(s,t){
 if(fleet.includes(s.opt.opponent))t.airframe=s.opt.opponent
 const side=s.pos.z>=0?-1:1
 t.pos.set(0,0,side*(region.z-120))
 t.pos.y=(s.floor??floorAt)(t.pos.x,t.pos.z)+flightBand[t.airframe]
 t.yaw=Math.atan2(s.pos.x,t.pos.z-s.pos.z)
 t.pace=paceFor(t.airframe,s.difficulty)
}
// The expert's loop uses the very same trajectory and angular constraints
// as the player's pitch exercise. The entry and exit both include levelling.
function displayLoop(s,t,dt){
 if(!t.display){
  if(t.age<(t.nextDisplay??13)||Math.abs(t.pos.x)>region.x-370||Math.abs(t.pos.z)>region.z-370||
    t.pos.y>890||t.pos.y<500||Math.abs(t.bank)>1.4||!s.makeCompanion)return false
  t.display={pilot:s.makeCompanion(t),time:0,angle:0,settle:0}
 }
 const show=t.display,p=show.pilot
 const returnToLevel=show.angle>=6.16
 const pulling=!returnToLevel&&show.time>.8
 const input={key:k=>+(k===(pulling?'ArrowDown':'Balance')),pitch:0,yaw:0,roll:0,lift:0,dx:0,dy:0}
 p.steer(dt,input);p.fly(dt,input)
 show.time+=dt;show.angle+=p.appliedPitch*dt
 if(returnToLevel)show.settle+=dt
 t.pos.copy(p.pos);t.pace=p.vel.length();t.pitch=p.pitch;t.yaw=p.yaw;t.bank=p.bank;t.boost=false
 if(show.settle>.8||show.time>9||p.death){
  t.nextDisplay=t.age+16;t.display=null;t.lean=t.bank
 }
 return true
}
function flyPass(s,t,dt){
 // A moving waypoint inside the flight area keeps the aircraft turning
 // continuously through the merge. Never translate it with the player.
 const profile=s.opt.rivalStyle
 const active=profile==='active'||profile==='expert',expert=profile==='expert'
 const phase=t.age*t.rate*(expert?1.44:1)
 const beat=.5-.5*Math.cos(t.age*.51)
 const desired=paceFor(t.airframe,s.difficulty)
 const jet=t.airframe==='jet'
 if(jet&&expert&&displayLoop(s,t,dt))return
 const speed=profile==='cruise'?.86:active?.85+beat*(jet&&expert?.38:.15):1
 // One broad rise and descent per cycle. Slower at the crest, with a
 // gradual recovery on the way down. Keep the two edge entries intact.
 const cycle=(t.age+2)%17
 const climb=jet&&active?Math.sin(Math.PI*clamp((cycle-5)/9,0,1))**2:0
 const drag=jet?Math.abs(t.lean||0)*8:0
 t.pace+=(desired*speed-drag-climb*14-t.pace)*(1-Math.exp(-dt*1.5))
 t.boost=jet&&t.pace>craft.jet.top
 // Leave room for a full reversal even if the player turns at a corner.
 const maxTurn=profile==='cruise'?.47:expert?1.08:active?.84:.76,pad=Math.max(420,240+2*t.pace/maxTurn)
 const x=clamp(s.pos.x,-region.x+pad,region.x-pad)+t.width*Math.sin(phase)
 const z=clamp(s.pos.z,-region.z+pad,region.z-pad)+190*Math.cos(phase)
 const delta=wrap(Math.atan2(x-t.pos.x,t.pos.z-z)-t.yaw)
 const turn=clamp(delta*3,-maxTurn,maxTurn)
 t.yaw+=turn*dt
 // Ease only the outward component in the last strip of the playable map.
 const stride=(axis,d)=>{
  const room=region[axis]-Math.sign(d)*t.pos[axis]
  return d*dt*t.pace*clamp(room/95,0,1)
 }
 t.pos.x+=stride('x',Math.sin(t.yaw))
 t.pos.z+=stride('z',-Math.cos(t.yaw))
 const floor=(s.floor??floorAt)(t.pos.x,t.pos.z),last=t.pos.y
 const offset=active?(expert?85:43)*Math.sin(phase*1.82)+28*Math.cos(phase*.7):0
 const goal=floor+flightBand[t.airframe]+20*Math.sin(phase)+offset+climb*(expert?154:77)
 t.pos.y=Math.max(floor+115,last+clamp(goal-last,-36*dt,36*dt))
 t.pitch+=(Math.atan2(t.pos.y-last,t.pace*dt)-t.pitch)*(1-Math.exp(-dt*5))
 const lean=active?turn*(expert?1.16:1.05):turn
 t.lean=(t.lean||0)+(lean-(t.lean||0))*(1-Math.exp(-dt*4))
 t.bank=t.lean
 if(expert&&t.airframe==='jet'&&t.nextDisplay==null){
  const u=clamp(((t.age+5)%19-14)/3.6,0,1)
  const roll=2*Math.PI*smoothstep(u,0,1)
  t.bank=wrap(t.lean+roll)
 }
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
 if(s.opt?.opponent)edgeEntry(s,t)
 else{anchor(s,t,0);place(s,t)}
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
 if(t.pace)return flyPass(s,t,dt)
 anchor(s,t,dt)
 place(s,t,dt)
 const dx=t.pos.x-x,dz=t.pos.z-z,speed=Math.hypot(dx,dz)
 const delta=speed>dt?wrap(Math.atan2(dx,-dz)-t.yaw):0
 const turn=clamp(delta*(1-Math.exp(-dt*8)),-dt*2,dt*2)
 const pitch=clamp(Math.atan2(t.pos.y-y,speed),-.55,.55)
 t.yaw+=turn
 t.pitch+=(pitch-t.pitch)*(1-Math.exp(-dt*5))
 t.bank+=(clamp(turn*.94/dt,-.86,.86)-t.bank)*(1-Math.exp(-dt*4))
}
