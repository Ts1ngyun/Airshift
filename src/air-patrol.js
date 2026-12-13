import {Vector3,MathUtils} from 'three'
import {floorAt,region} from './region.js'
import {flightBand} from './tuning.js'

const {clamp}=MathUtils
const paths={
 heavy:{radius:200,width:77,rate:.13,side:-1},
 jet:{radius:265,width:130,rate:.21,side:1}
}
// Start the high pass far enough ahead to put the jet inside the opening
// view from a helicopter. The closer pair share the shorter oval course.
const widePass={radius:720,width:160,rate:.17,side:1}

// Two tilted ovals with independent clocks. The centre drifts with the
// course, leaving room for the complete turn even near a map boundary.
function move(s,a,dt){
 const {radius,width,rate,side}=a.path
 const sin=a.path===widePass?.25:.4,cos=Math.sqrt(1-sin*sin)
 const {x,y,z}=a.pos
 a.age+=dt
 const phase=a.startPhase+a.age*rate
 const forward=radius*Math.cos(phase),right=side*width*Math.sin(phase)
 const ease=dt?1-Math.exp(-dt/.7):1
 for(const axis of ['x','z']){
  const edge=region[axis]-radius-20
  const target=clamp(s.pos[axis],-edge,edge)
  const shift=(target-a.center[axis])*ease
  a.center[axis]+=dt?clamp(shift,-115*dt,115*dt):shift
 }
 const px=a.center.x+side*sin*forward+cos*right
 const pz=a.center.z-cos*forward+side*sin*right
 const py=floorAt(px,pz)+a.height
 a.pos.set(px,dt?y+clamp(py-y,-32*dt,32*dt):py,pz)
 // The helicopter can strafe around the centre. The jet banks into
 // its direction of travel, including on the opening frame.
 const hover=a.kind==='heavy'
 const inward=Math.atan2(a.center.x-px,pz-a.center.z)
 if(!dt){
  const df=-radius*Math.sin(phase),dr=width*Math.cos(phase)
  a.yaw=hover?inward:Math.atan2(sin*df+cos*dr,cos*df-sin*dr)
  return
 }
 const dx=px-x,dz=pz-z,speed=Math.hypot(dx,dz)
 const delta=hover?inward-a.yaw:speed>dt?Math.atan2(dx,-dz)-a.yaw:0
 const turn=clamp(Math.atan2(Math.sin(delta),Math.cos(delta))*(1-Math.exp(-dt*5)),-dt*1.8,dt*1.8)
 a.yaw+=turn
 a.pitch+=(clamp(Math.atan2(a.pos.y-y,speed),-.43,.43)-a.pitch)*(1-Math.exp(-dt*5))
 a.bank+=(clamp(turn/dt*.9,-.75,.75)-a.bank)*(1-Math.exp(-dt*4))
}

export function initAirPatrol(s){
 s.airPatrol=[]
 if(s.mode!==1||![0,8,9].includes(s.variant))return
 for(const kind of ['heavy','jet']){
  const path=kind==='jet'&&s.variant!==9?widePass:paths[kind]
  let height=flightBand[kind]
  // Keep an explicitly low start playable in the isolated helicopter
  // exercise. The patrol never changes altitude when a warning begins.
  if(kind==='heavy'&&s.variant===9)height=Math.min(height,s.pos.y-floorAt(s.pos.x,s.pos.z)+220)
  const startPhase=.24+Math.random()*.16
  const a={kind,startPhase,airframe:kind,pos:new Vector3(),hp:100,full:100,yaw:0,pitch:0,bank:0,age:0,center:s.pos.clone(),height,path}
  move(s,a,0)
  s.airPatrol.push(a)
 }
}

export function advanceAirPatrol(s,dt){
 if(!(dt>0))return
 for(const a of s.airPatrol)move(s,a,dt)
}
