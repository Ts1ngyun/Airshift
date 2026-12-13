import test from 'node:test'
import assert from 'node:assert/strict'
import {equipment} from '../src/tuning.js'
import {Flight,defaults} from '../src/flight.js'
import {makeMagazine,takeRound,advanceMagazine} from '../src/magazine.js'

const almost=(a,b)=>assert.ok(Math.abs(a-b)<1e-8,`${a} != ${b}`)
const heat=['mg762','cannon20','cannon25','cannon30']
const ammo={infantry:[10,1],vehicle:[10,1],rocket70:[16,1.5],ground:[2,30],wire:[2,30],airMissile:[2,30],jetRadar:[2,30]}

test('each slot uses exactly one resource and instances do not share state',()=>{
 assert.deepEqual([...heat,...Object.keys(ammo)].sort(),Object.keys(equipment).sort())
 for(const id of Object.keys(equipment)){
  const a=makeMagazine(id),b=makeMagazine(id)
  assert.equal(a.id,id)
  if(heat.includes(id)){
   assert.equal(a.mode,'heat')
   assert.deepEqual([a.heat,a.hot],[0,false])
   assert(!('rounds' in a||'reload' in a))
  }else{
   assert.equal(a.mode,'ammo')
   assert.deepEqual([a.capacity,a.reloadTime],ammo[id])
   assert.equal(a.rounds,a.capacity)
   assert(a.reloadTime>equipment[id].interval)
   assert(!('heat' in a||'hot' in a))
  }
  assert(takeRound(a))
  assert.notDeepEqual(a,b)
  assert.deepEqual(b,makeMagazine(id))
 }
 assert.equal(makeMagazine('__proto__'),null)
 assert.equal(takeRound(null),false)
 advanceMagazine(null,1)
})

test('empty slots refill one at a time, including the exact boundary, with unlimited reserves',()=>{
 for(const id of Object.keys(ammo)){
  const mag=makeMagazine(id)
  for(let cycle=0;cycle<20;cycle++){
   for(let i=0;i<mag.capacity;i++)assert.equal(takeRound(mag),true)
   assert.equal(mag.reload,mag.reloadTime)
   assert.equal(mag.rounds,0)
   advanceMagazine(mag,mag.reloadTime-1e-5)
   assert.equal(takeRound(mag),false)
   assert.equal(mag.rounds,0)
   advanceMagazine(mag,1e-5)
   assert.equal(mag.rounds,1)
   assert.equal(takeRound(mag),true)
   advanceMagazine(mag,mag.capacity*mag.reloadTime)
   assert.equal(mag.rounds,mag.capacity)
   assert.equal(mag.reload,0)
  }
 }
})

test('repeated input never restarts a partial refill or banks time when full',()=>{
 for(const id of Object.keys(ammo)){
  const mag=makeMagazine(id),delay=equipment[id].interval
  takeRound(mag)
  advanceMagazine(mag,delay)
  assert(takeRound(mag))
  almost(mag.reload,mag.reloadTime-delay)
  advanceMagazine(mag,mag.reloadTime-delay)
  assert.equal(mag.rounds,mag.capacity-1)
  almost(mag.reload,mag.reloadTime)
  advanceMagazine(mag,100)
  assert.equal(mag.rounds,mag.capacity)
  assert.equal(mag.reload,0)
  takeRound(mag)
  assert.equal(mag.reload,mag.reloadTime)
 }
})

test('heat-only slots repeatedly cool down without any finite count or refill delay',()=>{
 for(const id of heat){
  const mag=makeMagazine(id)
  for(let cycle=0;cycle<8;cycle++){
   for(let i=0;i<mag.burst;i++){
    if(i)advanceMagazine(mag,equipment[id].interval)
    assert.equal(takeRound(mag),true)
   }
   assert.deepEqual([mag.heat,mag.hot],[1,true])
   const ticks=Math.round(mag.coolTime*120)
   for(let i=0;i<ticks;i++){
    assert.equal(takeRound(mag),false)
    advanceMagazine(mag,1/120)
   }
   assert.deepEqual([mag.heat,mag.hot],[0,false])
   assert(!('rounds' in mag||'reload' in mag))
  }
 }
})

test('a minute of continuous input preserves every round without a heat limit',()=>{
 const mag=makeMagazine('infantry'),step=1/120
 let shots=0,gained=0,delay=0
 for(let i=0;i<120*60;i++){
  const before=mag.rounds
  advanceMagazine(mag,step)
  gained+=mag.rounds-before
  delay-=step
  if(delay<=0&&takeRound(mag)){
   delay=equipment[mag.id].interval
   shots++
  }
  assert.ok(mag.rounds>=0&&mag.rounds<=mag.capacity)
  assert.equal(mag.reload>0,mag.rounds<mag.capacity)
 }
 assert.equal(gained,59)
 assert.equal(shots,gained+mag.capacity)
})

test('only elapsed simulation time advances partial heat and refill timers',()=>{
 for(const id of ['cannon20','vehicle']){
  const mag=makeMagazine(id)
  for(let i=0;i<9;i++)takeRound(mag)
  const initial={...mag}
  for(const dt of [NaN,Infinity,-1,0])advanceMagazine(mag,dt)
  assert.deepEqual(mag,initial)
  if(id==='vehicle'){
   advanceMagazine(mag,1.25)
   almost(mag.reload,.75)
   continue
  }
  advanceMagazine(mag,mag.coolDelay)
  assert.equal(mag.heat,initial.heat)
  advanceMagazine(mag,.25)
  almost(mag.heat,initial.heat-.25/mag.coolTime)
  const single={...initial}
  advanceMagazine(single,initial.coolDelay+.25)
  almost(mag.heat,single.heat)
  advanceMagazine(mag,20)
  assert.equal(mag.heat,0)
 }
})

test('Flight advances the inactive slot during both heat and automatic loading',()=>{
 const s=new Flight(0,1,0,{...defaults,airframe:'scout'})
 const input={key:k=>+(k==='Fire'||k==='Space'),dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0}
 const [main,secondary]=s.magazines
 for(let i=0;i<1200&&!main.hot;i++)s.step(1/120,input)
 assert(main.hot)
 assert.equal(s.shots,main.burst)
 s.setSlot(1)
 for(let i=0;i<Math.ceil(main.coolTime*120);i++)s.step(1/120,input)
 assert.equal(main.hot,false)
 assert.equal(main.heat,0)
 assert.ok(secondary.rounds<secondary.capacity)
 s.setSlot(0)
 for(let i=0;i<1200;i++)s.step(1/120,input)
 assert.equal(secondary.rounds,secondary.capacity)
 assert.equal(secondary.reload,0)
})
