import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene} from 'three'
import {Flight,defaults,floorAt,region} from '../src/flight.js'
import {advanceAirPatrol} from '../src/air-patrol.js'
import {mayRelease,queueWave,advanceWave} from '../src/arcade.js'
import {flightBand,incoming,openingSeconds} from '../src/tuning.js'
import {SourceModels} from '../src/source-models.js'

const fresh=(variant=0,startHeight=0,mode=1,airframe='scout')=>
 new Flight(mode,1,variant,{...defaults,airframe,startHeight})
const dt=1/120
const input={key:k=>+(k==='Space'),dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0}

test('evasion patrols appear before the first wave on mixed and air courses only',()=>{
 for(const [mode,variant] of [[0,0],[1,1],[1,3],[1,7],[2,0],[3,0]])assert.deepEqual(fresh(variant,0,mode).airPatrol,[])
 for(const variant of [0,8,9]){
  const s=fresh(variant)
  assert.deepEqual(s.airPatrol.map(a=>a.kind),['heavy','jet'])
  for(const a of s.airPatrol){
   assert.equal(a.airframe,a.kind)
   assert.equal(a.pos.y-floorAt(a.pos.x,a.pos.z),flightBand[a.airframe])
   assert.equal(a.velocity,undefined)
  }
  assert.equal(s.threats.length,0)
 }
})

test('the source layer keeps one model per actor before, during and after overlapping events',()=>{
 const s=fresh(),scene=new Scene(),models=new SourceModels(scene)
 s.time=openingSeconds
 const draw=()=>{
  models.draw(s)
  return scene.children.filter(m=>m.visible)
 }
 const groups=draw()
 assert.equal(groups.length,s.groundUnits.length+2)
 for(const type of [8,9,8]){
  assert(queueWave(s,type,.12,floorAt))
  const source=s.threats.at(-1).source
  assert.equal(source,s.airPatrol.find(a=>a.kind===(type===8?'jet':'heavy')))
  assert.deepEqual(draw(),groups)
 }
 const before=s.airPatrol.map(a=>a.pos.clone())
 for(let i=0;i<16;i++){
  advanceAirPatrol(s,dt)
  advanceWave(s,dt,floorAt)
 }
 assert.equal(s.threats.length,3)
 assert(s.threats.every(o=>o.started))
 assert.deepEqual(draw(),groups)
 for(const [i,a] of s.airPatrol.entries()){
  assert(!a.pos.equals(before[i]))
  const model=groups[s.groundUnits.length+i]
  assert(model.position.equals(a.pos))
  assert.equal(model.rotation.y,-a.yaw)
  assert.equal(model.rotation.z,-a.bank)
 }
 s.threats.length=0
 assert.deepEqual(draw(),groups)
 s.reset()
 assert.deepEqual(draw(),groups)
 models.draw(fresh(1))
 assert.equal(scene.children.filter(m=>m.visible).length,s.groundUnits.length)
})

test('single air courses use the same moving actor through release, including low starts',()=>{
 for(const variant of [8,9])for(const airframe of ['scout','jet'])for(const height of [0,70,120]){
  const s=fresh(variant,height,1,airframe),actors=s.airPatrol.slice()
  const controls=airframe==='jet'?{...input,key:()=>0}:input
  let event
  for(let frame=0;frame<12*120&&!event;frame++){
   s.step(dt,controls)
   event=s.threats.find(o=>o.started)
  }
  assert(event,airframe+' / '+height+' / '+variant)
  assert(actors.includes(event.source))
  assert.equal(event.type,variant)
  assert(event.origin.equals(event.source.pos))
  assert(mayRelease(s,event.source,incoming[variant]))
  if(variant===8)assert.equal(event.source.kind,'jet')
  if(variant===9&&height)assert.equal(event.source.kind,'heavy')
  const origin=event.origin.clone()
  for(let i=0;i<20;i++)s.step(dt,controls)
  assert(event.origin.equals(origin))
  assert(!event.source.pos.equals(origin))
 }
})

test('ineligible actors do not create a substitute and one turning away cancels a pending cue',()=>{
 for(const type of [8,9]){
  const s=fresh(type)
  s.time=openingSeconds
  assert(queueWave(s,type,.5,floorAt))
  const actor=s.threats[0].source
  actor.yaw+=Math.PI
  advanceWave(s,dt,floorAt)
  assert.equal(s.threats.length,0)
  for(const a of s.airPatrol)a.yaw=Math.atan2(a.pos.x-s.pos.x,s.pos.z-a.pos.z)
  assert(!queueWave(s,type,0,floorAt))
  s.airPatrol.length=0
  assert(!queueWave(s,type,0,floorAt))
 }
})

test('both actors stay inside the valley and move continuously when the pilot changes direction',()=>{
 const s=fresh(),actors=s.airPatrol.slice()
 for(const [x,z] of [[1199,1499],[-1199,1499],[-1199,-1499],[1199,-1499]]){
  s.pos.set(x,450,z)
  for(let i=0;i<1000;i++){
   const before=actors.map(a=>a.pos.clone()),angles=actors.map(a=>a.yaw)
   advanceAirPatrol(s,1/30)
   for(const [j,a] of actors.entries()){
    assert.equal(s.airPatrol[j],a)
    assert(Math.abs(a.pos.x)+11<region.x&&Math.abs(a.pos.z)+11<region.z)
    assert(a.pos.y>floorAt(a.pos.x,a.pos.z)+70)
    assert(a.pos.distanceTo(before[j])<8.5)
    assert(Math.abs(a.yaw-angles[j])<.061&&Math.abs(a.pitch)<.5&&Math.abs(a.bank)<.8)
   }
  }
 }
})
