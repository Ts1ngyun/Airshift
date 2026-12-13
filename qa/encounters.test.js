import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,aim,targetAt,vec,floorAt} from '../src/flight.js'
import {incoming,showsAlert,lockSeconds} from '../src/tuning.js'
import {inFront,mayRelease,queueWave,advanceWave} from '../src/arcade.js'
import {drawAlerts,originName} from '../src/alert-hud.js'
import {Sounds} from '../src/audio.js'

const dt=1/120
function exercise(type,opt={},mode=1){
 const events=[]
 const s=new Flight(mode,1,type,{...defaults,startHeight:120,...opt},(name,value)=>events.push([name,value]))
 s.time=5
 return {s,events}
}
function duel(){
 const {s,events}=exercise(0,{airframe:'heavy',loadouts:{heavy:['vehicle','airMissile']}},3)
 const t=s.targets[0]
 t.pos.copy(s.pos).add(vec(0,0,-210))
 t.yaw=Math.PI
 return {s,t,events}
}
function cue(s){
 s.next=2*dt
 s.updateThreats(dt)
 assert(s.warned)
 assert(!s.threats.at(-1).started)
}
function hud(s){
 const labels=[],noop=()=>{}
 drawAlerts(s,{ctx:{save:noop,restore:noop,translate:noop,rotate:noop},w:1350,h:790,
  rect:noop,line:noop,circle:noop,text:t=>labels.push(t),pt:()=>({inside:true,x:600,y:300})})
 return labels
}

test('a marker between the chase camera and the player cannot be selected or reuse a stale lock',()=>{
 const {s,t}=duel()
 s.setSlot(1)
 s.updateLock(lockSeconds)
 assert.equal(s.locked,t)
 assert.equal(s.lockTime,1)
 const look=aim(s)
 t.pos.copy(look.cam).addScaledVector(look.dir,5)
 assert(t.pos.clone().sub(look.cam).dot(look.dir)>0)
 assert.equal(inFront(s,t.pos),false)
 assert.equal(targetAt(s,look,true),null)
 const before=structuredClone(s.magazines)
 s.fire()
 assert.equal(s.shots,0)
 assert.deepEqual(s.magazines,before)
 s.updateLock(dt)
 assert.equal(s.locked,null)
 assert.equal(s.lockTime,0)
})

test('player selection includes the 3D boundary and rechecks height on the final frame',()=>{
 for(const [airframe,item] of [['heavy','airMissile'],['jet','airMissile'],['scout','ground']]){
  const {s}=exercise(0,{airframe,loadouts:{[airframe]:['',item]}},airframe==='scout'?0:3)
  s.setSlot(1)
  const t=s.targets[0],limit=s.profile.lock
  s.targets=[t]
  s.pitch=Math.atan2(3,4)
  t.pos.copy(s.pos).add(vec(0,.6*limit,-.8*limit))
  s.updateLock(lockSeconds)
  assert.equal(s.locked,t,item)
  assert.equal(s.lockTime,1)
  t.pos.y+=.5
  assert.equal(targetAt(s,aim(s),true),t,'the out-of-range marker remains visible')
  s.fire()
  assert.equal(s.shots,0)
  s.updateLock(dt)
  assert.equal(s.locked,null)
  t.pos.y-=.5
  s.updateLock(lockSeconds)
  s.fire()
  assert.equal(s.pulses.length,1)
  assert.equal(s.pulses[0].target,t)
 }
})

test('scout ground selection stays at 250 m across settings, with independent travel after release',()=>{
 for(const rangeScale of [50,100,150])for(const lockLimit of [0,200,700]){
  const {s}=exercise(0,{loadouts:{scout:['mg762','ground']},rangeScale,lockLimit},0)
  s.setSlot(1)
  assert.equal(s.profile.lock,250)
  const t=s.targets[0]
  s.targets=[t]
  t.pos.copy(s.pos);t.pos.z-=250.001
  s.updateLock(lockSeconds)
  assert.equal(s.locked,null)
  t.pos.z=s.pos.z-250
  s.updateLock(lockSeconds)
  assert.equal(s.lockTime,1)
  s.fire()
  const shot=s.pulses[0]
  assert.equal(shot.p.range,780*rangeScale/100)
  t.pos.z=s.pos.z-300
  s.updateLock(dt)
  assert.equal(s.locked,null)
  s.advanceShots(dt)
  assert.equal(shot.target,t)
  for(let i=0;i<240&&s.pulses.length;i++)s.advanceShots(dt)
  assert.equal(s.hits,1)
 }
})

