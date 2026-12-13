import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene} from 'three'
import {Flight,defaults,floorAt,vec} from '../src/flight.js'
import {aaLoadout,advanceStage,concealed,initStage,laserReady} from '../src/stage.js'
import {advanceWave,queueWave} from '../src/arcade.js'
import {drawAlerts} from '../src/alert-hud.js'
import {SourceModels} from '../src/source-models.js'
import {incoming} from '../src/tuning.js'

const dt=1/120
const road=['runner','hauler','tank','lightTank']
const still={key:k=>Number(k==='Space'),dx:0,dy:0,lift:0,roll:0,pitch:0,yaw:0}
const gap=(a,b)=>Math.hypot(a.x-b.x,a.z-b.z)
function practice(mode=2,startHeight=70,airframe='scout',variant=0){
 const s=new Flight(mode,1,variant,{...defaults,airframe,startHeight,loadouts:{scout:['cannon20','ground'],heavy:['vehicle','airMissile']}})
 s.time=5
 return s
}
function remove(s,unit){
 unit.hp=1
 s.registerHit(unit,{p:s.profile})
 assert.equal(unit.hp,0)
}
function tick(s,frames){
 for(let i=0;i<frames;i++)s.step(dt,still)
}
function labels(s){
 const out=new Map(),noop=()=>{}
 drawAlerts(s,{ctx:{save:noop,restore:noop,translate:noop,rotate:noop},w:1350,h:790,
  line:noop,circle:noop,rect:noop,pt:()=>({inside:true,x:600,y:300}),
  text:(value,x,y,size,colour)=>out.set(value,colour)})
 return out
}
function visibleAt(s){
 const scene=new Scene(),models=new SourceModels(scene)
 return pos=>{
  models.draw(s)
  return scene.children.filter(group=>group.visible&&group.position.equals(pos)).length
 }
}

test('the 30 m local-height boundary blocks only new lock cues and excludes transport',()=>{
 for(const frame of ['scout','heavy','jet','transport'])for(const h of [29.99,30,30.01]){
  const hidden=frame!=='transport'&&h<=30
  for(let type=1;type<=9;type++){
   const s=practice(1,h,frame,type)
   assert.equal(concealed(s),hidden)
   assert.equal(queueWave(s,type,.5,floorAt),!hidden||[5,6,7,8].includes(type),`${frame} at ${h} m, cue ${type}`)
  }
 }
 const s=practice()
 s.pos.set(900,130,70)
 assert(concealed(s,()=>100))
 assert(!concealed(s,()=>99))
})

test('crossing below 30 m leaves an active countdown and its animation intact',()=>{
 const s=practice(1,31)
 assert(queueWave(s,2,3*dt,floorAt))
 const o=s.threats[0]
 advanceWave(s,dt,floorAt)
 s.pos.y=floorAt(s.pos.x,s.pos.z)+20
 assert(!queueWave(s,2,3*dt,floorAt))
 advanceWave(s,dt,floorAt)
 assert(!o.started&&o.delay>0&&o.delay<2*dt)
 advanceWave(s,dt,floorAt)
 assert.equal(s.threats[0],o)
 assert(o.started&&o.traveled>0)
})

test('player selection keeps an existing low aircraft but allows a fresh ground selection',()=>{
 const s=practice(2,31,'heavy'),t=s.targets.find(t=>t.airframe==='scout')
 s.targets=[t]
 t.pos.set(0,floorAt(0,175)+31,175)
 s.setSlot(1)
 s.updateLock(.2)
 assert.equal(s.locked,t)
 const progress=s.lockTime
 t.pos.y-=2
 s.updateLock(.2)
 assert.equal(s.locked,t)
 assert(s.lockTime>progress)
 s.setSlot(0);s.setSlot(1);s.updateLock(.2)
 assert.equal(s.locked,null)
 t.airframe='transport'
 s.updateLock(.2)
 assert.equal(s.locked,t)
 const low=practice(2,20),car=low.targets.find(t=>t.kind==='standard')
 low.targets=[car]
 low.pos.z=car.pos.z+200
 low.setSlot(1);low.updateLock(.2)
 assert.equal(low.locked,car)
})

