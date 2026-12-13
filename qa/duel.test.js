import test from 'node:test'
import assert from 'node:assert/strict'
import {Vector3} from 'three'
import {Flight,defaults,aim,targetAt} from '../src/flight.js'
import {lockSeconds} from '../src/tuning.js'
import {floorAt,region} from '../src/region.js'
import {spawnRival,moveRival} from '../src/duel.js'

const still={key:()=>0,dx:0,dy:0,lift:0,pitch:0,roll:0,yaw:0}
const scene=(difficulty=1)=>({pos:new Vector3(0,74,355),yaw:0,difficulty,event:()=>{}})

for(const airframe of ['heavy','jet'])test(airframe+' starts with one visible rival at every difficulty',()=>{
 for(const difficulty of [0,1,2]){
  const s=new Flight(3,difficulty,0,{...defaults,airframe,startHeight:600,loadouts:{[airframe]:['','airMissile']}})
  const t=s.targets[0]
  assert.equal(s.targets.length,1)
  assert.equal(t.airframe,'jet')
  assert.equal(t.category,'air')
  assert.equal(t.kind,'air')
  assert.equal(t.i,0)
  assert.equal(t.hp,100)
  assert.equal(t.pos.x,s.pos.x)
  assert.ok(t.pos.z<s.pos.z)
  s.setSlot(1)
  assert.equal(targetAt(s,aim(s)),t)
  for(let i=0;i<Math.round(lockSeconds*120);i++)s.step(1/120,still)
  assert.equal(s.locked,t)
  assert.equal(s.lockTime,1)
 }
})

test('rivals bank, cross both sides, pass behind and return without jumps',()=>{
 const crossing=[]
 for(const difficulty of [0,1,2]){
  const s=scene(difficulty),t=spawnRival(s)
  let right=false,left=false,behind=false,returned=false,banked=false
  for(let i=0;i<33*120;i++){
   const before=t.pos.clone(),yaw=t.yaw
   moveRival(s,1/120)
   assert.ok(before.distanceTo(t.pos)<1.5)
   assert.ok(Math.abs(t.yaw-yaw)<.02&&Math.abs(t.pitch)<.6&&Math.abs(t.bank)<.9)
   if(t.pos.x>110)right=true
   if(t.pos.x<-110)left=true
   if(!behind&&t.pos.z>s.pos.z+100){behind=true;crossing.push(i)}
   if(behind&&t.pos.z<s.pos.z-220)returned=true
   if(Math.abs(t.bank)>.1)banked=true
  }
  assert.ok(right&&left&&behind&&returned&&banked)
 }
 assert.ok(crossing[0]>crossing[1]&&crossing[1]>crossing[2])
})

test('outer loops stay within the scenery and clear the terrain and landmarks',()=>{
 for(const [x,z] of [[-1190,-1490],[1190,1490],[-1190,1490],[1190,-1490],[1050,-540],[-480,-1176],[660,450]]){
  const s=scene(2)
  s.pos.set(x,16,z);s.yaw=Math.atan2(x,-z)
  const t=spawnRival(s)
  for(let i=0;i<1200;i++){
   moveRival(s,1/40)
   const p=t.pos
   assert.ok(Math.abs(p.x)<region.x&&Math.abs(p.z)<region.z)
   assert.ok(p.y>floorAt(p.x,p.z)+30)
   if(Math.abs(p.x)>600&&Math.abs(p.x)<710&&Math.abs(p.z)<840)
    assert.ok(p.y>floorAt(p.x,p.z)+110)
   if(Math.abs(p.x+480)<20&&Math.abs(p.z+1176)<20)assert.ok(p.y>87)
   if(Math.abs(p.x-1044)<24&&Math.abs(p.z+210)<24)assert.ok(p.y>81)
  }
 }
})

test('a three-second break replaces the object and leaves old references inactive',()=>{
 const s=scene(),messages=[]
 s.event=(name,label)=>messages.push([name,label])
 spawnRival(s)
 for(const model of ['heavy','scout','jet']){
  const old=s.targets[0],position=old.pos.clone()
  old.hp=0;old.flash=.11;old.respawn=3
  for(let i=0;i<359;i++)moveRival(s,1/120)
  assert.equal(s.targets[0],old)
  assert.equal(old.flash,0)
  assert.ok(old.pos.equals(position))
  moveRival(s,1/120)
  const t=s.targets[0]
  assert.notEqual(t,old)
  assert.ok(old.respawn>0)
  assert.equal(t.airframe,model)
  assert.equal(t.hp,t.full)
  assert.equal(t.respawn,0)
  assert.equal(s.targets.length,1)
  assert.equal(messages.at(-1)[0],'message')
  assert.match(messages.at(-1)[1],/入场$/)
 }
 assert.equal(messages.length,3)
})
