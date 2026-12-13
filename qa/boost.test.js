import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,jetBoost} from '../src/flight.js'
import {optionsFrom,selectFrame,Settings} from '../src/settings.js'
import {makeBindings} from '../src/bindings.js'
import {flightBaseline} from '../src/fit.js'

const dt=1/120
const fresh=(airframe='jet',opt={})=>new Flight(0,1,0,{...defaults,airframe,startHeight:340,...opt})
const input=(...keys)=>({dx:0,dy:0,yaw:0,pitch:0,roll:0,lift:0,key:k=>+keys.includes(k)})
function run(s,count,...keys){
 const controls=input(...keys)
 for(let i=0;i<count;i++)s.step(dt,controls)
 return s
}
const almost=(a,b)=>assert(Math.abs(a-b)<1e-8,a+' ≠ '+b)

test('Shift and Space both accelerate a cruising jet on their own',()=>{
 assert.deepEqual(makeBindings().ShiftLeft,['ShiftLeft','ShiftRight'])
 const normal=run(fresh(),120,'KeyW')
 const shift=run(fresh(),120,'ShiftLeft')
 const space=run(fresh(),120,'Space')
 const held=run(fresh(),120,'ShiftLeft','KeyW')
 assert(shift.boost&&!shift.boostHot)
 assert(-shift.vel.z>shift.frame.top&&-shift.vel.z>-normal.vel.z)
 assert.deepEqual(space.vel,shift.vel)
 assert.deepEqual(held.vel,shift.vel)
 almost(shift.boostHeat,1/jetBoost.duration)
 run(shift,1,'KeyS','ShiftLeft')
 assert(!shift.boost&&shift.boostHeat<space.boostHeat)
})

test('heat locks after five seconds, clears after four and survives holding the key',()=>{
 const s=run(fresh(),599,'ShiftLeft')
 assert(s.boost&&!s.boostHot&&s.boostHeat<1)
 run(s,1,'ShiftLeft')
 assert.deepEqual([s.boost,s.boostHot,s.boostHeat],[false,true,1])
 const hotSpeed=-s.vel.z
 s.step(0,input('ShiftLeft'))
 assert.equal(s.boostHeat,1)
 run(s,479,'ShiftLeft')
 assert(!s.boost&&s.boostHot&&s.boostHeat>0)
 assert(-s.vel.z<hotSpeed)
 run(s,1,'ShiftLeft')
 assert.deepEqual([s.boost,s.boostHot,s.boostHeat],[false,false,0])
 run(s,1,'ShiftLeft')
 assert(s.boost&&s.boostHeat>0)
 s.reset()
 assert.deepEqual([s.boost,s.boostHot,s.boostHeat],[false,false,0])
})

test('partial heat dissipates during hover and does not leak into other airframes',()=>{
 const jet=run(fresh(),300,'ShiftLeft')
 almost(jet.boostHeat,.5)
 jet.toggleMode()
 run(jet,60,'ShiftLeft','Space')
 assert(jet.assisted&&!jet.boost)
 almost(jet.boostHeat,.375)
 run(jet,180,'ShiftLeft')
 assert.equal(jet.boostHeat,0)
 assert(!jet.boost)
 for(const id of ['transport','scout','heavy']){
  const s=run(fresh(id),700,'ShiftLeft')
  assert.equal(s.boost,id!=='transport')
  assert.equal(s.boostHeat,0)
  assert.equal(s.boostHot,false)
 }
})

test('descent, hands-off sink and lift retain separate per-airframe values',()=>{
 const opt=optionsFrom({airframe:'heavy',liftPower:110,sink:81})
 assert.equal(opt.descentPower,100)
 assert.equal(optionsFrom({descentPower:171}).descentPower,100)
 assert.equal(optionsFrom({descentPower:44}).descentPower,100)
 const profiles={}
 opt.descentPower=145
 selectFrame(opt,profiles,'jet')
 assert.deepEqual([opt.descentPower,opt.liftPower,opt.sink],[100,100,100])
 Object.assign(opt,{descentPower:74,liftPower:114,sink:65})
 selectFrame(opt,profiles,'heavy')
 assert.deepEqual([opt.descentPower,opt.liftPower,opt.sink],[145,110,81])
 selectFrame(opt,profiles,'jet')
 assert.deepEqual([opt.descentPower,opt.liftPower,opt.sink],[74,114,65])
 const html=new Settings(null,opt,makeBindings(),()=>true).html(true)
 assert.match(html,/id="descentPower"[^>]*value="74"/)
 assert.match(html,/按 S 两秒下降/)
 assert.match(html,/左 Shift/)
 assert(!html.includes('NaN'))
})

test('commanded descent adjusts independently and the jet sinks slowly in vertical mode',()=>{
 for(const id of ['scout','heavy','jet','transport']){
  const y=(power,key)=>{
   const s=fresh(id,{descentPower:power})
   s.vertical=true;s.vtolBlend=1;s.vel.set(0,0,0)
   return run(s,240,key).pos.y
  }
  assert(y(45,'KeyS')>y(100,'KeyS'))
  assert(y(100,'KeyS')>y(170,'KeyS'))
  if(id==='jet')assert(y(100,'KeyS')>320)
  almost(y(45,'KeyW'),y(170,'KeyW'))
  almost(y(45,''),y(170,''))
 }
 const neutral=id=>parseFloat(flightBaseline({...defaults,airframe:id})[0].value)
 assert(neutral('jet')>0&&neutral('jet')<neutral('scout')*.6)
})
