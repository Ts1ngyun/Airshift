import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,aim,cameraView,axisRate,pointerRange,lookLimits} from '../src/flight.js'
import {flightBaseline} from '../src/fit.js'
import {optionsFrom,selectFrame} from '../src/settings.js'

const fresh=(airframe='scout',extra={})=>new Flight(0,1,0,{...defaults,airframe,level:0,...extra})
const input=(keys=[],dx=0,dy=0)=>({key:k=>Number(keys.includes(k)),dx,dy,pitch:0,yaw:0,lift:0,roll:0})
const run=(s,n,controls=input())=>{for(let j=0;j<n;j++)s.step(1/120,controls);return s}
const near=(a,b,tolerance=1e-7)=>assert.ok(Math.abs(a-b)<tolerance,a+' differs from '+b)
const aircraft=['scout','heavy','jet','transport']

test('with auto return off, vertical keyboard motion completes loops both ways without camera flips',()=>{
 for(const airframe of aircraft)for(const sign of [-1,1]){
  const s=fresh(airframe,{cameraReturn:false})
  const motion=input([sign===1?'ArrowDown':'ArrowUp'])
  let last=aim(s).rot,travel=0,inverted=false
  for(let i=0;i<2400&&travel<Math.PI*2;i++){
   s.step(1/120,motion)
   assert.equal(s.death,null)
   const view=aim(s)
   const step=view.rot.angleTo(last)
   assert(step<.025)
   assert(s.pitchRate*sign>0)
   last=view.rot
   travel+=step
   inverted ||= view.up.y<-.98
  }
  assert(inverted&&last.angleTo(aim(fresh(airframe)).rot)<.025)
  s.steer(1/120,input([],0,-sign*80))
  assert(s.pendingY*sign<0)
  for(let i=0;i<360;i++)s.steer(1/120,input())
  near(s.pendingY,0)
  near(s.pitchRate,0,.001)
 }
})

test('view correction is optional, works on release, and follows each aircraft',()=>{
 const options=optionsFrom({level:100}),profiles={}
 assert.equal(options.autoCorrect,false)
 options.autoCorrect=true
 selectFrame(options,profiles,'jet')
 assert.equal(options.autoCorrect,false)
 selectFrame(options,profiles,'scout')
 assert.equal(options.autoCorrect,true)
 for(const autoCorrect of [true,false]){
  const s=fresh('scout',{...options,autoCorrect})
  s.pitch=.45;s.bank=.3
  run(s,360)
  if(autoCorrect)assert(s.pitch<.05&&s.bank<.001)
  else{near(s.pitch,.45);near(s.bank,.3)}
 }
})

test('lateral mouse strokes keep their trim limit at maximum sensitivity',()=>{
 for(const airframe of aircraft)for(const axis of ['yaw','roll']){
  const s=fresh(airframe,{axis,sensitivity:250,pitchSens:250,rollSens:250,yawSens:250})
  s.vertical=true;s.vtolBlend=1;s.vel.set(0,0,0)
  run(s,240,input([],120))
  run(s,85)
  near(axis==='yaw'?s.yaw:s.bank,pointerRange[axis],.0001)
  assert.equal(s.crashes,0)
 }
})

test('lateral control styles separate yaw, roll and mixed movement',()=>{
 const swipe=axis=>run(fresh('scout',{axis}),30,input([],3))
 const classic=run(fresh(),30,input([],3)),yaw=swipe('yaw'),roll=swipe('roll'),mixed=swipe('mixed')
 near(classic.yaw,yaw.yaw);near(classic.bank,0)
 assert(yaw.yaw>0&&roll.bank>0)
 near(roll.yaw,0)
 assert(mixed.yaw>0&&mixed.bank>0&&mixed.yaw>mixed.bank)
})

test('nose-down climb keeps positive lift and forward movement in every vertical mode',()=>{
 for(const airframe of aircraft)for(const pitch of [-.45,-.98,-1.31]){
  const s=fresh(airframe)
  s.pitch=pitch;s.vertical=true;s.vtolBlend=1;s.vel.set(0,0,0)
  const y=s.pos.y
  run(s,120,input(['KeyW']))
  assert(s.vel.y>0&&s.pos.y>y&&s.vel.z<0,airframe+' '+pitch)
 }
})

