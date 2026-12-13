import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,aim,vec,defaults} from '../src/flight.js'
import {vehicleAtSight,spotDuration,hitDuration} from '../src/vehicle-tags.js'

const round=(mode=0,scoring='viewer')=>new Flight(mode,1,0,{...defaults,scoring,startHeight:70})
const sight=(s,t)=>({cam:s.pos,dir:t.pos.clone().sub(s.pos).normalize()})
const visible=s=>s.vehicleTags.visible(s,s.pos)
const shot={p:{id:'mg762',viewer:true}}
test('vehicle health is hidden by default, refreshed by actual hits, and expires on game time',()=>{
 const s=round(),a=s.targets[0],b=s.targets[1]
 assert.deepEqual(visible(s),[])
 s.registerHit(a,shot)
 assert.equal(a.hp,98.55)
 const [tag]=visible(s)
 assert.equal(tag.t,a)
 assert.equal(tag.ghost,1)
 assert.equal(tag.ratio,a.hp/a.full)
 assert.equal(tag.pinned,false)
 s.time=3
 s.registerHit(a,shot)
 s.registerHit(b,shot)
 assert.equal(visible(s).length,2)
 s.time=3+hitDuration-.1
 assert.equal(visible(s).length,2)
 assert.ok(visible(s)[0].alpha<1)
 s.time=3+hitDuration
 assert.deepEqual(visible(s),[])
})
test('classic health is relative to capacity and a lethal hit clears both sources of a tag',()=>{
 const s=round(0,'classic'),a=s.targets[0]
 s.vehicleTags.toggle(s,sight(s,a))
 const classic={p:{targets:[a.category],damage:10}}
 s.registerHit(a,classic)
 assert.equal(visible(s).length,1)
 assert.equal(visible(s)[0].ratio,.75)
 for(let i=0;i<3;i++)s.registerHit(a,classic)
 assert(a.respawn>0)
 assert.deepEqual(visible(s),[])
 a.hp=a.full;a.respawn=0
 assert.deepEqual(visible(s),[])
})
test('a pin works in both views and at zoom, without changing scoring, ammo or lock state',()=>{
 for(const pilot of [false,true])for(const zoom of [0,1]){
  const s=round()
  s.pilot=pilot;s.zoom=zoom;s.pitch=-.201
  const t=s.targets[0]
  const before=JSON.stringify([s.score,s.locked,s.magazines,s.pulses,s.shots])
  assert.equal(s.vehicleTags.toggle(s,aim(s)),'marked')
  assert.equal(visible(s)[0].t,t)
  assert.equal(visible(s)[0].pinned,true)
  assert.equal(JSON.stringify([s.score,s.locked,s.magazines,s.pulses,s.shots]),before)
  s.time=spotDuration-.01
  assert.equal(visible(s).length,1)
  s.time=spotDuration
  assert.deepEqual(visible(s),[])
 }
})
test('toggling or changing the pin preserves independent hit visibility and never tags a board',()=>{
 const s=round(),a=s.targets[0],b=s.targets[1],dummy=s.targets.find(t=>t.kind==='dummy')
 assert.equal(s.vehicleTags.toggle(s,sight(s,a)),'marked')
 s.registerHit(a,shot)
 assert.equal(visible(s).length,1)
 assert.equal(s.vehicleTags.toggle(s,sight(s,a)),'cleared')
 assert.equal(visible(s)[0].pinned,false)
 s.vehicleTags.toggle(s,sight(s,a))
 s.vehicleTags.toggle(s,sight(s,b))
 assert.equal(s.vehicleTags.pin.target,b)
 assert.equal(visible(s).length,2)
 s.time=4
 assert.equal(visible(s).length,1)
 s.targets=[dummy]
 assert.equal(vehicleAtSight(s,sight(s,dummy)),null)
 s.registerHit(dummy,{p:{id:'cannon20',viewer:true}})
 assert.equal(visible(s).length,1)
 s.reset()
 assert.deepEqual(visible(s),[])
})
test('foreground, occlusion, rear camera, inactive vehicles and a clear miss',()=>{
 const s=round(),[a,b]=s.targets
 const look={cam:s.pos,dir:vec(0,0,-1)}
 s.targets=[b,a]
 a.pos.copy(s.pos).add(vec(1,0,-90))
 b.pos.copy(s.pos).add(vec(0,0,-160))
 assert.equal(vehicleAtSight(s,look),a)
 s.vehicleTags.toggle(s,look)
 s.blocked=()=>true
 assert.equal(vehicleAtSight(s,look),null)
 assert.deepEqual(visible(s),[])
 s.blocked=()=>false
 assert.equal(visible(s).length,1)
 s.rear=true
 assert.equal(vehicleAtSight(s,look),null)
 assert.deepEqual(visible(s),[])
 s.rear=false
 a.respawn=2
 assert.equal(vehicleAtSight(s,look),b)
 b.pos.x+=45
 assert.equal(s.vehicleTags.toggle(s,look),'empty')
 assert.deepEqual(visible(s),[])
 a.respawn=0;a.pos.z+=160
 assert.equal(vehicleAtSight(s,look),null)
})
test('AA vehicles, unarmed mode patrols and the dogfight rival are pinnable, regardless of loadout',()=>{
 for(const m of [1,2,3]){
  const s=round(m)
  const cars=m===3?s.targets:[...s.aa,...s.airPatrol]
  for(const t of cars){
   assert.equal(vehicleAtSight(s,sight(s,t)),t)
   s.vehicleTags.toggle(s,sight(s,t))
   assert.equal(visible(s)[0].t,t)
   assert.equal(visible(s)[0].ratio,1)
  }
  s.crash()
  assert.deepEqual(visible(s),[])
 }
})
