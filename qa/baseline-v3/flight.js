import {Vector3,Quaternion,Euler} from 'three'

import {craft,shotProfile,incoming} from './tuning.js'
const angle=x=>Math.atan2(Math.sin(x),Math.cos(x))
export const modes=['对地打击','导弹规避','综合训练']
export const levels=['入门','标准','挑战']
export const variants=['混合',...incoming.slice(1).map(i=>i.name)]
export const presets={
 classic:{axis:'roll',reverse:true,inertia:52,level:8,sink:100},
 stable:{axis:'yaw',reverse:false,inertia:25,level:78,sink:35},
 manual:{axis:'roll',reverse:true,inertia:62,level:0,sink:120}
}
export const defaults={...presets.classic,airframe:'scout',startRange:0,lockLimit:0,rangeScale:100,dropScale:100,travelScale:100,waveScale:100,showArc:true,
 sensitivity:100,pitchSens:100,rollSens:100,yawSens:100,firstSens:100,zoomSens:52,
 liftPower:100,follow:100,fov:65,volume:38,shake:true,quality:'auto',duration:120}
export const rotationRates={
 pitchSens:{rate:1.17,max:3.2},
 rollSens:{rate:2.14,max:4.3},
 yawSens:{rate:1.42,max:3.6}
}
export const clamp=(v,a,b)=>Math.min(b,Math.max(a,v))
export const damp=(a,b,k,t)=>a+(b-a)*(1-Math.exp(-k*t))
export const vec=(...p)=>new Vector3(...p)
export const smooth=(a,b,t)=>{const x=clamp((t-a)/(b-a),0,1);return x*x*(3-2*x)}
export const river=z=>-206+44*Math.sin(z*.006)+13*Math.sin(.013*z)
export const roadZ=[-645,-300,55,380,710]
export const roadX=[-392,0,280,533]
export function ground(x,z){
 const bank=smooth(43,67,Math.abs(x-river(z)))
 const slope=Math.max(0,Math.abs(x)-552,Math.abs(z)*.76-585)
 const n=.52+.21*Math.sin(x*.012+z*.018)+.19*Math.cos(x*.027-z*.008)+.08*Math.cos(x*.065+z*.04)
 return -3+bank*7+Math.min(slope*.58,380)*n*smooth(0,95,slope)
}
export function floorAt(x,z){
 if(Math.abs(x-river(z))<69 && roadZ.some(r=>Math.abs(z-r)<11))return 4.6
 return Math.max(0,ground(x,z))
}
const yAxis=vec(0,1,0)
const routes=[
 [0,55,0,0],[280,-112,0,178],[-392,-130,0,226],[194,-300,120,0],
 [-435,380,97,0],[0,-545,0,168],[460,55,70,0],[280,516,0,166],
 [-392,661,0,105],[-392,-630,0,124],[95,710,155,0],[533,-425,0,227]
]
export function aim(s){
 const blend=s.pilot?1:s.zoom
 const body=new Quaternion().setFromEuler(new Euler(s.pitch,-s.yaw,-s.bank,'YXZ'))
 const bank=angle(s.bank-s.viewBank)*(1-blend)
 const q=body.clone().multiply(new Quaternion().setFromAxisAngle(vec(1,0,0),-.029+.008*blend))
 q.multiply(new Quaternion().setFromAxisAngle(vec(0,0,1),bank))
 const dir=vec(0,0,-1).applyQuaternion(q)
 const up=vec(0,1,0).applyQuaternion(q),lateral=vec(1,0,0).applyQuaternion(q)
 const offset=(.049+.069*Math.cos(bank))*(1-blend)
 const offsetX=.078*Math.sin(bank)*(1-blend)
 const arm=({scout:20.8,heavy:23.8,jet:27,transport:35})[s.airframe]
 const focal=2*Math.tan(s.opt.fov*Math.PI/360)*arm
 const rise=(.09+offset)*focal+s.cameraLift*s.opt.follow*.01
 const cam=s.pos.clone().addScaledVector(up,rise*(1-blend)+.8*blend)
 cam.addScaledVector(lateral,focal*offsetX)
 cam.addScaledVector(dir,-arm+(arm+2.4)*blend)
 cam.y=Math.max(cam.y,floorAt(cam.x,cam.z)+1)
 return {cam,rot:q,dir,up,offset,offsetX}
}
export function targetAt(s,{cam,dir},wide=false){
 let best=Infinity,chosen=null
 for(const t of s.targets){
   if(t.respawn>0)continue
   const v=t.pos.clone().sub(cam),distance=v.dot(dir)
   if(distance<=0||distance>1800)continue
   const radius=4.6+distance*(wide?.095:[.018,.009,.003][s.difficulty])
   const weight=Math.max(0,v.lengthSq()-distance*distance)/(radius*radius)
   if(weight>1||weight>=best)continue
   if(s.blocked?.(cam,v.normalize(),cam.distanceTo(t.pos)))continue
   best=weight;chosen=t
 }
 return chosen
}
// All views share a central origin. The third-person sight converges at 300 game metres.
export function shotLine(s,look=aim(s)){
 const start=s.pos.clone().addScaledVector(look.up,.8)
 const dir=look.cam.clone().addScaledVector(look.dir,300+start.clone().sub(look.cam).dot(look.dir)).sub(start).normalize()
 return {start,dir}
}
// A green ring means the current vehicle volume crosses the displayed arc.
// Motion of a patrolling vehicle can still change the result before arrival.
const hitRadius=[6.4,5.25,4.25]
export function arcTarget(s,look){
 const {start,dir}=shotLine(s,look),p=s.profile
 let nearest=Infinity,choice=null
 for(const t of s.targets){
  if(t.respawn>0)continue
  const v=t.pos.clone().sub(start)
  const h=dir.x*dir.x+dir.z*dir.z
  const d=h>.015?(v.x*dir.x+v.z*dir.z)/h:v.dot(dir)
  if(d<0||d>p.range||d>=nearest)continue
  v.addScaledVector(dir,-d)
  v.y+=.5*p.drop*(d/p.speed)**2
  if(v.length()>hitRadius[s.difficulty])continue
  const ray=t.pos.clone().sub(look.cam)
  if(s.blocked?.(look.cam,ray.normalize(),look.cam.distanceTo(t.pos)))continue
  nearest=d;choice=t
 }
 return choice
}
export function prediction(s,look){
 const {start,dir}=shotLine(s,look),p=s.profile
 if(p.lock)return null
 const point=vec()
 const sample=d=>{
  point.copy(start).addScaledVector(dir,d)
  point.y-=.5*p.drop*(d/p.speed)**2
  return point.y<=floorAt(point.x,point.z)||s.collide?.(point)
 }
 for(let distance=10;distance<=p.range+10;distance+=10){
  if(sample(Math.min(distance,p.range))){
   let lo=distance-10,hi=Math.min(distance,p.range)
   for(let i=0;i<6;i++){
    const mid=(lo+hi)*.5
    if(sample(mid))hi=mid;else lo=mid
   }
   sample(hi)
   return {pos:point,distance:hi,seconds:hi/p.speed}
  }
 }
 return null
}
export class Flight{
 constructor(mode,difficulty,variant,opt,notify=()=>{}){
  this.mode=mode;this.difficulty=difficulty;this.variant=variant
  this.opt=opt;this.airframe=Object.hasOwn(craft,opt.airframe)?opt.airframe:'scout'
  this.frame=craft[this.airframe];this.slot=0;this.pulses=[]
  this.event=notify
  this.time=0;this.duration=Number(opt.duration);this.wave=0
  this.pos=vec();this.vel=vec();this.pilot=false;this.zoom=0
  this.score=0;this.kills=0;this.dodges=0;this.shields=0;this.hits=0;this.shots=0;this.damage=0;this.crashes=0;this.resets=0
  this.threats=[];this.streak=0
  this.targets=mode===1?[]:routes.map(([x,z,dx,dz],i)=>({x,z,dx,dz,pos:vec(x,6.45,z),i,hp:4,respawn:0,angle:dx?Math.PI/2:0,flash:0}))
  this.cool=0;this.hit=0;this.flash=0;this.fired=0
  this.spawn()
 }
 spawn(){
  this.vertical=this.airframe!=='jet';this.vtolBlend=Number(this.vertical);this.boost=false
  this.pulses.length=0;this.lockTime=0;this.locked=null;this.warned=false;this.recharge=[0,0,0];this.fired=0
  if(this.vertical){this.pos.set(0,74,355);this.vel.set(0,0,0)}
  else{this.pos.set(0,155,698);this.vel.set(0,0,-this.frame.cruise)}
  if(this.mode!==1&&this.opt.startRange)this.pos.z=routes[0][1]+this.opt.startRange
  this.yaw=0;this.bank=0;this.pitch=0;this.turn=0;this.pitchRate=0;this.rollRate=0
  this.viewBank=0;this.cameraLift=0;this.pendingX=0;this.pendingY=0
  this.grounded=false;this.assisted=false
  this.energy=100;this.invulnerable=1.25;this.phase=0;this.threats.length=0;this.next=3.2
  this.throttle=0;this.zoom=0
 }
 reset(){
  this.spawn();this.resets++;this.streak=0
  if(this.targets.length&&this.opt.startRange){
   const first=this.targets[0]
   first.dx=0;first.pos.set(first.x,6.45,first.z);first.respawn=0;first.hp=4;first.flash=0
  }
  this.event('message','已返回起点')
 }
 damagePlayer(amount){
  if(this.invulnerable>0||this.phase>0)return
  this.flash=.6;this.damage++;this.streak=0;this.energy=Math.max(0,this.energy-amount);this.invulnerable=1.25
  this.event('impact')
  if(!this.energy)this.crash()
 }
 crash(){
  this.crashes++;this.streak=0;this.score=Math.max(0,this.score-200);this.flash=.8;this.spawn()
  this.event('crash')
 }
 get profile(){return shotProfile(this.slot,this.opt)}
 setSlot(n){
  if(this.mode===1||this.slot===n)return
  this.slot=n;this.locked=null;this.lockTime=0
  this.event('message',this.profile.name)
 }
 updateLock(dt){
  if(this.slot!==2||this.mode===1)return
  const candidate=targetAt(this,aim(this),true)
  const allowed=candidate&&candidate.pos.distanceTo(this.pos)<=this.profile.lock
  if(!allowed||candidate!==this.locked)this.lockTime=0
  this.locked=allowed?candidate:null
  if(this.locked&&this.lockTime<1){
   this.lockTime=Math.min(1,this.lockTime+dt/.95)
   if(this.lockTime===1)this.event('acquired')
  }
 }
 special(){
  if(this.cool>0||this.mode===0)return
  this.cool=[6,8,10][this.difficulty];this.phase=1.25
  this.event('shift')
 }
 fire(){
  if(this.mode===1||this.fired>0)return
  const p=this.profile
  if(this.recharge[this.slot]>0)return
  if(p.lock&&(!this.locked||this.lockTime<1||this.locked.respawn>0||this.locked.pos.distanceTo(this.pos)>p.lock))return
  this.fired=.09;this.recharge[this.slot]=p.interval;this.shots++
  const {start,dir}=shotLine(this)
  this.pulses.push({pos:start,dir,slot:this.slot,p,travel:0,time:0,target:this.locked})
  this.event('pulse',{slot:this.slot})
  this.locked=null;this.lockTime=0
 }
 registerHit(t,shot){
  this.hit=.19;this.hits++;t.flash=.11
  t.hp=Math.max(0,t.hp-shot.p.damage)
  this.event('hit',t.pos.clone())
  if(!t.hp){
   t.respawn=7.5;this.kills++;this.streak++
   if(t.i===0&&!this.opt.startRange&&this.difficulty>0)t.dx=this.difficulty===2?140:88
   this.score+=500
   this.event('destroy',t.pos.clone())
  }
 }
 advanceShots(dt){
  for(let i=this.pulses.length-1;i>=0;i--){
   const o=this.pulses[i],p=o.p
   const step=Math.min(dt,(p.range-o.travel)/p.speed)
   if(o.target&&o.target.respawn<=0){
    const towards=o.target.pos.clone().sub(o.pos).normalize()
    o.dir.lerp(towards,1-Math.exp(-8*step)).normalize()
   }
   const delta=o.dir.clone().multiplyScalar(p.speed*step)
   delta.y-=p.drop*step*(o.time+step*.5)
   const len=delta.length(),path=delta.normalize()
   let hit=null,at=len
   for(const t of this.targets){
    if(t.respawn>0)continue
    const off=t.pos.clone().sub(o.pos)
    const along=clamp(off.dot(path),0,len)
    const radius=hitRadius[this.difficulty]
    if(along<=at&&off.addScaledVector(path,-along).lengthSq()<radius*radius){
     hit=t;at=along
    }
   }
   const blocked=this.blocked?.(o.pos,path,at,0)
   o.time+=step;o.travel+=p.speed*step
   o.pos.addScaledVector(path,at)
   const groundHit=o.pos.y<floorAt(o.pos.x,o.pos.z)
   if(blocked||groundHit||hit||o.travel>=p.range-.0001){
    if(hit&&!blocked&&!groundHit)this.registerHit(hit,o)
    else if(blocked||groundHit)this.event('dust',o.pos.clone())
    this.pulses.splice(i,1)
   }
  }
 }
 get waveType(){return this.variant||1+(this.wave%4)}
 launchWave(){
  const type=this.waveType,side=this.wave%2?1:-1,c=incoming[type]
  this.wave++;this.next=[8,6.1,4.7][this.difficulty];this.warned=false
  for(const j of type===3?[-1,1]:[side]){
   const a=this.yaw+j*[0,.52,.66,.79,.28][type]
   const pos=this.pos.clone().addScaledVector(vec(Math.sin(a),0,-Math.cos(a)),c.span)
   pos.y=Math.max(floorAt(pos.x,pos.z)+12,type===1||type===4?18:this.pos.y+42)
   const dir=this.pos.clone().sub(pos).normalize()
   this.threats.push({pos,dir,age:0,type,speed:c.speed*[.85,1,1.16][this.difficulty]*this.opt.waveScale*.01,side:j,trail:[],traveled:0,
    delay:type===3&&j===1?.36:0})
  }
  this.event('wave',type)
 }
 updateThreats(dt){
  this.next-=dt
  if(!this.warned&&this.next<=incoming[this.waveType].wait){this.warned=true;this.event('warning')}
  if(this.next<=0)this.launchWave()
  for(let i=this.threats.length-1;i>=0;i--){
   const o=this.threats[i]
   if(!o)continue
   if((o.delay-=dt)>0)continue
   o.age+=dt
   const dest=this.pos.clone().sub(o.pos),gap=dest.length()
   const spec=incoming[o.type],wish=dest.clone().normalize()
   const arc=smooth(105,258,gap)
   if(gap>(o.type===2?46:29)&&o.dir.dot(dest)>0){
    if(o.type===1)wish.y+=arc*.16
    if(o.type===3)wish.applyAxisAngle(yAxis,o.side*arc*.26)
    if(o.type===4)wish.applyAxisAngle(yAxis,arc*.045*Math.sin(o.age*3))
    o.dir.lerp(wish.normalize(),1-Math.exp(-spec.turn*(o.type===4?1.78:1.13)*dt)).normalize()
   }
   if(!o.trail.length||o.pos.distanceToSquared(o.trail[0])>9){
    o.trail.unshift(o.pos.clone());if(o.trail.length>24)o.trail.pop()
   }
   const step=Math.min(o.speed*dt,spec.range-o.traveled)
   const blocked=this.blocked?.(o.pos,o.dir,step,0)
   o.pos.addScaledVector(o.dir,step);o.traveled+=step
   const phased=this.phase>0&&gap<46
   const contact=gap<7.9&&!blocked
   const gone=o.traveled>=spec.range||o.dir.dot(dest)<0||blocked||o.pos.y<floorAt(o.pos.x,o.pos.z)
   if(phased||contact||gone){
    this.threats.splice(i,1)
    if(contact&&!phased)this.damagePlayer([18,25,34][this.difficulty])
    else{
     if(phased)this.shields++
     this.dodges++;this.streak++;this.score+=250
     this.event('evade',o.pos.clone())
    }
   }
  }
 }
 toggleMode(){
  if(!this.frame.vtol)return
  this.vertical=!this.vertical
  this.event('message',this.vertical?'切换至垂直飞行':'切换至平飞')
 }
 steer(dt,input){
  const {key:k,dx,dy}=input,opt=this.opt,f=this.frame
  const brake=!!k('Space')&&this.vertical
  const scale=opt.sensitivity*.0000185*(this.pilot?opt.firstSens*.01:1)*(1+this.zoom*(opt.zoomSens*.01-1))
  const yawAxis=opt.axis==='yaw'
  const h=k('KeyD')-k('KeyA')+input.yaw,b=k('KeyE')-k('KeyQ')+input.roll
  const p=k('ArrowDown')-k('ArrowUp')-input.pitch
  // Preserve short flicks across a slow frame.
  this.pendingX=clamp(this.pendingX+dx*scale*(yawAxis?opt.yawSens:opt.rollSens)*.01,-.68,.68)
  this.pendingY=clamp(this.pendingY+dy*scale*opt.pitchSens*.01*(opt.reverse?1:-1),-.55,.55)
  const mx=clamp(this.pendingX/dt,-4.3,4.3),my=clamp(this.pendingY/dt,-3.2,3.2)
  this.pendingX-=mx*dt;this.pendingY-=my*dt
  const response=(16.8-opt.inertia*.109)*f.handling
  const wing=1-this.vtolBlend
  const speed=(axis,i,keys,mouse)=>{
   const id=axis+'Sens',{rate,max}=rotationRates[id]
   const factor=f[axis]*this.vtolBlend+(f.wing?.[i]||0)*wing
   return clamp((keys*rate*opt[id]*.01+mouse)*factor,-max,max)
  }
  this.turn=damp(this.turn,speed('yaw',2,h,yawAxis?mx:0),response,dt)
  this.pitchRate=damp(this.pitchRate,speed('pitch',0,p,my),response,dt)
  this.rollRate=damp(this.rollRate,speed('roll',1,b,yawAxis?0:mx),response,dt)
  // Rotate around the local axes. Banked back pressure changes heading. Keep
  // the wing camera continuous when a loop takes pitch through vertical.
  const turn=this.turn+wing*Math.sin(this.bank)*.32
  const attitude=new Quaternion().setFromEuler(new Euler(this.pitch,-this.yaw,-this.bank,'YXZ'))
  attitude.premultiply(new Quaternion().setFromAxisAngle(yAxis,-turn*dt))
  attitude.multiply(new Quaternion().setFromEuler(new Euler(this.pitchRate*dt,0,-this.rollRate*dt,'XYZ')))
  const lastBank=this.bank
  const e=new Euler().setFromQuaternion(attitude,'YXZ')
  this.yaw+=angle(-e.y-this.yaw)
  this.pitch=e.x;this.bank=-e.z
  const change=angle(this.bank-lastBank)
  if(Math.abs(change)>Math.PI/2)this.viewBank=angle(this.viewBank+change)
  const assist=opt.level*.01
  if(brake||(!p&&!dy))this.pitch=damp(this.pitch,0,brake?5:assist*.82*(1-this.zoom),dt)
  if(brake||(!b&&(yawAxis||!dx)))this.bank=damp(this.bank,0,brake?5.7:assist*2.48,dt)
  const follow=Math.sin(this.bank)*f.follow
  const target=this.bank+angle(follow-this.bank)*this.vtolBlend
  const relative=angle(this.viewBank-this.bank)
  const followSpeed=15*smooth(.028,.36,Math.cos(this.pitch))
  const lagged=relative+angle(target-this.bank-relative)*(1-Math.exp(-followSpeed*dt))
  this.viewBank=angle(this.bank+lagged*this.vtolBlend)
 }
 fly(dt,input){
  const {key:k}=input,opt=this.opt,f=this.frame
  if(f.vtol)this.vtolBlend=clamp(this.vtolBlend+(this.vertical?1:-1)*dt/f.transition,0,1)
  const rotor=smooth(0,1,this.vtolBlend),wing=1-rotor
  const brake=this.assisted=!!k('Space')&&this.vertical
  this.boost=!!(k('ShiftLeft')||(!this.vertical&&k('Space')))
  const lift=clamp(k('KeyW')-k('KeyS')+input.lift,-1,1)
  const response=(9-.056*opt.inertia)*f.handling
  this.throttle=damp(this.throttle,brake?0:lift,response,dt)
  const speed=Math.hypot(this.vel.x,this.vel.z)
  const forward=vec(Math.sin(this.yaw),0,-Math.cos(this.yaw))
  const right=vec(-forward.z,0,forward.x)
  const up=vec(0,1,0).applyEuler(new Euler(this.pitch,-this.yaw,-this.bank,'YXZ'))
  const nose=forward.clone().multiplyScalar(Math.cos(this.pitch))
  nose.y=Math.sin(this.pitch)
  const drift=this.vel.dot(right),travel=this.vel.dot(forward)
  const inertia=(1.4-opt.inertia*.0077)*f.mass
  if(rotor>0){
   // Throttle drives rotor load, never altitude. Release keeps residual
   // climb. Banking loses support and lowering the nose turns height into speed.
   const gravity=26,trim=gravity-f.sink*opt.sink*.01
   const power=this.throttle>0?gravity+f.lift*opt.liftPower*.01:1.4
   const thrust=trim+(power-trim)*Math.abs(this.throttle)+(this.boost?6.5:0)
   const drag=f.drag+.0054*speed
   const vertical=up.y*(.62+.38*Math.abs(up.y))
   const noseUp=Math.sin(this.pitch)
   const pull=clamp(noseUp*15,0,7)*clamp(this.pitchRate*1.4,0,1)*Math.max(0,up.y)
   const exchange=clamp(Math.max(0,travel)*noseUp*.31,-10,10)+pull
   const cushion=(1-smooth(3,14,this.pos.y-floorAt(this.pos.x,this.pos.z)))*Math.max(0,-this.vel.y)*.91*Math.max(0,up.y)*(1+Math.min(0,this.throttle))
   const accelY=thrust*vertical-gravity+exchange+cushion
   if(brake){
    this.vel.multiplyScalar(Math.exp(-4.75*rotor*dt))
   }else{
    const r=rotor*inertia*dt
    this.vel.x+=(thrust*up.x-drag*this.vel.x-.23*drift*right.x)*r
    this.vel.z+=(thrust*up.z-drag*this.vel.z-.23*drift*right.z)*r
    this.vel.y+=(accelY-(.51+.011*Math.abs(this.vel.y))*this.vel.y)*r
   }
  }
  if(wing>0){
   const desired=f.cruise+this.throttle*(this.throttle>0?f.top-f.cruise:f.cruise-f.min)+(this.boost?f.extra:0)
   const magnitude=this.vel.length()
   const supported=smooth(f.min*.84,f.cruise*.78,magnitude)
   const glide=damp(magnitude,desired,1.32*inertia,dt*wing)
   const path=nose.clone().multiplyScalar(glide)
   const follow=(2.2+supported*1.5)*inertia
   if(magnitude>.1)this.vel.setLength(glide)
   this.vel.lerp(path,1-Math.exp(-follow*wing*dt))
   this.vel.y-=wing*(1-supported*Math.max(0,up.y))*32*dt
  }
  this.pos.addScaledVector(this.vel,dt)
  if(Math.abs(this.pos.x)>792||Math.abs(this.pos.z)>1000){
   // A new pass comes back into the arena instead of sticking to an invisible wall.
   const x=this.pos.x,z=this.pos.z
   this.yaw=Math.atan2(-x,z);this.pitch=0;this.bank=this.viewBank=0
   this.pos.set(clamp(x*.92,-730,730),Math.max(this.pos.y,115),clamp(z*.92,-920,920))
   this.vel.set(Math.sin(this.yaw),0,-Math.cos(this.yaw)).multiplyScalar(speed*.86)
   this.threats.length=0;this.pulses.length=0;this.next=3;this.warned=false
   this.locked=null;this.lockTime=0
   this.event('message','训练场边界 · 已转向场内')
  }
  if(this.pos.y>430){this.pos.y=430;this.vel.y=Math.min(0,this.vel.y)}
  const floor=floorAt(this.pos.x,this.pos.z)+2.6
  const wall=this.collide?.(this.pos)
  this.grounded=this.pos.y<=floor
  if(this.grounded||wall){
   if(this.invulnerable<=0&&(this.vel.y < -12.8||speed>20||Math.abs(this.bank)>1.2||wall))this.crash()
   else{
    this.vel.multiplyScalar(Math.exp(-8*dt));this.pos.y=Math.max(floor,this.pos.y)
    this.vel.y=Math.max(0,this.vel.y)
   }
  }
  this.cameraLift=damp(this.cameraLift,clamp(-this.vel.y*.103,-1.53,1.88),6.4,dt)
 }
 step(dt,input){
  if(!(dt>0))return
  this.time+=dt
  const k=input.key
  for(const field of ['cool','phase','flash','hit','fired','invulnerable'])this[field]=Math.max(0,this[field]-dt)
  for(let i=0;i<this.recharge.length;i++)this.recharge[i]=Math.max(0,this.recharge[i]-dt)
  this.steer(dt,input)
  this.fly(dt,input)
  this.zoom=damp(this.zoom,k('Zoom'),13,dt)
  for(const t of this.targets){
   if(t.respawn>0){t.respawn-=dt;if(t.respawn<=0)t.hp=4;else continue}
   t.flash=Math.max(0,t.flash-dt)
   const a=this.time*[.066,.116,.166][this.difficulty]*(1+.12*(t.i%3))
   t.pos.x=t.x+t.dx*Math.sin(a);t.pos.z=t.z+t.dz*Math.sin(a)
   t.angle=(t.dx?Math.PI/2:0)+(Math.cos(a)<0?Math.PI:0)
  }
  this.advanceShots(dt)
  this.updateLock(dt)
  if(this.mode!==1&&k('Fire')&&this.fired<=0)this.fire()
  if(this.mode!==0)this.updateThreats(dt)
 }
 get accuracy(){return this.shots?Math.round(this.hits/this.shots*100):0}
 get ended(){return this.duration>0&&this.time>=this.duration}
}
