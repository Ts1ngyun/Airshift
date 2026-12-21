import test from 'node:test'
import assert from 'node:assert/strict'
import {courses,makeSession,rehearse,advance,emptyInput,controlsFor} from '../src/syllabus.js'
import {Flight,defaults} from '../src/flight.js'
import {makeBindings,lookup} from '../src/bindings.js'
import {moveRival} from '../src/duel.js'
import {floorAt,region} from '../src/region.js'
for(const course of courses)test('Demonstration and takeover replay complete / '+course.name,()=>{
 const ref=rehearse(course)
 assert(ref.finished&&!ref.s.death)
 assert.equal(ref.completed.length,course.steps.length)
 assert.equal(ref.s.airframe,course.frame)
 const run=makeSession(course,{airframe:'transport'})
 run.s.pilot=true
 for(let j=0;j<30*120&&!run.finished;j++)advance(run,controlsFor(run))
 assert(run.finished&&!run.s.death)
 const idle=makeSession(course)
 for(let j=0;j<240;j++)advance(idle,emptyInput())
 assert.equal(idle.index,0)
})
test('the updated keyboard uses control and S for deceleration, big moves stay on keys',()=>{
 const b=makeBindings()
 assert.equal(lookup(b,'ControlLeft'),'KeyS')
 assert.deepEqual(b.KeyQ,['KeyQ',''])
 assert.deepEqual(b.KeyE,['KeyE',''])
 assert.deepEqual(b.Rear,['KeyV',''])
 assert.equal(lookup(b,'ArrowDown'),'ArrowDown')
})
for(const rivalStyle of ['cruise','active','expert'])test('opposing aircraft / '+rivalStyle,()=>{
 const s=new Flight(3,2,0,{...defaults,airframe:'jet',opponent:'jet',enemyFire:false,rivalStyle})
 const t=s.targets[0]
 let lean=0
 for(let i=0;i<7200;i++){
  s.time+=1/120
  moveRival(s,1/120)
  s.updateThreats(1/120)
  lean=Math.max(lean,Math.abs(t.bank))
  assert(t.pos.y>floorAt(t.pos.x,t.pos.z))
  assert(Math.abs(t.pos.x)<region.x&&Math.abs(t.pos.z)<region.z)
 }
 assert.equal(s.threats.length+s.effects.length,0)
 assert(!s.markedLeft&&s.waveType===0)
 if(rivalStyle==='expert')assert(lean>3)
 s.opt.enemyFire=true
 t.pos.copy(s.pos);t.pos.z+=50;t.yaw=t.pitch=t.bank=0
 s.updateThreats(.01)
 assert(s.effects.length>0&&s.effects[0].duel)
})
