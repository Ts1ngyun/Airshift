import {floorAt,ground,roadX,roadZ,runway} from './region.js'
import {roadAt,roads,roadSurface,coastFloor} from './coast.js'

// Original scene pacing. A run eases to a full stop before the next leg.
const pace={standard:19,runner:26,tank:11,lightTank:16,hauler:13}
const ease=t=>t*t*(3-2*t)
const near=(n,roads)=>Math.min(...roads.map(v=>Math.abs(n-v)))

function route(t){
 const dx=Math.abs(t.dx||0),dz=Math.abs(t.dz||0)
 const airfield=Math.abs(t.x-runway.x)<60
 const across=dx||dz?dx>dz:!airfield&&near(t.z,roadZ)<near(t.x,roadX)
 const axis=across?'x':'z',origin=t[axis]
 const radius=(across?dx:dz)||(across?120:150)
 // The paved rectangles end at ±570 and ±775. The airfield has its own strip.
 const centre=airfield&&!across?runway.z:0
 const extent=airfield&&!across?runway.length/2-10:across?560:765
 const bridge=across&&near(t.z,roadZ)<=7
 // Clip the entire leg once, not just the destination. Only the east-west
 // roads have a deck spanning the river. It stays at the roadway's height.
 function boundary(dir){
  const distance=Math.max(0,Math.min(radius,extent-dir*(origin-centre)))
  if(!bridge){
   for(let step=0;step<=Math.ceil(distance);step++){
    const n=origin+dir*Math.min(distance,step)
    if(ground(across?n:t.x,across?t.z:n)<3.5)return origin+dir*Math.max(0,step-5)
   }
  }
  return origin+dir*distance
 }
 const heading=across?Math.PI/2:0
 t.angle??=heading
 return {axis,heading,min:boundary(-1),max:boundary(1),dir:Math.cos(t.angle-heading)<0?-1:1}
}

function setRoadPosition(t){
 const {distance:d,road:id}=t.patrol
 const point=roadAt(id,d)
 const before=roadAt(id,d-5),after=roadAt(id,d+5)
 const heading=Math.atan2(after.x-before.x,after.z-before.z)
 const slope=(after.y-before.y)/Math.max(.1,Math.hypot(after.z-before.z,after.x-before.x))
 t.angle=heading+(t.patrol.dir<0?Math.PI:0)
 t.grade=Math.atan(slope)*t.patrol.dir
 t.pos.set(point.x,point.y+2.45,point.z)
}
const assignments=[1,6,0,4,3,9,2,8,7,0,11,12,null,null,null,null,null,null,null,null,5,1,10]
function onCoast(t){
 const id=assignments[t.i]??0
 const p=t.patrol={min:14,max:roads[id].length-14,dir:1,heading:0,road:id}
 const base=t.i===0?roadSurface(0,55).along:p.min+(p.max-p.min)*(.08+.84*Math.random())
 p.distance=base
 setRoadPosition(t)
 if(!t.i)t.pos.set(0,coastFloor(0,55)+2.45,55)
}

function plan(s,t,p,first){
 p.from=p.road!=null?p.distance:t.pos[p.axis]
 if(p.dir>0?p.from>=p.max:p.from<=p.min)p.dir*=-1
 else if(!first&&Math.min(p.from-p.min,p.max-p.from)>20&&Math.random()<.2)p.dir*=-1
 const speed=pace[t.kind]*[.8,1,1.2][s.difficulty]*(.82+.36*Math.random())
 const travel=speed*(2+Math.random()*3)
 p.to=p.dir>0?Math.min(p.max,p.from+travel):Math.max(p.min,p.from-travel)
 // The derivative of the cubic easing curve peaks at 1.5.
 p.duration=1.5*Math.abs(p.to-p.from)/speed
 p.startAngle=t.angle
 const heading=p.road!=null?roadAt(p.road,p.from).angle:p.heading
 const delta=heading+(p.dir<0?Math.PI:0)-t.angle
 p.turn=Math.atan2(Math.sin(delta),Math.cos(delta))
 // The lead car sets out at once. Some of the others are already parked
 // when the scene opens, with independent waits of up to two seconds.
 const wait=first?(t.i>1?Math.max(0,4*Math.random()-2):0):.85+Math.random()*2.6
 p.pause=Math.max(wait,Math.abs(p.turn)/2.4)
 p.elapsed=0
}

// Return true when this actor belongs to the road simulation, including
// the calibration vehicle and paused actors. Other modes keep their own paths.
export function movePatrol(s,t,dt){
 if((s.mode!==2&&s.mode!==0)||!Object.hasOwn(pace,t.kind))return false
 if(t.i===0){
  if(s.opt.startRange)return true
  if(s.mode===0&&!t.dx)return true
  // The opening calibration interval is game time, independent of speed.
  if(s.mode===2)dt=Math.min(dt,Math.max(0,s.time-5))
 }
 const elapsed=dt*s.opt.groundPace/100
 if(t.stationary||t.respawn>0||!(elapsed>0)||!Number.isFinite(elapsed))return true
 if(!t.patrol&&s.field?.id==='coast')onCoast(t)
 const p=t.patrol??=route(t)
 if(p.max-p.min<1e-6)return true
 if(p.elapsed===undefined)plan(s,t,p,true)
 let remaining=elapsed
 while(remaining>0){
  const total=p.pause+p.duration,step=Math.min(remaining,total-p.elapsed)
  remaining-=step
  p.elapsed+=step
  if(p.pause)t.angle=p.startAngle+p.turn*ease(Math.min(1,p.elapsed/p.pause))
  if(p.elapsed>=p.pause){
   const u=Math.min(1,(p.elapsed-p.pause)/p.duration)
   const at=p.from+(p.to-p.from)*ease(u)
   if(p.road!=null){p.distance=at;setRoadPosition(t)}
   else t.pos[p.axis]=at
  }
  if(p.elapsed<total)break
  if(p.road!=null)p.distance=p.to
  else t.pos[p.axis]=p.to
  plan(s,t,p,false)
 }
 return true
}

// Start each road actor somewhere on its own drivable route. Exclude
// the fixed calibration pass and never rotate a parked model in place.
export function distribute(s){
 if(s.duel||(!s.armed&&!s.exercise))return
 for(const t of s.targets){
  if(t.patrol)continue
  if(t.airframe){
   const agl=t.pos.y-(s.floor??floorAt)(t.pos.x,t.pos.z)
   t.phase=(Math.random()||0)*Math.PI*2
   const f=Math.sin(t.phase)
   t.pos.x=t.x+t.dx*f;t.pos.z=t.z+t.dz*f;t.pos.y=(s.floor??floorAt)(t.pos.x,t.pos.z)+agl
   continue
  }
  if(!Object.hasOwn(pace,t.kind))continue
  if(s.field?.id==='coast'){onCoast(t);continue}
  if(t.i===0)continue
  const leg=route(t)
  t.pos[leg.axis]=leg.min+(leg.max-leg.min)*(.08+.84*(Math.random()||0))
 }
}
