import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,aim,cameraView,axisRate,pointerRange,lookLimits} from '../src/flight.js'
import {flightBaseline} from '../src/fit.js'

const fresh=(airframe='scout',extra={})=>new Flight(0,1,0,{...defaults,airframe,level:0,...extra})
const input=(keys=[],dx=0,dy=0)=>({key:k=>Number(keys.includes(k)),dx,dy,pitch:0,yaw:0,lift:0,roll:0})
const run=(s,n,controls=input())=>{for(let j=0;j<n;j++)s.step(1/120,controls);return s}
const near=(a,b,tolerance=1e-7)=>assert.ok(Math.abs(a-b)<tolerance,a+' differs from '+b)
const aircraft=['scout','heavy','jet','transport']

test('one long mouse swipe cannot replace a keyboard turn, even at maximum sensitivity',()=>{
 for(const airframe of aircraft)for(const axis of ['yaw','roll']){
  const s=fresh(airframe,{axis,sensitivity:250,pitchSens:250,rollSens:250,yawSens:250})
  s.vertical=true;s.vtolBlend=1;s.vel.set(0,0,0)
  run(s,240,input([],0,80))
  run(s,85)
  near(s.pitch,pointerRange.pitch,.0001)
  run(s,70,input([],0,-2))
  run(s,90)
  near(s.pitch,0,.00015)
  s.reset();s.vertical=true;s.vtolBlend=1;s.vel.set(0,0,0)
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

test('cockpit observer turns its head independently of flight, with a smaller transport window',()=>{
 for(const id of ['jet','transport']){
  const observed=fresh(id),straight=fresh(id)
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
