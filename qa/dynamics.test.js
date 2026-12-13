import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,floorAt} from '../src/flight.js'

const fresh=(opt={})=>new Flight(0,1,0,{...defaults,...opt})
const near=(a,b,tolerance=1e-8)=>assert(Math.abs(a-b)<=tolerance,`${a} ≠ ${b} (tolerance ${tolerance})`)
// dx and dy are the total displacement, never a per-frame mouse speed.
function run(s,seconds,{keys=[],dx=0,dy=0,hz=120}={}){
 const frames=Math.round(seconds*hz)
 const input={key:k=>Number(keys.includes(k)),dx:dx/frames,dy:dy/frames,lift:0,pitch:0,roll:0,yaw:0}
 for(let i=0;i<frames;i++)s.step(seconds/frames,input)
 return s
}

test('neutral starts sinking progressively; reducing lift descends faster',()=>{
 const s=fresh(),start=s.pos.y
 run(s,.5)
 const early=s.vel.y
 assert(early<0&&s.pos.y<start)
 run(s,.5)
 assert(s.vel.y<early)
 const down=run(fresh(),1,{keys:['KeyS']})
 assert(down.pos.y<s.pos.y&&down.vel.y<s.vel.y)
})

test('release after climbing preserves upward momentum before losing altitude',()=>{
 const s=fresh(),start=s.pos.y
 run(s,1,{keys:['KeyW']})
 const release=s.pos.y
 assert(release>start&&s.vel.y>0)
 run(s,.2)
 assert(s.pos.y>release&&s.vel.y>0)
 run(s,3)
 assert(s.vel.y<0)
 const height=s.pos.y
 run(s,.5)
 assert(s.pos.y<height&&!s.grounded)
})

test('sink and lift power each affect the corresponding vertical motion',()=>{
 const low=run(fresh({sink:40}),1),high=run(fresh({sink:120}),1)
 assert(high.vel.y<low.vel.y&&high.pos.y<low.pos.y)
 const weak=run(fresh({liftPower:80}),1,{keys:['KeyW']})
 const strong=run(fresh({liftPower:120}),1,{keys:['KeyW']})
 assert(weak.vel.y>0&&strong.vel.y>weak.vel.y&&strong.pos.y>weak.pos.y)
})

test('bank trades vertical lift for lateral drift with symmetric responses',()=>{
 const samples=[0,.5,1,-1].map(angle=>{
  const s=fresh({level:0})
  s.bank=angle
  return run(s,1,{keys:['KeyW']})
 })
 const [level,slight,right,left]=samples
 assert(level.pos.y>slight.pos.y&&slight.pos.y>right.pos.y)
 assert(level.vel.y>slight.vel.y&&slight.vel.y>right.vel.y)
 assert(right.vel.x>slight.vel.x&&slight.vel.x>0)
 near(left.vel.x,-right.vel.x)
 near(left.vel.y,right.vel.y)
})

test('yaw keys turn without banking; roll keys bank without changing heading',()=>{
 for(const [turn,roll,sign] of [['KeyA','KeyQ',-1],['KeyD','KeyE',1]]){
  const yawed=run(fresh(),.5,{keys:[turn]})
  assert(sign*yawed.yaw>0)
  near(yawed.bank,0);near(yawed.pitch,0)
  near(Math.hypot(yawed.vel.x,yawed.vel.z),0)
  const banked=run(fresh(),.5,{keys:[roll]})
  assert(sign*banked.bank>0&&sign*banked.vel.x>0)
  near(banked.yaw,0);near(banked.pitch,0)
 }
})

test('default mouse push pitches down and moves forward; sideways input rolls',()=>{
 const forward=run(fresh(),.5,{dy:-140})
 assert(forward.pitch<0&&forward.vel.z<0)
 assert(forward.pos.y<run(fresh(),.5).pos.y)
 const pull=run(fresh(),.5,{dy:140})
 assert(pull.pitch>0&&pull.vel.z>0)
 const banked=run(fresh(),.5,{dx:140})
 assert(banked.bank>0);near(banked.yaw,0)
})

