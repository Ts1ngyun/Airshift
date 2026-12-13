import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,aim,prediction,vec} from '../src/flight.js'
import {selectable,lockSeconds} from '../src/tuning.js'

const held={key:k=>+(k==='Fire'),dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0}
const run=(s,n)=>{for(let i=0;i<n;i++)s.step(1/120,held)}
function setup(frame,id){
 const events=[]
 const s=new Flight(0,1,0,{...defaults,airframe:frame,startHeight:id==='ground'?45:0,startRange:id==='ground'?200:0,sink:0,level:0,groundPace:0,
   loadouts:{[frame]:['',id]}},name=>events.push(name))
 s.setSlot(1)
 return {s,events}
}

test('one completed ring covers both releases exactly a second apart',()=>{
 assert.equal(lockSeconds,1.1)
 for(const [frame,id] of [['heavy','airMissile'],['scout','ground']]){
  const {s,events}=setup(frame,id)
  const t=s.targets[id==='ground'?0:12]
  s.targets=[t]
  if(id==='ground')s.pitch=-.201
  else {t.stationary=true;t.pos.copy(s.pos).add(vec(0,0,-304))}
  run(s,131)
  assert.equal(s.shots,0)
  assert(s.lockTime<1)
  run(s,1)
  assert.equal(s.shots,1)
  assert.equal(s.lockTime,1)
  assert.equal(s.locked,t)
  run(s,119)
  assert.equal(s.shots,1)
  run(s,1)
  assert.equal(s.shots,2)
  // The faster air card has already touched its marker by release two.
  assert.equal(s.hits,id==='airMissile'?1:0)
  assert.equal(s.pulses.length+s.hits,2)
  assert(s.pulses.every(o=>o.target===t))
  assert.equal(events.filter(e=>e==='acquired').length,1)
  assert(Math.abs(s.magazines[1].reload-29)<1e-8)
 }
})

test('a completed ring stays with an eligible marker and never transfers to a replacement',()=>{
 const {s,events}=setup('heavy','airMissile')
 const [a,b]=s.targets.slice(12,14)
 s.targets=[a,b]
 const {cam,dir}=aim(s)
 a.pos.copy(cam).addScaledVector(dir,220)
 b.pos.copy(a.pos);b.pos.x+=10
 s.updateLock(lockSeconds);s.fire()
 assert.equal(s.locked,a)
 a.pos.x+=8;b.pos.x-=10
 s.updateLock(.25)
 assert.equal(s.locked,a)
 a.respawn=1
 s.updateLock(.25)
 assert.equal(s.locked,b)
 assert(s.lockTime>0&&s.lockTime<1)
 assert.equal(events.filter(e=>e==='acquired').length,1)
 s.blocked=()=>true
 s.updateLock(.2)
 assert.equal(s.locked,null)
 assert.equal(s.lockTime,0)
})

test('wire and radar use independent fire intervals and the full 30-second refill',()=>{
 for(const [frame,id,ticks] of [['heavy','wire',300],['jet','jetRadar',120]]){
  const {s,events}=setup(frame,id)
  s.targets=[]
  const mag=s.magazines[1]
  run(s,1);assert.equal(s.shots,1)
  run(s,ticks-1);assert.equal(s.shots,1)
  run(s,1);assert.equal(s.shots,2)
  assert.equal(s.locked,null)
  assert(!events.includes('acquired'))
  assert(Math.abs(mag.reload-(30-ticks/120))<1e-8)
  s.setSlot(0)
  run(s,3599-ticks);assert.equal(mag.rounds,mag.capacity-2)
  run(s,1);assert.equal(mag.rounds,mag.capacity-1)
  assert(Math.abs(mag.reload-30)<1e-8)
 }
})

test('radar has no ring, starts straight, and can pick up a new airborne marker late',()=>{
 const {s,events}=setup('jet','jetRadar')
 const plane=s.targets[12],ground=s.targets[0]
 s.targets=[ground]
 assert.equal(s.profile.lock,0)
 assert.equal(prediction(s,aim(s)),null)
 assert(!selectable(s.profile,ground))
 assert(selectable(s.profile,plane))
 s.updateLock(4)
 s.fire()
 const o=s.pulses[0],dir=o.dir.clone()
 assert.equal(o.target,null)
 ground.pos.copy(o.pos).addScaledVector(dir,260);ground.pos.x+=10
 plane.pos.copy(o.pos).addScaledVector(dir,400);plane.pos.x+=12
 s.targets.push(plane)
 s.advanceShots(1.5)
 assert(o.dir.equals(dir)&&!o.target)
 s.advanceShots(.05)
 assert(o.pos.distanceTo(plane.pos)<=100)
 assert(o.dir.equals(dir)&&!o.target)
 s.setSlot(0)
 s.advanceShots(.05)
 assert.equal(o.target,plane)
 assert(o.dir.x>dir.x)
 assert(!s.locked&&!events.includes('acquired'))
 for(let i=0;i<240&&s.pulses.length;i++)s.advanceShots(1/120)
 assert.equal(s.hits,1)
 assert.equal(ground.hp,ground.full)
 assert(plane.hp<plane.full)
})

test('radar leaves obscured, hidden, rear or absent markers alone',()=>{
 for(const reason of ['wall','low','rear','gone','outside']){
  const {s}=setup('jet','jetRadar')
  const t=s.targets[12]
  s.targets=[t]
  if(reason==='low')s.pos.y=25
  s.fire()
  const o=s.pulses[0],dir=o.dir.clone()
  t.pos.copy(o.pos).addScaledVector(dir,reason==='rear'?-300:reason==='outside'?1150:300)
  t.pos.x+=11
  if(reason==='wall')s.blocked=()=>true
  if(reason==='gone')t.respawn=10
  for(let i=0;i<800&&s.pulses.length;i++)s.advanceShots(1/120)
  assert.equal(o.target,null,reason)
  assert(o.dir.equals(dir),reason)
  assert.equal(s.pulses.length,0)
  assert.equal(s.hits,0)
 }
})
