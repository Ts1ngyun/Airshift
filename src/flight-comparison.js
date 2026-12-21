// The same playback model drives the in-game comparison and npm run measure.
// Timing data contain game actions and numeric observations only.
import {Flight,defaults,presets,axisRate} from './flight.js'
import tracks from '../assets/motion/flight206.json' with {type:'json'}
export {tracks}

const rad=Math.PI/180
const delta=x=>Math.atan2(Math.sin(x*rad),Math.cos(x*rad))/rad
const average=xs=>xs.reduce((v,q)=>v+q,0)/xs.length
const input=key=>({key,dx:0,dy:0,lift:0,pitch:0,yaw:0,roll:0})
function trial(profile,airframe){
 const selected=typeof profile==='string'?presets[profile]:profile
 const opt={...defaults,terrain:'coast',...selected,airframe,startHeight:0,startRange:0,duration:0}
 const s=new Flight(0,1,0,opt)
 s.targets=[];s.armed=false
 return s
}

// Kiana's E hold, then release. Compare *unwrapped* control rotation
// across the Euler seam, with no arbitrary snap to a complete revolution.
export function rollTrace(profile,hz=120){
 const {frames,hz:fps,rows}=tracks.roll
 const s=trial(profile,'scout')
 s.setPilot(true)
 s.throttle=1;s.pitch=-.31;s.vel.set(0,14,-6)
 const held=frames/fps
 let down=true
 const controls=input(k=>+(k==='KeyW'||k==='KeyE'&&down))
 const crossings=[],errors=[],trajectory=[]
 let amount=0,lastAngle=0
 for(let i=0;i<rows.length;i++){
  const target=i/20
  while(s.time<target-1e-9){
   const t=s.time
   const dt=Math.min(1/hz,target-t,t<held-1e-9?held-t:1)
   lastAngle=amount
   down=t<held-1e-8
   s.time+=dt;s.steer(dt,controls)
   amount+=s.appliedRoll/rad*dt
   const next=90*(1+crossings.length)
   if(amount>=next)crossings.push(t+dt*(next-lastAngle)/(amount-lastAngle))
  }
  errors.push(Math.abs(amount-rows[i]))
  trajectory.push([target,rows[i],amount])
 }
 const atLast=amount
 // Observe the remaining inertia briefly after the last reference frame.
 while(s.time<2.5&&crossings.length<4){
  const dt=1/hz,t=s.time
  lastAngle=amount
  s.time+=dt;s.steer(dt,controls)
  amount+=s.appliedRoll/rad*dt
  const next=90*(1+crossings.length)
  if(amount>=next)crossings.push(t+dt*(next-lastAngle)/(amount-lastAngle))
 }
 return {angle:atLast,mae:average(errors),crossings,trajectory}
}

// 60 Hz key spans are half open, and minimap heading is sampled every
// fourth frame. The seat run supplies observed pitch only, as a proxy
// for the missing vertical mouse counts. Yaw and bank run freely.
// The separate third-person check starts level because no attitude
// ladder is visible at its start. Neither replays mouse displacement.
export function replayKeys(track,profile,hz=120,initialPitch=0,initialBank=0){
 const {hz:fps,step,rows,seat,keys}=track
 const s=trial(profile,track.frame||'scout')
 s.setPilot(seat)
 s.yaw=(seat?rows[0][0]:rows[0])*rad
 s.pitch=(seat?rows[0][1]:initialPitch)*rad
 s.bank=(seat?rows[0][2]:initialBank)*rad
 let frame=0
 const controls=input(k=>+!!keys[k.slice(3)]?.some(([a,b])=>frame>=a&&frame<b))
 const heading=[],bank=[],trajectory=[]
 for(frame=0;frame<track.frames;frame++){
  const i=Math.floor(frame/step),r=rows[i],next=rows[Math.min(rows.length-1,i+1)]
  if(!(frame%step)){
   const yaw=seat?r[0]:r
   heading.push(Math.abs(delta(s.yaw/rad-yaw)))
   if(seat)bank.push(Math.abs(delta(s.bank/rad-r[2])))
   trajectory.push([frame/fps,yaw,s.yaw/rad,seat?r[2]:null,s.bank/rad])
  }
  const n=Math.ceil(hz/fps)
  for(let tick=0;tick<n;tick++){
   const f=(frame%step+tick/n)/step
   if(seat)s.pitch=(r[1]+(next[1]-r[1])*f)*rad
   const dt=1/(n*fps)
   s.time+=dt
   s.steer(dt,controls)
  }
 }
 return {yaw:average(heading),bank:seat?average(bank):null,peak:Math.max(...heading),trajectory}
}

