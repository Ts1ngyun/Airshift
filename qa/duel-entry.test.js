import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults} from '../src/flight.js'
import {moveRival} from '../src/duel.js'
import {floorAt,region} from '../src/region.js'

for(const opponent of ['cycle','jet','scout','heavy'])test('opposed map entries and continuous passes / '+opponent,()=>{
 const s=new Flight(3,2,0,{...defaults,airframe:'jet',opponent})
 assert.equal(s.pos.z,region.z-120)
 for(const [i,id] of ['jet','heavy','scout'].entries()){
  const t=s.targets[0]
  assert.equal(t.airframe,opponent==='cycle'?id:opponent)
  assert.ok(t.pos.z*s.pos.z<0)
  assert.ok(Math.cos(t.yaw)*t.pos.z>0)
  let distance=Infinity
  for(let j=0;j<60*60;j++){
   const p=t.pos.clone()
   moveRival(s,1/60)
   distance=Math.min(distance,Math.hypot(t.pos.x-s.pos.x,t.pos.z-s.pos.z))
   assert.ok(Math.hypot(p.x-t.pos.x,p.z-t.pos.z)<2.1)
   assert.ok(Math.abs(t.pos.x)<region.x&&Math.abs(t.pos.z)<region.z)
   assert.ok(t.pos.y-floorAt(t.pos.x,t.pos.z)>=114)
  }
  assert.ok(distance<650)
  s.pos.z=(i%2?1:-1)*(region.z-120)
  t.respawn=3;moveRival(s,3)
 }
 s.spawn()
 assert.equal(s.pos.z,region.z-120)
 assert.equal(s.targets[0].pos.z,-region.z+120)
})