test('the independent vehicle effects still appear at low height in combined practice',()=>{
 const s=practice(2,20)
 // Exercise a known nearby car even when all random road starts are distant.
 s.targets.find(t=>t.kind==='runner').pos.set(280,6.45,400)
 assert(concealed(s))
 s.aaTime=s.roadTime=0
 advanceStage(s,dt)
 assert(s.aa.every(unit=>s.effects.some(e=>e.source===unit)))
 assert(s.effects.some(e=>road.includes(e.source.kind)))
 assert(!s.effects.some(e=>e.source.kind==='standard'))
 assert.equal(s.threats.length,0)
 const solo=practice(1,20)
 solo.aaTime=solo.roadTime=0
 advanceStage(solo,dt)
 assert.equal(solo.effects.length,0)
})

test('the game includes the last visible degree for road and AA effects',()=>{
 for(const kind of [...road,'aa']){
  const limit=kind==='aa'?80:30
  for(const delta of [-.01,0,.01]){
   const s=practice(),unit=s.targets.find(t=>t.kind===kind)
   // Only the selected actor can contribute the effect being checked.
   s.targets=[unit]
   s.pos.copy(unit.pos).add(vec(50,50*Math.tan((limit+delta)*Math.PI/180),0))
   s.aaTime=s.roadTime=0
   advanceStage(s,dt)
   assert.equal(s.effects.some(e=>e.source===unit),delta<=0,`${kind} at ${limit+delta}°`)
  }
 }
})

test('each AA draws its own card at creation and again only when returning',t=>{
 assert.deepEqual([0,.75-Number.EPSILON,.75,1-Number.EPSILON].map(aaLoadout),[3,3,5,5])
 const draws=[.74,.75]
 const random=t.mock.method(Math,'random',()=>draws.shift())
 const s=practice()
 random.mock.mockImplementation(()=>.9)
 const cards=()=>s.aa.map(unit=>unit.secondary)
 assert.deepEqual(cards(),[3,5])
 s.next=s.aaTime=s.roadTime=Infinity
 s.blocked=()=>true
 remove(s,s.aa[0])
 advanceStage(s,20-dt)
 assert.deepEqual(cards(),[3,5])
 advanceStage(s,dt)
 assert.deepEqual(cards(),[5,5])
 assert.equal(draws.length,0)
})

test('mixed practice follows the AA card in both modes and single lessons override it',()=>{
 for(const card of [3,5]){
  const other=card===3?5:3
  for(const [mode,variant] of [[1,0],[1,other],[2,other],[2,0]]){
   const s=practice(mode,70,'scout',variant)
   if(variant)assert(s.aa.every(unit=>unit.secondary===variant))
   else for(const unit of s.aa)unit.secondary=card
   for(const slot of [other,card]){
    s.wave=slot-1
    s.launchWave()
   }
   const types=new Set(s.threats.map(o=>o.type))
   assert.deepEqual(types,new Set([variant||card]))
  }
 }
})

test('two parked AA models stay distinct, disappear on removal and return after 20 s',()=>{
 const s=practice(2,70,'scout',3),visible=visibleAt(s)
 // Isolate the stage clock from unrelated waves and random road events.
 s.next=s.aaTime=s.roadTime=Infinity
 const initial=s.aa.map(unit=>unit.pos.clone())
 assert.equal(initial.length,2)
 assert(gap(...initial)>500)
 tick(s,120)
 initStage(s)
 assert.equal(s.targets.filter(t=>t.kind==='aa').length,2)
 for(const [i,unit] of s.aa.entries()){
  assert(unit.pos.equals(initial[i]))
  assert.equal(visible(unit.pos),1)
 }
 assert(queueWave(s,3,.5,floorAt))
 assert(s.threats.every(o=>s.aa.includes(o.source)))
 assert.equal(visible(s.threats[0].source.pos),1)
 for(const unit of s.aa)remove(s,unit)
 assert.equal(s.score,1000)
 assert(!queueWave(s,3,.5,floorAt))
 tick(s,1)
 assert.equal(s.threats.length,0)
 for(const pos of initial)assert.equal(visible(pos),0)
 tick(s,20*120-2)
 for(const [i,unit] of s.aa.entries()){
  assert(unit.respawn>0)
  assert.equal(visible(initial[i]),0)
 }
 tick(s,1)
 assert.equal(s.aa.length,2)
 assert(gap(s.aa[0].pos,s.aa[1].pos)>500)
 for(const [i,unit] of s.aa.entries()){
  assert.equal(unit.respawn,0)
  assert.equal(unit.hp,unit.full)
  assert(!unit.pos.equals(initial[i]))
  assert(gap(unit.pos,s.pos)>=600)
  assert.equal(visible(unit.pos),1)
 }
})