test('the rival must face the player at queue time and again on the release frame',()=>{
 const {s,t,events}=duel()
 t.yaw=0
 assert(!queueWave(s,9,1,floorAt))
 t.yaw=Math.PI
 cue(s)
 assert.equal(s.threats[0].source.pos,t.pos)
 t.yaw=0
 s.updateThreats(dt)
 assert.equal(s.threats.length,0)
 assert.equal(s.wave,0)
 assert.equal(s.duelShot,0)
 assert.equal(s.score,0)
 assert.deepEqual(events,[['warning',9]])
 t.yaw=Math.PI
 cue(s)
 s.updateThreats(dt)
 assert(s.threats[0].started)
 assert.equal(s.waveType,8)
 assert.equal(originName(s.threats[0]),'F-45A')
 t.yaw=0
 s.updateThreats(dt)
 assert.equal(s.threats.length,1,'a released animation is independent of the later turn')
})

test('rival types and replacement identity constrain pending duel events',()=>{
 const {s,t}=duel()
 t.airframe='scout'
 assert.equal(s.waveType,0)
 assert(!queueWave(s,9,1,floorAt))
 t.airframe='heavy'
 assert(!queueWave(s,8,1,floorAt))
 cue(s)
 assert.equal(originName(s.threats[0]),'武直')
 s.targets[0]={...t,pos:t.pos.clone()}
 s.updateThreats(dt)
 assert.equal(s.threats.length,0)
 assert.equal(s.wave,0)
 assert.equal(s.dodges,0)
})

test('AA and airborne exercises have distinct origins, while both pair members share one origin',()=>{
 for(const [type,wave,kind,label] of [[3,0,'aa','LAV-AA'],[5,0,'aa','LAV-AA'],[8,0,'jet','F-45A'],[9,0,'heavy','武直'],[9,1,'jet','F-45A']]){
  const {s}=exercise(type,type===9?{startHeight:450}:{})
  s.wave=wave
  cue(s)
  const [first,second]=s.threats
  assert.equal(first.source.kind,kind)
  assert.equal(originName(first),label)
  assert.equal(s.threats.length,type===3?2:1)
  if(second){
   assert.equal(first.source,second.source)
   assert.notEqual(first.pos,second.pos)
   assert.deepEqual(first.pos,second.pos)
   assert(Math.abs(second.delay-first.delay-incoming[type].gap)<1e-8)
  }
  const before=first.source.pos.clone()
  s.updateThreats(dt)
  assert.equal(before.equals(first.source.pos),kind==='aa')
  assert(first.started)
  if(second)assert(!second.started)
 }
})

test('all limited exercises use 3D distance; leaving the boundary cancels only pending members',()=>{
 for(const spec of incoming.slice(1).filter(o=>o.lock)){
  const {s}=exercise(1)
  const source={kind:spec.source,pos:s.pos.clone().add(vec(0,.6*spec.lock,-.8*spec.lock)),yaw:Math.PI,pitch:0,bank:0}
  assert(mayRelease(s,source,spec),spec.code)
  source.pos.y+=.5
  assert(!mayRelease(s,source,spec),spec.code)
 }
 for(const releaseFirst of [false,true]){
  const {s,events}=exercise(3)
  cue(s)
  if(releaseFirst)s.updateThreats(dt)
  const first=s.threats[0]
  s.pos.y=first.source.pos.y+incoming[3].lock
  s.updateThreats(dt)
  assert.equal(s.threats.length,Number(releaseFirst))
  if(releaseFirst)assert.equal(s.threats[0],first)
  assert.equal(events.filter(([name])=>name==='wave').length,Number(releaseFirst))
  assert.equal(s.score,0)
  assert.equal(s.damage,0)
 }
})

test('changes to global and per-exercise animation speeds apply together on the next wave',()=>{
 const {s}=exercise(3,{waveScale:80,waveSpeeds:{3:125}})
 cue(s)
 const duration=incoming[3].seconds
 s.opt.waveScale=125
 s.opt.waveSpeeds={3:50,5:170}
 s.updateThreats(dt)
 cue(s)
 assert.equal(s.threats.length,4)
 for(const [i,o] of s.threats.entries()){
  const expected=i<2?duration:duration/(1.25*.5)
  assert(Math.abs(o.duration-expected)<1e-9)
  assert(Math.abs(o.speed*expected-incoming[3].span)<1e-9)
 }
})

test('the silent exercise stays hidden; the delayed cue appears only once moving',()=>{
 for(const type of [6,7]){
  const {s,events}=exercise(type)
  const sounds=new Sounds(),notes=[]
  sounds.signal=(...args)=>notes.push(args)
  cue(s)
  const o=s.threats[0]
  assert(!showsAlert(o))
  assert.deepEqual(hud(s),[])
  sounds.alerts(s)
  assert.equal(notes.length,0)
  s.updateThreats(dt)
  assert(o.started)
  assert.equal(showsAlert(o),type===7)
  assert.deepEqual(hud(s),type===7?['导弹来袭']:[])
  s.opt.showTypes=true
  assert.equal(hud(s).includes(incoming[type].name),type===7)
  sounds.alerts(s)
  assert.equal(notes.length>0,type===7)
  assert(!events.some(([event])=>event==='warning'))
 }
})

