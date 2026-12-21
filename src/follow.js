// A local, unarmed attitude exercise. Only pose samples are compared.
// A reference run shows the angles visible on screen, a practice run
// leaves the same Flight as free play entirely in the player's hands.
import {Flight,clamp,vec} from './flight.js'
import {tracks} from './flight-comparison.js'

const rad=Math.PI/180
const wrap=x=>Math.atan2(Math.sin(x),Math.cos(x))
const mix=(a,b,f)=>a+wrap(b-a)*f
const cold={key:()=>0,dx:0,dy:0,pitch:0,yaw:0,lift:0,roll:0}
export const followTrack=id=>id==='seat'||id==='bank'?tracks.seat:id==='taps'?tracks.heavyTaps:null
export const trackDuration=track=>(track.rows.length-1)*track.step/track.hz

export function poseAt(track,t){
 const cursor=clamp(t*track.hz/track.step,0,track.rows.length-1)
 const j=Math.floor(cursor),k=Math.min(j+1,track.rows.length-1)
 const [a,b,c]=track.rows[j],[d,e,f]=track.rows[k]
 const u=cursor-j
 return {yaw:mix(a*rad,d*rad,u),pitch:mix(b*rad,e*rad,u),bank:mix(c*rad,f*rad,u)}
}

export function poseError(s,ref){
 const yaw=wrap(s.yaw-ref.yaw)
 const dot=Math.sin(s.pitch)*Math.sin(ref.pitch)+Math.cos(s.pitch)*Math.cos(ref.pitch)*Math.cos(yaw)
 return {heading:yaw/rad,pointing:Math.acos(clamp(dot,-1,1))/rad,bank:wrap(s.bank-ref.bank)/rad}
}

export class FollowRun{
 constructor(track,opt,bindings,demo=false){
  const airframe=track.frame||'scout'
  const s=new Flight(0,1,0,{...opt,airframe,duration:0,exercise:null,defense:false,shake:false,
   telemetry:true,startRange:0,startHeight:440,markDelay:0})
  Object.assign(s,{bindings,tutor:true,following:true,targets:[],groundUnits:[],airPatrol:[],aa:[],
   lasers:[],supplySites:[],loadout:[],magazines:[],armed:false})
  this.s=s;this.track=track;this.demo=demo
  this.duration=trackDuration(track)
  this.samples=[];this.done=false
  this.ref=poseAt(track,0)
  Object.assign(s,this.ref)
  s.viewBank=s.bank*s.frame.follow
  s.pilot=true
  // Only the scout has a clean minimap displacement measurement at entry.
  // The practice arena has its own origin and elevation in both runs.
  if(airframe==='scout'){
   const path=tracks.drift[0]
   const [vx,vz]=path.rows[Math.round((track.fromSec-path.fromSec)*path.hz)]
   s.vel.set(vx,0,vz)
  }
  this.sample()
 }
 sample(){
  this.error=poseError(this.s,this.ref)
  this.samples.push({time:this.s.time,...this.error,
   yaw:(this.ref.yaw/rad)+this.error.heading,pitch:this.s.pitch/rad,roll:this.ref.bank/rad+this.error.bank})
 }
 advance(dt,input=cold){
  if(!(dt>0)||this.done)return
  const s=this.s,track=this.track
  const until=Math.min(s.time+dt,this.duration)
  const n=Math.ceil((until-s.time)*120-1e-9)||1
  const step=(until-s.time)/n
  // Split at every 15 Hz observation as well as the ordinary flight ticks.
  // Mouse travel is shared by time, not repeated for each sub-step.
  const controls={...input}
  for(let j=0;j<n&&!this.done;j++){
   const limit=until-(n-j-1)*step
   while(s.time<limit-1e-9){
    const checkpoint=this.samples.length*track.step/track.hz
    const h=Math.min(checkpoint,limit)-s.time
    const ref=poseAt(track,s.time+h)
    if(this.demo){
     // Interpolate observations, never infer missing raw mouse motion.
     s.step(h,cold)
     Object.assign(s,ref)
    }else{
     controls.dx=input.dx*h/dt;controls.dy=input.dy*h/dt
     s.step(h,controls)
    }
    this.ref=ref;this.error=poseError(s,ref)
    if(s.death){this.done=true;break}
    if(s.time+1e-9>=checkpoint)this.sample()
    if(this.samples.length===track.rows.length){this.done=true;break}
   }
  }
 }
 get result(){
  if(!this.done||this.demo||this.s.death||this.samples.length!==this.track.rows.length)return null
  const mean=field=>this.samples.reduce((v,p)=>v+Math.abs(p[field]),0)/this.samples.length
  return {samples:this.samples,pointing:mean('pointing'),bank:mean('bank'),heading:mean('heading')}
 }
}

export function followOffset(camera,look,reference,width,height){
 const inv=camera.quaternion.clone().invert()
 const goal=reference.dir.clone().applyQuaternion(inv)
 const right=vec().crossVectors(reference.dir,reference.up).applyQuaternion(inv)
 const focal=height*.5/Math.tan(camera.fov*rad*.5)
 const scale=focal/Math.max(.005,-goal.z)
 const x=width*.5+height*look.offsetX+goal.x*scale
 const y=height*(.5-look.offset)-goal.y*scale
 const padX=Math.min(48,width*.1),padY=Math.min(123,height*.24)
 return {x:clamp(x,padX,width-padX),y:clamp(y,padY,height-padY),angle:Math.atan2(-right.y,right.x),
  clipped:goal.z>=0||x<padX||x>width-padX||y<padY||y>height-padY}
}
