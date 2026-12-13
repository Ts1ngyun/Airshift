import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,floorAt,river} from '../src/flight.js'

const height=s=>s.pos.y-floorAt(s.pos.x,s.pos.z)
const climb={key:k=>Number(k==='KeyW'),dx:0,dy:0,lift:0,pitch:0,roll:0,yaw:0}
for(const [airframe,limit] of Object.entries({scout:600,heavy:600,transport:800,jet:1100})){
 test(airframe+' limits both spawn and reset to '+limit+' m above ground',()=>{
  const s=new Flight(1,1,0,{...defaults,airframe,startHeight:1200})
  assert.equal(s.frame.ceiling,limit)
  assert.equal(height(s),limit)
  s.opt.startHeight=limit-30
  s.reset()
  assert.equal(height(s),limit-30)
  s.opt.startHeight=limit+30
  s.reset()
  assert.equal(height(s),limit)
 })
 test(airframe+' can climb to its ceiling, level off and descend',()=>{
  const s=new Flight(1,1,0,{...defaults,airframe,startHeight:limit-5})
  if(!s.vertical)s.pitch=.3
  for(let i=0;i<240;i++){
   s.step(1/120,climb)
   assert.ok(height(s)<=limit)
  }
  assert.equal(height(s),limit)
  assert.equal(s.vel.y,0)
  assert.equal(s.altitudeTrail.at(-1),limit)
  if(!s.vertical)assert.ok(s.vel.z<0)
  s.vel.y=-6
  s.step(1/120,climb)
  assert.ok(height(s)<limit&&s.vel.y<0)
 })
}
test('the same ceiling follows the river and hillside terrain',()=>{
 const s=new Flight(1,1,0,{...defaults,airframe:'scout'})
 for(const x of [river(0),750]){
  s.pos.set(x,900,0)
  s.step(1/120,climb)
  assert.ok(Math.abs(height(s)-600)<1e-8)
 }
})
