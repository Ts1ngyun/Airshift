import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,cameraView} from '../src/flight.js'
import {pilotOptions,selectFrame,Settings} from '../src/settings.js'
import {makeBindings} from '../src/bindings.js'
import {motion64} from '../src/rotor64.js'
import tables from '../assets/motion/rotor64.json' with {type:'json'}
const ids=['scout','heavy','transport']
const tick=1/120
const near=(a,b,e=1e-6)=>assert(Math.abs(a-b)<e,a+' vs '+b)
const hand=(keys=[],dx=0,dy=0)=>({key:k=>+keys.includes(k),dx,dy,lift:0,pitch:0,roll:0,yaw:0})
const run=(s,t,keys=[],hz=120)=>{
 const input=hand(keys)
 for(let i=0;i<Math.round(t*hz);i++)s.step(1/hz,input)
 assert(!s.death&&Number.isFinite(s.pos.length()+s.vel.length()))
}
const kmh=s=>s.vel.length()*3.6/s.speedFactor
function plane(airframe,extra={}){
 const s=new Flight(0,1,0,pilotOptions({airframe,duration:0,...extra}))
 s.targets=[]
 return s
}

test('only the three player blueprints participate, with no borrowed damping or boss variant',()=>{
 assert.equal(Object.keys(tables.sources).length,10)
 const {scout,heavy,transport}=tables.frames
 assert.equal(scout.id,1301005)
 assert.equal(heavy.id,1301002)
 assert.equal(transport.id,1301008)
 assert.equal(transport.fields.bAllowJetSpeedUp,false)
 for(const a of ['Pitch','Roll','Yaw']){
  assert(scout.curves[a+'DampingCurvePC'])
  assert.equal(heavy.curves[a+'DampingCurvePC'],undefined)
 }
 for(const h of [scout,heavy]){
  assert(!h.curves.RightAccelerationRatioCurvePC)
  assert(!h.curves.LiftAccelerationCurvePC)
 }
 assert(!motion64(pilotOptions({airframe:'jet'})))
})
test('all 106 selected curves are sampled during flight across the two seats, reversals and Z',()=>{
 const seen=new Set(),names=[],undo=[]
 let count=0
 try{
  for(const id of ids){
   for(const [name,rows] of Object.entries(tables.frames[id].curves)){
    const label=id+'/'+name,first=rows[0]
    names.push(label);count+=rows.length
    Object.defineProperty(rows,0,{configurable:true,get(){seen.add(label);return first}})
    undo.push(()=>Object.defineProperty(rows,0,{value:first,writable:true,configurable:true}))
   }
   const s=plane(id,{motionCurve:'recorded',axis:'mixed',autoCorrect:true,level:28})
   assert(motion64(s.opt))
   s.pitch=-.09;s.bank=.22
   s.step(tick,hand())
   if(id==='transport'){s.toggleMode();run(s,2)}
   for(let i=0;i<300;i++){
    if(i===120)s.setPilot(true)
    const keys=i<68?['KeyA','KeyE','ArrowDown','KeyW']:i<160?['KeyD','KeyQ','ArrowUp','KeyS']:[]
    s.step(tick,hand(keys,1+i%13,1-i%9))
    assert(!s.death&&Number.isFinite(cameraView(s).cam.length()+s.rotorMotion.rpm))
   }
  }
  assert.deepEqual(names.filter(n=>!seen.has(n)),[])
  assert.equal(seen.size,106);assert.equal(count,282)
 }finally{for(const fn of undo)fn()}
})

test('per-aircraft toggle persists in recorded mode, is hidden in classic, and cannot affect jet flight',()=>{
 const opt=pilotOptions(),stored={}
 const html=()=>new Settings(null,opt,makeBindings(),()=>true).html(true)
 assert.match(html(),/id="rotor64"/)
 opt.rotor64=false;opt.yawSens=117
 assert.equal(pilotOptions(opt).rotor64,false)
 selectFrame(opt,stored,'heavy');assert(opt.rotor64)
 opt.motionCurve='classic';assert(!motion64(opt));assert.doesNotMatch(html(),/id="rotor64"/)
 selectFrame(opt,stored,'transport');assert.match(html(),/id="rotor64"/)
 selectFrame(opt,stored,'jet');assert.doesNotMatch(html(),/id="rotor64"/)
 selectFrame(opt,stored,'scout');assert.equal(opt.yawSens,117);assert.equal(opt.rotor64,false)
 const a=plane('jet'),b=plane('jet',{rotor64:false})
 for(const s of [a,b]){
  run(s,1,['KeyD','ShiftLeft']);s.toggleMode();run(s,2,['KeyW','KeyQ'])
  assert(!s.rotorMotion)
 }
 assert.deepEqual(a.pos,b.pos);assert.deepEqual(a.vel,b.vel)
})
test('powered lift, sink and rotor spool respond to throttle and the speed sliders in both seats',()=>{
 for(const id of ids)for(const pitch of [-15,0,15]){
  const s=plane(id),old=plane(id,{rotor64:false}),soft=plane(id,{liftPower:60,descentPower:60})
  const base=s.pos.y
  for(const ship of [s,soft,old]){
   ship.pitch=pitch*Math.PI/180
   ship.setPilot(pitch>0);run(ship,2,['KeyW'])
   assert(ship.pos.y>base)
  }
  assert(s.pos.y>soft.pos.y)
  assert(Math.abs(old.pos.y-s.pos.y)>.01)
  assert(!old.rotorMotion)
  const top=s.rotorMotion.rpm
  assert(top>4800&&top<=5000)
  for(const ship of [s,soft])run(ship,3,['KeyS'])
  assert(s.vel.y<soft.vel.y&&soft.vel.y<0)
  assert(s.rotorMotion.rpm<top)
  s.spawn();assert.equal(s.rotorMotion,null)
 }
})
test('transport leaves hover nose-first in one second, trims level and returns without jet boost',()=>{
 for(const hz of [30,60,120,240]){
  const s=plane('transport'),base=s.pos.y
  run(s,.1,['Space'],hz)
  const phase=s.rotorMotion.blade
  s.toggleMode();run(s,.5,[],hz)
  near(s.vtolBlend,.5)
  assert.notEqual(s.rotorMotion.blade,phase)
  run(s,.5,[],hz);near(s.vtolBlend,0)
  assert(s.vel.z<-15&&s.vel.y<0&&s.vel.y>-6)
  assert(base-s.pos.y<3)
  run(s,10,['ShiftLeft'],hz)
  near(kmh(s),205.2,.25);near(s.vel.y,0,.08);near(s.rotorMotion.rpm,5000)
  assert(!s.boost)
  run(s,7,['KeyW','ShiftLeft'],hz)
  assert(!s.boost&&kmh(s)<=319.00001&&kmh(s)>315)
  near(s.rotorMotion.engine,10000,.1)
  s.toggleMode();run(s,1,[],hz);near(s.vtolBlend,1)
 }
 const prior=plane('transport',{rotor64:false})
 prior.toggleMode();run(prior,1);near(prior.vtolBlend,1-1/2.35)
})
test('changing the rotor setting mid-flight preserves attitude, mode and key authority',()=>{
 for(const id of ids){
  const s=plane(id)
  run(s,.24,['KeyE'])
  for(const enable of [false,true]){
   const before=s.bank
   s.opt.rotor64=enable;s.applyTuning();run(s,tick,['KeyE'])
   assert(s.bank>before&&s.bank-before<.04)
   assert.equal(Boolean(s.rotorMotion),enable)
   assert(s.vertical&&s.vtolBlend===1)
  }
 }
})
