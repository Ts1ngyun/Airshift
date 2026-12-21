// 01-39-07, 1920x1080. Compare the ring centre in screen pixels,
// not world pitch. The button overlay contains no raw mouse counts.
import {Flight,aim,presets,defaults} from './flight.js'
export const jetRuns=[
 {name:'reversal',from:142.4,buttons:{ArrowDown:[[142.43,142.88]],ArrowUp:[[143.1,143.68]]},
 samples:[[142.4,537],[142.6,534],[142.8,520],[143,504],[143.2,508],[143.4,535],[143.6,563],[143.8,586]]},
 {name:'push',from:154.7,buttons:{ArrowUp:[[154.75,158.13]],KeyA:[[154.78,157.58]],KeyW:[[155.63,157.63]]},
 samples:[[154.9,539],[155.1,560],[156.1,616],[156.3,618],[156.5,619],[156.7,619],[156.9,620],[157.1,619],[157.3,618],[157.5,616]]},
 {name:'pull-release',from:158.5,buttons:{ArrowDown:[[158.58,159.83]],KeyW:[[158.32,161]],ShiftLeft:[[159.73,160.63]]},
 samples:[[158.9,526],[159.1,510],[159.3,498],[159.5,493],[159.7,493],[159.9,490],[160,491],[160.5,521]]}
]
function simulation(profile){
 const s=new Flight(0,1,0,{...defaults,...(typeof profile==='string'?presets[profile]:profile),
  airframe:'jet',terrain:'coast',startRange:0,startHeight:0,duration:0})
 s.targets=[]
 return s
}

export function jetSamples(profile='kiana',hz=120,only=null){
 return jetRuns.filter(run=>!only||run.name===only).map(({name,from,buttons,samples})=>{
  const s=simulation(profile)
  const rows=[]
  const ctl={key:k=>+!!buttons[k]?.some(([a,b])=>t>=a&&t<b),dx:0,dy:0,pitch:0,yaw:0,lift:0,roll:0}
  let t=from,tick=0
  for(const [time,ref] of samples){
   while(tick<Math.round((time-from)*hz)){
    t=from+(tick+.5)/hz
    s.time+=1/hz;s.steer(1/hz,ctl);s.fly(1/hz,ctl)
    tick++
   }
   rows.push([time,ref,540-1080*aim(s).offset])
  }
  return {name,from,buttons,rows,mae:rows.reduce((d,[,a,b])=>d+Math.abs(b-a),0)/rows.length}
 })
}

export function pitchTrace(name,opt){
 const {from,buttons,rows,mae}=jetSamples(opt,120,name)[0]
 const events=Object.fromEntries(Object.entries(buttons).map(([key,times])=>
  [key,times.map(pair=>pair.map(t=>(t-from)*60))]))
 return {origin:from,events,error:mae,unit:' px',
  rows:rows.map(([t,ref,sim])=>[t-from,540-ref,540-sim]),
  note:'按原片的按键时序重放。纵轴是准星相对屏幕中心的高度，按 1080p 折算，向上为正。未记录鼠标位移。'}
}

// Signed bank from the 30 Hz attitude-ladder measurements, sampled
// every 3 frames. The 60 Hz Q overlay lights from frame 6893 to 6910.
const rollDegrees=[29,28,26.5,21,11,-.5,-10.5,-17,-21.75,-25.75,-28.25,-30.25,-31.5]
export function jetRollTrace(opt,hz=120){
 const s=simulation(opt)
 s.setPilot(true)
 s.bank=s.viewBank=rollDegrees[0]*Math.PI/180
 const events={Q:[[5,23]],W:[[-16,64]],ShiftLeft:[[35,55]]}
 let frame=0,tick=0
 const ctl={key:k=>+!!events[k.replace(/^Key/,'')]?.some(([a,b])=>frame>=a&&frame<b),
  dx:0,dy:0,pitch:0,yaw:0,roll:0,lift:0}
 const rows=rollDegrees.map((bank,i)=>{
  while(tick<Math.round(i*hz/10)){
   frame=60*(tick+.5)/hz
   s.time+=1/hz;s.steer(1/hz,ctl);s.fly(1/hz,ctl)
   tick++
  }
  return [i/10,bank,s.bank*180/Math.PI]
 })
 return {origin:114.8,events,unit:'°',rows,
  error:rows.reduce((n,[,ref,v])=>n+Math.abs(v-ref),0)/rows.length,
  note:'座舱姿态梯读数。左滚键按了约 0.3 秒，松开后机身仍在转动。初始倾角取自录像，初始角速度和俯仰按零估算。'}
}
