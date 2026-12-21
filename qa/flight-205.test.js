import test from 'node:test'
import assert from 'node:assert/strict'
import {Vector3,Raycaster,Group} from 'three'
import {pavementNetwork,nearAt} from '../src/pavement.js'
import {roadX,roadZ,runway,floorAt} from '../src/region.js'
import {Flight,defaults} from '../src/flight.js'
import {courses,makeSession,advance,emptyInput,rehearse} from '../src/syllabus.js'
import {listFor,principles} from '../src/school.js'
import {moveRival} from '../src/duel.js'
const course=id=>courses.find(c=>c.id===id)
const hand=key=>({...emptyInput(),key:k=>+(k===key)})
test('crossings and road segments have exactly one visible surface',()=>{
 const root=new Group()
 pavementNetwork(root);root.updateMatrixWorld()
 const ray=new Raycaster(new Vector3(),new Vector3(0,-1,0))
 const check=(x,z)=>{
  ray.ray.origin.set(x,900,z)
  const hits=ray.intersectObjects(root.children)
  assert.equal(hits.length,1,'at '+x+', '+z)
  if(hits[0].object.material.map)assert(hits[0].object.material.map.generateMipmaps)
 }
 for(const x of roadX)for(const z of roadZ){
  check(x+.15,z+.44);check(x-3.5,z+17.2);check(x-12.3,z+2.1)
 }
 check(runway.x+.5,runway.z+125)
 assert.equal(nearAt(0),.35);assert.equal(nearAt(850),2.2)
 for(let h=0;h<1100;h++)assert(Math.abs(nearAt(h)-nearAt(h+1))<.006)
})
test('each school entry appears once under its own frame with briefing and observation',()=>{
 const all=Object.keys({jet:1,heavy:1,transport:1,scout:1}).flatMap(frame=>{
  const ids=listFor(frame)
  assert(ids.length>=3)
  assert(ids.every(i=>courses[i].frame===frame&&principles(courses[i]).every(txt=>txt.length>=16)))
  return ids
 })
 assert.deepEqual(all.sort((a,b)=>a-b),courses.map((_,i)=>i))
})
test('independent peers keep turning when the user stops and fly opposite / matching arcs',()=>{
 for(const id of ['single','double']){
  const r=rehearse(course(id)),idle=makeSession(course(id))
  for(let i=0;i<480;i++)advance(idle,emptyInput())
  assert.equal(idle.index,0)
  assert(Math.abs(idle.s.trainingPeer.pos.x)>60)
  assert.equal(idle.s.pos.x,0)
  const n=r.motion.findIndex(m=>m.t>4)
  assert.equal(Math.sign(r.trace[n].x*r.peerTrace[n].x),id==='single'?1:-1)
  assert.equal(r.trace.length,r.peerTrace.length)
 }
})
test('the two out-of-plane exercises and the pace comparison generate different actual paths',()=>{
 const high=rehearse(course('highYo')),low=rehearse(course('lowYo'))
 assert(Math.max(...high.trace.map(v=>v.y))>630)
 assert(Math.min(...low.trace.map(v=>v.y))<546)
 for(const r of [high,low])assert(r.peerTrace.every(p=>Math.abs(p.y-598)<.05))
 const pace=rehearse(course('rate'))
 const [fast,slow]=[1,3].map(n=>pace.motion.find(p=>p.t===pace.completed[n].time))
 assert(fast.pace>slow.pace&&fast.turn>slow.turn&&fast.pace/fast.turn>slow.pace/slow.turn)
})
test('jet drift is consistent with the slow-flight HUD sample under the assumed entry state',()=>{
 const jet=new Flight(0,1,0,{...defaults,airframe:'jet'})
 jet.pos.set(0,600,980);jet.vel.set(0,-6.3,-73/3.6)
 jet.vertical=true;jet.vtolBlend=1
 for(let i=1;i<=800;i++){
  jet.step(1/120,emptyInput())
  const sample={267:[55,14],533:[43,28],800:[30,42]}[i]
  if(sample){
   assert(Math.abs(-jet.vel.z*3.6-sample[0])<3.5)
   assert(Math.abs(600-jet.pos.y-sample[1])<1)
  }
 }
})
test('shallow descent allows a temporary gain and returns to 350 in level flight',()=>{
 const s=new Flight(0,1,0,{...defaults,airframe:'jet'})
 s.pos.set(0,600,980);s.vel.set(0,-10.5,-100);s.pitch=-.107
 for(let j=0;j<720;j++)s.step(1/120,hand('KeyW'))
 assert.equal(Math.round(-s.vel.z*3.6),363)
 s.pitch=0
 for(let j=0;j<720;j++)s.step(1/120,hand('KeyW'))
 assert.equal(Math.round(-s.vel.z*3.6),350)
})
test('expert F-45A performs a continuous loop, cruising companion stays level',()=>{
 for(const rivalStyle of ['expert','cruise']){
  const s=new Flight(3,1,0,{...defaults,airframe:'jet',opponent:'jet',enemyFire:false,rivalStyle})
  const t=s.targets[0];let sweep=0,peak=0
  for(let i=0;i<3600;i++){
   const before=t.pos.clone()
   moveRival(s,1/120)
   assert(before.distanceTo(t.pos)<1.2)
   assert(t.pos.y-floorAt(t.pos.x,t.pos.z)>115)
   if(t.display){
    sweep=Math.max(sweep,t.display.angle)
    peak=Math.max(peak,t.pos.y)
   }
  }
  if(rivalStyle==='expert')assert(sweep>6.2&&peak>670)
  else assert.equal(sweep,0)
 }
})
