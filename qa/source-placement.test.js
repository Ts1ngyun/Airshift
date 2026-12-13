import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene} from 'three'
import {Flight,defaults} from '../src/flight.js'
import {alertBearing} from '../src/alert-hud.js'
import {queueWave} from '../src/arcade.js'
import {region,ground,floorAt} from '../src/region.js'
import {valley} from '../src/valley.js'

const state=(startHeight=70,variant=0)=>Object.assign(new Flight(1,1,variant,{...defaults,startHeight}),{time:5})
const map=valley(new Scene(),'low')

test('the opening ground props face the player from dry land, including shuffled parking sites',()=>{
 for(const height of [70,260,320])for(let type=1;type<=7;type++){
  const s=state(height,type)
  s.collide=map.collide
  assert(queueWave(s,type,0),`type ${type} at ${height}`)
  const {pos,kind,yaw}=s.threats[0].source
  if(kind==='aa')assert(s.aa.some(t=>t.pos===pos))
  else {
   const {a}=alertBearing(s,pos)
   assert(Math.abs(a-Math.atan2(pos.x-s.pos.x,s.pos.z-pos.z))<1e-8)
  }
  assert.equal(pos.y,floorAt(pos.x,pos.z)+4)
  assert(Math.abs(yaw-Math.atan2(s.pos.x-pos.x,pos.z-s.pos.z))<1e-8)
  const r=kind==='aa'?5.4:.6
  for(let i=0;i<24;i++){
   const p=pos.clone()
   p.x+=r*Math.sin(i*Math.PI/12)
   p.z+=r*Math.cos(i*Math.PI/12)
   p.y-=kind==='aa'?2:3
   assert(ground(p.x,p.z)>0)
   assert.equal(ground(p.x,p.z),floorAt(p.x,p.z))
   assert(!s.collide(p))
  }
 }
})

test('flat zero-height stages work, and props clear buildings even when their labels would not touch',()=>{
 const s=state(),flat=()=>0
 assert(queueWave(s,3,0,flat))
 const {pos}=s.threats[0].source
 assert.equal(pos.y,4)
 s.collide=p=>p.y<3&&Math.hypot(p.x-pos.x-5,p.z-pos.z)<1
 assert(queueWave(s,3,0,flat))
 assert(pos.distanceTo(s.threats.at(-1).source.pos)>10)
 s.collide=()=>true
 assert(!queueWave(s,3,0,flat))
 assert.equal(s.threats.length,4)
})

test('outer corners use a different bearing so the full model stays on the map',()=>{
 for(const sx of [-1,1])for(const sz of [-1,1])for(const type of [1,3,8,9]){
  const s=state()
  s.pos.set(sx*(region.x-1),90,sz*(region.z-1))
  s.yaw=Math.atan2(sx,-sz)
  if(type===8||type===9){
   const before=s.airPatrol.map(a=>a.pos.clone())
   assert(!queueWave(s,type,0,()=>0),'distant patrol cannot teleport to the corner')
   assert.deepEqual(s.airPatrol.map(a=>a.pos),before)
   continue
  }
  assert(queueWave(s,type,0,()=>0))
  const p=s.threats[0].source.pos,radius=type===1?.6:type===3?5.4:10
  assert(Math.abs(p.x)+radius<=region.x&&Math.abs(p.z)+radius<=region.z)
 }
})

test('high flight never creates a floating ground prop or an invalid cue',()=>{
 const s=state(550,3)
 for(const type of [1,2,3,4])assert(!queueWave(s,type,0,floorAt))
 // A radar round has no lock on the source. Its source still respects the map and range.
 s.aa[0].secondary=5
 assert(queueWave(s,5,0,floorAt))
 assert(s.aa.includes(s.threats[0].source))
 s.threats.length=0
 s.pos.y=1100
 assert(!queueWave(s,5,0,floorAt))
 assert.equal(s.threats.length,0)
 s.aa[0].secondary=3
 s.pos.y=45
 assert(queueWave(s,3,0,floorAt))
 const {pos}=s.threats[0].source
 assert.equal(pos.y,ground(pos.x,pos.z)+4)
})

test('every permanent parking footprint clears the valley buildings and water',async()=>{
 const {stalls}=await import('../src/stage.js')
 const s=state()
 for(const [x,z] of stalls)for(const radius of [0,3.5,6.5])for(let j=0;j<24;j++){
  const px=x+radius*Math.cos(j*Math.PI/12),pz=z+radius*Math.sin(j*Math.PI/12)
  assert.equal(ground(px,pz),4)
  for(const altitude of [5,6,8])assert(!map.collide(s.pos.clone().set(px,altitude,pz)),x+' / '+z)
 }
 assert(!map.collide(s.laser.pos))
 assert.equal(ground(s.laser.pos.x,s.laser.pos.z),4)
})
