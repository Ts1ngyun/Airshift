import {defaults,Flight} from '../src/flight.js'
import {craft,shotProfile} from '../src/tuning.js'
const hz=120
function advance(s,n,key=''){
 const input={key:k=>+(k===key),dx:0,dy:0,yaw:0,pitch:0,roll:0,lift:0}
 for(let i=0;i<n;i++)s.step(1/hz,input)
}
const measurements=[]
for(const airframe of Object.keys(craft)){
 const opt={...defaults,airframe}
 const init=()=>{
  const s=new Flight(0,1,0,opt)
  s.pos.set(0,240,355);s.vel.set(0,0,0);s.vtolBlend=1;s.vertical=true
  return s
 }
 const fall=init(),up=init(),roll=init()
 advance(fall,3*hz)
 advance(up,2*hz,'KeyW')
 const raised=up.pos.y
 let peak=raised,lag=0
 for(let i=1;i<=5*hz;i++){
  advance(up,1)
  if(up.pos.y>peak){peak=up.pos.y;lag=i/hz}
 }
 let side,invert
 for(let i=1;i<=5*hz;i++){
  advance(roll,1,'KeyQ')
  if(!side&&Math.cos(roll.bank)<=0)side=i/hz
  if(roll.bank>0){invert=i/hz;break}
 }
 measurements.push({airframe,drop3:(240-fall.pos.y).toFixed(2),lift2:(raised-240).toFixed(2),extra:(peak-raised).toFixed(1),
  timeToPeak:lag.toFixed(2),roll90:side.toFixed(2),roll180:invert.toFixed(2),ceiling:craft[airframe].ceiling,lock:shotProfile(1,opt)?.lock||0})
}
console.table(measurements)
for(const i of [0,1]){
 const p=shotProfile(i,defaults),t=300/p.speed
 console.log(p.name,t.toFixed(2)+' s',(.5*p.drop*t*t).toFixed(1)+' m')
}
