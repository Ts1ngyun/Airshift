import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,markedDuration,floorAt,vec} from '../src/flight.js'
import {advanceWave,queueWave} from '../src/arcade.js'
import {incoming} from '../src/tuning.js'
import {alertList} from '../src/alert-state.js'
import {optionsFrom} from '../src/settings.js'
import {supplySites,updateSupply,supplyCooldown} from '../src/supply.js'
import {flightEffects} from '../src/flight-fx.js'
import {Scene,Mesh} from 'three'

const hold={key:k=>+(k==='Space'),dx:0,dy:0,pitch:0,roll:0,lift:0,yaw:0}
const dt=1/120
function tick(s,count){
 for(let i=0;i<count;i++)s.step(dt,hold)
}
function exercise(mode,markDelay,variant=1){
 const events=[]
 const s=new Flight(mode,1,variant,optionsFrom({markDelay,startHeight:120,sink:0}),e=>events.push(e))
 s.invulnerable=Infinity
 s.aaTime=s.roadTime=Infinity
 return {s,events}
}
test('new training profiles use the Viewer fleet on low and allow an explicit procedural choice',()=>{
 assert.equal(defaults.quality,'low')
 assert.equal(optionsFrom({}).modelDetail,'viewer')
 assert.equal(optionsFrom({modelDetail:'low'}).modelDetail,'low')
 assert.equal(optionsFrom({markDelay:4}).markDelay,45)
})
test('a surviving pilot gets a 30 second mark in every incoming mode, with a full recovery interval',()=>{
 for(const mode of [1,2,3]){
  const {s,events}=exercise(mode,15)
  s.next=Infinity
  tick(s,1800-1)
  assert.equal(s.markedLeft,0)
  tick(s,1)
  assert.equal(s.markedLeft,markedDuration)
  assert.equal(s.markedLeft,30)
  assert.equal(events.filter(e=>e==='marked').length,1)
  s.step(0,hold)
  assert.equal(s.markedLeft,30)
  tick(s,3600-1)
  assert(s.markedLeft>0&&s.markedLeft<.009)
  tick(s,1)
  assert.equal(s.markedLeft,0)
  tick(s,1800)
  assert.equal(events.filter(e=>e==='marked').length,2)
  assert.equal(s.markedLeft,30)
  s.crash()
  assert.equal(s.markedLeft,0)
  assert.equal(s.nextMarkAt,s.time+15)
  s.reset()
  assert.equal(s.markedLeft,0)
 }
})
test('quiet modes and a disabled mark never emit the announcement',()=>{
 for(const [mode,delay] of [[0,15],[1,0]]){
  const {s,events}=exercise(mode,delay)
  s.next=Infinity
  tick(s,60*120)
  assert.equal(s.markedLeft,0)
  assert(!events.includes('marked'))
 }
})
test('marked interval creates extra waves without shortening cues or changing the individual speed',()=>{
 const rounds=[]
 for(const delay of [0,15]){
  const {s,events}=exercise(1,delay)
  tick(s,15*120)
  events.length=0
  const warnings=[],releases=[],speeds=new Set()
  s.event=(name,type)=>{
   if(name==='warning')warnings.push(s.time)
   if(name==='wave'){
    releases.push(s.time)
    const o=s.threats.find(o=>o.started&&o.wave===s.wave-1)
    assert(o?.source&&o.type===type)
    speeds.add(o.speed)
   }
  }
  tick(s,30*120)
  assert.equal(s.markedLeft,0)
  assert(releases.length>3)
  for(const at of releases){
   const t=warnings.findLast(v=>v<at)
   if(t)assert(Math.abs(at-t-incoming[1].wait)<=dt+.0001)
  }
  rounds.push({releases,speeds})
 }
 assert(rounds[1].releases.length>rounds[0].releases.length)
 assert.deepEqual(rounds[1].speeds,rounds[0].speeds)
})
test('a missed object outlives its alert and scores exactly once',()=>{
 const flat=()=>0
 for(const type of [1,2,3,4,5,6,7,8,9]){
  const {s}=exercise(1,0,type)
  s.time=6
  if(type===8||type===9){
   s.pos.copy(s.airPatrol.find(t=>t.kind===(type===8?'jet':'heavy')).pos)
   const unit=s.airPatrol.find(t=>t.kind===(type===8?'jet':'heavy'))
   unit.yaw=unit.pitch=unit.bank=0
   s.pos.z-=200
  }
  assert(queueWave(s,type,0,floorAt),'source '+type)
  const o=s.threats[0],range=incoming[type].range
  s.threats=[o]
  o.started=o.passed=true
  if(incoming[type].terminal)o.radarCue={entry:o.pos.clone(),at:0}
  o.pos.copy(s.pos).add(vec(42,0,0));o.dir.set(1,0,0)
  o.traveled=42
  const expected=o.pos.x+range-o.traveled
  const duration=(range-o.traveled)/o.speed
  advanceWave(s,.34,flat)
  assert.equal(alertList(s).some(a=>a.object===o),!incoming[type].silent)
  advanceWave(s,duration-.3405,flat)
  assert.equal(s.dodges,0)
  assert(s.threats.includes(o))
  assert.equal(alertList(s).some(a=>a.object===o),false)
  advanceWave(s,.01,flat)
  assert.equal(o.traveled,range)
  assert(Math.abs(o.pos.x-expected)<.00001)
  assert(!s.threats.length&&!alertList(s).some(a=>a.object===o))
  advanceWave(s,.1,flat)
  assert.equal(s.dodges,1)
 }
})
test('the first service starts one shared cooldown, including travel time, a reset and a different centre',()=>{
 const {s}=exercise(0,0)
 const mag=s.magazines[1]
 mag.rounds=0
 s.energy=60
 s.pos.copy(supplySites[0])
 updateSupply(s,.5)
 assert.equal(s.supplyCool,supplyCooldown)
 assert.equal(mag.rounds,mag.capacity)
 updateSupply(s,1)
 assert.equal(s.energy,72)
 s.pos.copy(supplySites[1])
 mag.rounds=0
 updateSupply(s,3.5)
 assert.equal(s.supplyCool,25.5)
 assert.equal(mag.rounds,0)
 assert.equal(s.energy,72)
 s.reset()
 assert.equal(s.supplyCool,25.5)
 s.pos.copy(supplySites[3])
 s.magazines[1].rounds=0
 updateSupply(s,25.8)
 assert.equal(s.supplyReady,false)
 assert(Math.abs(s.supplyTime-.3)<1e-7)
 updateSupply(s,.2)
 assert.equal(s.supplyReady,true)
 assert.equal(s.supplyCool,30)
})
test('gold point stays legible at distance, has opaque amber and a white core and respects scene depth',()=>{
 const scene=new Scene(),model=new Mesh(),fx=flightEffects(scene)
 model.scale.setScalar(2)
 for(const z of [45,450,950]){
  fx.paint('point',model,vec(0,0,z),0)
  const dot=scene.children[0],{width,data}=dot.material.map.image
  assert(dot.scale.x/z>.055&&dot.scale.x/z<.09)
  assert(dot.material.depthTest&&!dot.material.depthWrite)
  const px=(x,c)=>data[((width>>1)*width+x)*4+c]
  assert(px(width/2,2)>224)
  assert(px(width*.6|0,3)>230&&px(width*.6|0,1)>175)
  assert(px(0,3)<3)
  fx.finish()
 }
})
