import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,floorAt,vec} from '../src/flight.js'
import {queueWave,advanceWave} from '../src/arcade.js'
import {alertList,primaryAlert,danger,yellow,lockedSeconds} from '../src/alert-state.js'
import {drawAlerts} from '../src/alert-hud.js'
const dt=1/120,hold={key:k=>+(k==='Space'),dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0}
const fresh=(variant=0,mode=1)=>new Flight(mode,1,variant,{...defaults,startHeight:120})
const step=(s,n)=>{for(let i=0;i<n;i++)s.step(dt,hold)}
function paint(s){
 const labels=[],arcs=[],plates=[],empty=()=>{}
 drawAlerts(s,{ctx:{save:empty,restore:empty},w:1366,h:768,
  text:(t,x,y,px,color)=>labels.push({t,color}),
  rect:(x,y,w,h,color)=>{if(w===178&&h===36)plates.push(color)},
  line:empty,circle:(x,y,r,color,width,a,b)=>{
   if((width===4||width===7)&&[yellow,danger].includes(color))arcs.push({r,color,width,angle:(a+b)/2})
  }})
 return {labels,arcs,plates}
}
test('a complete linked exercise keeps one steady laser bearing under all four status plates',()=>{
 const s=fresh(2),labels=[],times=[]
 for(let i=0;i<1200;i++){
  s.step(dt,hold)
  const items=alertList(s),a=items[0],p=paint(s)
  if(i<599){assert(!a&&!p.labels.length);continue}
  const laser=items.find(t=>t.stage==='laser')
  assert.equal(laser.object,s.laser)
  assert.equal(laser.pos,s.laser.pos)
  assert.equal(p.labels.length,1)
  assert.equal(p.labels[0].t,a.label)
  assert.equal(p.arcs.length,items.length)
  assert(p.arcs.some(arc=>arc.r===103&&arc.color===yellow))
  assert.equal(p.arcs[0].color,a.color)
  assert.deepEqual(p.plates,[a.color===yellow?'#ffdb51':'#d51d35'])
  if(labels.at(-1)!==a.label){labels.push(a.label);times.push(s.time)}
 }
 assert.deepEqual(labels,['镭射锁定','导弹锁定中','导弹锁定','导弹来袭','镭射锁定'])
 assert(Math.abs(times[3]-times[2]-lockedSeconds)<dt)
 assert(Math.abs(times[3]-7)<dt)
})
test('standalone laser stays yellow between waves, ends on removal or exit, and X needs five seconds to clear',()=>{
 for(const variant of [0,2,4]){
  const s=fresh(variant,2)
  s.next=s.aaTime=s.roadTime=Infinity
  step(s,600)
  assert.equal(primaryAlert(s).stage,'laser')
  assert(s.special())
  assert.equal(primaryAlert(s),null)
  step(s,599);assert.equal(primaryAlert(s),null)
  step(s,1);assert.equal(primaryAlert(s).stage,'laser')
  // Isolate one boundary from the other five independent districts.
  for(const t of s.lasers.slice(1))t.respawn=Infinity
  s.pos.copy(s.laser.pos).add(vec(400,300,0))
  assert.equal(primaryAlert(s).stage,'laser')
  s.pos.y+=.001
  assert.equal(primaryAlert(s),null)
  s.pos.y-=3
  assert.equal(primaryAlert(s).stage,'laser')
  s.laser.respawn=Infinity
  assert.equal(primaryAlert(s),null)
 }
})
test('concealment leaves an existing laser cue alone but prevents its return until eligible',()=>{
 const s=fresh(0)
 s.next=Infinity
 s.time=6
 const height=h=>{s.pos.y=floorAt(s.pos.x,s.pos.z)+h;step(s,1)}
 height(25);assert.equal(primaryAlert(s),null)
 height(31);assert.equal(primaryAlert(s).stage,'laser')
 height(25);assert.equal(primaryAlert(s).stage,'laser')
 s.special();step(s,601)
 assert.equal(primaryAlert(s),null)
 height(40);assert.equal(primaryAlert(s).stage,'laser')
})
test('all isolated non-laser exercises stay free of an unrelated laser label',()=>{
 for(const v of [1,3,5,6,7,8,9]){
  const s=fresh(v)
  s.time=6
  assert.equal(primaryAlert(s),null)
 }
 for(const mode of [0,3]){
  const s=fresh(0,mode)
  s.time=6;assert.equal(primaryAlert(s),null)
 }
})
test('the last ready member of a pair never hides a member already in flight',()=>{
 const s=fresh(3)
 s.time=6
 assert(queueWave(s,3,1.2,floorAt))
 const [a,b]=s.threats
 assert.deepEqual(alertList(s).map(i=>i.stage),['pending','pending'])
 a.delay=lockedSeconds;b.delay=.68
 assert.deepEqual(alertList(s).map(i=>i.stage),['locked','pending'])
 a.delay=dt;b.delay=.38
 advanceWave(s,dt,floorAt)
 assert.deepEqual(alertList(s).map(i=>i.stage),['incoming','locked'])
 assert.equal(primaryAlert(s).object,a)
 const p=paint(s)
 assert.deepEqual(p.labels.map(x=>x.t),['导弹来袭'])
 assert.deepEqual(p.arcs.map(x=>x.width),[7,4])
 assert.notEqual(p.arcs[0].r,p.arcs[1].r)
 assert(s.special())
 assert.deepEqual(alertList(s).map(c=>c.stage),['incoming'])
 assert.equal(primaryAlert(s).object,a)
 assert(a.diverted&&s.threats.length===1)
})
test('a launched linked animation survives marker loss and never reverts to a pending cue',()=>{
 const s=fresh(2)
 s.time=6
 assert(queueWave(s,2,dt,floorAt))
 const o=s.threats[0]
 assert.equal(primaryAlert(s).stage,'locked')
 advanceWave(s,dt,floorAt)
 assert.deepEqual(alertList(s).map(a=>a.stage),['incoming','laser'])
 s.laser.respawn=Infinity
 advanceWave(s,dt,floorAt)
 assert.deepEqual(alertList(s).map(a=>a.stage),['incoming'])
 assert.equal(primaryAlert(s).object,o)
 o.passed=true
 assert.equal(primaryAlert(s).stage,'incoming')
 o.traveled=999.9
 advanceWave(s,dt,floorAt)
 assert.equal(primaryAlert(s),null)
})
