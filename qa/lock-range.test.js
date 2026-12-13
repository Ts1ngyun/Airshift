import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,aim,defaults,vec,floorAt} from '../src/flight.js'
import {advanceWave,queueWave,rememberPose} from '../src/arcade.js'
import {equipment,shotProfile,incoming,lockSeconds,craft} from '../src/tuning.js'
import {setFeel} from '../src/feel.js'
import {optionsFrom,quickPanel} from '../src/settings.js'

const dt=1/120
const profile=(airframe,id)=>optionsFrom({airframe,loadouts:{[airframe]:['',id]}})

test('the two forward locks use the exact sight half-angle, independently of view and distance',()=>{
 for(const [frame,id] of [['heavy','airMissile'],['jet','airMissile'],['scout','ground']]){
  const opt=profile(frame,id),s=new Flight(0,1,0,opt)
  const t=s.targets[id==='ground'?0:12]
  s.targets=[t]
  s.setSlot(1)
  assert.equal(s.profile.lockAngle,12)
  for(const pilot of [true,false]){
   s.pilot=pilot
   const {cam,dir}=aim(s)
   const place=angle=>{
    t.pos.copy(cam).addScaledVector(dir,180)
    t.pos.x+=180*Math.tan(angle*Math.PI/180)
    s.updateLock(lockSeconds)
   }
   place(12)
   assert.equal(s.locked,t)
   place(12.01)
   assert.equal(s.locked,null)
   setFeel(opt,id,'lockAngle',23)
   place(20)
   assert.equal(s.locked,t)
   setFeel(opt,id,'lockDistance',100)
   s.updateLock(dt)
   assert.equal(s.locked,null)
   setFeel(opt,id)
  }
 }
})

test('saved 5.9 limits migrate once, per-airframe values survive reload and real distances respect range',()=>{
 const opt=optionsFrom({...profile('heavy','airMissile'),lockLimit:450})
 assert.equal(shotProfile(1,opt).lock,450)
 assert.equal(opt.feel.jet.airMissile.lockDistance,450)
 assert(!opt.feel.scout)
 setFeel(opt,'airMissile','lockDistance',100)
 setFeel(opt,'airMissile','lockAngle',2)
 assert.equal(shotProfile(1,opt).lock,100)
 assert.deepEqual(optionsFrom(JSON.parse(JSON.stringify(opt))),opt)
 assert.equal(opt.feel.jet.airMissile.lockDistance,450)
 setFeel(opt,'airMissile')
 assert.equal(shotProfile(1,opt).lock,350)
 assert.equal(shotProfile(1,{...opt,rangeScale:150}).lock,350)
 const ground=profile('scout','ground')
 setFeel(ground,'ground','lockDistance',550)
 assert.equal(shotProfile(1,ground).lock,550)
 ground.rangeScale=50
 assert.equal(shotProfile(1,ground).lock,390)
 assert.match(quickPanel(ground,true),/锁定距离 390 m/)
 assert.deepEqual(optionsFrom({feel:{scout:{ground:{lockDistance:781,lockAngle:31}},jet:{airMissile:{lockDistance:49,lockAngle:0}}}}).feel,{})
})

test('radar never receives pre-lock controls or stored angle and distance overrides',()=>{
 const opt=profile('jet','jetRadar')
 setFeel(opt,'jetRadar','lockAngle',9)
 setFeel(opt,'jetRadar','lockDistance',400)
 assert.deepEqual(opt.feel,{})
 const p=shotProfile(1,opt)
 assert.equal(p.lock,0)
 assert.equal(p.terminal,100)
 assert.doesNotMatch(quickPanel(opt,true),/锁定半角|锁定距离/)
 for(const type of [5,8]){
  assert.equal(incoming[type].terminal,100)
  assert.equal(incoming[type].lock,0)
 }
})

