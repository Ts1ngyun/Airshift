import {initAirPatrol,advanceAirPatrol} from './air-patrol.js'
import {updateSupply,supplyHitPause} from './supply.js'
import {movePatrol} from './patrol.js'
import {unitName} from './units.js'
import {concealed,advanceStage,initStage,activeAA} from './stage.js'
import {makeMagazine,takeRound,advanceMagazine,retimeMagazine} from './magazine.js'
import {Vector3,Quaternion,Euler} from 'three'

import {queueWave,advanceWave,breakLocks,rememberPose,touchesHull,inFront} from './arcade.js'
import {craft,shotProfile,incoming,loadoutFor,supports,selectable,pointsFor,lockSeconds,flightBand,defaultHeight,openingSeconds} from './tuning.js'
import {region,river,roadX,roadZ,ground,floorAt} from './region.js'
export {region,river,roadX,roadZ,ground,floorAt}
import {spawnRival,moveRival} from './duel.js'
import {concise} from './scoring.js'
const angle=x=>Math.atan2(Math.sin(x),Math.cos(x))
export const modes=['靶场训练','导弹规避','综合训练','狗斗模式']
export const modeName=(id,mode)=>id==='transport'&&mode===0?'自由飞行':modes[mode]
export const levels=['入门','标准','挑战']
export const variants=['混合',...incoming.slice(1).map(i=>i.name)]
export const presets={
 classic:{scoutKeyRoll:100,axis:'roll',reverse:true,inertia:52,level:8,sink:100},
 tutorial:{scoutKeyRoll:145,axis:'yaw',reverse:false,inertia:52,level:0,sink:100},
 stable:{scoutKeyRoll:100,axis:'yaw',reverse:false,inertia:25,level:78,sink:35},
 manual:{scoutKeyRoll:100,axis:'roll',reverse:true,inertia:62,level:0,sink:120}
}
export const defaults={...presets.classic,loadouts:{},cockpit:true,telemetry:false,startHeight:0,mouseResponse:65,drift:100,groundPace:100,wavePace:100,defense:true,airframe:'scout',startRange:0,lockLimit:0,rangeScale:100,dropScale:100,travelScale:100,waveScale:100,waveSpeeds:{},showTypes:false,showArc:true,
 sensitivity:100,pitchSens:100,rollSens:100,yawSens:100,firstSens:100,zoomSens:52,
 pitchCockpitSens:100,rollCockpitSens:100,yawCockpitSens:100,
 descentPower:100,flightSpeed:100,
 liftPower:100,follow:100,fov:65,volume:38,shake:true,quality:'low',modelDetail:'follow',aaAccuracy:55,scoring:'viewer',feel:{},duration:120}
