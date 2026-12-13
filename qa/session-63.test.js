import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene} from 'three'
import {Flight,defaults,vec,floorAt} from '../src/flight.js'
import {glintSites,ground} from '../src/region.js'
import {valley} from '../src/valley.js'
import {alertList} from '../src/alert-state.js'
import {advanceStage,closestLaser} from '../src/stage.js'
import {queueWave,advanceWave} from '../src/arcade.js'
import {reportHTML} from '../src/debrief.js'
const session=()=>new Flight(2,1,0,{...defaults,startHeight:120})
const still={key:k=>Number(k==='Space'),dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0}
test('the report records actual losses, including repaired points, and pauses until one confirmation',()=>{
 const s=session()
 s.time=6;s.invulnerable=0
 s.damagePlayer(42,s.aa[0],undefined,'第一条')
 s.damagePlayer(19,s.aa[1])
 s.energy+=12
 s.time=9;s.invulnerable=0
 s.damagePlayer(89,{kind:'ground'},undefined,'第二条')
 assert.equal(s.energy,0)
 const record=s.death
 assert.deepEqual(record.entries.map(e=>[e.at,e.name,e.value,e.left]),[[6,'LAV-AA 防空车',42,58],[9,'步兵',70,0]])
 assert.equal(record.total,112)
 assert.equal(record.life,9)
 assert.match(reportHTML(record),/第二条.*第一条/)
 s.reset()
 for(let i=0;i<120;i++)s.step(.1,still)
 assert.equal(s.time,9);assert.equal(s.death,record)
 assert.equal(s.reports.length,1)
 assert(s.returnToBattle())
 assert.equal(s.returnToBattle(),false)
 assert.equal(s.energy,100);assert.equal(s.losses.length,0)
 s.time+=3
 s.crash('撞击建筑或桥梁')
 assert.equal(s.death.life,3)
 assert.equal(s.death.entries[0].name,'环境')
 assert.equal(s.reports.length,2)
 assert.equal(s.reports[0],record)
})
test('a new session distributes the fleet once, and six independent glints have clear, dry footprints',context=>{
 let seed=78
 context.mock.method(Math,'random',()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/2**32))
 const map=valley(new Scene(),'low')
 for(const [x,z] of glintSites){
  assert.equal(ground(x,z),4,[x,z].join(','))
  assert(!map.collide(vec(x,5.55,z)))
 }
 const choices=Array.from({length:4},()=>new Set())
 for(let i=0;i<45;i++){
  const s=session()
  assert.equal(s.lasers.length,6)
  assert.equal(s.groundUnits.length,8)
  const units=[s.aa[0],s.laser,s.targets[2],s.targets.find(t=>t.airframe)]
  assert(s.aa[0].pos.distanceTo(s.aa[1].pos)>500)
  const points=units.map(t=>t.pos.toArray())
  points.forEach((p,j)=>choices[j].add(p.join(',')))
  s.reset()
  assert.deepEqual(units.map(t=>t.pos.toArray()),points)
 }
 for(const group of choices)assert(group.size>=3)
})
test('simultaneous yellow directions, independent removal, and a complete five-second pause',()=>{
 const s=session()
 s.time=6;s.aaTime=s.roadTime=Infinity
 const [a,b]=s.lasers
 b.pos.copy(s.pos).add(vec(54,-90,40))
 advanceStage(s,1/120)
 const yellow=()=>alertList(s).filter(item=>item.stage==='laser')
 assert.equal(yellow().length,2)
 assert.equal(closestLaser(s),b)
 assert(queueWave(s,2,1,floorAt))
 assert.equal(s.threats[0].designator,b)
 b.respawn=Infinity;advanceWave(s,.02,floorAt)
 assert.equal(s.threats.length,0)
 assert.deepEqual(yellow().map(x=>x.object),[a])
 assert(s.special())
 assert.equal(yellow().length,0)
 s.next=Infinity
 for(let i=0;i<599;i++)s.step(1/120,still)
 assert.equal(yellow().length,0)
 s.step(1/120,still)
 assert.equal(yellow().length,1)
})