test('the independent yellow marker checks the full 500 m distance before and during a cue',()=>{
 const s=practice()
 s.pos.copy(s.laser.pos).add(vec(400,300,0))
 assert(laserReady(s))
 assert(queueWave(s,2,1,floorAt))
 assert.notEqual(s.threats[0].source,s.laser)
 assert.equal(s.threats[0].designator,s.laser)
 assert(s.threats[0].pos.equals(s.laser.pos))
 s.pos.y+=.01
 assert(!laserReady(s))
 advanceWave(s,dt,floorAt)
 assert.equal(s.threats.length,0)
 assert(!queueWave(s,2,1,floorAt))
 assert.equal(s.score,0)
})

test('removing the marker cancels both pending cues but leaves ordinary AT4 silent and independent',()=>{
 const s=practice()
 assert(s.targets.includes(s.laser))
 for(const type of [2,4])assert(queueWave(s,type,.5,floorAt))
 remove(s,s.laser)
 advanceWave(s,dt,floorAt)
 assert.equal(s.threats.length,0)
 assert.equal(s.dodges,0)
 assert.equal(s.score,500)
 s.next=s.aaTime=s.roadTime=Infinity
 tick(s,21*120)
 for(const type of [2,4])assert(!queueWave(s,type,.5,floorAt))
 assert(queueWave(s,6,dt,floorAt))
 assert.equal(labels(s).size,0)
 advanceWave(s,dt,floorAt)
 assert(s.threats[0].started&&!s.threats[0].designator)
 assert.equal(labels(s).size,0)
})

test('status is always visible, optional names follow the same colour as their own arc',()=>{
 for(const type of [2,4]){
  const s=practice()
  assert.deepEqual([...labels(s).keys()],['镭射锁定'])
  assert(queueWave(s,type,.85,floorAt))
  assert.deepEqual([...labels(s).keys()],['导弹锁定中'])
  s.opt.showTypes=true
  assert.equal(labels(s).get(incoming[type].name),'#ffdb51')
  advanceWave(s,.6,floorAt)
  assert(labels(s).has('导弹锁定'))
  advanceWave(s,.25,floorAt)
  remove(s,s.laser)
  advanceWave(s,dt,floorAt)
  const live=labels(s)
  assert(live.has('导弹来袭')&&!live.has('镭射锁定'))
  assert.equal(live.get(incoming[type].name),'#ff4248')
 }
 const s=practice()
 assert(queueWave(s,1,dt,floorAt))
 assert.deepEqual([...labels(s).keys()],['导弹锁定'])
 s.opt.showTypes=true
 assert.equal(labels(s).get(incoming[1].name),'#ff4248')
})

test('the single-ring source remains visible until exactly five seconds after release',()=>{
 const s=practice(1),visible=visibleAt(s)
 s.next=Infinity
 assert(queueWave(s,1,.5,floorAt))
 const {source}=s.threats[0]
 tick(s,59)
 assert.equal(s.footmen.length,0)
 tick(s,1)
 assert.equal(s.footmen[0],source)
 assert.equal(visible(source.pos),1)
 tick(s,5*120-1)
 assert.equal(s.threats.length,0)
 assert.equal(visible(source.pos),1)
 tick(s,1)
 assert.equal(s.footmen.length,0)
 assert.equal(visible(source.pos),0)
})