test('all difficulties keep the air card faster than the default boosted jet, at the exact 350 m boundary',()=>{
 const speed=craft.jet.top+craft.jet.extra
 assert.deepEqual([equipment.airMissile.lock,equipment.airMissile.range],[350,800])
 assert.deepEqual([incoming[9].lock,incoming[9].range,incoming[9].speed],[350,800,equipment.airMissile.speed])
 for(const difficulty of [0,1,2]){
  const s=new Flight(1,difficulty,9,{...defaults,airframe:'jet'})
  s.time=5;s.invulnerable=0
  const a=s.airPatrol[1]
  s.airPatrol=[a]
  a.pos.copy(s.pos).add(vec(0,0,350.01));a.yaw=a.pitch=a.bank=0
  assert(!queueWave(s,9,0,floorAt))
  a.pos.z=s.pos.z+350
  assert(queueWave(s,9,0,floorAt))
  const o=s.threats[0]
  assert(o.speed>speed)
  advanceWave(s,dt,floorAt)
  assert(Math.abs(o.traveled-o.speed*dt)<1e-7)
  for(let i=0;i<360&&s.threats.length;i++){
   rememberPose(s)
   s.pos.z-=speed*dt
   advanceWave(s,dt,floorAt)
  }
  assert.equal(s.damage,1)
  assert(o.traveled<800)
 }
})

test('actual roll controls let scout and heavy clear the air card while jet and transport stay attached',()=>{
 for(const airframe of ['scout','heavy','jet','transport'])for(const banking of [false,true]){
  const s=new Flight(1,1,9,{...defaults,airframe})
  s.time=5;s.invulnerable=0;s.next=incoming[9].wait+dt
  const input={key:k=>+(banking?['KeyE','KeyW'].includes(k):k==='Space'),dx:0,dy:0,pitch:0,roll:0,lift:0,yaw:0}
  for(let i=0;i<410;i++)s.step(dt,input)
  const canSlip=banking&&['scout','heavy'].includes(airframe)
  assert.equal(s.dodges,+canSlip,airframe)
  assert.equal(s.damage,+!canSlip,airframe)
  assert.equal(s.threats.length,0)
 }
})

test('a rotor slip is no invulnerability and an active jet chase is still interrupted by X',()=>{
 const s=new Flight(1,1,9,{...defaults})
 s.time=5;s.invulnerable=0;s.bank=Math.PI/3
 assert(queueWave(s,9,0,floorAt))
 const o=s.threats[0]
 for(let i=0;i<180&&s.threats.length;i++)advanceWave(s,dt,floorAt)
 assert(o.slipped)
 assert.equal(s.damage,1)
 const jet=new Flight(1,1,9,{...defaults,airframe:'jet'})
 jet.time=5
 assert(queueWave(jet,9,0,floorAt))
 advanceWave(jet,dt,floorAt)
 const cue=jet.threats[0]
 assert(jet.special())
 const bent=cue.bend.exit.clone()
 jet.pos.x+=20
 for(let i=0;i<14;i++)advanceWave(jet,dt,floorAt)
 assert(cue.diverted&&cue.dir.distanceTo(bent)<1e-8)
})

test('the player air card shares the same bank rules and keeps its snapshot after a change in settings',()=>{
 for(const airframe of ['scout','heavy','jet','transport'])for(const degrees of [44,46]){
  const opt=profile('jet','airMissile')
  const s=new Flight(3,1,0,opt)
  const t=s.targets[0]
  t.airframe=airframe
  t.bank=degrees*Math.PI/180
  s.setSlot(1)
  s.updateLock(lockSeconds);s.fire()
  const o=s.pulses[0]
  setFeel(opt,'airMissile','speed',50)
  setFeel(opt,'airMissile','lockDistance',100)
  s.updateLock(dt)
  assert.equal(s.locked,null)
  assert.equal(o.p.lock,350)
  assert.equal(o.p.speed,equipment.airMissile.speed)
  for(let i=0;i<300&&s.pulses.length;i++){
   t.pos.x+=30*dt
   s.advanceShots(dt)
  }
  const canSlip=degrees>45&&['scout','heavy'].includes(airframe)
  assert.equal(s.hits,+!canSlip,airframe)
  if(canSlip)assert.equal(o.travel,800)
  assert.equal(s.pulses.length,0)
 }
})
