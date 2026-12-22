import {checkScore,nextCheck,threat,lensGain,predictionRule} from './client212.js'
import {updateSeat} from './camera212.js'
import {skillsFor,dropAt,distanceAt,flightTime,steer,turnRate} from './client210.js'
import {motion64,chaseArm210,rotorLag64,transportDrive64,balance64,pointer64,advanceRotor64,rotorForces64,transportCruise64} from './rotor64.js'
import {pilotOffsets16} from './jet-camera.js'
import {newEngine,flyCruise16} from './jet-energy.js'
import {cruise16,fullCruise16,cruiseDrive,cruisePointer,lift16,rollFollow16,rollLag16,shoulderTime16} from './jet-cruise.js'
import {pitchGain,seatGain} from './flight04.js'
import {padDefaults} from './flight-pad.js'
import {cursorDirection,obstruction,advanceCourse,trackCourse,segmentEntry} from './course-length.js'
import {recordedJet,newChase,updateChase,chaseView,pitchDrive} from './jet-motion.js'
import {visible} from './exercise.js'
import {initAirPatrol,advanceAirPatrol} from './air-patrol.js'
import {fieldFor} from './coast.js'
import {updateSupply,supplyHitPause,stationsFor} from './supply.js'
import {movePatrol,distribute} from './patrol.js'
import {recordLoss,reportFor} from './debrief.js'
import {unitName} from './units.js'
import {VehicleTags} from './vehicle-tags.js'
import {concealed,clearLasers,advanceStage,initStage,activeAA} from './stage.js'
import {makeMagazine,takeRound,advanceMagazine,retimeMagazine} from './magazine.js'
import {Vector3,Quaternion,Euler} from 'three'

import {queueWave,advanceWave,breakLocks,rememberPose,touchesHull,inFront,chaseDirection} from './arcade.js'
import {craft,shotProfile,incoming,loadoutFor,supports,selectable,pointsFor,lockSeconds,lockSlope,flightBand,defaultHeight,openingSeconds,inRadarPatch} from './tuning.js'
import {region,river,roadX,roadZ,ground,floorAt} from './region.js'
export {region,river,roadX,roadZ,ground,floorAt}
import {spawnRival,moveRival} from './duel.js'
import {concise,clearScore} from './scoring.js'
const angle=x=>Math.atan2(Math.sin(x),Math.cos(x))
export const modes=['靶场训练','导弹规避','自定义训练','狗斗模式','飞行教学']
export const modeName=(id,mode)=>id==='transport'&&mode===0?'自由飞行':modes[mode]
export const levels=['入门','标准','挑战']
export const variants=['混合',...incoming.slice(1).map(i=>i.name)]
export const presets={
 kiana:{motionCurve:'recorded',zoomMode:'tap',aimControl:'body',scoutKeyRoll:183,axis:'yaw',reverse:true,inertia:52,autoCorrect:false,level:8,sink:100},
 classic:{motionCurve:'classic',zoomMode:'hold',aimControl:'world',scoutKeyRoll:100,axis:'yaw',reverse:true,inertia:52,autoCorrect:false,level:8,sink:100},
 tutorial:{motionCurve:'classic',zoomMode:'hold',aimControl:'world',scoutKeyRoll:145,axis:'yaw',reverse:false,inertia:52,autoCorrect:false,level:0,sink:100},
 stable:{motionCurve:'classic',zoomMode:'hold',aimControl:'world',scoutKeyRoll:100,axis:'yaw',reverse:false,inertia:25,autoCorrect:true,level:78,sink:35},
 manual:{motionCurve:'classic',zoomMode:'hold',aimControl:'world',scoutKeyRoll:100,axis:'roll',reverse:true,inertia:62,autoCorrect:false,level:0,sink:120}
}
export const defaults={...presets.classic,...padDefaults,data210:false,data212:true,mapRule:0,opticalZoom:2,zoomTable:1,cruise16:true,rotor64:true,aspect04:false,seat04:false,keyMouse:false,loadouts:{},cockpit:true,cameraReturn:true,terrain:'valley',alertLayout:'wide',mapSpan:300,mapNorth:true,telemetry:false,startHeight:0,mousePitchRate:32,mouseResponse:65,drift:100,groundPace:100,wavePace:100,defense:true,airframe:'scout',startRange:0,rangeScale:100,dropScale:100,travelScale:100,lockStrength:100,waveScale:100,waveSpeeds:{},showTypes:false,showArc:true,
 sensitivity:100,pitchSens:100,rollSens:100,yawSens:100,firstSens:100,zoomSens:52,
 pitchCockpitSens:100,rollCockpitSens:100,yawCockpitSens:100,
 descentPower:100,flightSpeed:100,
 liftPower:100,follow:100,fov:65,keyOverlay:false,volume:38,shake:true,quality:'low',groundSkin:'arctic',modelDetail:'viewer',markDelay:45,aaAccuracy:55,scoring:'viewer',feel:{},duration:120}