// A short E → Q reversal from the attitude ladder, followed by three
// independent chase views. The camera follows some of the airframe roll.
// Subtract that component before comparing to the stripe on the tailplane.
// Each curve starts at zero because the stripe has a small static tilt.
export function heavyRollTrace(track,profile,hz=120){
 const {hz:fps,step,rows,seat,keys}=track
 const s=trial(profile,'heavy')
 s.setPilot(seat)
 let frame=0
 const controls=input(k=>+!!keys[k.slice(3)]?.some(([a,b])=>frame>=a&&frame<b))
 const n=Math.ceil(hz/fps),dt=1/(n*fps)
 const trajectory=[],errors=[]
 for(frame=0;frame<=(rows.length-1)*step;frame++){
  if(!(frame%step)){
   const ref=rows[frame/step]
   const roll=(s.bank-(seat?0:s.viewBank))/rad
   trajectory.push([frame/fps,ref,roll])
   errors.push(Math.abs(delta(ref-roll)))
  }
  for(let i=0;i<n;i++){
   s.time+=dt
   s.steer(dt,controls)
  }
 }
 return {trajectory,mae:average(errors),peak:Math.max(...trajectory.map(r=>r[2]))}
}

// The three drift records supply [vx, vz, pitch, bank, yaw] in m/s and
// degrees. Only the first measured velocity is supplied to each replay.
export function driftTrace(row,profile){
 const s=trial(profile,row.frame)
 const control=input(()=>0),n=120/row.hz
 s.pos.set(0,400,0);s.vel.set(row.rows[0][0],0,row.rows[0][1])
 const err=[],trajectory=[]
 for(const [x,z,pitch,bank,yaw] of row.rows){
  s.pitch=pitch*rad;s.bank=bank*rad;s.yaw=yaw*rad
  trajectory.push([err.length/row.hz,Math.hypot(x,z),Math.hypot(s.vel.x,s.vel.z),x,z,s.vel.x,s.vel.z,yaw])
  err.push(Math.hypot(s.vel.x-x,s.vel.z-z))
  for(let i=0;i<n;i++)s.fly(1/120,control)
 }
 return {mae:average(err),trajectory}
}
export const replayDrift=(row,profile)=>driftTrace(row,profile).mae

export function jetTurn(profile){
 const {hz,rows}=tracks.jet
 let v=0
 const observed=rows.map((a,i)=>v+=i?delta(a-rows[i-1]):0)
 const mid=(rows.length-1)/2
 const rate=average(observed.map((a,i)=>a*(i-mid)))/average(rows.map((_,i)=>(i-mid)**2))*hz
 const s=trial(profile,'jet')
 const controls=input(k=>+(k==='KeyD'))
 const trajectory=[]
 // D was already down for 0.75 s at the first map reading. Keep this
 // rotation test away from the boundary turn for very slow custom profiles.
 let origin=0
 for(let i=-90;i<=(rows.length-1)*120/hz;i++){
  if(i===0)origin=s.yaw
  if(i>=0&&!(i%(120/hz)))trajectory.push([i/120,observed[i*hz/120],(s.yaw-origin)/rad])
  s.time+=1/120;s.steer(1/120,controls);s.fly(1/120,controls)
  s.pos.set(0,600,0)
 }
 return {rate,actual:s.headingRate/rad,requested:axisRate(s.opt,'yaw',1)/rad,trajectory}
}
