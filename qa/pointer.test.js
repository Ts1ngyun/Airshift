import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults} from '../src/flight.js'

const dt=1/120
const idle={key:()=>0,dx:0,dy:0,yaw:0,roll:0,pitch:0,lift:0}
const fresh=axis=>new Flight(0,1,0,{...defaults,airframe:'scout',axis,level:0,startHeight:260})

for(const axis of ['roll','yaw']){
 test('pausing mid-flick cannot transfer '+axis+' input to another axis',()=>{
  const s=fresh(axis)
  s.step(dt,{...idle,dx:480,dy:-240})
  assert(s.pendingX>0&&s.pendingY<0)
  assert(s.drives.some(d=>d.pointer!==0))
  const attitude=[s.bank,s.yaw,s.pitch]
  s.clearPointer()
  s.opt.axis=axis==='roll'?'yaw':'roll'
  for(let i=0;i<120;i++)s.step(dt,idle)
  for(const [i,value] of [s.bank,s.yaw,s.pitch].entries()){
   assert(Math.abs(value-attitude[i])<1e-9)
  }
 })
}

test('clearing pointer input preserves keyboard response, velocity and attitude',()=>{
 const s=fresh('roll')
 s.step(dt,{...idle,dx:480,dy:320,key:k=>Number(k==='KeyD'||k==='KeyW')})
 const state=()=>[s.bank,s.pitch,s.yaw,...s.vel.toArray(),s.throttle,...s.drives.map(d=>d.keys)]
 const before=state()
 assert(s.drives.some(d=>d.keys!==0)&&s.vel.length()>0)
 s.clearPointer()
 assert.deepEqual(state(),before)
 assert.equal(s.pendingX,0)
 assert.equal(s.pendingY,0)
 assert(s.drives.every(d=>d.pointer===0))
})
