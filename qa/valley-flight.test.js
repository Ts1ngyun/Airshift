import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,floorAt,vec} from '../src/flight.js'
import {moveRival} from '../src/duel.js'
import {advanceStage} from '../src/stage.js'
import {optionsFrom} from '../src/settings.js'

const controls=(held='')=>({key:k=>+(k===held),dx:0,dy:0,yaw:0,roll:0,pitch:0,lift:0})
const dt=1/120
const height=({pos})=>pos.y-floorAt(pos.x,pos.z)
const bands={jet:600,scout:200,heavy:410,transport:450}

test('all airborne valley actors retain their own local height over the changing ground',()=>{
 for(const mode of [0,2]){
  const s=new Flight(mode,1,0,{...defaults})
  const aircraft=s.targets.filter(t=>t.airframe)
  assert.deepEqual(new Set(aircraft.map(t=>t.airframe)),new Set(Object.keys(bands)))
  const still=controls('Space')
  for(let frame=0;frame<=600;frame++){
   for(const t of aircraft)assert(Math.abs(height(t)-bands[t.airframe])<1e-8)
   s.step(dt,still)
  }
 }
})

test('duel arrivals respect frame height and do not override a pilot-selected start height',()=>{
 for(const airframe of ['scout','heavy','jet']){
  for(const startHeight of [0,350]){
   const s=new Flight(3,1,0,optionsFrom({airframe,startHeight}))
   for(const type of ['jet','heavy','scout']){
    const t=s.targets[0]
    assert.equal(t.airframe,type)
    assert.equal(height(t),bands[type])
    assert.equal(height(s),startHeight||(airframe==='jet'?600:400))
    t.respawn=dt
    moveRival(s,dt)
   }
   s.reset()
   assert.equal(height(s),startHeight||(airframe==='jet'?600:400))
  }
 }
 for(const airframe of Object.keys(bands)){
  const s=new Flight(0,1,0,optionsFrom({airframe,startHeight:350}))
  assert.equal(height(s),350)
 }
})

test('the 400 m road event boundary is inclusive and three-dimensional, and excludes parked AA',()=>{
 for(const kind of ['runner','hauler','tank','lightTank','aa']){
  for(const offset of [vec(400,0,0),vec(400.001,0,0),vec(399,40,0),vec(750,0,0)]){
   const s=new Flight(2,1,0,{...defaults})
   const t=s.targets.find(v=>v.kind===kind)
   s.targets=[t]
   s.pos.copy(t.pos).add(offset)
   s.roadTime=s.aaTime=0
   advanceStage(s,dt)
   assert.equal(s.effects.some(a=>a.source===t),kind==='aa'||offset.length()<=400,kind+' '+offset.length())
  }
 }
})

test('the standard single-ring flight gives a distinct boost escape with no protection skill',()=>{
 for(const boost of [false,true]){
  const s=new Flight(1,1,1,{...defaults,airframe:'jet',startHeight:150,wavePace:50,defense:false})
  s.time=5
  const cruise=controls(),accelerate=controls('ShiftLeft')
  for(let frame=0;frame<1260;frame++)s.step(dt,boost&&frame>=384?accelerate:cruise)
  assert.equal(s.shields,0)
  assert.equal(s.damage,boost?0:1)
  assert.equal(s.dodges,boost?1:0)
  if(boost)assert.equal(s.lastEvade,'加力脱离')
 }
})

test('the updated heavy preset is independent of the scout and custom settings',()=>{
 const heavy=new Flight(0,1,0,{...defaults,airframe:'heavy'})
 const scout=new Flight(0,1,0,{...defaults,airframe:'scout'})
 scout.setSlot(1)
 assert.deepEqual([heavy.profile.speed,heavy.profile.drop],[500,20])
 assert.deepEqual([scout.profile.speed,scout.profile.drop],[255,26])
 heavy.opt.feel={heavy:{vehicle:{speed:75,drop:125}}}
 assert.deepEqual([heavy.profile.speed,heavy.profile.drop],[375,25])
 heavy.setSlot(1)
 assert.deepEqual([heavy.profile.speed,heavy.profile.drop],[165,0])
})
