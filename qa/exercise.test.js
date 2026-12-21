import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,vec,floorAt} from '../src/flight.js'
import {exercise,selection,choices} from '../src/exercise.js'
import {advanceStage,laserLinked,activeAA} from '../src/stage.js'
import {queueWave,advanceWave} from '../src/arcade.js'
import {alertList} from '../src/alert-state.js'
import {Sounds} from '../src/audio.js'
function create(keys,airframe='scout'){
 const s=new Flight(2,1,0,{...defaults,airframe,exercise:exercise(keys),startHeight:120})
 s.time=6
 return s
}
test('empty selection persists, retains player equipment and scenery, no alarms or mark',()=>{
 assert.deepEqual(selection(null),choices)
 assert.deepEqual(selection([5,5,12,0,'aa','fake']),[5,'aa'])
 const s=create([])
 s.time=70
 s.updateThreats(.01)
 assert(s.armed&&s.targets.length>10)
 s.fire()
 assert(s.pulses.length)
 assert.equal(s.waveType,0)
 assert.equal(s.markedLeft,0)
 assert.equal(s.lasers.length,0)
 assert.deepEqual(alertList(s),[])
})
test('individual choices never bring in excluded types or markers',()=>{
 for(const key of choices){
  const s=create([key])
  for(s.wave=0;s.wave<12;s.wave++)assert.equal(s.waveType,Number(key)||0)
  assert.equal(!!s.lasers.length,[2,4,'laser'].includes(key))
  assert(s.aa.every(a=>a.secondary===([3,5].includes(key)?key:0)))
 }
})
test('road and AA animation clocks run independently even for unarmed transport',()=>{
 for(const key of ['road','aa']){
  const s=create([key],'transport')
  assert(!s.armed)
  s.roadTime=s.aaTime=0
  const car=s.targets.find(t=>t.kind==='tank')
  for(const t of [s.aa[0],car])t.pos.copy(s.pos).add(vec(250,-60,0))
  advanceStage(s,.01)
  assert(s.effects.length)
  assert(s.effects.every(e=>(e.source.kind==='aa')===(key==='aa')))
 }
})
test('terrain breaks marker links, AA availability and incomplete countdowns',()=>{
 const s=create([1,2,3])
 s.laser.pos.copy(s.pos).add(vec(100,-60,0))
 s.aa[0].pos.copy(s.laser.pos)
 assert(laserLinked(s)&&activeAA(s))
 assert(queueWave(s,1,1,floorAt))
 s.blocked=()=>true
 advanceWave(s,.01,floorAt)
 assert(!laserLinked(s)&&!activeAA(s)&&!s.threats.length)
 assert(!queueWave(s,1,1,floorAt))
})
test('protection clears laser banner and recorded feedback, silences diverted objects',()=>{
 const s=create([2]),a=new Sounds()
 a.signal=()=>null
 a.laserFeedback=true
 s.locked=s.laser;s.lockTime=1
 s.laser.pos.copy(s.pos).add(vec(100,-60,0))
 a.alerts(s)
 assert.equal(a.alertStage,'laser')
 assert(s.special())
 a.alerts(s)
 assert(!a.alertStage)
 s.threats.push({started:true,type:2,pos:s.pos,diverted:true})
 assert.deepEqual(alertList(s).map(a=>a.stage),[])
})
test('permanent airborne sources can be selected and do not duplicate on reset',()=>{
 const s=create([8,9])
 for(let i=0;i<3;i++){
  s.spawn()
  assert.equal(s.targets.filter(t=>t.patrol).length,2)
  assert(s.airPatrol.every(t=>s.targets.includes(t)&&Number.isFinite(t.pos.x)))
 }
})