export const jetBoost={duration:5,coolTime:4}
// Approximate screen roll of one keyboard demonstration. Keep this gain
// separate from the saved mouse and stick sensitivity and other aircraft.
export const keyRollGain=opt=>opt.airframe==='scout'&&opt.scoutKeyRoll===145?1.45:1
export const rotationRates={
 pitchSens:{rate:1.17,max:3.2},
 rollSens:{rate:2.14,max:4.3},
 yawSens:{rate:1.42,max:3.6}
}
export const clamp=(v,a,b)=>Math.min(b,Math.max(a,v))
export const damp=(a,b,k,t)=>a+(b-a)*(1-Math.exp(-k*t))
export const vec=(...p)=>new Vector3(...p)
export const smooth=(a,b,t)=>{const x=clamp((t-a)/(b-a),0,1);return x*x*(3-2*x)}
const yAxis=vec(0,1,0)
const paths={
 standard:{category:'light',durability:40,pace:1},runner:{category:'light',durability:30,pace:1.34},
 tank:{category:'armor',durability:100,pace:.48},lightTank:{category:'armor',durability:100,pace:.82},
 hauler:{category:'armor',durability:100,pace:.69},air:{category:'air',durability:50,pace:1.25},
 dummy:{category:'dummy',durability:40,pace:0}
}
const routes=[
 [0,55,0,0],[280,-112,0,166],[-392,-130,0,206],[106,-300,40,0],
 [-435,380,97,0],[0,-545,0,168],[460,55,70,0],[280,516,0,166],
 [-392,661,0,105],[-392,-630,0,124],[95,710,155,0],[533,-425,0,227],
 [75,15,75,0,'air'],[-175,-400,180,0,'air'],
 [-66,55,0,0,'dummy'],[134,55,0,0,'dummy'],[52,-300,0,0,'dummy'],
 [846,-475,0,446,'air'],[-368,-1105,290,0,'air'],
 [0,-159,90,0,'air'],[858,-435,0,266,'runner'],
 [325,-300,153,0,'tank'],[-392,193,0,100,'lightTank']
]
export const targetKinds=routes.map((r,i)=>r[4]??['standard','runner','hauler'][i%3])
function makeMark([x,z,dx,dz,,height=6.45],i,classic){
 const kind=targetKinds[i],{category,durability}=paths[kind],full=classic?durability:100
 const airframe=kind==='air'?({12:'scout',13:'heavy',17:'jet',18:'transport',19:'scout'})[i]:undefined
 if(airframe)height=floorAt(x,z)+flightBand[airframe]
 return {x,z,dx,dz,airframe,pos:vec(x,height,z),i,kind,category,hp:full,full,respawn:0,angle:dx?Math.PI/2:0,flash:0}
}
export function aim(s){
 const blend=s.pilot?1:s.zoom
 const body=new Quaternion().setFromEuler(new Euler(s.pitch,-s.yaw,-s.bank,'YXZ'))
 const bank=s.pilot?0:(s.twist??(angle(s.bank-s.viewBank)*(1-blend)))
 const q=body.clone().multiply(new Quaternion().setFromAxisAngle(vec(1,0,0),-.029+.008*blend))
 q.multiply(new Quaternion().setFromAxisAngle(vec(0,0,1),bank))
 const dir=vec(0,0,-1).applyQuaternion(q)
 const up=vec(0,1,0).applyQuaternion(q),lateral=vec(1,0,0).applyQuaternion(q)
 // Keep the sight tied to the airframe. The lateral chase arm lags a
 // rolling rotorcraft, while a wing-borne camera banks with the pilot.
 const tilt=Math.cos(bank),side=Math.sin(bank)
 const orbit=s.vtolBlend*s.opt.follow*.01
 // The jet uses a centred chase camera in cruise. Morph continuously
 // back to the higher rotorcraft sight line as the aircraft transitions.
 const cruise=s.airframe==='jet'?1-s.vtolBlend:0
 const offset=(.11*(1-cruise)-orbit*(.154*(1-tilt)-.033*side*side))*(1-blend)
 const offsetX=(.014*side+.145*s.armLag)*orbit*(1-blend)
 const arm=({scout:20.8,heavy:23.8,jet:27+16*cruise,transport:35})[s.airframe]
 const focal=2*Math.tan(s.opt.fov*Math.PI/360)*arm
 const rise=(.09+.03*cruise+offset)*focal+s.cameraLift*s.opt.follow*.01
 const cam=s.pos.clone().addScaledVector(up,rise*(1-blend)+.8*blend)
 cam.addScaledVector(lateral,focal*offsetX)
 cam.addScaledVector(dir,-arm+(arm+2.4)*blend)
 cam.y=Math.max(cam.y,floorAt(cam.x,cam.z)+1)
 return {cam,rot:q,dir,up,offset,offsetX}
}
// Looking back only changes the rendered camera. Flight and the forward
// sight still use aim(), including any training effects already in motion.
export function cameraView(s){
 if(!s.rear)return aim(s)
 const follow=aim({...s,pilot:false,zoom:0,twist:null})
 const rot=follow.rot.multiply(new Quaternion().setFromAxisAngle(yAxis,Math.PI))
 const dir=vec(0,0,-1).applyQuaternion(rot),up=vec(0,1,0).applyQuaternion(rot)
 const distance=follow.cam.distanceTo(s.pos)
 const cam=s.pos.clone().addScaledVector(dir,-distance).addScaledVector(up,distance*.13)
 cam.y=Math.max(floorAt(cam.x,cam.z)+1,cam.y)
 return {cam,dir,up,rot,offset:0,offsetX:0}
}
export function targetAt(s,{cam,dir},wide=false,profile=s.profile,travel=null){
 let best=Infinity,chosen=null
 for(const t of s.targets){
   if(t.respawn>0||!selectable(profile,t)||(profile.lock&&(concealed(t)&&s.locked!==t||!inFront(s,t.pos))))continue
   const v=t.pos.clone().sub(cam),distance=v.dot(dir)
   if(distance<=0||distance>1800)continue
   // A radar pulse can pick up a visible airborne marker only once it is close.
   if(travel!==null&&(v.lengthSq()>Math.min(profile.terminal,profile.range-travel)**2||concealed(t)))continue
   const radius=4.6+distance*(wide?.095:[.018,.009,.003][s.difficulty])
   const weight=Math.max(0,v.lengthSq()-distance*distance)/(radius*radius)
   // Keep a distant marker for the out-of-range label only when no
   // compatible marker in the selection ring is within reach.
   const limit=profile.lock||profile.range
   const inRange=travel!==null||s.pos.distanceToSquared(t.pos)<=limit*limit
   const keep=wide&&profile.keepLock&&s.lockTime===1&&t===s.locked&&inRange
   const priority=keep?-1:weight+(inRange?0:2)
   if((travel===null&&weight>1)||priority>=best)continue
   if(s.blocked?.(cam,v.normalize(),cam.distanceTo(t.pos)))continue
   best=priority;chosen=t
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
const hitRadius=(s,t)=>[6.4,5.25,4.25][s.difficulty]*(t.kind==='dummy'?.62:1)
export function arcTarget(s,look){
 const {start,dir}=shotLine(s,look),p=s.profile
 let nearest=Infinity,choice=null
 for(const t of s.targets){
  if(t.respawn>0||!supports(p,t))continue
  const v=t.pos.clone().sub(start)
  const h=dir.x*dir.x+dir.z*dir.z
  const d=h>.015?(v.x*dir.x+v.z*dir.z)/h:v.dot(dir)
  if(d<0||d>p.range||d>=nearest)continue
  v.addScaledVector(dir,-d)
  v.y+=.5*p.drop*(d/p.speed)**2
  if(v.length()>hitRadius(s,t))continue
  const ray=t.pos.clone().sub(look.cam)
  if(s.blocked?.(look.cam,ray.normalize(),look.cam.distanceTo(t.pos)))continue
  nearest=d;choice=t
 }
 return choice
}
export function prediction(s,look){
 const {start,dir}=shotLine(s,look),p=s.profile
 if(!p||p.lock||p.wire||p.terminal)return null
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
  this.loadout=mode===1?[]:loadoutFor(opt)
  this.armed=this.loadout.length>0
  this.modeName=modeName(this.airframe,mode)
  this.event=notify
  this.time=0;this.patrolClock=0;this.duration=Number(opt.duration);this.wave=0
  this.pos=vec();this.vel=vec();this.pilot=false;this.zoom=0
  this.score=0;this.kills=0;this.dodges=0;this.shields=0;this.hits=0;this.shots=0;this.damage=0;this.crashes=0;this.resets=0
  this.threats=[];this.streak=0
  this.groundUnits=[];this.footmen=[];this.effects=[]
  this.duel=mode===3&&this.armed
  this.targets=this.armed&&!this.duel?routes.map((r,i)=>makeMark(r,i,opt.scoring==='classic')):[]
  this.cool=0;this.repairCool=0;this.hit=0;this.flash=0;this.fired=0
  this.spawn();initStage(this)
 }
 spawn(){
  this.laserLatched=false
  this.footmen.length=0;this.effects.length=0;this.aaTime=4.5;this.roadTime=3.9;this.lastSource=null;this.pendingType=0
  for(const t of this.targets)t.sceneTurn=null
  this.supplySite=null;this.supplyTime=0;this.supplyReady=false;this.supplyPause=0
  this.magazines=this.loadout.map(id=>makeMagazine(id,this.opt))
  this.vertical=this.airframe!=='jet';this.vtolBlend=Number(this.vertical);this.boost=false
  this.boostHeat=0;this.boostHot=false
  this.pulses.length=0;this.lockTime=0;this.locked=null;this.warned=false;this.recharge=this.loadout.map(()=>0);this.fired=0;this.lastHit=null
  if(this.vertical){this.pos.set(0,0,355);this.vel.set(0,0,0)}
  else{this.pos.set(0,0,698);this.vel.set(0,0,-this.frame.cruise*this.speedFactor)}
  if(this.armed&&!this.duel&&this.opt.startRange)this.pos.z=routes[0][1]+this.opt.startRange
  const start=this.opt.startHeight||defaultHeight(this.airframe)
  this.pos.y=floorAt(this.pos.x,this.pos.z)+Math.min(start,this.frame.ceiling)
  this.peak=Math.max(this.peak||0,this.pos.y-floorAt(this.pos.x,this.pos.z))
  this.altitudeTrail=[];this.sampleIn=0;this.startTime=this.time
  this.yaw=0;this.bank=0;this.pitch=0;this.turn=0;this.pitchRate=0;this.rollRate=0
  this.returnHeading=null;this.lastTwist=0;this.twist=null;this.wingLag=0
  this.lowSpeed=false;this.drives=Array.from({length:3},()=>({keys:0,pointer:0}))
  this.viewBank=0;this.armLag=0;this.cameraLift=0;this.pendingX=0;this.pendingY=0
  this.grounded=false;this.assisted=false;this.rear=false;this.balancing=false
  this.previousPose=null;this.releasedWave=null;this.energy=100;this.invulnerable=1.25;this.phase=0;this.threats.length=0;this.next=3.2
  this.throttle=0;this.zoom=0;this.repairLeft=0
  initAirPatrol(this)
  if(this.duel){this.next=5;this.duelShot=0;spawnRival(this)}
 }
 clearPointer(){
  this.pendingX=this.pendingY=0
  for(const drive of this.drives)drive.pointer=0
 }
 reset(){
  this.spawn();this.resets++;this.streak=0
  if(!this.duel&&this.targets.length&&this.opt.startRange){
   const first=this.targets[0]
   first.dx=0;first.angle=0;first.patrol=null
   first.pos.set(first.x,6.45,first.z);first.respawn=0;first.hp=first.full;first.flash=0
  }
  this.event('message','已返回起点')
 }
 damagePlayer(amount,source,sourceLabel){
  if(!amount||this.invulnerable>0)return
  this.supplyPause=supplyHitPause
  this.flash=.6;this.damage++;this.streak=0;this.energy=Math.max(0,this.energy-amount);this.invulnerable=.15
  if(source)this.lastSource={until:this.time+1.8,name:sourceLabel??(source.kind==='ground'?'步兵':unitName(source)),value:concise(amount)}
  this.event('impact')
  if(!this.energy)this.crash()
 }
 crash(){
  this.crashes++;this.streak=0;this.score=Math.max(0,this.score-200);this.flash=.8;this.spawn()
  this.event('crash')
 }
 get speedFactor(){return (this.opt.flightSpeed??100)*.01}
 applyTuning(){
  for(const mag of this.magazines)retimeMagazine(mag,this.opt)
 }
 get profile(){return shotProfile(this.slot,this.opt,this.loadout,this.duel)}
 setSlot(n){
  if(!Number.isInteger(n)||!this.loadout[n]||this.slot===n)return
  // Freeze each active cursor effect at the most recent sight direction.
  if(this.profile.wire){
   const {dir}=shotLine(this)
   for(const o of this.pulses)if(o.p.wire)o.dir.copy(dir)
  }
  this.slot=n;this.locked=null;this.lockTime=0
  this.event('message',this.profile.name)
 }
 cycleSlot(){
  if(this.armed)this.setSlot((this.slot+1)%this.loadout.length)
 }
 updateLock(dt){
  if(this.rear){this.lockTime=0;this.locked=null;return}
  if(!this.armed||this.slot!==1)return
  const p=this.profile
  if(!p.lock)return
  const candidate=targetAt(this,aim(this),true,p)
  const allowed=candidate&&candidate.pos.distanceTo(this.pos)<=p.lock
  if(!allowed||candidate!==this.locked)this.lockTime=0
  this.locked=allowed?candidate:null
  if(this.locked&&this.lockTime<1){
   const progress=this.lockTime+dt/lockSeconds
   this.lockTime=progress>=1-1e-9?1:progress
   if(this.lockTime===1)this.event('acquired')
  }
 }
 special(){
  if(this.cool>0||!this.opt.defense)return false
  this.cool=30;this.phase=5;this.laserLatched=false
  breakLocks(this)
  this.event('shift')
  return true
 }
 repair(){
  if(this.repairCool>0)return false
  const recovered=Math.min(35,100-this.energy)
  if(recovered<=0){this.event('message','机体耐久已满');return false}
  this.repairLeft=2
  this.repairCool=20
  this.event('repair',recovered)
  return true
 }
 fire(){
  if(!this.armed||this.rear||this.fired>0)return
  const p=this.profile
  if(this.recharge[this.slot]>0)return
  if(p.lock&&(!this.locked||this.lockTime<1||this.locked.pos.distanceTo(this.pos)>p.lock||targetAt(this,aim(this),true,p)!==this.locked))return
  if(!takeRound(this.magazines[this.slot]))return
  this.fired=Math.min(.09,p.interval);this.recharge[this.slot]=p.interval;this.shots++
  const {start,dir}=shotLine(this)
  this.pulses.push({pos:start,dir,slot:this.slot,p,travel:0,time:0,target:p.lock?this.locked:null})
  this.event('pulse',{slot:this.slot,effect:p.wire||p.lock||p.terminal?2:p.interval>=.3?1:0})
  if(!p.keepLock){this.locked=null;this.lockTime=0}
 }
 registerHit(t,shot){
  const value=pointsFor(shot.p,t)
  if(!value||t.respawn>0)return
  this.hit=.19;this.hits++;t.flash=.11
  t.hp=Math.max(0,concise(t.hp-value))
  this.lastHit={value,viewer:shot.p.viewer,until:this.time+.65}
  this.event('hit',t.pos.clone())
  if(!t.hp){
   t.sceneTurn=null;t.respawn=this.duel?3:t.kind==='laser'?Infinity:t.kind==='aa'?20:7.5;this.kills++;this.streak++
   if(this.locked===t){this.locked=null;this.lockTime=0}
   if(this.duel){
    this.threats=this.threats.filter(o=>o.started)
    this.warned=false;this.next=7
   }
   this.score+=500
   this.event('destroy',t.pos.clone())
  }
 }
 advanceShots(dt){
  for(let i=this.pulses.length-1;i>=0;i--){
   const o=this.pulses[i],p=o.p
   const step=Math.min(dt,(p.range-o.travel)/p.speed)
   // A released effect owns its original marker. A removed marker must
   // never reattach on respawn or inherit another slot's selection.
   if(o.target?.respawn>0){o.target=null;o.finishedTracking=true}
   if(p.terminal&&!o.target&&!o.finishedTracking){
    o.target=targetAt(this,{cam:o.pos,dir:o.dir},true,p,o.travel)
   }
   if(p.wire&&this.slot===o.slot){
    // Re-selecting this slot also resumes every cursor effect still visible.
    o.dir.lerp(shotLine(this).dir,1-Math.exp(-15*step)).normalize()
   }else if(o.target&&o.target.respawn<=0){
    const towards=o.target.pos.clone().sub(o.pos).normalize()
    o.dir.lerp(towards,1-Math.exp(-8*step)).normalize()
   }
   const delta=o.dir.clone().multiplyScalar(p.speed*step)
   delta.y-=p.drop*step*(o.time+step*.5)
   const len=delta.length(),path=delta.normalize()
   let hit=null,at=len
   for(const t of this.targets){
    if(t.respawn>0)continue
    if(this.duel){
     if(touchesHull(t,o.pos,o.pos.clone().addScaledVector(path,len)))hit=t
     continue
    }
    const off=t.pos.clone().sub(o.pos)
    const along=clamp(off.dot(path),0,len)
    const radius=hitRadius(this,t)
    if(along<=at&&off.addScaledVector(path,-along).lengthSq()<radius*radius){
     hit=t;at=along
    }
   }
   const blocked=this.blocked?.(o.pos,path,at,0)
   o.time+=step;o.travel+=p.speed*step
   o.pos.addScaledVector(path,at)
   const groundHit=o.pos.y<floorAt(o.pos.x,o.pos.z)
   if(blocked||groundHit||hit||o.travel>=p.range-.0001){
    if(hit&&supports(p,hit)&&!blocked&&!groundHit)this.registerHit(hit,o)
    else if(blocked||groundHit||hit)this.event('dust',o.pos.clone())
    this.pulses.splice(i,1)
   }
  }
 }
 // Only the round clock controls this window. Resetting cannot renew it.
 get openingProtected(){return this.time<openingSeconds-1e-9}
 get lockProtected(){return this.openingProtected||this.phase>0}
 get waveType(){
  if(!this.duel){
   if(this.warned&&this.pendingType)return this.pendingType
   const type=this.variant||1+(this.wave%(incoming.length-1))
   if(!this.variant&&incoming[type].source==='aa')return activeAA(this)?.secondary??type
   return type
  }
  const rival=this.targets[0]
  if(rival.airframe==='jet')return this.duelShot%2?8:9
  return rival.airframe==='heavy'?9:0
 }
 launchWave(){
  const type=this.waveType
  if(!type)return
  if(!this.warned&&!queueWave(this,type,0,floorAt)){this.deferWave();return}
  this.wave++
  if(this.duel)this.duelShot++
  this.next=(this.duel?[12,9,7]:[8,6.1,4.7])[this.difficulty]*100/this.opt.wavePace
  this.warned=false;this.event('wave',type)
 }
 deferWave(){
  // A cancelled cue earns no points. Wait for a valid view in a duel.
  if(!this.duel&&!this.variant)this.wave++
  this.warned=false
  this.next=this.duel?incoming[this.waveType].wait+.24:2.65
 }
 updateThreats(dt){
  advanceAirPatrol(this,dt)
  const type=this.waveType
  if(!type||(this.duel&&this.targets[0].respawn>0)){advanceWave(this,dt,floorAt);return}
  const spec=incoming[type]
  // Hold at the start of a full countdown. Do not consume a mixed-mode
  // entry, shorten the cue, or freeze independently animated objects.
  if(!this.warned&&spec.lock&&this.lockProtected){
   this.next=Math.max(spec.wait+dt,this.next-dt)
   advanceWave(this,dt,floorAt)
   return
  }
  this.next-=dt
  if(!this.warned&&this.next<=spec.wait+1e-9){
   if(queueWave(this,type,Math.max(0,this.next+dt),floorAt)){
    this.warned=true;this.pendingType=type
    if(spec.lock)this.event('warning',type)
   }else this.deferWave()
  }
  // Advance first so that a source turning away on the last frame
  // cancels the cue instead of creating a rear-facing launch.
  advanceWave(this,dt,floorAt)
  if(this.warned&&this.next<=1e-9){
   if(this.releasedWave===this.wave)this.launchWave()
   else this.deferWave()
  }
 }
 toggleMode(){
  if(!this.frame.vtol)return
  this.vertical=!this.vertical
  if(this.vertical)this.boost=false
  this.event('message',this.vertical?'切换至垂直飞行':'切换至平飞')
 }
 steer(dt,input){
  const {key:k,dx,dy}=input,opt=this.opt,f=this.frame
  const brake=!!k('Space')&&this.vertical
  const scale=opt.sensitivity*.0000185*(this.pilot?opt.firstSens*.01:1)*(1+this.zoom*(opt.zoomSens*.01-1))
  const yawAxis=opt.axis==='yaw'
  const h=k('KeyD')-k('KeyA')+input.yaw,b=(k('KeyE')-k('KeyQ'))*keyRollGain(opt)+input.roll
  const p=k('ArrowDown')-k('ArrowUp')-input.pitch
  // Reserve the turn budget for the player's mouse travel. Keep unconsumed
  // travel between frames; the keyboard and mouse have independent filters.
  const response=(16.8-opt.inertia*.109)*f.handling
  const wing=1-this.vtolBlend
  const ratio=(axis,i)=>f[axis]*this.vtolBlend+(f.wing?.[i]||0)*wing
  const axisX=yawAxis?'yaw':'roll'
  const inputScale=(axis,i)=>opt[axis+'Sens']*.01*ratio(axis,i)*
   (this.pilot?(opt[axis+'CockpitSens']??100)*.01:1)
  this.pendingX=clamp(this.pendingX+dx*scale*inputScale(axisX,yawAxis?2:1),-1.68,1.68)
  this.pendingY=clamp(this.pendingY+dy*scale*inputScale('pitch',0)*(opt.reverse?1:-1),-1.28,1.28)
  const direct=opt.mouseResponse*.01
  const mouseRate=response*(1+direct*(this.airframe==='scout'?1.5:.88))
  const immediate=direct*(.24+.2*f.handling)
  const drive=(axis,i,deflection,pending)=>{
   const {rate,max}=rotationRates[axis+'Sens']
   const u=this.drives[i]
   const raw=clamp(rate*deflection*inputScale(axis,i),-max,max)
   const mouse=pending?clamp(this[pending]/dt,-max- Math.min(raw,0),max-Math.max(raw,0)):0
   if(pending)this[pending]-=mouse*dt
   u.keys=damp(u.keys,raw,response,dt)
   u.pointer=damp(u.pointer,mouse,mouseRate,dt)
   return clamp(u.keys+u.pointer*(1-immediate)+mouse*immediate,-max,max)
  }
  this.turn=drive('yaw',2,h,yawAxis?'pendingX':null)
  this.pitchRate=drive('pitch',0,p,'pendingY')
  this.rollRate=drive('roll',1,b,yawAxis?null:'pendingX')
  // Rotate around the local axes. Banked back pressure changes heading. Keep
  // the wing camera continuous when a loop takes pitch through vertical.
  const heading=vec(0,0,-1).applyEuler(new Euler(this.pitch,-this.yaw,-this.bank,'YXZ'))
  const liftRatio=wing?smooth(f.min*.86,f.cruise*.77,this.vel.dot(heading)/this.speedFactor):1
  const authority=1-wing*(1-liftRatio)*.53
  this.lowSpeed=wing>.85&&liftRatio<.5
  const turn=this.turn*authority+wing*liftRatio*Math.sin(this.bank)*.4
  const attitude=new Quaternion().setFromEuler(new Euler(this.pitch,-this.yaw,-this.bank,'YXZ'))
  attitude.premultiply(new Quaternion().setFromAxisAngle(yAxis,-turn*dt))
  attitude.multiply(new Quaternion().setFromEuler(new Euler(this.pitchRate*authority*dt,0,-this.rollRate*(.35+.65*authority)*dt,'XYZ')))
  const lastBank=this.bank
  const e=new Euler().setFromQuaternion(attitude,'YXZ')
  this.yaw+=angle(-e.y-this.yaw)
  this.pitch=e.x;this.bank=-e.z
  const change=angle(this.bank-lastBank)
  if(Math.abs(change)>Math.PI/2)this.viewBank=angle(this.viewBank+change)
  // Balance levels attitude without cancelling travel or vertical input.
  const balance=this.balancing=!!k('Balance')&&!brake
  const assist=opt.level*.01
  if(brake||(!p&&!dy))this.pitch=damp(this.pitch,0,brake||balance?5:assist*.82*(1-this.zoom),dt)
  if(brake||(!b&&(yawAxis||!dx)))this.bank=damp(this.bank,0,brake||balance?5.7:assist*2.48,dt)
  // Start a bounded, continuous bank back before a fast aircraft reaches
  // the valley rim. Slow rotorcraft can slide along the rim instead.
  const px=this.pos.x,pz=this.pos.z,vx=this.vel.x,vz=this.vel.z
  if(wing<.55)this.returnHeading=null
  if(wing>.65&&this.returnHeading==null){
   const closeX=px*vx>0&&Math.abs(px)+Math.abs(vx)*1.65>region.x-18
   const closeZ=pz*vz>0&&Math.abs(pz)+Math.abs(vz)*1.65>region.z-20
   if(closeX||closeZ){
    this.returnHeading=this.yaw+angle(Math.atan2(-px,pz)-this.yaw)
    this.event('message','接近边界 · 自动返场')
   }
  }
  if(this.returnHeading!=null){
   const error=angle(this.returnHeading-this.yaw)
   const control=clamp(error*1.6,-1,1)
   this.yaw+=control*dt*1.75
   this.bank+=clamp(angle(control*.83-this.bank),-dt*2.5,dt*2.5)
   this.pitch+=clamp((this.pos.y<126?.22:0)-this.pitch,-dt*1.5,dt*1.5)
   if(Math.abs(error)<.045&&Math.abs(this.bank)<.13)this.returnHeading=null
  }
  this.wingLag=damp(this.wingLag,clamp(this.rollRate*.102,-.255,.255),9,dt)
  const follow=Math.sin(this.bank)*f.follow
  const target=this.bank+angle(follow-this.bank)*this.vtolBlend
  const relative=angle(this.viewBank-this.bank)
  const followSpeed=15*smooth(.028,.36,Math.cos(this.pitch))
  const lagged=relative+angle(target-this.bank-relative)*(1-Math.exp(-followSpeed*dt))
  this.viewBank=angle(this.bank+lagged*this.vtolBlend-wing*this.wingLag*smooth(.045,.55,Math.cos(this.pitch))*opt.follow*.01)
  this.armLag=damp(this.armLag,Math.sin(this.bank-this.viewBank),5.25,dt)
 }
 fly(dt,input){
  const {key:k}=input,opt=this.opt,f=this.frame
  if(f.vtol)this.vtolBlend=clamp(this.vtolBlend+(this.vertical?1:-1)*dt/f.transition,0,1)
  const rotor=smooth(0,1,this.vtolBlend),wing=1-rotor
  const brake=this.assisted=!!k('Space')&&this.vertical
  const lift=clamp(k('KeyW')-k('KeyS')+input.lift,-1,1)
  if(this.airframe==='jet'){
   // Shift can accelerate from cruise by itself. Braking and automatic
   // return take priority, and switching to hover never clears the heat.
   const held=k('ShiftLeft')||k('Space')
   this.boost=!!held&&!this.vertical&&!this.boostHot&&lift>=0&&this.returnHeading==null
   if(this.boost){
    this.boostHeat+=dt/jetBoost.duration
    if(this.boostHeat>=1-1e-9){
     this.boostHeat=1;this.boostHot=true;this.boost=false
    }
   }else{
    this.boostHeat-=dt/jetBoost.coolTime
    if(this.boostHeat<=1e-9){this.boostHeat=0;this.boostHot=false}
   }
  }else this.boost=this.airframe!=='transport'&&!!k('ShiftLeft')
  const response=(9-.056*opt.inertia)*f.handling
  this.throttle=damp(this.throttle,brake?0:lift,response,dt)
  const pace=this.speedFactor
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
   const pickup=lift>0?lift*clamp((gravity-trim)/(f.lift*opt.liftPower*.01+gravity-trim),0,.82):0
   const load=this.throttle<0?this.throttle:Math.max(pickup,this.throttle)
   const thrust=trim+(power-trim)*Math.abs(load)+(this.boost?6.5:0)
   const drag=(f.drag+.0054*speed/pace)*100/opt.drift
   const vertical=up.y*(.62+.38*Math.abs(up.y))
   const noseUp=Math.sin(this.pitch)
   const pull=clamp(noseUp*15,0,7)*clamp(this.pitchRate*1.4,0,1)*Math.max(0,up.y)
   const exchange=clamp(Math.max(0,travel)*noseUp*.31,-10,10)+pull
   const cushion=(1-smooth(3,14,this.pos.y-floorAt(this.pos.x,this.pos.z)))*Math.max(0,-this.vel.y)*.91*Math.max(0,up.y)*(1+Math.min(0,this.throttle))
   // Change only the commanded descent. Hands-off sink and climb keep
   // their own trim, including in the calibration preview.
   const downScale=(opt.descentPower??100)*.01*(this.airframe==='jet'?.75:1)
   const descent=1+Math.max(0,-this.throttle)*(downScale-1)
   const accelY=(thrust*vertical-gravity)*descent+exchange+cushion
   if(brake){
    this.vel.multiplyScalar(Math.exp(-4.75*rotor*dt))
   }else{
    const r=rotor*inertia*dt
    this.vel.x+=(thrust*up.x*1.14*pace-drag*this.vel.x-.23*drift*right.x)*r
    this.vel.z+=(thrust*up.z*1.24*pace-drag*this.vel.z-.23*drift*right.z)*r
    this.vel.y+=(accelY-(.51+.011*Math.abs(this.vel.y))*this.vel.y)*r
   }
  }
  if(wing>0){
   const cruise=f.cruise
   const drive=this.boost?1:this.throttle
   const desired=this.returnHeading!=null?cruise:cruise+drive*(drive>0?f.top-cruise:cruise-f.min)+(this.boost?f.extra:0)
   const magnitude=this.vel.length()
   const supported=smooth(f.min*.87,cruise*.77,this.vel.dot(nose)/pace)
   // Loss of speed while pulling, energy exchange on climbs and dives,
   // and a finite change of direction instead of snapping velocity to the nose.
   const loaded=Math.min(1,Math.hypot(this.pitchRate*.82,this.turn*.55))
   const climbCost=12*Math.sin(this.pitch)
   const dragLoss=loaded*(this.airframe==='jet'?19:10)*(this.boost?.6:1)
   const steady=Math.max(f.min*.87,desired-climbCost-dragLoss)*pace
   const glide=damp(magnitude,steady,(this.boost?1.58:1.08)*inertia,dt*wing)
   if(magnitude>.05){
    const previous=this.vel.clone().normalize()
    const response=(1.8+2.9*supported)*inertia
    const velocity=previous.lerp(nose,1-Math.exp(-response*wing*dt))
    this.vel.copy(velocity).setLength(glide)
   }else this.vel.copy(nose).multiplyScalar(glide)
   this.vel.y-=wing*(1-supported*Math.max(0,up.y))*32*dt
  }
  this.pos.addScaledVector(this.vel,dt)
  for(const [axis,edge] of [['x',region.x],['z',region.z]]){
   const remaining=edge-Math.abs(this.pos[axis])
   if(remaining<55&&this.vel[axis]*this.pos[axis]>0){
    this.vel[axis]*=Math.exp(-9*(1-smooth(0,55,remaining))*dt)
   }
   if(remaining<0)this.pos[axis]=clamp(this.pos[axis],-edge,edge)
  }
  // The practice height, HUD and ceiling all use the same local ground level.
  const surface=floorAt(this.pos.x,this.pos.z),ceiling=surface+f.ceiling
  if(this.pos.y>=ceiling){this.pos.y=ceiling;this.vel.y=Math.min(0,this.vel.y)}
  this.peak=Math.max(this.peak,this.pos.y-surface)
  const floor=surface+2.6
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
  if(this.repairLeft>0){
   const part=Math.min(dt,this.repairLeft)
   this.energy=Math.min(100,this.energy+17.5*part)
   this.repairLeft-=part
   if(this.energy>=100-1e-9){this.energy=100;this.repairLeft=0}
   if(this.repairLeft<1e-9){this.repairLeft=0;this.energy=concise(this.energy)}
  }
  const k=input.key
  if(this.mode!==0)rememberPose(this)
  for(const field of ['cool','repairCool','phase','flash','hit','fired','invulnerable'])
   this[field]=this[field]<=dt+1e-9?0:this[field]-dt
  for(const mag of this.magazines)advanceMagazine(mag,dt)
  for(let i=0;i<this.recharge.length;i++)this.recharge[i]=this.recharge[i]<=dt+1e-9?0:this.recharge[i]-dt
  this.rear=!!k('Rear')
  this.steer(dt,input)
  this.fly(dt,input)
  if(!this.opt.defense)this.phase=0
  const prev=this.zoom
  this.zoom=damp(this.zoom,k('Zoom'),13,dt)
  // The signed chase-bank angle wraps at ±pi. Never multiply a wrapped
  // angle by an in-between zoom value while crossing that seam.
  const twist=angle(this.bank-this.viewBank)
  if(this.zoom>.0001){
   const track=this.twist==null?twist:this.twist+angle(twist-this.lastTwist)*(1-prev)
   const to=k('Zoom')?0:twist
   this.twist=angle(track+clamp(angle(to-track)*(1-Math.exp(-13*dt)),-dt*15,dt*15))
  }else this.twist=null
  this.lastTwist=twist
  this.sampleIn-=dt
  if(this.sampleIn<=0){
   this.sampleIn+=.08
   this.altitudeTrail.push(this.pos.y-floorAt(this.pos.x,this.pos.z))
   if(this.altitudeTrail.length>76)this.altitudeTrail.shift()
  }
  this.patrolClock+=dt*this.opt.groundPace*.01
  if(this.duel){
   const t=this.targets[0]
   t.previousPose={centre:t.pos.clone(),inverse:new Quaternion().setFromEuler(new Euler(t.pitch,-t.yaw,-t.bank,'YXZ')).invert()}
   moveRival(this,dt)
  }
  else for(const t of this.targets){
   if(t.stationary)continue
   if(t.respawn>0){
    t.respawn-=dt
    if(t.respawn>0)continue
    t.hp=t.full
    // Keep the range's first calibration pass still. Its replacement uses
    // the cross street between the two practice boards.
    if(t.i===0&&this.mode===0&&!this.opt.startRange&&this.difficulty>0&&!t.dx){
     t.dx=48
     if(this.opt.groundPace){
      const side=Math.random()<.5?-1:1
      t.pos.x=t.x+side*t.dx;t.angle=-side*Math.PI/2
     }
    }
   }
   t.flash=Math.max(0,t.flash-dt)
   if(movePatrol(this,t,dt))continue
   const a=this.patrolClock*paths[t.kind].pace*[.066,.116,.166][this.difficulty]*(1+.12*(t.i%3))
   t.pos.x=t.x+t.dx*Math.sin(a);t.pos.z=t.z+t.dz*Math.sin(a)
   if(t.airframe)t.pos.y=floorAt(t.pos.x,t.pos.z)+flightBand[t.airframe]
   if(t.dx||t.dz){
    const facing=(t.dx?Math.PI/2:0)+(Math.cos(a)<0?Math.PI:0)
    if(this.opt.groundPace)t.angle+=clamp(angle(facing-t.angle),-4.2*dt,4.2*dt)
   }
  }
  this.advanceShots(dt)
  this.updateLock(dt)
  if(this.armed&&k('Fire')&&this.fired<=0)this.fire()
  if(this.mode===1||this.mode===2)advanceStage(this,dt)
  if(this.mode!==0)this.updateThreats(dt)
  updateSupply(this,dt)
 }
 get accuracy(){return this.shots?Math.round(this.hits/this.shots*100):0}
 get ended(){return this.duration>0&&this.time>=this.duration}
}
