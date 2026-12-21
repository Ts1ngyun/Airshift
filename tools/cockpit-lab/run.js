import {Flight,defaults} from '../../src/flight.js'
import {makeBindings,lookup} from '../../src/bindings.js'

export const bindings=makeBindings()
export const trials=['A','B','C','D']
export function aircraft(settings,trial,map){
 const s=new Flight(0,1,0,{...defaults,...settings,trial,modelDetail:'low',duration:0})
 Object.assign(s,{targets:[],loadout:[],armed:false,magazines:[],bindings,tutor:true,pilot:settings.pilot,
  collide:map?.collide,blocked:map?.blocked})
 return s
}
// Match the game's frame subdivision so mouse deltas are consumed exactly once.
export function step(s,row){
 const {dt,dx,dy,keys,pilot,vertical}=row
 if(s.death)return
 const active=new Set(keys.map(code=>lookup(bindings,code)))
 s.pilot=pilot
 if(vertical!==s.vertical)s.toggleMode()
 const steps=Math.max(1,Math.ceil(dt*120))
 const input={dx:dx/steps,dy:dy/steps,yaw:0,pitch:0,lift:0,roll:0,key:k=>Number(active.has(k))}
 for(let i=0;i<steps&&!s.death;i++)s.step(dt/steps,input)
}
const fields=('time pilot vertical rear freeLook lookPitch lookYaw pitch bank yaw zoom turn rollRate pitchRate '+
 'armLag viewBank twist cameraLift vtolBlend throttle boost grounded').split(' ')
export function pose(s){
 const p={pos:s.pos.clone(),vel:s.vel.clone(),stopped:!!s.death}
 for(const k of fields)p[k]=s[k]
 return p
}
export function simulate(clip,trial,map){
 const s=aircraft(clip.settings,trial,map)
 return [pose(s),...clip.rows.map(row=>{step(s,row);return pose(s)})]
}
// Compare nose vectors, not Euler angles, including near vertical and ±180°.
export function firstDifference(reference,other){
 const threshold=Math.cos(.5*Math.PI/180)
 for(let i=1;i<reference.length;i++){
  const a=reference[i],b=other[i]
  if(a.stopped||b.stopped)break
  const dot=Math.sin(a.pitch)*Math.sin(b.pitch)+Math.cos(a.pitch)*Math.cos(b.pitch)*Math.cos(a.yaw-b.yaw)
  if(dot<=threshold)return i
 }
 return -1
}
export function sample(settings){
 const rows=[]
 // An input illustration, with no claim that this is the player's maneuver.
 const hold={scout:.66,heavy:.78,jet:.7,transport:2.3}[settings.airframe]
 const until=.35+hold
 for(let i=0;i<Math.ceil((until+3.4)*60);i++){
  const t=i/60,keys=[]
  if(t>.35&&t<until)keys.push('KeyE')
  if(t>until+.25&&t<until+1.7)keys.push('Mouse2')
  if(t>until+2&&t<until+2.6)keys.push('ArrowDown')
  const dx=t>until+.4&&t<until+1.6?20:0
  const dy=t>until+2&&t<until+2.6?(settings.reverse?-14:14):0
  rows.push({dt:1/60,dx,dy,keys,pilot:true,vertical:settings.airframe!=='jet'})
 }
 return {sample:true,settings:{...settings,pilot:true},recorded:'A',rows}
}