test('limits remain in force at maximum input, and cruise boost dissipates continuously',()=>{
 for(const [airframe,cap] of [['scout',68],['heavy',61],['transport',46],['jet',69]]){
  const s=fresh(airframe,{yawSens:250,rollSens:250,pitchSens:250})
  s.vertical=true;s.vtolBlend=1;s.vel.set(200,0,150)
  run(s,1)
  near(Math.hypot(s.vel.x,s.vel.z),cap)
  for(const [axis,code,field] of [['yaw','KeyD','turn'],['roll','KeyE','rollRate'],['pitch','ArrowUp','pitchRate']]){
   s.reset();s.vertical=true;s.vtolBlend=1;s.vel.set(0,0,0)
   run(s,90,input([code],25,-25))
   assert(Math.abs(s[field])<=axisRate(s.opt,axis)+1e-8)
  }
 }
 const jet=fresh('jet')
 run(jet,480,input(['ShiftLeft']))
 const speed=jet.vel.length()
 assert(speed<=jet.frame.top+jet.frame.extra&&speed>jet.frame.top)
 run(jet,1)
 assert(jet.vel.length()<speed&&jet.vel.length()>speed-2)
})

test('the jet steers with A/D while the transport needs a longer committed bank',()=>{
 const jet=fresh('jet')
 run(jet,120,input(['KeyD']))
 assert(jet.yaw>.85&&jet.vel.x>32)
 const transport=run(fresh('transport'),120,input(['KeyE']))
 const heavy=run(fresh('heavy'),120,input(['KeyE']))
 assert(transport.bank>0&&transport.bank<heavy.bank*.45)
 assert(Number.isFinite(parseFloat(flightBaseline({...defaults,airframe:'transport',rollSens:5})[2].value)))
})

test('with auto return off, the independent cockpit observer snaps back and transport has a smaller window',()=>{
 for(const id of ['jet','transport']){
  const observed=fresh(id,{cameraReturn:false}),straight=fresh(id,{cameraReturn:false})
  observed.pilot=straight.pilot=true
  run(observed,60,input(['Rear','KeyD'],35,-35))
  run(straight,60,input(['KeyD']))
  assert(observed.freeLook&&!observed.rear)
  near(observed.lookYaw,lookLimits[id].yaw)
  near(observed.lookPitch,lookLimits[id].up)
  assert.deepEqual(aim(observed),aim(straight))
  assert.deepEqual(observed.vel,straight.vel)
  assert(cameraView(observed).dir.dot(aim(straight).dir)<.5)
  run(observed,1);run(straight,1)
  assert(!observed.freeLook&&!observed.rear)
  assert.deepEqual(cameraView(observed),cameraView(straight))
  run(observed,30,input(['Rear'],-35,35))
  near(observed.lookPitch,-lookLimits[id].down)
  observed.reset()
  assert(!observed.freeLook&&!observed.rear)
  assert.equal(observed.lookYaw,0)
  assert.equal(observed.lookPitch,0)
 }
 assert(lookLimits.transport.yaw<lookLimits.jet.yaw*.6)
})

test('continuous mouse pitch has a speed limit, no stroke end, and no growing backlog',()=>{
 for(const airframe of aircraft)for(const pilot of [false,true])for(const sign of [-1,1]){
  const s=fresh(airframe,{sensitivity:250,pitchSens:250,mousePitchRate:32})
  s.pilot=pilot
  const motion=input([],0,sign*8000)
  let total=0
  for(let i=0;i<120*13;i++){
   s.steer(1/120,motion)
   assert(s.pitchRate*sign>0&&Math.abs(s.pitchRate)<=32*Math.PI/180+1e-9)
   total+=Math.abs(s.pitchRate)/120
  }
  assert(total>2*Math.PI)
  assert(Math.abs(s.pendingY)<.07)
  for(let i=0;i<360;i++)s.steer(1/120,input())
  near(s.pitchRate,0,.0001)
 }
})
test('fixed-wing level speed is 350 or 450 km/h at the default speed scale',()=>{
 for(const held of [['KeyW'],['ShiftLeft'],['Space']]){
  const s=fresh('jet')
  run(s,held[0]==='KeyW'?720:585,input(held))
  assert.equal(Math.round(s.vel.length()*3.6),held[0]==='KeyW'?350:450)
 }
})
