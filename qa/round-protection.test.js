import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,vec,floorAt} from '../src/flight.js'
import {advanceWave,queueWave} from '../src/arcade.js'
import {incoming,showsAlert,lockSeconds} from '../src/tuning.js'
import {drawAlerts} from '../src/alert-hud.js'
const dt=1/120
const still={key:k=>+(k==='Space'),dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0}
const fresh=(variant,notify)=>new Flight(1,1,variant,{...defaults,startHeight:120,wavePace:50},notify)
const step=(s,count)=>{for(let i=0;i<count;i++)s.step(dt,still)}
const live=type=>{
 const s=fresh(type)
 s.time=5;s.invulnerable=0
 s.launchWave()
 const o=s.threats[0]
 advanceWave(s,dt,floorAt)
 assert(o?.started)
 return {s,o}
}
test('first five round seconds exclude every instant and pending lock with a full cue afterward',()=>{
 for(const type of [1,2,3,4,9]){
  const events=[]
  const s=fresh(type,name=>events.push([name,s.time]))
  for(const delay of [0,1])assert(!queueWave(s,type,delay,floorAt))
  step(s,599)
  assert(s.openingProtected)
  assert.equal(s.threats.length,0)
  assert.deepEqual(events,[])
  step(s,1)
  assert(!s.openingProtected)
  assert.equal(events.length,1)
  assert.equal(events[0][0],'warning')
  assert(Math.abs(events[0][1]-5)<1e-8)
  assert(Math.abs(s.threats[0].delay-incoming[type].wait)<1e-8)
  s.reset()
  assert(!s.openingProtected)
  assert(queueWave(s,type,.3,floorAt))
  s.crash()
  assert(!s.openingProtected)
 }
})
test('a paused round preserves its remaining grace and an early reset never extends it',()=>{
 const s=fresh(2)
 step(s,360);s.reset()
 for(let i=0;i<500;i++)s.step(0,still)
 assert(Math.abs(s.time-3)<1e-8)
 step(s,239);assert(s.openingProtected)
 step(s,1);assert(!s.openingProtected)
 assert.equal(s.threats[0].delay,2)
})
test('both radar cues are blocked during the opening and during X, including the exact boundary',()=>{
 for(const type of [5,8]){
  const s=fresh(type)
  s.launchWave()
  const o=s.threats[0]
  advanceWave(s,dt,floorAt)
  function atBoundary(){
   o.dir.set(0,0,-1)
   o.pos.copy(s.pos).add(vec(0,0,100+o.speed*dt))
   advanceWave(s,dt,floorAt)
  }
  atBoundary();assert(!o.radarCue&&!showsAlert(o))
  s.time=5
  s.special();atBoundary();assert(!o.radarCue&&!showsAlert(o))
  s.phase=0;atBoundary();assert(o.radarCue&&showsAlert(o))
  s.cool=0;s.special()
  assert(o.diverted&&!showsAlert(o)&&!o.radarCue)
  const dir=o.bend.exit.clone()
  advanceWave(s,.12,floorAt)
  assert(!o.bend&&o.dir.distanceTo(dir)<1e-8)
 }
})
test('X interrupts pending locks, prevents their reappearance for 5 s, and leaves no phantom score',()=>{
 const s=fresh(2)
 step(s,650)
 assert(s.threats.length===1&&!s.threats[0].started)
 s.special()
 assert.equal(s.threats.length,0)
 assert(!queueWave(s,1,.25,floorAt))
 step(s,599)
 assert.equal(s.threats.length,0)
 assert.equal(s.score,0)
 step(s,1)
 assert(!s.lockProtected)
 assert.equal(s.threats.length,1)
 assert.equal(s.threats[0].delay,incoming[2].wait)
 assert(Math.abs(s.cool-25)<1e-7)
})
test('a flare releases every attached member once, leaves other objects alone and does not reacquire',()=>{
 const {s,o}=live(3)
 for(let i=0;i<60;i++)advanceWave(s,dt,floorAt)
 assert(s.threats.every(a=>a.started))
 assert(queueWave(s,4,0,floorAt))
 assert(queueWave(s,6,0,floorAt))
 assert(queueWave(s,7,0,floorAt))
 advanceWave(s,dt,floorAt)
 const old=s.threats.map(a=>a.dir.clone())
 s.special()
 const after=s.threats.map(a=>(a.bend?.exit||a.dir).clone())
 assert(s.threats[0]===o)
 for(const [i,a] of s.threats.entries()){
  const released=i<3
  assert.equal(a.diverted,released)
  if(released){
   const delta=after[i].angleTo(old[i])
   assert(delta>.1&&delta<.3)
   assert(!showsAlert(a)&&a.bend)
   assert.deepEqual(a.dir,old[i])
  }else assert.deepEqual(after[i],old[i])
 }
 s.phase=0
 s.pos.x+=20
 for(let i=0;i<5;i++)advanceWave(s,dt,floorAt)
 for(let i=0;i<3;i++){
  const angle=s.threats[i].dir.angleTo(old[i])
  assert(angle>0&&angle<after[i].angleTo(old[i]))
 }
 for(let i=0;i<19;i++)advanceWave(s,dt,floorAt)
 for(let i=0;i<3;i++)assert(s.threats[i].dir.distanceTo(after[i])<1e-8)
})
test('an actual model overlap still causes damage while X is active',()=>{
 const {s,o}=live(1)
 o.dir.set(0,0,1)
 s.special()
 o.pos.copy(s.pos).addScaledVector(o.dir,-4)
 advanceWave(s,.06,floorAt)
 assert(s.phase>0)
 assert.equal(s.threats.length,0)
 assert.equal(s.damage,1)
 assert.equal(s.energy,35)
 assert.equal(s.shields,0)
 assert.equal(s.dodges,0)
})
test('the high arc holds through ordinary bank, later marker loss and a subsequent independent lock',()=>{
 const {s,o}=live(4)
 s.laser.respawn=Infinity
 assert(queueWave(s,1,1,floorAt))
 s.bank=1.2
 s.vel.set(o.speed,0,0)
 for(let i=0;i<20;i++){
  s.pos.x+=.05
  advanceWave(s,dt,floorAt)
  assert(o.cursor.equals(s.pos)&&!o.outrun)
 }
 const old=o.cursor.clone()
 s.vel.x=o.speed+.1;s.pos.x+=1
 advanceWave(s,dt,floorAt)
 assert(o.outrun&&o.cursor.equals(old))
 assert(showsAlert(o))
 assert(showsAlert(s.threats[1]))
})
test('player lock changes and slot changes never reassign a released marker, including after respawn',()=>{
 const s=new Flight(0,1,0,{...defaults,startHeight:45,startRange:200,loadouts:{scout:['mg762','ground']}})
 const [a,b]=s.targets
 s.targets=[a,b];s.pitch=-.201;s.setSlot(1)
 s.updateLock(lockSeconds);assert.equal(s.locked,a)
 s.fire()
 const shot=s.pulses[0],initial=a.pos.clone()
 a.pos.x+=170;b.pos.copy(initial)
 s.updateLock(lockSeconds)
 assert.equal(s.locked,b)
 s.setSlot(0);s.advanceShots(dt)
 assert.equal(shot.target,a)
 a.respawn=.01;s.advanceShots(dt)
 a.respawn=0;s.advanceShots(dt)
 assert.equal(shot.target,null)
})
test('default warning follows the camera and shows only its generic status',()=>{
 const s=fresh(1),cx=640,cy=330
 s.time=6
 s.launchWave()
 advanceWave(s,dt,floorAt)
 const o=s.threats[0]
 for(const rear of [false,true])for(const angle of [0,Math.PI/2,Math.PI,-Math.PI/2]){
  s.rear=rear
  o.pos.copy(s.pos).add(vec(Math.sin(angle)*50,0,-Math.cos(angle)*50))
  const bands=[],noop=()=>{}
  drawAlerts(s,{w:1280,h:780,cx,cy,ctx:{save:noop,restore:noop},line:noop,rect:noop,
   text:label=>assert.equal(label,'导弹来袭'),
   circle:(x,y,r,color,width,start,end)=>{
    assert.equal(x,cx);assert.equal(y,cy)
    if(color==='#ff4248'&&width===7)bands.push((start+end)/2)
   }})
  assert.equal(bands.length,1)
  assert(Math.abs(Math.cos(bands[0]-angle+Math.PI/2)-(rear?-1:1))<1e-8)
 }
})
