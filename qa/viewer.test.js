import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,aim,targetAt,floorAt,vec} from '../src/flight.js'
import {racks,shotProfile,pointsFor,selectable,showsAlert,incoming,openingSeconds} from '../src/tuning.js'
import {comparison} from '../src/loadout.js'
import {waveCost,concise} from '../src/scoring.js'
import {optionsFrom} from '../src/settings.js'
const still={key:()=>0,lift:0,pitch:0,roll:0,yaw:0,dx:0,dy:0}
const run=(s,n,key=()=>0)=>{for(let i=0;i<n;i++)s.step(1/120,{...still,key})}

test('default viewer references, protected zero values and target tags are consistent with the hangar',()=>{
 const opt=optionsFrom()
 assert.equal(opt.scoring,'viewer');assert.equal(opt.quality,'low')
 const s=new Flight(0,1,0,opt)
 const columns=[s.targets[0],s.targets[1],s.targets[2],s.targets[12],{category:'air',airframe:'heavy'}]
 assert(s.targets.every(t=>t.hp===100))
 const expected={
  mg762:[1.45,.725,0,1.885,1.015],cannon20:[8,2.4,1.6,6,4],
  infantry:[18,8,2.2,24,10],ground:[85,61.2,37.4,68,68],
  vehicle:[35,28,10.5,70,35],wire:[120,100,25,120,120],
  cannon25:[10,4,0,4,2.5],cannon30:[6.3,4.95,1.8,8.25,4.95],
  jetRadar:[150,66,39,45,30],rocket70:[27,21,6.5,40.5,28.5],airMissile:[112.5,33.75,22.5,67.5,45]
 }
 for(const [airframe,slots] of Object.entries(racks))for(const id of slots.flat()){
  const profile=shotProfile(0,{...opt,airframe},[id])
  assert.deepEqual(columns.map(t=>concise(pointsFor(profile,t))),expected[id],id)
 }
 assert.match(comparison(opt),/data-result="none"/)
 assert.match(comparison({...opt,airframe:'jet',loadouts:{jet:['cannon25','airMissile']}}),/contact">112.5.*direct">67.5/)
})
test('eligibility for a lock is separate from crossing damage',()=>{
 const s=new Flight(0,1,0,optionsFrom({airframe:'heavy',loadouts:{heavy:['vehicle','airMissile']}}))
 const p=shotProfile(1,s.opt)
 const a=s.targets[0],b=s.targets[12]
 assert(!selectable(p,a)&&pointsFor(p,a)>0&&selectable(p,b))
 const q=shotProfile(1,{...defaults},['mg762','ground'])
 assert(!selectable(q,b)&&pointsFor(q,b)===68&&selectable(q,a))
 s.targets=[a,b];s.setSlot(1)
 const look=aim(s)
 for(const [t,d] of [[a,95],[b,260]])t.pos.copy(look.cam).addScaledVector(look.dir,d)
 assert.equal(targetAt(s,look,true,p),b)
 s.locked=b;s.lockTime=1;s.fire()
 const shot=s.pulses[0]
 a.pos.copy(shot.pos).addScaledVector(shot.dir,20)
 for(let i=0;i<40;i++)s.advanceShots(1/120)
 assert.equal(s.hits,1);assert.equal(a.hp,0);assert.equal(b.hp,100)
})
test('a zero score column cannot count as a hit or let an effect pass through',()=>{
 const s=new Flight(0,1,0,optionsFrom())
 const immune=s.targets[2],behind=s.targets[0]
 s.targets=[immune,behind];s.fire()
 const shot=s.pulses[0]
 for(const [t,d] of [[immune,20],[behind,32]])t.pos.copy(shot.pos).addScaledVector(shot.dir,d)
 for(let i=0;i<18;i++)s.advanceShots(1/120)
 assert.equal(s.hits,0);assert.equal(s.pulses.length,0)
 assert(s.targets.every(t=>t.hp===100))
})
test('fractional vehicle score never leaves a nearly empty bar at zero',()=>{
 const s=new Flight(0,1,0,optionsFrom())
 const t=s.targets[1]
 for(let i=0;i<137;i++)s.registerHit(t,{p:s.profile})
 assert.equal(t.hp,.675)
 s.registerHit(t,{p:s.profile})
 assert.equal(t.hp,0);assert.equal(s.kills,1)
})
test('wave values are per contact and independent of difficulty in viewer scoring',()=>{
 for(const difficulty of [0,1,2]){
  for(const [airframe,list] of Object.entries({
   scout:[65,100.17,68,93.75,30,100.17,118.72,45,67.5],jet:[65,100.17,68,93.75,30,100.17,118.72,45,67.5],
   heavy:[65,100.17,68,93.75,25,100.17,118.72,30,45],transport:[52,43.2,30.6,31.25,20,43.2,32,20.1,27]
  })){
   const s=new Flight(1,difficulty,0,optionsFrom({airframe}))
   assert.deepEqual(list.map((_,i)=>waveCost(s,{type:i+1})),list)
  }
 }
 const s=new Flight(1,1,3,optionsFrom({airframe:'transport',startHeight:70}))
 s.time=openingSeconds
 run(s,740,k=>+(k==='Space'))
 assert.equal(s.damage,2);assert.equal(concise(s.energy),38.8)
})
test('two seconds of viewer repair, a 20 s cooldown, full and reset states',()=>{
 const s=new Flight(0,1,0,optionsFrom())
 assert(!s.repair())
 s.energy=35;assert(s.repair());assert.equal(s.energy,35)
 run(s,120);assert.equal(concise(s.energy),52.5);assert(!s.repair())
 run(s,120);assert.equal(s.energy,70);assert.equal(s.repairLeft,0)
 run(s,2160);assert.equal(s.repairCool,0)
 s.energy=99;s.repair();run(s,120);assert.equal(s.energy,100);assert.equal(s.repairLeft,0)
 run(s,2280);s.energy=34;s.repair();run(s,10);s.reset()
 assert.equal(s.repairLeft,0);assert.equal(s.energy,100);assert(s.repairCool>19)
})
test('ground cues, anonymous indicators and silent exercise stay separate',()=>{
 for(const [type,pending,live] of [[1,true,true],[2,true,true],[3,true,true],[4,true,true],[5,false,false],[6,false,false],[7,false,true]]){
  const s=new Flight(1,1,type,optionsFrom({startHeight:320}))
  s.time=openingSeconds
  s.launchWave()
  assert.equal(s.threats.length,type===3?2:1)
  for(const o of s.threats){
   if(type!==5)assert.equal(o.origin.y,floorAt(o.pos.x,o.pos.z)+4)
   assert.equal(showsAlert({...o,delay:1}),pending)
   assert.equal(showsAlert({...o,delay:0}),live)
   assert.equal(incoming[o.type].color,'#ff4248')
  }
 }
})
test('real simulated duel contacts, scores, 3 s replacements, reset and independent return cues',()=>{
 for(const airframe of ['heavy','jet']){
  const s=new Flight(3,0,7,optionsFrom({airframe,startHeight:600,loadouts:{[airframe]:['','airMissile']}}))
  const first=s.targets[0]
  s.setSlot(1)
  run(s,765,k=>+(k==='Fire'||k==='Space'&&airframe==='heavy'))
  assert.equal(s.hits,2);assert.equal(s.kills,1);assert.equal(s.score,500)
  assert(first.respawn>0)
  run(s,360)
  assert.equal(s.targets[0].airframe,'heavy')
  s.reset()
  assert.equal(s.targets.length,1);assert.equal(s.targets[0].airframe,'jet')
  assert.equal(s.threats.length,0)
  // The rival must now turn towards us before the first cue.
  for(let i=0;i<2400&&!s.threats.length;i++)run(s,1,k=>+(k==='Space'&&airframe==='heavy'))
  assert.equal(s.threats.length,1)
  assert(s.threats[0].duel&&s.threats[0].origin.equals(s.targets[0].pos))
 }
})
test('duel and training only allow the armaments available to that aircraft',()=>{
 const s=new Flight(3,0,0,optionsFrom({airframe:'heavy',scoring:'classic'}))
 assert.equal(pointsFor(s.profile,s.targets[0]),30)
 assert.match(comparison(s.opt,true),/direct">30/)
 for(const airframe of ['scout','transport']){
  const sim=new Flight(0,0,0,optionsFrom({airframe,loadouts:{[airframe]:['','airMissile']}}))
  assert(!sim.loadout.includes('airMissile'))
 }
})
test('an eligible marker inside the ring outranks a perfectly centred distant marker',()=>{
 const s=new Flight(0,1,0,optionsFrom({loadouts:{scout:['cannon20','ground']}}))
 s.setSlot(1)
 const [near,far]=s.targets,look=aim(s)
 s.targets=[far,near]
 near.pos.copy(look.cam).addScaledVector(look.dir,240).add(vec(12,0,0))
 far.pos.copy(look.cam).addScaledVector(look.dir,920)
 assert.equal(targetAt(s,look,true),near)
 s.updateLock(1);assert.equal(s.locked,near)
 near.respawn=1;s.updateLock(1)
 assert.equal(s.locked,null)
 assert.equal(targetAt(s,look,true),far)
})
