import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults} from '../src/flight.js'
import {advanceStage,cards,gameChance} from '../src/stage.js'
import {groundCost,scoreFor} from '../src/scoring.js'
import {instanceFor,importLocalModel,clearLocalModel} from '../src/local-model.js'
import {triangle} from './glb-fixture.js'
import {Box3} from 'three'

test('the expanded practice table uses a separate score for each road and aircraft class',()=>{
 const expected={
  tank:[85,68,39.1],lightTank:[107.5,107.5,39.775],hauler:[32.5,19.5,10.4],runner:[3,2,1.8],aa:[14,9,3.5]
 }
 for(const [kind,row] of Object.entries(expected)){
  assert.deepEqual(['jet','heavy','transport'].map(airframe=>groundCost({airframe},{kind})),row)
  assert.equal(groundCost({airframe:'scout'},{kind}),row[0])
 }
 for(const [id,values] of Object.entries({mg762:[0,0],ground:[34,34],wire:[20,23],jetRadar:[30,34.5],rocket70:[5,6.25]})){
  assert.deepEqual(['tank','lightTank'].map(kind=>scoreFor(id,{category:'armor',kind})),values)
 }
})

test('repeating road animations keep their own clocks while the vehicle moves',()=>{
 for(const [kind,frames] of [['tank',360],['lightTank',360],['hauler',60]]){
  const s=new Flight(2,1,0,{...defaults,startHeight:70})
  const actor=s.targets.find(t=>t.kind===kind)
  actor.pos.set(0,6.45,0)
  s.targets=[actor];s.aaTime=Infinity;s.roadTime=0
  const stamps=[]
  s.invulnerable=100
  for(let i=0;i<frames*3+2;i++){
   advanceStage(s,1/120)
   if(s.effects.some(o=>o.age===1/120))stamps.push(i)
   actor.pos.x+=.005
  }
  assert.deepEqual(stamps,[0,frames,frames*2,frames*3])
 }
 assert(cards.tank.duration<cards.hauler.duration&&cards.hauler.duration<cards.lightTank.duration)
 assert(cards.tank.curve<cards.hauler.curve&&cards.hauler.curve<cards.lightTank.curve)
})

test('a zero AA slider disables scoring but keeps a visual and no lock cue',()=>{
 const s=new Flight(2,1,0,{...defaults,aaAccuracy:0})
 s.roadTime=Infinity;s.aaTime=0;s.invulnerable=0
 advanceStage(s,.01)
 assert(s.effects.length===2&&s.effects.every(o=>!o.onBeat))
 for(let i=0;i<300;i++)advanceStage(s,.01)
 assert.equal(s.damage,0);assert.equal(s.threats.length,0)
 assert(gameChance('aa',100,defaults)>gameChance('aa',400,defaults))
 assert(gameChance('aa',400,defaults)>gameChance('aa',900,defaults))
})

test('both AA secondary cards retain the same primary, independent score and hit label',t=>{
 t.mock.method(Math,'random',()=>0)
 const hold={key:k=>Number(k==='Space'),dx:0,dy:0,lift:0,roll:0,pitch:0,yaw:0}
 for(const secondary of [3,5]){
  const s=new Flight(2,1,secondary,{...defaults,aaAccuracy:100})
  const [unit,other]=s.aa
  assert.equal(unit.secondary,secondary)
  other.respawn=20
  s.roadTime=s.next=Infinity
  const shots=[]
  for(let i=0;i<720;i++){
   s.step(1/120,hold)
   for(const o of s.effects)if(o.age===1/120)shots.push(o.source)
  }
  assert.equal(shots.length,9)
  assert(shots.every(source=>source===unit))
  assert.equal(s.threats.length,0)
  assert(s.damage>=4&&s.damage<=8)
  assert.equal(s.energy,Math.max(0,100-14*s.damage))
  assert.equal(s.lastSource.name,'LAV-AA · 30 mm 机炮')
  assert.equal(s.lastSource.value,14)
  // A different event from the same source must not inherit the primary label.
  s.damagePlayer(1,unit)
  assert.equal(s.lastSource.name,'LAV-AA 防空车')
 }
})

test('AA primary includes 1000 m, ignores the road cap and resets its animation on replacement',()=>{
 const s=new Flight(2,1,0,{...defaults,aaAccuracy:0})
 const [unit,other]=s.aa
 s.aaTime=0;s.roadTime=Infinity
 other.respawn=20
 s.pos.copy(unit.pos);s.pos.x+=1000.01
 advanceStage(s,.01)
 assert.equal(s.effects.length,0)
 s.pos.x=unit.pos.x+1000
 for(let i=0;i<56;i++)advanceStage(s,.01)
 assert.equal(s.effects.length,1)
 assert.equal(s.effects[0].source,unit)
 unit.respawn=.01
 s.aaTime=Infinity
 advanceStage(s,.01)
 assert.equal(unit.respawn,0)
 assert.equal(unit.sceneTurn,null)
})

test('a parked vehicle can use two independent local copies without changing its anchor',async()=>{
 await importLocalModel('aa',triangle())
 try{
  const opt={modelDetail:'local'}
  const a=instanceFor('aa',opt),b=instanceFor('aa',opt)
  assert.notEqual(a.group,b.group)
  a.group.position.x=412
  assert.equal(b.group.position.x,0)
  assert(Math.abs(new Box3().setFromObject(b.group,true).min.y+4)<1e-5)
  assert.equal(instanceFor('aa',{modelDetail:'low'}),null)
  assert.equal(instanceFor('aa',{modelDetail:'high'}),null)
 }finally{clearLocalModel('aa')}
})
