import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,aim,cameraView,presets,pointerScale} from '../src/flight.js'
import {authorBindings,flightAction} from '../src/bindings.js'
import {replayKeys,tracks} from '../src/flight-comparison.js'
import {pilotOptions,selectFrame,quickPanel} from '../src/settings.js'
import {MotionKeys,stepFlight} from '../src/motion-keys.js'
import {mixedRun} from './coordination.mjs'
const frames=['scout','heavy','jet','transport']
const near=(a,b,eps=1e-8)=>assert(Math.abs(a-b)<eps,a+' vs '+b)
const make=(airframe='scout',opts={})=>new Flight(0,1,0,pilotOptions({airframe,keyMouse:true,...opts}))
const control=(held=[],dx=0,dy=0)=>({key:k=>+held.includes(k),dx,dy,pitch:0,yaw:0,lift:0,roll:0})
const tick=(s,c,dt=1/120)=>{s.time+=dt;s.steer(dt,c)}
test('coordinated input follows each plane and can switch back without replacing existing bindings or tuning',()=>{
 const original={...presets.kiana,firstSens:73,pitchSens:80,zoomSens:21}
 const opt=pilotOptions(original),profiles={}
 assert.equal(opt.keyMouse,true)
 for(const k of Object.keys(original))assert.equal(opt[k],original[k])
 assert.equal(pilotOptions(presets.classic).keyMouse,false)
 assert.equal(pilotOptions({keyMouse:'true'}).keyMouse,false)
 opt.keyMouse=false
 selectFrame(opt,profiles,'heavy');assert.equal(opt.keyMouse,true)
 selectFrame(opt,profiles,'scout')
 assert.equal(pilotOptions(JSON.parse(JSON.stringify(opt))).keyMouse,false)
 assert(quickPanel(opt,false).includes('键鼠协同'))
 assert.equal(opt.firstSens,73)
})
test('attack helicopter short key trace improves at all 3 rates, preserving the two scout traces',()=>{
 for(const hz of [60,120,240])for(const t of [tracks.heavyTaps,tracks.seat,tracks.check]){
  const old=replayKeys(t,'kiana',hz),now=replayKeys(t,{...presets.kiana,keyMouse:true},hz)
  if(t===tracks.heavyTaps){
   assert(now.yaw<old.yaw-.14&&now.bank<old.bank-.1&&now.peak<old.peak)
  }else assert.deepEqual(now,old)
 }
})
test('first-person simultaneous Q + D + raise nose with fast opposing pointer motion retains all three commands',()=>{
 for(const id of frames)for(const hz of [30,60,120,240]){
  const before=mixedRun(id,false,hz),after=mixedRun(id,true,hz)
  assert(after.yaw>0&&after.pitch>0&&after.roll<0)
  assert(before.yaw<0)
  near(after.roll,before.roll)
 }
})
test('left and right side-button chords hold the commanded sign from rest, releasing restores the pointer',()=>{
 for(const id of frames)for(const sign of [-1,1]){
  const s=make(id)
  s.setPilot(true)
  const action=flightAction(authorBindings(),sign>0?'Mouse4':'Mouse3',id)
  const ui=control([sign>0?'KeyD':'KeyA',action],-sign*34,-sign*34)
  for(let i=0;i<7;i++){
   tick(s,ui)
   assert(s.turn*sign>0&&s.pitchRate*sign>0)
   assert(Math.abs(s.turn)>=.6499*Math.abs(s.drives[2].keys))
   assert(Math.abs(s.pitchRate)>=.6499*Math.abs(s.drives[0].keys))
   near(s.pendingX,0);near(s.pendingY,0)
  }
  tick(s,control())
  near(s.turn,s.drives[2].keys);near(s.pitchRate,s.drives[0].keys)
  tick(s,control([],-sign*34,-sign*34))
  assert((s.turn-s.drives[2].keys)*sign<0)
  assert((s.pitchRate-s.drives[0].keys)*sign<0)
 }
})
test('mouse micro corrections conserve total travel, reverse in the next tick, and remain rate limited through the vertical',()=>{
 for(const hz of [30,60,120,240]){
  const s=make('scout',{mouseResponse:0})
  const unit=pointerScale(s)*s.frame.pitch
  let pitch=0
  for(let i=0;i<hz*4;i++){
   tick(s,control([],0,i<hz?120/hz:0),1/hz)
   pitch+=s.pitchRate/hz
  }
  near(pitch,120*unit,1e-6)
  pitch=0
  for(let i=0;i<5*hz;i++){
   tick(s,control([],800,800),1/hz)
   assert(s.pitchRate<=32*Math.PI/180+1e-10)
   pitch+=s.pitchRate/hz
  }
  assert(pitch>Math.PI*.7)
  tick(s,control([],-1,-1),1/hz)
  assert(s.turn<0&&s.pitchRate<0)
 }
})
test('entering a banked cockpit discards queued mouse travel only, maintaining the held roll and pose',()=>{
 for(const id of frames){
  const s=make(id)
  s.bank=1.43;s.pitch=-.55
  const c=control(['KeyQ'],44,-55)
  for(let j=0;j<30;j++)tick(s,c)
  const prior=[s.pitch,s.bank,s.yaw],roll=s.drives[1].keys
  assert(roll<0&&s.pendingX>0&&s.pendingY<0)
  s.setPilot(true)
  assert.deepEqual([s.pitch,s.bank,s.yaw],prior)
  near(cameraView(s).rot.angleTo(aim(s).rot),0,1e-6)
  near(s.drives[1].keys,roll)
  near(s.pendingX,0);near(s.pendingY,0)
  tick(s,control(['KeyQ']))
  near(s.turn,0);near(s.pitchRate,0);assert(s.rollRate<0)
 }
})
test('event sampling splits mouse motion on both sides of a key edge even when the draw-frame movement sums to zero',()=>{
 const active=new Set(),motion=new MotionKeys(k=>active.has(k)),out=[]
 const plane={step(h,c){if(c.dx)out.push([c.key('KeyA'),c.dx,c.dy])}}
 const input={...control(),key:motion.key}
 motion.move(12,3,104)
 active.add('KeyA');motion.changed('KeyA',112)
 motion.move(-12,-3,117)
 motion.move(50,-7,139)
 stepFlight(plane,motion,input,133,.033)
 assert.deepEqual(out,[[0,12,3],[1,-12,-3]])
 stepFlight(plane,motion,input,141,.008)
 assert.deepEqual(out.at(-1),[1,50,-7])
 motion.move(-7,5,145);motion.clear()
 stepFlight(plane,motion,input,150,.009)
 assert.equal(out.length,3)
})