test('an animation ending at its game range cannot overshoot or create a silent notification',()=>{
 const {s,events}=exercise(6,{airframe:'jet',startHeight:1050})
 s.launchWave()
 const o=s.threats[0],limit=incoming[6].range
 assert(o.pos.distanceTo(s.pos)>limit)
 for(let i=0;i<600&&s.threats.length;i++)advanceWave(s,dt,floorAt)
 assert.equal(s.threats.length,0)
 assert(Math.abs(o.traveled-limit)<1e-7)
 assert.equal(s.lastEvade,'超出射程')
 assert.equal(s.damage,0)
 assert(!events.some(([name])=>name==='evade'))
})

test('both radar exercises stay straight and silent until the 100 m cue, then alert once',()=>{
 for(const type of [5,8]){
  const {s,events}=exercise(type,{airframe:'jet'})
  const audio=new Sounds(),tones=[]
  audio.signal=(...args)=>tones.push(args)
  cue(s)
  assert.deepEqual(events,[])
  assert(!showsAlert(s.threats[0]))
  s.updateThreats(dt)
  const o=s.threats[0],direct=o.dir.clone()
  assert.equal(o.source.kind,type===5?'aa':'jet')
  assert.deepEqual(events,[['wave',type]])
  s.pos.x+=20
  let lastDistance=o.pos.distanceTo(s.pos)
  for(let i=0;i<1500&&!o.radarCue;i++){
   assert(lastDistance>100)
   assert(o.dir.distanceTo(direct)<1e-8)
   assert(!showsAlert(o))
   assert.deepEqual(hud(s),[])
   audio.alerts(s)
   assert.equal(tones.length,0)
   advanceWave(s,dt,floorAt)
   lastDistance=o.pos.distanceTo(s.pos)
  }
  assert(lastDistance<=100&&lastDistance>98)
  assert(showsAlert(o))
  assert.deepEqual(hud(s),['导弹来袭'])
  assert(!hud(s).includes(incoming[type].name))
  audio.alerts(s)
  assert(tones.length>0)
  advanceWave(s,dt,floorAt)
  assert(o.dir.distanceTo(direct)>.01)
  s.pos.y=floorAt(s.pos.x,s.pos.z)+20
  advanceWave(s,dt,floorAt)
  assert(showsAlert(o))
  assert.deepEqual(events,[['wave',type],['warning',type]])
 }
})

test('radar UI includes the exact boundary, honors low flight, and exempts transport',()=>{
 for(const type of [5,8])for(const airframe of ['jet','transport']){
  const {s}=exercise(type,{airframe})
  s.launchWave()
  const o=s.threats[0]
  advanceWave(s,dt,floorAt)
  o.dir.set(0,0,-1)
  s.pos.set(0,34,355)
  o.pos.set(0,34,455+o.speed*dt)
  advanceWave(s,dt,floorAt)
  assert.equal(o.pos.distanceTo(s.pos),100)
  assert.equal(showsAlert(o),airframe==='transport')
  if(airframe==='jet'){
   s.pos.y+=.1
   advanceWave(s,dt,floorAt)
   assert(showsAlert(o))
  }
 }
})

test('no nearby aircraft means no radar turn, marker, sound, or lock event through expiry',()=>{
 for(const type of [5,8]){
  const {s,events}=exercise(type,{airframe:'jet'})
  s.launchWave()
  const o=s.threats[0]
  advanceWave(s,dt,floorAt)
  const dir=o.dir.clone()
  s.pos.addScaledVector(vec(dir.z,0,-dir.x).normalize(),180)
  for(let i=0;i<2200&&s.threats.length;i++){
   advanceWave(s,dt,floorAt)
   assert(o.dir.distanceTo(dir)<1e-7)
   assert(!showsAlert(o))
  }
  assert(!s.threats.length)
  assert.equal(s.damage,0)
  assert.deepEqual(events,[['wave',type]])
 }
})

test('mixed AA uses each parked unit’s own card and range, even when the closer car cannot participate',()=>{
 const {s}=exercise(0)
 const [near,far]=s.aa
 near.secondary=3;far.secondary=5
 near.pos.copy(s.pos).add(vec(0,-80,-600))
 far.pos.copy(s.pos).add(vec(0,-80,850))
 s.wave=2
 assert.equal(s.waveType,5)
 s.launchWave()
 assert.equal(s.threats[0].source,far)
 assert(!queueWave(s,3,0,floorAt))
 far.respawn=20
 assert(!queueWave(s,5,0,floorAt))
})