export const markedDuration=30
export const jetBoost={duration:5,coolTime:4}
// Retain the older third-person estimate and the 60 Hz key-overlay fit
// as separate choices. Neither multiplier applies to mouse or touch.
export const keyRollGain=opt=>opt.airframe==='scout'&&[145,183].includes(opt.scoutKeyRoll)?opt.scoutKeyRoll/100:1
export const rotationRates={
 pitchSens:{rate:1.17,max:1.72},
 rollSens:{rate:2.14,max:3.22},
 yawSens:{rate:1.42,max:2.0}
}
// Game controls: an airframe-specific response, independent of mouse DPI.
// Keep the calibrated scout and attack helicopter keyboard rolls intact.
const handling={
 scout:{hover:[.93,1,.89],top:68},
 heavy:{hover:[.94,1,.88],top:61},
 transport:{hover:[.78,.59,.61],wing:[.74,.68,.72],top:46},
 jet:{hover:[.86,.89,.9],wing:[.84,.91,1.85],top:69}
}
const axisIndex={pitch:0,roll:1,yaw:2}
function authorityFor(id,axis,wing){
 const f=craft[id],h=handling[id],i=axisIndex[axis]
 return f[axis]*h.hover[i]*(1-wing)+(f.wing?.[i]??0)*(h.wing?.[i]??0)*wing
}
// Kiana's two 60 Hz recordings. Rates are gameplay estimates. Keep
// the original curve available for other controllers and older saves.
const radians=Math.PI/180
// Upright rotorcraft retain powered climb across level, including both endpoints.
export const rotorLiftLimit=15
const tiltLimit=rotorLiftLimit*radians
const tiltFade=tiltLimit+3*radians
function axisLimits(opt,axis,wing){
 const {rate,max}=rotationRates[axis+'Sens']
 const id=opt.airframe
 let base=rate*authorityFor(id,axis,wing),cap=max
 if(opt.motionCurve==='recorded'){
  if(axis==='pitch'){
   if(id==='scout')base=112*radians
   if(id==='heavy')base=65.5*radians
   if(id==='jet')base=(32+13.5*wing)*radians
   cap=Math.max(cap,base*1.2)
  }
  if(axis==='yaw'&&id==='scout')base=90*radians
  if(axis==='yaw'&&id==='jet')base=base*(1-wing)+21.7*radians*wing
  if(axis==='roll'&&id==='heavy')base=121*radians
  if(axis==='roll'&&id==='jet')base=(50*(1-wing)+153*wing)*radians
 }
 if(id==='scout'&&axis==='roll'&&opt.scoutKeyRoll===183)cap=253*radians
 const extra=id==='scout'&&axis==='roll'?Math.max(1.55,keyRollGain(opt)*1.16):1.55
 return {base,limit:Math.min(cap,base*extra)}
}
function keySpeed(opt,axis,wing,pilot,deflection,limits=axisLimits(opt,axis,wing)){
 const {base,limit}=limits
 const scale=opt[axis+'Sens']*.01*(pilot?(opt[axis+'CockpitSens']??100)*.01:1)
 return clamp(base*scale*deflection,-limit,limit)
}
export function axisRate(opt,axis,wing=0,pilot=false){
 return keySpeed(opt,axis,wing,pilot,axis==='roll'?keyRollGain(opt):1)
}
export const mouseTravel=.00074
export function pointerScale(s){
 const {opt}=s
 return lensGain(s)*opt.sensitivity*.01*mouseTravel*(s.pilot?seatGain(opt):1)*(1+s.zoom*(opt.zoomSens*.01-1))
}
export const pointerRange={pitch:Infinity,roll:10*Math.PI/180,yaw:10*Math.PI/180}
export const lookLimits={
 jet:{yaw:125*Math.PI/180,up:68*Math.PI/180,down:43*Math.PI/180},
 transport:{yaw:66*Math.PI/180,up:36*Math.PI/180,down:27*Math.PI/180}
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
function makeMark([x,z,dx,dz,,height=6.45],i,classic,field){
 const kind=targetKinds[i],{category,durability}=paths[kind],full=classic?durability:100
 const airframe=kind==='air'?({12:'scout',13:'heavy',17:'jet',18:'transport',19:'scout'})[i]:undefined
 if(airframe)height=field.floorAt(x,z)+flightBand[airframe]
 else if(field.id==='coast')height=field.floorAt(x,z)+2.45
 return {x,z,dx,dz,airframe,pos:vec(x,height,z),i,kind,category,hp:full,full,respawn:0,angle:dx?Math.PI/2:0,flash:0}
}
export function aim(s){
 const shoulder=s.airframe==='jet'&&!s.pilot
 const blend=s.pilot?1:shoulder?0:s.zoom
 const body=new Quaternion().setFromEuler(new Euler(s.pitch,-s.yaw,-s.bank,'YXZ'))
 const bank=s.pilot?0:(s.twist??(angle(s.bank-s.viewBank)*(1-blend)))
 const q=body.clone().multiply(new Quaternion().setFromAxisAngle(vec(1,0,0),-.029+.008*blend))
 q.multiply(new Quaternion().setFromAxisAngle(vec(0,0,1),bank))
 const dir=vec(0,0,-1).applyQuaternion(q)
 const up=vec(0,1,0).applyQuaternion(q),lateral=vec(1,0,0).applyQuaternion(q)
 // Keep the sight tied to the airframe. The lateral chase arm lags a
 // rolling rotorcraft, while a wing-borne camera banks with the pilot.
 const tilt=Math.cos(bank),side=Math.sin(bank)
 const orbit=s.vtolBlend*s.opt.follow*.01*(1-smooth(.36,.9,s.chaseIdle??0))
 // The jet uses a centred chase camera in cruise. Morph continuously
 // back to the higher rotorcraft sight line as the aircraft transitions.
 const cruise=s.airframe==='jet'?1-s.vtolBlend:0
 const followSeat=(1-blend)*s.opt.follow*.01*(1-smooth(.36,.9,s.chaseIdle??0))
 const offset=(s.seatMotion?.up??0)*followSeat+(.11*(1-cruise)-orbit*(.154*(1-tilt)-.033*side*side))*(1-blend)
 const offsetX=(s.seatMotion?.side??0)*followSeat+(.014*side+.145*s.armLag)*orbit*(1-blend)
 const arm=(s.seatMotion?.arm??0)*followSeat+chaseArm210(s,({scout:19,heavy:23.8,jet:27+16*cruise,transport:38})[s.airframe])
 const focal=2*Math.tan(s.opt.fov*Math.PI/360)*arm
 // In the scout nose-up pass the belly rises into view before
 // the chase horizon completes its turn. Fade the effect on inversion.
 const over=s.opt.motionCurve==='recorded'&&['scout','heavy'].includes(s.airframe)
  ?s.riseLag*(.5+.5*tilt):0
 const rise=(.09+.03*cruise+offset-.082*over)*focal+s.cameraLift*s.opt.follow*.01
 const cam=s.pos.clone().addScaledVector(up,rise*(1-blend)+.8*blend)
 cam.addScaledVector(lateral,focal*offsetX)
 cam.addScaledVector(dir,-arm+(arm+2.4)*blend)
 cam.y=Math.max(cam.y,(s.floor??floorAt)(cam.x,cam.z)+1)
 const look={cam,rot:q,dir,up,offset,offsetX}
 if(s.pilot)pilotOffsets16(s,look)
 return shoulder?chaseView(s,look,lateral,s.zoom):look
}
// Looking back only changes the rendered camera. Flight and the forward
// sight still use aim(), including any training effects already in motion.
export function cameraView(s){
 if(s.freeLook||s.headReturn){
  const look=aim(s)
  look.rot.multiply(new Quaternion().setFromEuler(new Euler(s.lookPitch,-s.lookYaw,0,'YXZ')))
  look.dir.set(0,0,-1).applyQuaternion(look.rot)
  look.up.set(0,1,0).applyQuaternion(look.rot)
  return look
 }
 // Cockpit, horizon scale and roll cue share the body axes from
 // the very first frame. Chase-camera levelling is never carried in.
 if(!s.rear)return aim(s)
 const follow=aim({...s,pilot:false,zoom:0,twist:null})
 const rot=follow.rot.multiply(new Quaternion().setFromAxisAngle(yAxis,Math.PI))
 const dir=vec(0,0,-1).applyQuaternion(rot),up=vec(0,1,0).applyQuaternion(rot)
 const distance=follow.cam.distanceTo(s.pos)
 const cam=s.pos.clone().addScaledVector(dir,-distance).addScaledVector(up,distance*.13)
 cam.y=Math.max((s.floor??floorAt)(cam.x,cam.z)+1,cam.y)
 return {cam,dir,up,rot,offset:0,offsetX:0}
}
export function targetAt(s,{cam,dir},wide=false,profile=s.profile,travel=null){
 const slope=wide&&profile.lock?lockSlope(profile):0
 let best=Infinity,chosen=null
 for(const t of s.targets){
   if(t.respawn>0||!selectable(profile,t)||(profile.lock&&(concealed(t,s.floor)&&s.locked!==t||!inFront(s,t.pos))))continue
   const v=t.pos.clone().sub(cam),distance=v.dot(dir)
   if(distance<=0||distance>1800)continue
   // A radar pulse can pick up a visible airborne marker only once it is close.
   if(travel!==null&&(v.lengthSq()>Math.min(profile.terminal,profile.range-travel)**2||!inRadarPatch(v,dir,profile.row?.cone)||concealed(t,s.floor)))continue
   const radius=slope?distance*slope:4.6+distance*(wide?.095:[.018,.009,.003][s.difficulty])
   const weight=Math.max(0,v.lengthSq()-distance*distance)/(radius*radius)
   // Keep a distant marker for the out-of-range label only when no
   // compatible marker in the selection ring is within reach.
   const limit=profile.lock||profile.range
   const inRange=travel!==null||s.pos.distanceToSquared(t.pos)<=limit*limit
   const keep=wide&&profile.keepLock&&s.lockTime===1&&t===s.locked&&inRange
   const priority=keep?-1:weight+(inRange?0:2)
   if((travel===null&&weight>1+1e-9)||priority>=best)continue
   if(s.blocked?.(cam,v.normalize(),cam.distanceTo(t.pos)))continue
   if(profile.lock&&travel===null&&!visible(s,s.pos,t.pos))continue
   best=priority;chosen=t
 }
 return chosen
}
// Keep the established convergence for ballistic effects. The wire
// cursor instead shares the same scene ray as its on-screen marker.
export function shotLine(s,look=aim(s)){
 const start=s.pos.clone().addScaledVector(look.up,.8)
 const wire=s.loadout?.[s.slot]==='wire'?s.profile:null
 const dir=wire?cursorDirection(look,start,wire.range):
  look.cam.clone().addScaledVector(look.dir,300+start.clone().sub(look.cam).dot(look.dir)).sub(start).normalize()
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
  let d
  if(p.wire){
   d=segmentEntry(v,dir,hitRadius(s,t),p.range)
   if(d>=nearest)continue
  }else{
   const h=dir.x*dir.x+dir.z*dir.z
   d=h>.015?(v.x*dir.x+v.z*dir.z)/h:v.dot(dir)
   if(d<0||d>p.range||d>=nearest)continue
   v.addScaledVector(dir,-d)
   v.y+=dropAt(p,d)
   if(v.length()>hitRadius(s,t))continue
  }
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
  point.y-=dropAt(p,d)
  return point.y<=(s.floor??floorAt)(point.x,point.z)||s.collide?.(point)
 }
 const rule=predictionRule(p.hit)
 const max=rule?Math.min(p.range,p.speed*rule[1]):p.range
 // Respect the 10 Hz predictor, substep long segments for narrow obstacles.
 const step=rule&&p.speed>0?p.speed/rule[0]/Math.ceil(p.speed/rule[0]/10):10
 for(let distance=step;distance<=max+step;distance+=step){
  if(sample(Math.min(distance,max))){
   let lo=distance-step,hi=Math.min(distance,max)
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
  this.exercise=mode===2?opt.exercise:null
  this.mode=mode;this.difficulty=difficulty;this.variant=variant
  this.opt=opt;this.airframe=Object.hasOwn(craft,opt.airframe)?opt.airframe:'scout'
  this.frame=craft[this.airframe];this.slot=0;this.pulses=[]
  this.field=fieldFor(opt);this.floor=this.field.floorAt;this.supplySites=stationsFor(this.field)
  this.loadout=mode===1?[]:loadoutFor(opt)
  this.armed=this.loadout.length>0
  this.modeName=modeName(this.airframe,mode)
  this.event=notify
  this.supplyCool=0
  this.time=0;this.patrolClock=0;this.duration=Number(opt.duration);this.wave=0
  this.pos=vec();this.vel=vec();this.pilot=false;this.zoom=0
  this.reports=[]
  this.score=0;this.kills=0;this.dodges=0;this.shields=0;this.hits=0;this.shots=0;this.damage=0;this.crashes=0;this.resets=0
  this.threats=[];this.streak=0
  this.groundUnits=[];this.footmen=[];this.effects=[]
  this.duel=mode===3&&this.armed
  this.targets=(this.armed||this.exercise)&&!this.duel?routes.map((r,i)=>makeMark(r,i,opt.scoring==='classic',this.field)):[]
  this.cool=0;this.repairCool=0;this.hit=0;this.flash=0;this.fired=0
  this.spawn();initStage(this);distribute(this)
  this.castAngle=(Math.random()-.5)*.72
 }
 spawn(){
  this.death=null;this.losses=[];this.hitAt=-Infinity;this.seatMotion=null;this.markBase=this.score
  this.vehicleTags=new VehicleTags()
  this.markedLeft=0
  this.nextMarkAt=nextCheck(this)
  clearLasers(this)
  this.footmen.length=0;this.effects.length=0;this.aaTime=4.5;this.roadTime=3.9;this.lastSource=null;this.pendingType=0
  for(const t of this.targets)t.sceneTurn=null
  for(const t of this.aa||[]){t.sceneTurn=null;t.aaFlash=0}
  this.supplySite=null;this.supplyTime=0;this.refilledUntil=0;this.supplyReady=false;this.supplyPause=0
  this.magazines=this.loadout.map(id=>makeMagazine(id,this.opt))
  this.vertical=this.airframe!=='jet';this.vtolBlend=Number(this.vertical);this.boost=false
  this.boostHeat=0;this.boostHot=false
  this.courses=[];this.courseId=0
  this.pulses.length=0;this.lockTime=0;this.locked=null;this.warned=false;this.recharge=this.loadout.map(()=>0);this.fired=0;this.lastHit=null
  if(this.vertical){this.pos.set(0,0,355);this.vel.set(0,0,0)}
  else{this.pos.set(0,0,698);this.vel.set(0,0,-this.frame.cruise*this.speedFactor)}
  if(this.armed&&!this.duel&&this.opt.startRange)this.pos.z=routes[0][1]+this.opt.startRange
  if(this.duel&&this.opt.opponent)this.pos.z=region.z-120
  const start=this.opt.startHeight||defaultHeight(this.airframe)
  this.pos.y=this.floor(this.pos.x,this.pos.z)+Math.min(start,this.frame.ceiling)
  this.peak=Math.max(this.peak||0,this.pos.y-this.floor(this.pos.x,this.pos.z))
  this.altitudeTrail=[];this.mapTrail=[];this.sampleIn=0;this.startTime=this.time
  this.yaw=0;this.bank=0;this.pitch=0;this.turn=0;this.pitchRate=0;this.rollRate=0;this.headingRate=0;this.appliedPitch=0;this.appliedRoll=0
  this.returnHeading=null;this.lastTwist=0;this.twist=null;this.wingLag=0
  this.rotorMotion=null
  this.jetEngine=fullCruise16(this)?newEngine():null
  this.jetMotion=this.airframe==='jet'?newChase():null
  this.lowSpeed=false;this.drives=Array.from({length:3},()=>({keys:0,pointer:0,press:0,stick:0,spool:0}))
  this.viewBank=0;this.armLag=0;this.cameraLift=0;this.riseLag=0;this.chaseIdle=0;this.headReturn=null
  this.freeLook=false;this.lookYaw=0;this.lookPitch=0;this.mapOpen=false
  this.clearPointer()
  this.grounded=false;this.assisted=false;this.rear=false;this.balancing=false
  this.previousPose=null;this.releasedWave=null;this.energy=100;this.invulnerable=1.25;this.phase=0;this.threats.length=0;this.next=3.2
  this.throttle=0;this.zoom=0;this.zoomLatch=false;this.repairLeft=0
  initAirPatrol(this)
  if(this.duel){this.next=5;this.duelShot=0;spawnRival(this)}
 }
 clearPointer(){
  this.pendingX=this.pendingY=this.pendingMix=0
  for(const drive of this.drives){
   drive.swipe=drive.pointer=drive.stroke=drive.idle=drive.trimKey=0
  }
 }
 // The jet has two independent zoom contexts. Only the seat action
 // switches between them. Other aircraft enter the seat on first tap.
 tapZoom(){
  if(this.opt.zoomMode!=='tap'||this.rear||this.freeLook||this.death)return
  if(!this.pilot&&this.airframe!=='jet')this.setPilot(true)
  else{this.centerHead();this.zoomLatch=!this.zoomLatch}
 }
 setPilot(enabled){
  if(this.pilot===enabled)return
  this.zoomLatch=false
  if((!enabled&&this.opt.zoomMode==='tap')||this.airframe==='jet'){this.zoom=0;this.twist=null}
  if(!enabled)this.centerHead()
  if(this.opt.keyMouse)this.clearPointer()
  this.pilot=enabled
 }
 centerHead(){
  this.headReturn=null
  this.lookYaw=this.lookPitch=0
 }
 observe(held,instant=false){
  const free=!!(held&&this.pilot&&lookLimits[this.airframe])
  if(free!==this.freeLook){
   this.clearPointer()
   if(free){
    // Re-grabbing the view mid-return starts at the displayed head pose.
    this.headReturn=null
   }else if(this.pilot&&this.opt.cameraReturn&&(this.lookYaw||this.lookPitch)){
    this.headReturn={yaw:this.lookYaw,pitch:this.lookPitch,elapsed:0}
   }else this.centerHead()
  }
  if(instant||(!this.pilot&&this.headReturn))this.centerHead()
  this.freeLook=free
  this.rear=!!held&&!free
 }
 // The companion runs only the motion integrator, independent of the
 // player's bindings, goals and camera.
 makeCompanion(t){
  const pilot=new Flight(0,1,0,{...defaults,airframe:'jet',terrain:this.field.id,duration:0})
  pilot.pos.copy(t.pos)
  pilot.yaw=t.yaw;pilot.bank=t.bank;pilot.pitch=t.pitch
  pilot.vel.set(Math.sin(t.yaw),0,-Math.cos(t.yaw)).multiplyScalar(t.pace)
  pilot.targets=[];pilot.armed=false
  return pilot
 }
 reset(){
  if(this.death)return
  this.spawn();this.resets++;this.streak=0
  if(!this.duel&&this.targets.length&&this.opt.startRange){
   const first=this.targets[0]
   first.dx=0;first.angle=0;first.patrol=null
   first.pos.set(first.x,this.floor(first.x,first.z)+2.45,first.z);first.respawn=0;first.hp=first.full;first.flash=0
  }
  this.event('message','已返回起点')
 }
 damagePlayer(amount,source,sourceLabel,detail,locked=false){
  if(!(amount>0)||this.invulnerable>0||this.death)return
  recordLoss(this,amount,source,detail||sourceLabel||'受击',locked)
  this.hitAt=this.time
  this.supplyPause=supplyHitPause
  this.flash=.6;this.damage++;this.streak=0;this.energy=Math.max(0,this.energy-amount);this.invulnerable=.15
  if(source)this.lastSource={until:this.time+1.8,name:sourceLabel??(source.kind==='ground'?'步兵':unitName(source)),value:concise(amount)}
  this.event('impact')
  if(!this.energy)this.crash()
 }
 crash(cause='撞击地面'){
  if(this.death)return
  if(this.energy>0)recordLoss(this,this.energy,null,cause)
  this.crashes++;this.streak=0;this.score=Math.max(0,this.score-200)
  if(this.opt.markDelay===-1&&this.markedLeft>0)this.threatCooldown=this.time+threat.death
  this.energy=0;this.markedLeft=0;this.nextMarkAt=nextCheck(this)
  this.death=reportFor(this)
  this.reports.push(this.death)
  this.threats.length=0;this.effects.length=0;this.vehicleTags=new VehicleTags()
  this.event('crash')
 }
 returnToBattle(){
  if(!this.death)return false
  this.spawn()
  return true
 }
 get drivePower(){return this.airframe==='jet'&&this.boost?1:this.throttle}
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
  if(this.phase>0||this.rear){this.lockTime=0;this.locked=null;return}
  if(!this.armed||this.slot!==1)return
  const p=this.profile
  if(!p.lock)return
  const candidate=targetAt(this,aim(this),true,p)
  const allowed=candidate&&candidate.pos.distanceTo(this.pos)<=p.lock
  if(!allowed||candidate!==this.locked)this.lockTime=0
  this.locked=allowed?candidate:null
  if(this.locked&&this.lockTime<1){
   const progress=this.lockTime+dt/(p.lockTime||lockSeconds)
   this.lockTime=progress>=1-1e-9?1:progress
   if(this.lockTime===1)this.event('acquired')
  }
 }
 special(){
  if(this.cool>0||!this.opt.defense)return false
  const {flare}=skillsFor(this.opt)
  this.cool=flare.cooldown;this.phase=flare.seconds;this.locked=null;this.lockTime=0;clearLasers(this)
  breakLocks(this)
  this.event('shift')
  return true
 }
 repair(){
  if(this.repairCool>0)return false
  const recovered=Math.min(35,100-this.energy)
  if(recovered<=0){this.event('message','机体耐久已满');return false}
  const {repair}=skillsFor(this.opt)
  this.repairLeft=repair.seconds
  this.repairCool=repair.cooldown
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
  // Leave the reticle steady. A compact first tap opens into a small
  // irregular group on successive pulses, without changing camera input.
  if(p.spread){
   const mag=this.magazines[this.slot]
   mag.burstCount=this.time-mag.lastTap<p.interval+.23?mag.burstCount+1:0
   mag.lastTap=this.time
   const size=p.spread*Math.min(1,.09+.33*mag.burstCount)*Math.sqrt(Math.random())
   const off=vec(1,0,0).applyQuaternion(new Quaternion().setFromUnitVectors(vec(0,0,1),dir))
   dir.addScaledVector(off.applyAxisAngle(dir,Math.random()*2*Math.PI),size).normalize()
  }
  const pulse={pos:start,dir,slot:this.slot,p,travel:0,time:0,target:p.lock?this.locked:null}
  this.pulses.push(pulse)
  if(p.wire)trackCourse(this,pulse)
  this.event('pulse',{id:p.id,slot:this.slot,effect:p.wire||p.lock||p.terminal?2:p.interval>=.3?1:0})
  if(!p.keepLock){this.locked=null;this.lockTime=0}
 }
 registerHit(t,shot){
  const value=pointsFor(shot.p,t)
  if(!value||t.respawn>0)return
  this.hit=.19;this.hits++;t.flash=.11
  const previous=t.hp
  t.hp=Math.max(0,concise(t.hp-value))
  this.vehicleTags.hit(t,previous,this.time)
  this.lastHit={value,loss:concise(previous-t.hp),fatal:!t.hp,viewer:shot.p.viewer,until:this.time+.65}
  this.event('hit',(shot.pos||t.pos).clone())
  if(!t.hp){
   t.sceneTurn=null;t.respawn=this.duel?3:t.kind==='laser'?Infinity:t.kind==='aa'?20:7.5;this.kills++;this.streak++
   if(this.locked===t){this.locked=null;this.lockTime=0}
   if(this.duel){
    this.threats=this.threats.filter(o=>o.started)
    this.warned=false;this.next=7
   }
   this.score+=clearScore
   this.event('destroy',t.pos.clone())
  }
 }
 advanceShots(dt){
  if(this.courses.length)this.courses=this.courses.filter(c=>c.until>this.time)
  let cursorView
  for(let i=this.pulses.length-1;i>=0;i--){
   const o=this.pulses[i],p=o.p
   const motor=p.row?.top&&!p.wire
   const step=Math.min(dt,motor?Math.max(0,flightTime(p,p.range)-o.time):(p.range-o.travel)/p.speed)
   const distance=motor?Math.min(p.range-o.travel,distanceAt(p,o.time+step)-distanceAt(p,o.time)):p.speed*step
   // A released effect owns its original marker. A removed marker must
   // never reattach on respawn or inherit another slot's selection.
   if(o.target?.respawn>0){o.target=null;o.finishedTracking=true}
   if(p.terminal&&!o.target&&!o.finishedTracking&&o.time+1e-8>=(p.row?.seekAfter??0)){
    o.target=targetAt(this,{cam:o.pos,dir:o.dir},true,p,o.travel)
   }
   if(p.wire&&this.slot===o.slot){
    // Re-selecting this slot also resumes every cursor effect still visible.
    // Follow the on-screen cursor with a short easing interval. Limit a
    // single animation step, including after a weapon slot change.
    const cursor=cursorDirection(cursorView??=aim(this),o.pos,p.range-o.travel)
    const delta=o.dir.angleTo(cursor)
    if(delta>1e-7){
     const rotation=new Quaternion().setFromUnitVectors(o.dir,cursor)
     const blend=Math.min(1-Math.exp(-23*step),(p.row?turnRate(p.row):4.2)*step/delta)
     o.dir.applyQuaternion(new Quaternion().slerp(rotation,blend)).normalize()
    }
   }else if(o.target&&p.row){
    const towards=o.target.pos.clone().sub(o.pos).normalize()
    if(towards.dot(o.dir)<=0){o.target=null;o.finishedTracking=true}
    else steer(o.dir,towards,turnRate(p.row,o.target.airframe)*step)
   }else if(o.target&&p.id==='airMissile'){
    chaseDirection(o,o.target)
   }else if(o.target&&o.target.respawn<=0){
    const towards=o.target.pos.clone().sub(o.pos).normalize()
    o.dir.lerp(towards,1-Math.exp(-8*step)).normalize()
   }
   const delta=o.dir.clone().multiplyScalar(distance)
   delta.y-=dropAt(p,o.travel+distance)-dropAt(p,o.travel)
   const len=delta.length(),path=delta.normalize()
   let hit=null,at=len
   for(const t of this.targets){
    if(t.respawn>0)continue
    if(this.duel){
     if(touchesHull(t,o.pos,o.pos.clone().addScaledVector(path,len),undefined,this.opt))hit=t
     continue
    }
    const off=t.pos.clone().sub(o.pos)
    const radius=hitRadius(this,t)
    if(p.wire){
     const contact=segmentEntry(off,path,radius,at)
     if(contact<=at){hit=t;at=contact}
    }else{
     const along=clamp(off.dot(path),0,len)
     if(along<=at&&off.addScaledVector(path,-along).lengthSq()<radius*radius){hit=t;at=along}
    }
   }
   let blocked,groundHit,done
   if(p.wire){
    const stop=obstruction(this,o.pos,path,at)
    blocked=!!stop
    const prior=o.pos.clone()
    o.pos.addScaledVector(path,stop?.distance??at)
    const reason=stop?.reason||(hit?(supports(p,hit)?'命中':'碰撞'):'')
    done=advanceCourse(this,o,prior.distanceTo(o.pos),reason)
   }else{
    blocked=this.blocked?.(o.pos,path,at,0)
    o.time+=step;o.travel+=distance
    o.pos.addScaledVector(path,at)
    groundHit=o.pos.y<this.floor(o.pos.x,o.pos.z)
    done=o.travel>=p.range-.0001
   }
   if(blocked||groundHit||hit||done){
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
  if(this.duel&&this.opt.enemyFire===false)return 0
  if(!this.duel){
   if(this.warned&&this.pendingType)return this.pendingType
   const pool=this.exercise?.types
   if(pool&&!pool.length)return 0
   const type=pool?pool[this.wave%pool.length]:this.variant||1+(this.wave%(incoming.length-1))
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
  if(!this.warned&&!queueWave(this,type,0,this.floor)){this.deferWave();return}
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
 // Arcade bursts use the same fixed, visible event and score clock as the range.
 duelBeats(dt){
  const actor=this.targets[0]
  if(!actor.respawn&&this.time>=5&&this.time>=(actor.nextBeat??0)){
   const gap=actor.pos.distanceTo(this.pos)
   if(gap<480&&inFront(actor,this.pos)&&visible(this,actor.pos,this.pos)){
    const n=actor.beat??0
    actor.beat=(n+1)%3
    actor.nextBeat=this.time+(actor.beat?.13:[4.8,3.8,3][this.difficulty])
    const end=this.pos.clone()
    if(n!==1)end.x+=n?11:-11
    this.effects.push({source:actor,start:actor.pos.clone(),end,duration:.22,age:0,curve:0,duel:true})
   }
  }
  for(let i=this.effects.length-1;i>=0;i--){
   const effect=this.effects[i]
   if((effect.age+=dt)<effect.duration)continue
   this.effects.splice(i,1)
   if(this.pos.distanceToSquared(effect.end)<=25&&visible(this,effect.start,effect.end))this.damagePlayer(4,effect.source,undefined,'对练命中')
  }
 }
 updateThreats(dt){
  // Time is the simulation clock. Pausing freezes both the survival
  // interval and the mark. A new life starts with a fresh interval.
  if((this.exercise&&!this.exercise.types.length)||this.duel&&this.opt.enemyFire===false)return
  if(this.duel&&this.opt.enemyFire===true){this.duelBeats(dt);if(this.death)return}
  if(this.markedLeft>0){
   this.markedLeft=this.markedLeft<=dt+1e-8?0:this.markedLeft-dt
   if(!this.markedLeft)this.nextMarkAt=nextCheck(this)
  }else if(this.time+1e-8>=this.nextMarkAt&&!this.ended&&checkScore(this)){
   this.markedLeft=markedDuration
   this.event('marked')
  }
  advanceAirPatrol(this,dt)
  const type=this.waveType
  if(!type||(this.duel&&this.targets[0].respawn>0)){advanceWave(this,dt,this.floor);return}
  const spec=incoming[type]
  // Hold at the start of a full countdown. Do not consume a mixed-mode
  // entry, shorten the cue, or freeze independently animated objects.
  if(!this.warned&&spec.lock&&this.lockProtected){
   this.next=Math.max(spec.wait+dt,this.next-dt)
   advanceWave(this,dt,this.floor)
   return
  }
  // Only accelerate the quiet time between waves. Do not compress
  // warnings, alter an object in flight, or bypass source availability.
  if(this.markedLeft>0&&!this.warned&&this.next>spec.wait+dt)
   this.next=Math.max(spec.wait+dt,this.next-dt*1.6)
  this.next-=dt
  if(!this.warned&&this.next<=spec.wait+1e-9){
   if(queueWave(this,type,Math.max(0,this.next+dt),this.floor)){
    this.warned=true;this.pendingType=type
    if(spec.lock)this.event('warning',type)
   }else this.deferWave()
  }
  // Advance first so that a source turning away on the last frame
  // cancels the cue instead of creating a rear-facing launch.
  advanceWave(this,dt,this.floor)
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
  const {key:k}=input,opt=this.opt,f=this.frame
  // Returning the view never sends the stored glance to the flight axes.
  // As soon as V is released, fresh mouse input controls the aircraft.
  const head=this.headReturn
  if(head){
   head.elapsed+=dt
   if(!opt.cameraReturn||head.elapsed>=.24-1e-9)this.centerHead()
   else{
    const remaining=1-smooth(0,.24,head.elapsed)
    this.lookYaw=head.yaw*remaining;this.lookPitch=head.pitch*remaining
   }
  }
  const dx=this.freeLook?0:input.dx,dy=this.freeLook?0:input.dy
  if(this.freeLook){
   const limit=lookLimits[this.airframe]
   const response=.00275*clamp(opt.sensitivity*.01,.45,2)
   this.lookYaw=clamp(this.lookYaw+input.dx*response,-limit.yaw,limit.yaw)
   this.lookPitch=clamp(this.lookPitch-input.dy*response,-limit.down,limit.up)
  }
  const brake=!!k('Space')&&this.vertical
  const scale=pointerScale(this)
  const yawAxis=opt.axis==='yaw',mixed=opt.axis==='mixed'
  const precise=opt.aimControl==='body'
  const measured=opt.motionCurve==='recorded'&&this.airframe!=='transport'
  const h=k('KeyD')-k('KeyA')+input.yaw,b=(k('KeyE')-k('KeyQ'))*keyRollGain(opt)+input.roll
  const p=k('ArrowDown')-k('ArrowUp')-input.pitch
  const response=(16.8-opt.inertia*.109)*f.handling*(this.airframe==='transport'?.72:1)
  const wing=1-this.vtolBlend
  const cruise=cruise16(this),profile=motion64(opt)
  const heading=vec(0,0,-1).applyEuler(new Euler(this.pitch,-this.yaw,-this.bank,'YXZ'))
  const forwardSpeed=this.vel.dot(heading)/this.speedFactor
  const kmh=Math.max(0,forwardSpeed*3.6)
  const ratio=(axis,i)=>f[axis]*this.vtolBlend+(f.wing?.[i]||0)*wing
  const inputScale=(axis,i)=>opt[axis+'Sens']*.01*ratio(axis,i)*
   (this.pilot?(opt[axis+'CockpitSens']??100)*.01:1)
  const direct=opt.mouseResponse*.01
  const mouseRate=response*(1+direct*(this.airframe==='scout'?1.5:.88))*(precise?1.36:1)
  const immediate=direct*(.24+.2*f.handling+(precise?.20:0))
  // The recorded layout uses continuous, rate-limited yaw on the mouse.
  // Keyboard roll and pitch remain separate, full-authority inputs.
  const drive=(axis,i,deflection,pending,travel)=>{
   const u=this.drives[i]
   const limits=axisLimits(opt,axis,wing),{limit}=limits
   const raw=keySpeed(opt,axis,wing,this.pilot,deflection,limits)
   const continuousYaw=precise&&axis==='yaw'&&yawAxis
   const trimRate=axis==='pitch'?Math.min(limit,(opt.mousePitchRate??32)*Math.PI/180):
    Math.min(limit*.56,continuousYaw?.54:.92)
   if(u.trimKey&&deflection!==u.trimKey)u.pointer=u.trimKey=0
   let mouse=0
   if(pending){
    const curve=cruise?cruisePointer(this,u,axis,axis==='pitch'?dy:dx,dt,scale*inputScale(axis,i)):
     profile?pointer64(profile,this,axis,axis==='pitch'?dy:dx,dt):1
    const radius=pointerRange[axis]
    if(travel){
     u.idle=0
     const delta=travel*scale*inputScale(axis,i)*curve
     if(opt.keyMouse&&u.pointer*delta<0)u.pointer=0
     if(axis==='pitch'||continuousYaw){
      // A short flick can finish on the next ticks. Reverse instantly
      // and discard excess travel so a long swipe cannot create a backlog.
      const pendingAngle=this[pending]*delta<0?0:this[pending]
      const budget=trimRate*(dt+(precise?.036:.115))
      this[pending]=clamp(pendingAngle+delta,-budget,budget)
     }else{
      const next=clamp(u.stroke+delta,-radius,radius)
      this[pending]+=next-u.stroke
      u.stroke=next
     }
    }else if((u.idle+=dt)>.18&&Math.abs(this[pending])<1e-8)u.stroke=0
    mouse=clamp(this[pending]/dt,-trimRate,trimRate)
    this[pending]-=mouse*dt
   }
   if(cruise){
    const full=keySpeed(opt,axis,wing,this.pilot,1,limits)
    cruiseDrive(u,axis,raw,full,(16.8-opt.inertia*.109)/11.132,dt,
     !deflection&&k('Balance'),kmh)
   }else if(profile&&this.airframe==='transport'){
    transportDrive64(this,axis,u,raw,keySpeed(opt,axis,wing,this.pilot,1,limits),dt,response,kmh,
     !deflection&&(brake||k('Balance')))
   }else if(measured){
    // A brief Q/E tap moves the scout much less than its steady roll rate
    // suggests. Shape the key envelope before the two inertia stages.
    // Use time constants, never a delayed queue of input events.
    const roll=axis==='roll',scout=this.airframe==='scout'
    const gain=(16.8-opt.inertia*.109)/11.132
    const quick=roll&&scout&&!input.roll
    const heavy=this.airframe==='heavy',reversal=heavy&&roll&&!input.roll
    const fineYaw=(scout||heavy)&&axis==='yaw'&&!input.yaw
    // The hover recording has a noticeably longer A/D envelope than
    // cruise. Fade it in with the mode, not with the selected camera.
    const jetYaw=this.airframe==='jet'&&!input.yaw?7.7-1.85*smooth(0,1,this.vtolBlend):7.7
    // Short alternating taps in the attack helicopter capture. Leave
    // scout taps and both cruise modes on their existing envelopes.
    const fasterTap=fineYaw&&heavy&&opt.keyMouse
    const lag=axis==='yaw'?(fineYaw?(scout?4.6:fasterTap?6:5.2):jetYaw):
      roll?(quick?6.35:reversal?10.8:this.airframe==='jet'?4+4.8*wing:6.1):scout?6.1:heavy?4.65:7
    // Holding balance or hover discharges the stored turn smoothly.
    const settle=!deflection&&(brake||k('Balance'))?30:lag*gain*(profile?rotorLag64(profile,axis,u,raw,opt.data210):1)
    let shaped=raw
    const wingPitch=this.airframe==='jet'&&axis==='pitch'
    if(wingPitch){
     pitchDrive(u,raw,gain,dt,!deflection&&(brake||k('Balance')))
    }else if(reversal){
     // In the attack helicopter the bank continues through the first
     // part of a direction change. Integrate the key and stick separately
     // so a reversal can brake an unfinished roll without a timed lockout.
     const full=keySpeed(opt,axis,wing,this.pilot,1,limits)
     const demand=full?raw/full:0
     // At fast roll, an opposing input initially takes out momentum.
     // As the rate falls, restore the full reverse input continuously.
     // Same-direction and slow corrections never lose authority.
     const opposing=full?-u.keys*demand/full:0
     const applied=demand*(1-.9*smooth(.60,.82,opposing))
     u.press=damp(u.press,applied,settle,dt)
     u.stick=damp(u.stick,u.press,settle,dt)
     shaped=full*u.stick*(1+.74*(1-Math.abs(u.stick)))
    }else if(quick||fineYaw){
     const full=keySpeed(opt,axis,wing,this.pilot,quick?keyRollGain(opt):1,limits)
     // A/D is frequently tapped for only 3–7 video frames. Give short
     // taps a fraction of the sustained heading change of a long press.
     u.press=damp(u.press,full?raw/full:0,(quick?29:fasterTap?22:20)*gain,dt)
     shaped=full*u.press**(quick||heavy?3:5)
    }else u.press=u.stick=0
    if(!wingPitch){
     u.spool=damp(u.spool,shaped,settle,dt)
     u.keys=damp(u.keys,u.spool,settle,dt)
    }
   }else{
    u.keys=damp(u.keys,raw,response,dt)
    u.spool=u.keys;u.press=u.stick=0
   }
   const before=u.pointer
   u.pointer=damp(before,mouse,mouseRate,dt)
   if(opt.keyMouse){
    // Average the exponential response over the tick. Splitting a frame
    // at a key edge must not amplify or shrink a small mouse correction.
    const mean=dt>0?mouse+(before-u.pointer)/(mouseRate*dt):before
    let trim=mean*(1-immediate)+mouse*immediate
    const digital=axis==='pitch'?!input.pitch:axis==='yaw'?!input.yaw:!input.roll
    if(digital&&deflection*trim<0){
     // A slow turn can be smaller than a single mouse impulse. Preserve
     // the requested turn as it builds. Never bank unused counter-trim
     // into the first frame after release, or block a key reversal.
     if(pending)this[pending]=0
     u.trimKey=deflection
     trim=Math.sign(trim)*Math.min(Math.abs(trim)*.25,Math.max(0,Math.sign(deflection)*u.keys)*.35)
    }else u.trimKey=0
    return clamp(u.keys+trim,-limit,limit)
   }
   const correction=u.pointer*(1-immediate)+mouse*immediate
   // A full pitch key (including a mouse side button) should not be
   // cancelled by a small opposite pointer correction during a bank.
   const opposed=precise&&axis==='pitch'&&deflection*correction<0
   return clamp(u.keys+correction*(opposed?.25:1),-limit,limit)
  }
  this.turn=drive('yaw',2,h,yawAxis||mixed?'pendingX':null,dx*(mixed?.82:1))
  this.pitchRate=drive('pitch',0,p,'pendingY',dy*(opt.reverse?1:-1)*pitchGain(opt))
  this.rollRate=drive('roll',1,b,yawAxis?null:mixed?'pendingMix':'pendingX',dx*(mixed?.48:1))
  // Rotate around the local axes. Banked back pressure changes heading. Keep
  // the wing camera continuous when a loop takes pitch through vertical.
  const liftRatio=cruise?lift16(kmh):wing?smooth(f.min*.86,f.cruise*.77,forwardSpeed):1
  const authority=1-wing*(1-liftRatio)*.53
  this.lowSpeed=wing>.85&&liftRatio<.5
  // The jet responds more gradually below cruise. At high speed the
  // increase in turn rate is smaller than the increase in distance flown.
  const arcGain=cruise?1:this.airframe==='jet'?1+wing*(-.16+.16*smooth(36,81,forwardSpeed)+.095*smooth(83,121,forwardSpeed)):1
  const turn=this.headingRate=this.turn*authority*arcGain+wing*liftRatio*Math.sin(this.bank)*(this.airframe==='jet'?(measured?.09:.52):.25)
  this.appliedPitch=this.pitchRate*authority
  this.appliedRoll=this.rollRate*(.35+.65*authority)
  const attitude=new Quaternion().setFromEuler(new Euler(this.pitch,-this.yaw,-this.bank,'YXZ'))
  // In the recorded rotorcraft, bank changes with heading during a
  // sustained pitched turn even after Q/E have been released. Resolve
  // A/D in the aircraft frame in both seats. Keep automatic turns level.
  const byBody=measured&&(this.airframe==='scout'||this.airframe==='heavy')
  const byMouse=precise&&this.pilot&&yawAxis
  const keyYaw=this.drives[2].keys
  const local=(byBody?keyYaw:0)+(byMouse||byBody&&precise?this.turn-keyYaw:0)
  // In hover, A/D moves the nose along the wings even when looking
  // straight down. World yaw would instead rotate the view around the
  // sight and cancel part of Q/E. Leave both cruise curves intact.
  const jetFrame=this.airframe==='jet'
  const wingYaw=jetFrame&&measured?(this.turn-local)*wing:0
  const hoverYaw=jetFrame?keyYaw*this.vtolBlend:0
  const localYaw=(local+wingYaw+hoverYaw)*authority*arcGain
  attitude.premultiply(new Quaternion().setFromAxisAngle(yAxis,-(turn-localYaw)*dt))
  if(localYaw)attitude.multiply(new Quaternion().setFromAxisAngle(yAxis,-localYaw*dt))
  attitude.multiply(new Quaternion().setFromEuler(new Euler(this.appliedPitch*dt,0,-this.appliedRoll*dt,'XYZ')))
  const lastBank=this.bank
  // YXZ's generic Euler conversion discards bank near vertical. Retain
  // heading at the pole and recover roll using the aircraft's right vector.
  const forward=heading.set(0,0,-1).applyQuaternion(attitude)
  const side=vec(1,0,0).applyQuaternion(attitude)
  const flat=Math.hypot(forward.x,forward.z)
  if(flat>1e-10)this.yaw+=angle(Math.atan2(forward.x,-forward.z)-this.yaw)
  this.pitch=Math.atan2(forward.y,flat)
  const up=side.clone().cross(forward)
  this.bank=flat>1e-10?Math.atan2(-side.y,up.y):Math.sign(forward.y)*angle(this.yaw-Math.atan2(side.z,side.x))
  const change=angle(this.bank-lastBank)
  if(opt.cameraReturn&&this.vtolBlend>0){
   // Carry the chase horizon across a vertical pitch. A half turn in
   // the Euler basis here is not a roll input. Also cover off-axis loops.
   const basis=angle(change-this.appliedRoll*dt)
   this.viewBank=angle(this.viewBank+basis*(1-smooth(.12,.36,flat)))
  }else if(flat<.028||Math.abs(change)>Math.PI/2)this.viewBank=angle(this.viewBank+change)
  // Balance levels attitude without cancelling travel or vertical input.
  const balance=this.balancing=!!k('Balance')&&!brake
  const assist=opt.autoCorrect&&!p&&!dy&&!this.pendingY?opt.level*.01:0
  if(brake||(!p&&!dy))this.pitch=damp(this.pitch,0,(brake||balance?5:assist*.82*(1-this.zoom))*balance64(profile,this.pitch,'pitch'),dt)
  if(brake||(!b&&(yawAxis||!dx)))this.bank=damp(this.bank,0,(brake||balance?5.7:assist*2.48)*balance64(profile,this.bank,'roll'),dt)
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
  const jet=recordedJet(this)
  this.wingLag=cruise?damp(this.wingLag,rollLag16(this.appliedRoll),rollFollow16,dt):
   damp(this.wingLag,clamp(this.rollRate*(jet?.145:.102),jet?-.38:-.255,jet?.38:.255),jet?6.8:9,dt)
  if(this.jetMotion)updateChase(this,dt)
  else updateSeat(this,dt)
  const rig=this.jetMotion?.rig
  if(rig)this.wingLag=damp(this.wingLag,rig.RollRotationOffset*radians,.1*rig.weight*rollFollow16,dt)
  // Only the chase camera seeks the upright horizon. In the cockpit
  // the horizon rolls with the aircraft. Cruise keeps its banked camera.
  const autoView=opt.cameraReturn&&this.vtolBlend>0
  const inverted=!autoView&&!brake&&!balance&&!assist&&Math.cos(this.viewBank)<0
  // Ease the lateral camera arm back as well, without snapping it out
  // again on the next key press. Do not recentre during a held loop.
  const idle=!b&&!h&&!p&&!dx&&!dy&&Math.abs(this.rollRate)+Math.abs(this.turn)+Math.abs(this.pitchRate)<.09
  this.chaseIdle=autoView?clamp(this.chaseIdle+(idle&&Math.abs(this.bank)>.04?dt:-3*dt),0,.9):0
  const lean=Math.sin(this.bank)*f.follow*(1-smooth(.36,.9,this.chaseIdle))
  const follow=inverted?Math.PI-lean:lean
  // The jet's chase rig stays with the fuselage when entering hover.
  // A pitch loop must not command an unrelated half-roll.
  const horizon=jet?0:this.vtolBlend
  const target=this.bank+angle(follow-this.bank)*horizon
  const relative=angle(this.viewBank-this.bank)
  const error=angle(target-this.bank-relative)
  let correction=error*(1-Math.exp(-15*smooth(.028,.36,flat)*dt))
  if(autoView){
   // Two tail-camera passes in 01-39-07 show a quick middle section
   // and a longer settle. Limit roll speed instead of flipping the view.
   const rate=15-11*smooth(.04,.22,Math.abs(error))
   correction=clamp(error*(1-Math.exp(-rate*dt)),-7*dt,7*dt)*smooth(.006,.135,flat)
  }
  const lagged=relative+correction
  this.viewBank=angle(this.bank+lagged*horizon-wing*this.wingLag*(jet?1:smooth(.045,.55,Math.cos(this.pitch)))*opt.follow*.01)
  const liftView=smooth(.15,1.8,this.appliedPitch)*smooth(-.12,.68,this.pitch)
  this.riseLag=damp(this.riseLag,liftView,7.4,dt)
  this.armLag=damp(this.armLag,Math.sin(this.bank-this.viewBank),5.25,dt)
 }
 fly(dt,input){
  const {key:k}=input,opt=this.opt,f=this.frame
  const profile=motion64(opt)
  const tilt=profile&&this.airframe==='transport'?profile.fields:null
  const transition=tilt?tilt.JetDriveModeChangeTime*tilt.JetDriveModeChangeTimeScalar:f.transition
  if(f.vtol){
   this.vtolBlend=clamp(this.vtolBlend+(this.vertical?1:-1)*dt/transition,0,1)
   if(tilt&&this.vtolBlend<1e-9)this.vtolBlend=0
   if(tilt&&this.vtolBlend>1-1e-9)this.vtolBlend=1
  }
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
  }else this.boost=(tilt?tilt.bAllowJetSpeedUp:this.airframe!=='transport')&&!!k('ShiftLeft')
  const response=(9-.056*opt.inertia)*f.handling
  this.throttle=damp(this.throttle,brake?0:lift,response,dt)
  advanceRotor64(this,profile,dt)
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
   // On the jet, switching to vertical flight retains a visible coast.
   // Blend it away near a standstill so the existing hover trim is stable.
   const coast=this.airframe==='jet'?smooth(2,7,speed/pace):0
   const recorded=opt.motionCurve==='recorded'
   const scout=recorded&&this.airframe==='scout',heavy=recorded&&this.airframe==='heavy'
   // The measured coast segments all follow W release. Blend back to
   // the powered response as the pilot reapplies lift.
   const active=Math.max(0,this.throttle)
   const horizontalDrag=scout?.061+.023*active+(.00021+.00054*active)*speed/pace+.17*smooth(45,67,speed/pace):
    heavy?.297-.024*active+(.00467-.00007*active)*speed/pace:f.drag-.133*coast+(.0054-.0006*coast)*speed/pace
   const drag=horizontalDrag*100/opt.drift
   const vertical=up.y*(.62+.38*Math.abs(up.y))
   const noseUp=Math.sin(this.pitch)
   const pull=clamp(noseUp*15,0,7)*clamp(this.pitchRate*1.4,0,1)*Math.max(0,up.y)
   const exchange=clamp(Math.max(0,travel)*noseUp*.31,-10,10)+pull
   const cushion=(1-smooth(3,14,this.pos.y-this.floor(this.pos.x,this.pos.z)))*Math.max(0,-this.vel.y)*.91*Math.max(0,up.y)*(1+Math.min(0,this.throttle))
   // Change only the commanded descent. Hands-off sink and climb keep
   // their own trim, including in the calibration preview.
   const downScale=(opt.descentPower??100)*.01*(this.airframe==='jet'?.75:1)
   const descent=1+Math.max(0,-this.throttle)*(downScale-1)
   let accelY=(thrust*vertical-gravity)*descent+exchange+cushion-.46*coast*(1-Math.abs(load))
   // Pitch is relative to the airframe. Preserve spool, bank, velocity and
   // the original jet response. Blend back into the steep nose-up sink
   // over three degrees instead of switching the force in a single tick.
   if(lift>0&&this.throttle>0){
    const raised=noseUp>0&&up.y>0
    const fade=raised?(this.airframe==='jet'?1:smooth(tiltLimit,tiltFade,this.pitch)):0
    const free=accelY
    if(noseUp<0||(raised&&fade<1)){
     const bank=Math.cos(this.bank)
     const support=this.throttle*opt.liftPower*.01*f.lift*(.34+.66*Math.cos(this.pitch))
     accelY+=Math.max(0,support-accelY)*smooth(.12,.83,bank)*smooth(.01,.19,Math.abs(noseUp))
     if(up.y>0&&bank>.55)accelY=Math.max(accelY,this.throttle*.35*f.lift*opt.liftPower*.01)
    }
    if(fade>0){
     const sink=Math.min(free,-this.throttle*(1.4+12*noseUp)*downScale)
     accelY=fade===1?sink:accelY+(sink-accelY)*fade
    }
   }
   if(scout||heavy){
    // Match the observed vertical drift during sustained rolls. Crossing
    // inverted briefly costs height, without instantly erasing a climb.
    const rolling=smooth(.55,1.9,Math.abs(this.rollRate)+Math.abs(this.pitchRate))
    const freeFall=-gravity*.52*opt.sink*.01
    const residual=Math.max(0,this.throttle)*(f.lift*.21)*opt.liftPower*.01
    if(lift>=0&&this.throttle>-.05){
     const floor=freeFall+residual
     accelY+=Math.max(0,floor-accelY)*rolling*(1-.49*Math.max(0,this.throttle))
    }
   }
   if(brake){
    this.vel.multiplyScalar(Math.exp(-4.75*rotor*dt))
   }else{
    const r=rotor*inertia*dt
    const lateral=this.airframe==='transport'?.72:1
    const table=profile?rotorForces64(this,profile,forward,right,up,travel,drift,thrust,accelY,descent,r,pace):null
    const vx=this.vel.x,vz=this.vel.z
    if(scout||heavy){
     // The north-up map reveals a substantial coast across a turn. Resolve
     // accelerations along and across the nose, retaining world velocity.
     const forwardPush=thrust*pace*up.dot(forward)*(scout?.825+.235*active:.858+.172*active)
     const sidePush=thrust*pace*up.dot(right)*(scout?.35+.43*active:.778+.132*active)
     const sideDrag=(scout?.40:.04+.05*active)*drift*100/opt.drift
     this.vel.x+=(forwardPush*forward.x+(sidePush-sideDrag)*right.x-drag*this.vel.x)*r
     this.vel.z+=(forwardPush*forward.z+(sidePush-sideDrag)*right.z-drag*this.vel.z)*r
    }else{
     this.vel.x+=(thrust*up.x*1.14*pace*lateral-drag*this.vel.x-.23*drift*right.x)*r
     this.vel.z+=(thrust*up.z*1.24*pace*lateral-drag*this.vel.z-.23*drift*right.z)*r
    }
    if(table){
     const x=vx+(table.x*forward.x+table.y*right.x)*r
     const z=vz+(table.x*forward.z+table.y*right.z)*r
     this.vel.x+=(x-this.vel.x)*table.blend
     this.vel.z+=(z-this.vel.z)*table.blend
    }else this.vel.y+=(accelY-(.51+.011*Math.abs(this.vel.y))*this.vel.y)*r
   }
  }
  const useEngine=fullCruise16(this)
  if(!useEngine)this.jetEngine=null
  if(useEngine){
   this.jetEngine??=newEngine()
   flyCruise16(this,nose,up,inertia,dt)
  }else if(tilt&&wing>0){
   const power=this.returnHeading==null?this.throttle:0
   const desired=f.cruise+power*(power>0?f.top-f.cruise:f.cruise-f.min)
   transportCruise64(this,nose,up,pace,dt*wing,inertia,desired)
  }else if(wing>0){
   const cruise=f.cruise
   const drive=this.drivePower
   const desired=this.returnHeading!=null?cruise:cruise+drive*(drive>0?f.top-cruise:cruise-f.min)+(this.boost?f.extra:0)
   const magnitude=this.vel.length()
   const axial=this.vel.dot(nose)/pace
   const calibrated=cruise16(this)
   const supported=calibrated?lift16(axial*3.6):smooth(f.min*.87,cruise*.77,axial)
   // Loss of speed while pulling, energy exchange on climbs and dives,
   // and a finite change of direction instead of snapping velocity to the nose.
   const loaded=Math.min(1,Math.hypot(this.pitchRate*.82,this.turn*.55))
   const slope=Math.sin(this.pitch)
   const dive=this.airframe==='jet'?4.2*smooth(.01,.108,-slope):0
   const climbCost=this.airframe==='jet'&&slope<0?-dive:(calibrated?8:12)*slope
   const dragLoss=loaded*(calibrated?15:this.airframe==='jet'?19:10)*(this.boost?.6:1)
   const steady=Math.max(f.min*.87,desired-climbCost-dragLoss)*pace
   const glide=damp(magnitude,steady,(this.boost?1.58:1.08)*inertia,dt*wing)
   if(magnitude>.05){
    const previous=this.vel.clone().normalize()
    const response=(1.8+2.9*supported)*inertia
    const velocity=previous.lerp(nose,1-Math.exp(-response*wing*dt))
    this.vel.copy(velocity).setLength(glide)
   }else this.vel.copy(nose).multiplyScalar(glide)
   if(calibrated){
    // Climb cost already accounts for the loss along the flight path.
    // Gravity bends the path; subtracting its axial component a second
    // time would make a normal-speed loop stall before the apex.
    const sink=(1-supported*Math.max(0,up.y))*9.8*dt
    this.vel.y-=sink
    this.vel.addScaledVector(nose,slope*sink)
   }else this.vel.y-=wing*(1-supported*Math.max(0,up.y))*32*dt
   // Limit total cruise speed during turns and dives. Bleed off remaining
   // boost gradually on release rather than removing speed in one tick.
   const peak=(f.top+(f.extra||0))*pace
   const cap=this.boost?peak:Math.min(peak,Math.max((f.top+dive)*pace,magnitude-15*dt*pace))
   this.vel.clampLength(0,cap)
  }
  const horizontal=Math.hypot(this.vel.x,this.vel.z)
  const top=handling[this.airframe].top*rotor+(f.top||0)*wing+(f.extra||0)*wing
  if(horizontal>top*pace){
   const fraction=top*pace/horizontal
   this.vel.x*=fraction;this.vel.z*=fraction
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
  const surface=this.floor(this.pos.x,this.pos.z),ceiling=surface+f.ceiling
  if(this.pos.y>=ceiling){this.pos.y=ceiling;this.vel.y=Math.min(0,this.vel.y)}
  this.peak=Math.max(this.peak,this.pos.y-surface)
  const floor=surface+2.6
  const wall=this.collide?.(this.pos)
  this.grounded=this.pos.y<=floor
  if(this.grounded||wall){
   if(this.invulnerable<=0&&(this.vel.y < -12.8||speed>20||Math.abs(this.bank)>1.2||wall))this.crash(wall?'撞击建筑或桥梁':'撞击地形')
   else{
    this.vel.multiplyScalar(Math.exp(-8*dt));this.pos.y=Math.max(floor,this.pos.y)
    this.vel.y=Math.max(0,this.vel.y)
   }
  }
  this.cameraLift=damp(this.cameraLift,clamp(-this.vel.y*.103,-1.53,1.88),6.4,dt)
 }
 step(dt,input){
  if(this.death||!(dt>0))return
  this.time+=dt
  if(this.repairLeft>0){
   const part=Math.min(dt,this.repairLeft)
   this.energy=Math.min(100,this.energy+35*part/skillsFor(this.opt).repair.seconds)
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
  this.mapOpen=!!k('Map')&&!this.tutor
  this.observe(k('Rear'))
  this.steer(dt,input)
  this.fly(dt,input)
  if(this.death)return
  if(!this.opt.defense)this.phase=0
  const prev=this.zoom
  const tap=this.opt.zoomMode==='tap'
  if(!tap)this.zoomLatch=false
  const zooming=tap?this.zoomLatch:k('Zoom')
  if(this.airframe==='jet'&&!this.pilot){
   this.zoom=clamp(this.zoom+(zooming?1:-1)*dt/(cruise16(this)?shoulderTime16:.145),0,1)
  }else this.zoom=damp(this.zoom,Number(zooming),13,dt)
  // The signed chase-bank angle wraps at ±pi. Never multiply a wrapped
  // angle by an in-between zoom value while crossing that seam.
  const twist=angle(this.bank-this.viewBank)
  if(this.zoom>.0001){
   const track=this.twist==null?twist:this.twist+angle(twist-this.lastTwist)*(1-prev)
   const to=zooming?0:twist
   this.twist=angle(track+clamp(angle(to-track)*(1-Math.exp(-13*dt)),-dt*15,dt*15))
  }else this.twist=null
  this.lastTwist=twist
  this.sampleIn-=dt
  if(this.sampleIn<=0){
   this.sampleIn+=.08
   this.altitudeTrail.push(this.pos.y-this.floor(this.pos.x,this.pos.z))
   if(this.altitudeTrail.length>76)this.altitudeTrail.shift()
   if(!this.tutor||this.following){
    this.mapTrail.push({x:this.pos.x,z:this.pos.z})
    if(this.mapTrail.length>76)this.mapTrail.shift()
   }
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
   const a=(t.phase||0)+this.patrolClock*paths[t.kind].pace*[.066,.116,.166][this.difficulty]*(1+.12*(t.i%3))
   t.pos.x=t.x+t.dx*Math.sin(a);t.pos.z=t.z+t.dz*Math.sin(a)
   if(t.airframe)t.pos.y=this.floor(t.pos.x,t.pos.z)+flightBand[t.airframe]
   if(t.dx||t.dz){
    const facing=(t.dx?Math.PI/2:0)+(Math.cos(a)<0?Math.PI:0)
    if(this.opt.groundPace)t.angle+=clamp(angle(facing-t.angle),-4.2*dt,4.2*dt)
   }
  }
  this.advanceShots(dt)
  this.updateLock(dt)
  if(this.armed&&k('Fire')&&this.fired<=0)this.fire()
  if(this.mode===1||this.mode===2)advanceStage(this,dt)
  if(!this.death&&this.mode!==0)this.updateThreats(dt)
  if(!this.death)updateSupply(this,dt)
 }
 get accuracy(){return this.shots?Math.round(this.hits/this.shots*100):0}
 get ended(){return this.duration>0&&this.time>=this.duration}
}
