import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,aim,region} from '../src/flight.js'
import {optionsFrom,selectFrame} from '../src/settings.js'
import {compare} from './motion-reference.mjs'
const fresh=(opt={},mode=0)=>new Flight(mode,1,1,{...defaults,scoring:'classic',...opt})
const step=(sim,keys=[],dx=0,dy=0)=>sim.step(1/120,{key:k=>+keys.includes(k),dx,dy,yaw:0,pitch:0,lift:0,roll:0})
const run=(s,n,...keys)=>{for(let i=0;i<n;i++)step(s,keys);return s}
for(const holdout of [false,true])test('left roll camera observation '+(holdout?'held out':'fit'),()=>{
 const m=compare({},holdout)
 assert(m.rmseDeg<2&&m.rmsePx<7)
})
test('90 px flick reaches its requested angle earlier without changing final travel',()=>{
 for(const horizontal of [true,false]){
  const key=horizontal?'bank':'pitch'
  const data=[0,65].map(mouseResponse=>{
   const s=fresh({mouseResponse,level:0})
   step(s,[],horizontal?90:0,horizontal?0:90)
   run(s,11)
   const early=s[key]
   run(s,120)
   return {early,late:s[key]}
  })
  assert(data[1].early>data[0].early*1.2)
  for(const d of data)assert(Math.abs(d.late-90*.00185)<.0002)
 }
})
test('per-airframe settings switch independently of practice and display choices',()=>{
 const a=optionsFrom({inertia:31,volume:64,mouseResponse:79,groundPace:0})
 const saved={}
 selectFrame(a,saved,'heavy')
 assert.equal(a.inertia,defaults.inertia)
 a.inertia=86
 selectFrame(a,saved,'scout')
 assert.equal(a.inertia,31);assert.equal(a.mouseResponse,79);assert.equal(a.groundPace,0)
 selectFrame(a,saved,'heavy')
 assert.equal(a.inertia,86);assert.equal(a.volume,64)
})
test('zoom cannot flip the camera across a full roll seam',()=>{
 for(const [airframe,sec] of [['scout',1.54],['heavy',1.82],['transport',3.04]]){
  const s=fresh({airframe,startHeight:260})
  let prev=aim(s).rot
  for(let i=0;i<(sec+.4)*120;i++){
   step(s,s.time>sec*.93&&s.time<sec*1.08?['KeyQ','Zoom']:['KeyQ'])
   const now=aim(s).rot
   assert(prev.angleTo(now)<.19,airframe+' jumped during zoom')
   prev=now
  }
 }
})
test('wing camera trails the aircraft then realigns on release',()=>{
 const s=run(fresh({airframe:'jet'}),34,'KeyE')
 assert(s.bank-s.viewBank>.07)
 run(s,135)
 assert(Math.abs(s.bank-s.viewBank)<.005)
})
test('jet shows a low speed state and can recover',()=>{
 const s=run(fresh({airframe:'jet'}),360,'KeyS')
 assert(s.lowSpeed&&s.vel.y<0)
 run(s,240,'KeyW')
 assert(!s.lowSpeed)
})
test('automatic returns keep continuous speed and orientation across the valley',()=>{
 const s=fresh({airframe:'jet'})
 let turns=0,was=false
 for(let i=0;i<12000;i++){
  const before=s.pos.clone(),q=aim(s).rot
  step(s,['KeyW','Space'])
  if(!was&&s.returnHeading!=null)turns++
  was=s.returnHeading!=null
  assert(before.distanceTo(s.pos)<1.5);assert(q.angleTo(aim(s).rot)<.06)
  assert(Math.abs(s.pos.z)<=region.z&&Math.abs(s.pos.x)<=region.x)
 }
 assert(turns>=3&&s.crashes===0)
})
test('moving vehicles pause and resume without jumping on pace changes',()=>{
 const s=run(fresh({startHeight:180}),120)
 assert.equal(new Set(s.targets.map(t=>t.kind)).size,7)
 assert.deepEqual(s.targets.slice(0,3).map(t=>t.hp),[40,30,100])
 const t=s.targets[1],pos=t.pos.clone()
 s.opt.groundPace=0;run(s,360)
 assert.equal(pos.distanceTo(t.pos),0)
 s.opt.groundPace=180;step(s)
 assert(pos.distanceTo(t.pos)<.8&&pos.distanceTo(t.pos)>0)
})
test('independent wave cadence, flare opt-out and data trail reset',()=>{
 const a=fresh({defense:false,wavePace:150,startHeight:180},1)
 const b=fresh({wavePace:75,startHeight:180},1)
 a.special();assert.equal(a.phase,0)
 // The first countdown begins at five seconds. By 11 s only the
 // higher cadence has released its second wave.
 run(a,11*120,'Space');run(b,11*120,'Space')
 assert.equal(a.wave,2);assert.equal(b.wave,1)
 assert.equal(a.altitudeTrail.length,76)
 a.reset()
 assert.equal(a.altitudeTrail.length,0);assert.equal(a.pos.y,184)
})
