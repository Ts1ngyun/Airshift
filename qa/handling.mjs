// Run from the Airshift root with node qa/handling.mjs [--json].
// These are controlled A/B runs of the two local games. No external benchmarks.
import * as V3 from './baseline-v3/flight.js'
import * as V5 from '../src/flight.js'
import {Euler,Quaternion} from 'three'

const hz=120,dt=1/hz
const deg=a=>a*180/Math.PI
const heading=a=>(deg(a)%360+360)%360
const fmt=x=>Number(x.toFixed(3))
const out={lift:[],flick:[],reversal:[],turn:[],switches:[],continuity:[],slow:[]}
const stick=(code='',dx=0,dy=0)=>({
 key:k=>Number(code.split('+').includes(k)),dx,dy,lift:0,pitch:0,yaw:0,roll:0
})
const idle=stick()
function run(s,seconds,input=idle){
 for(let n=0;n<Math.round(seconds*hz);n++)s.step(dt,input)
 if(s.crashes)throw Error('Unexpected aircraft reset at '+s.time)
}
const body=s=>new Quaternion().setFromEuler(new Euler(s.pitch,-s.yaw,-s.bank,'YXZ'))
function compare(version,api){
 const flight=(airframe='jet')=>new api.Flight(0,1,0,{...api.defaults,airframe})
 const data=s=>({
  version,sec:fmt(s.time),y:fmt(s.pos.y),agl:fmt(s.pos.y-api.floorAt(s.pos.x,s.pos.z)),
  vy:fmt(s.vel.y),speed:fmt(s.vel.length()),kmh:fmt(Math.hypot(s.vel.x,s.vel.z)*3.6),
  yaw:fmt(heading(s.yaw)),track:fmt(heading(Math.atan2(s.vel.x,-s.vel.z))),
  pitch:fmt(deg(s.pitch)),bank:fmt(deg(s.bank)),vertical:fmt(s.vtolBlend)
 })

 // Each release run starts at rest, level, in vertical mode. Use the same
 // altitude as qa/measure.mjs to exclude landing assistance and ground contact.
 for(const frame of ['scout','heavy','jet','transport']){
  for(const [key,seconds] of [['KeyW',2],['KeyS',1]]){
   const s=flight(frame)
   s.pos.set(0,240,355);s.vel.set(0,0,0);s.vertical=true;s.vtolBlend=1;s.throttle=0
   run(s,seconds,stick(key))
   const yRelease=fmt(s.pos.y),vyRelease=fmt(s.vel.y)
   run(s,2.8-seconds)
   out.lift.push({version,frame,key,seconds,yRelease,vyRelease,y2_8:fmt(s.pos.y),
    dy2_8:fmt(s.pos.y-240),vy2_8:fmt(s.vel.y)})
  }
 }
 // A 90 px displacement is delivered in one simulation tick. Additional
 // samples at 2.8 s isolate passive return. A separate run reverses at 500 ms.
 for(const [axis,field,rate] of [['X','bank','rollRate'],['Y','pitch','pitchRate']]){
  function impulse(s,px){
   const samples={}
   let elapsed=0
   for(const ms of [50,100,200,500]){
    if(!elapsed)run(s,dt,stick('',axis==='X'?px:0,axis==='Y'?px:0))
    run(s,(ms-elapsed)*.001-(elapsed?0:dt))
    samples['deg'+ms]=fmt(deg(s[field]))
    samples['dps'+ms]=fmt(deg(s[rate]))
    elapsed=ms
   }
   return samples
  }
  for(const px of [90,-90]){
   const s=flight('scout')
   const samples=impulse(s,px)
   run(s,2.3)
   out.flick.push({version,axis,px,...samples,deg2800:fmt(deg(s[field]))})
  }
  const s=flight('scout')
  impulse(s,90)
  out.reversal.push({version,axis,startDeg:fmt(deg(s[field])),...impulse(s,-90)})
 }

 const turn=flight()
 out.turn.push(data(turn))
 run(turn,.55,stick('KeyE'));out.turn.push(data(turn))
 for(const seconds of [.45,.5,.75]){
  run(turn,seconds,stick('ArrowDown'));out.turn.push(data(turn))
 }

 const jet=flight()
 out.switches.push(data(jet))
 run(jet,1.5,stick('KeyW+Space'))
 out.switches.push(data(jet))
 for(const mode of ['vertical','forward']){
  const before={pos:jet.pos.clone(),vel:jet.vel.clone(),body:body(jet),view:api.aim(jet).rot}
  jet.toggleMode()
  const record={version,mode,sec:fmt(jet.time),jumpM:fmt(before.pos.distanceTo(jet.pos)),
   jumpMps:fmt(before.vel.distanceTo(jet.vel)),jumpDeg:fmt(deg(before.body.angleTo(body(jet)))),
   viewJumpDeg:fmt(deg(before.view.angleTo(api.aim(jet).rot)))}
  let dv=0,da=0,dc=0
  for(let n=1;n<=2*hz;n++){
   const vel=jet.vel.clone(),q=body(jet),view=api.aim(jet).rot
   run(jet,dt)
   dv=Math.max(dv,vel.distanceTo(jet.vel))
   da=Math.max(da,deg(q.angleTo(body(jet))))
   dc=Math.max(dc,deg(view.angleTo(api.aim(jet).rot)))
   if(n%(hz/2)===0)out.switches.push(data(jet))
  }
  out.continuity.push({...record,maxTickDv:fmt(dv),maxTickDeg:fmt(da),maxViewDeg:fmt(dc)})
 }

 // Additional level, low-speed release run without any attitude inputs.
 const slow=flight()
 for(let i=1;i<=5;i++){
  run(slow,1,i<=3?stick('KeyS'):idle)
  out.slow.push(data(slow))
 }
}
compare('v3',V3)
compare('v5',V5)
if(process.argv.includes('--json'))console.log(JSON.stringify(out,null,2))
else{
 console.log('本地默认操控，120 Hz。坐标高度 y、离地高度 agl 均用 m，vy、speed 用 m/s，kmh 为水平地速。')
 console.log('yaw 为机头航向，track 为地面航迹方向。角度用 °，dps 为角速度 °/s，vertical 为垂直模式混合值。')
 const labels={
  lift:'静止垂直模式，初始 y = 240 m，W 按两秒或 S 按一秒，分别从起算点飞到 2.8 秒',
  flick:'侦察直升机单帧输入，X 向右为正，Y 向下为正，列尾数字为毫秒',
  reversal:'侦察直升机 +90 px 后 500 ms 输入 −90 px，从反向一刻重新计时',
  turn:'战斗机平飞按 E 至 0.55 s，然后单独按 ↓ 至 2.25 s',
  switches:'战斗机 W + 空格至 1.5 s，松开并按 Z，在 3.5 s 再按 Z，观察至 5.5 s',
  continuity:'Z 切换瞬间的位置、速度、姿态、镜头跳变量及随后两秒的单步最大变化',
  slow:'战斗机平飞按 S 三秒后松开，继续观察两秒'
 }
 for(const [key,rows] of Object.entries(out)){
  console.log(labels[key])
  console.table(rows)
 }
}