test('both directions complete a continuous full roll across the ±π seam',()=>{
 for(const [key,sign] of [['KeyE',1],['KeyQ',-1]]){
  const s=fresh()
  s.pos.y=250
  let angle=0,inverted=false
  for(let i=0;i<120*6&&angle<2*Math.PI;i++){
   const previous=s.bank
   run(s,1/120,{keys:[key]})
   const delta=s.bank-previous
   const step=sign*Math.atan2(Math.sin(delta),Math.cos(delta))
   assert(step>=0&&step<Math.PI/8,'roll must be continuous and in the commanded direction')
   angle+=step
   if(Math.cos(s.bank)<-.99)inverted=true
  }
  assert(inverted&&angle>=2*Math.PI&&Math.cos(s.bank)>.98)
  near(s.yaw,0)
  assert.equal(s.crashes,0)
 }
})

const axes=[
 ['pitchSens','pitch','ArrowUp',{dy:-60},'roll'],
 ['rollSens','bank','KeyE',{dx:60},'roll'],
 ['yawSens','yaw','KeyD',{dx:60},'yaw']
]
for(const [setting,angle,key,mouse,axis] of axes){
 test(setting+' changes only its own axis for keyboard and mouse',()=>{
  const other=Object.fromEntries(axes.filter(([name])=>name!==setting).map(([name])=>[name,50]))
  for(const gesture of [mouse,{keys:[key]}]){
   const measure=opt=>Math.abs(run(fresh({axis,...opt}),.25,gesture)[angle])
   const normal=measure({})
   assert(normal>0)
   near(measure(other),normal)
   near(measure({[setting]:50}),normal*.5)
   near(measure({[setting]:150}),normal*1.5)
  }
 })
}

test('first-person and zoom multipliers apply only in the selected view and stack',()=>{
 const measure=(pilot,zoom)=>{
  const s=fresh({firstSens:70,zoomSens:40})
  s.pilot=pilot
  s.zoom=Number(zoom)
  run(s,.25,{dy:-100,keys:zoom?['Zoom']:[]})
  return Math.abs(s.pitch)
 }
 const base=measure(false,false)
 assert(base>0)
 near(measure(true,false),base*.7)
 near(measure(false,true),base*.4)
 near(measure(true,true),base*.7*.4)
})

test('equal mouse travel gives consistent angles at 30, 60, 120, 144 and 240 Hz',()=>{
 for(const [_,angle,,mouse,axis] of axes){
  const sweep=hz=>{
   const s=fresh({axis,level:0})
   run(s,.5,{hz,...mouse})
   run(s,.75,{hz})
   return s[angle]
  }
  const reference=sweep(120)
  assert(Math.abs(reference)>.01)
  for(const hz of [30,60,144,240])near(sweep(hz),reference,Math.abs(reference)*.01)
 }
})

test('a short flick is integrated instead of losing travel to the per-frame rate limit',()=>{
 for(const hz of [30,120,240]){
  const flick=fresh({level:0}),sweep=fresh({level:0})
  run(flick,1/hz,{hz,dx:200})
  run(flick,1-1/hz,{hz})
  run(sweep,.5,{hz,dx:200})
  run(sweep,.5,{hz})
  assert(sweep.bank>0)
  near(flick.bank,sweep.bank,.001)
 }
})

test('neutral descent settles without a crash or bounce and W lifts off again',()=>{
 const s=fresh({startHeight:70})
 for(let i=0;i<30&&!s.grounded;i++)run(s,1)
 assert(s.grounded)
 const touchdown=s.pos.y
 assert(touchdown>=floorAt(s.pos.x,s.pos.z))
 run(s,2)
 near(s.pos.y,touchdown);near(s.vel.y,0)
 run(s,1,{keys:['KeyW']})
 assert(!s.grounded&&s.pos.y>touchdown&&s.vel.y>0)
 assert.equal(s.crashes,0)
})
