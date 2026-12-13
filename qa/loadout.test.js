import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,aim,shotLine,arcTarget,prediction,targetAt} from '../src/flight.js'
import {optionsFrom,selectFrame,Settings} from '../src/settings.js'
import {makeBindings} from '../src/bindings.js'
import {loadoutFor,pointsFor,shotProfile,equipment,slotsFor} from '../src/tuning.js'

const config=(airframe,ids)=>optionsFrom({airframe,scoring:'classic',loadouts:{[airframe]:ids}})
const make=(airframe,ids,mode=0)=>new Flight(mode,1,0,config(airframe,ids))
const idle={dx:0,dy:0,yaw:0,roll:0,lift:0,pitch:0,key:()=>0}
const held={...idle,key:code=>Number(code==='Fire')}
const tick=1/120
test('only complete, compatible pairs survive a save, frame change and refresh',()=>{
 const opt=config('scout',['cannon20','ground']),profiles={}
 opt.startHeight=600
 selectFrame(opt,profiles,'jet')
 opt.loadouts.jet=['cannon30','rocket70']
 opt.startHeight=1100
 selectFrame(opt,profiles,'scout')
 assert.deepEqual(loadoutFor(opt),['cannon20','ground'])
 assert.equal(opt.startHeight,600)
 selectFrame(opt,profiles,'jet')
 assert.equal(opt.startHeight,1100)
 const saved=optionsFrom(JSON.parse(JSON.stringify(opt)))
 assert.deepEqual(loadoutFor(saved),['cannon30','rocket70'])
 assert.deepEqual(saved.loadouts.scout,['cannon20','ground'])
 assert.deepEqual(loadoutFor(config('scout',['ground','mg762'])),['mg762','infantry'])
 assert.deepEqual(loadoutFor(config('heavy',['cannon20','ground'])),['vehicle','wire'])
 assert.deepEqual(loadoutFor(config('transport',['mg762','wire'])),[])
 assert.deepEqual(loadoutFor(config('jet',['__proto__','constructor'])),['cannon25','rocket70'])
 assert.deepEqual(defaults.loadouts,{})
})
test('scout stats match the supplied notes, including hit points on an armored game marker',()=>{
 const opt=config('scout',['mg762','infantry'])
 assert.equal(shotProfile(0,opt).range,1000)
 assert.equal(shotProfile(1,opt).range,400)
 const s=make('scout',['cannon20','ground'])
 assert.equal(s.profile.range,600)
 s.cycleSlot()
 assert.equal(s.profile.lock,250)
 assert.equal(s.profile.range,780)
 assert.equal(s.profile.damage,60)
 const t=s.targets.find(t=>t.category==='armor')
 s.registerHit(t,{p:s.profile})
 assert.equal(t.hp,t.full-60)
 assert.equal(s.lastHit.value,60)
 assert.equal(s.kills,0)
})
test('all compatible choices are playable and no third slot exists',()=>{
 for(const id of ['scout','heavy','jet']){
  const [primaries,secondaries]=slotsFor(id)
  for(const primary of primaries)for(const secondary of secondaries){
   const s=make(id,[primary,secondary])
   assert.deepEqual(s.loadout,[primary,secondary])
   assert.equal(s.profile.id,primary)
   s.setSlot(2);assert.equal(s.slot,0)
   s.fire();assert.equal(s.pulses[0].p.id,primary)
   s.cycleSlot()
   assert.equal(s.profile.id,secondary)
   assert.equal(s.recharge[1],0)
   assert(s.recharge[0]>0)
   s.cycleSlot();assert.equal(s.slot,0)
   s.opt.loadouts[id]=[]
   assert.deepEqual(s.loadout,[primary,secondary])
   s.reset()
   assert.equal(s.profile.id,primary)
   assert.deepEqual(s.recharge,[0,0])
  }
 }
})
test('transport and evasion disable scoring, firing and cycling including held input',()=>{
 for(const [id,m] of [['transport',0],['transport',1],['transport',2],['scout',1],['jet',1],['heavy',1]]){
  const s=make(id,['mg762','ground'],m)
  s.setSlot(1);s.cycleSlot();s.fire()
  for(let i=0;i<90;i++)s.step(tick,held)
  assert.equal(s.armed,false)
  assert.equal(s.slot,0)
  assert.equal(s.profile,null)
  assert.equal(prediction(s,aim(s)),null)
  assert.equal(s.lockTime,0)
  assert.deepEqual([s.targets.length,s.shots,s.pulses.length,s.hits],[0,0,0,0])
  if(id==='transport'&&!m)assert.equal(s.modeName,'自由飞行')
 }
})
test('air, light, armor and dummy markers have separate eligibility and damage',()=>{
 const damage=(id,category)=>pointsFor(equipment[id],{category})
 assert(damage('mg762','air')>0&&damage('mg762','light')>0)
 assert.equal(damage('mg762','armor'),0)
 assert(damage('cannon20','armor')>0&&damage('cannon20','dummy')>0)
 assert(damage('infantry','dummy')>damage('infantry','armor'))
 assert.equal(damage('infantry','air'),0)
 for(const k of ['light','armor'])assert.equal(damage('ground',k),60)
 for(const k of ['dummy','air'])assert.equal(damage('ground',k),0)
})
test('incompatible targets do not trigger aim cues, locks or contacts',()=>{
 const s=new Flight(0,1,0,{...config('scout',['mg762','ground']),startHeight:70})
 s.targets=[s.targets[0]]
 const t=s.targets[0]
 s.pitch=-.201
 assert.equal(arcTarget(s,aim(s)),t)
 assert.equal(targetAt(s,aim(s)),t)
 t.category='armor'
 assert.equal(arcTarget(s,aim(s)),null)
 assert.equal(targetAt(s,aim(s)),null)
 s.fire()
 for(let i=0;i<120;i++)s.advanceShots(tick)
 assert.equal(s.hits,0)
 t.category='air';s.setSlot(1)
 for(let i=0;i<150;i++)s.step(tick,held)
 assert.equal(s.lockTime,0)
 assert.equal(s.shots,1)
})
test('the heavy secondary has a distinct cursor-following effect without a lock',()=>{
 const s=make('heavy')
 s.setSlot(1)
 assert.equal(s.profile.lock,0)
 assert(s.profile.wire)
 s.fire()
 const shot=s.pulses[0],first=shot.dir.clone()
 s.yaw=.5;s.advanceShots(.05)
 assert(shot.dir.x>first.x)
 for(const yaw of [-.5,.4,-.6]){
  const frozen=shotLine(s).dir
  s.setSlot(0);s.yaw=yaw;s.advanceShots(.05)
  assert(shot.dir.equals(frozen))
  s.setSlot(1);s.advanceShots(.05)
  assert(shot.dir.distanceTo(shotLine(s).dir)<frozen.distanceTo(shotLine(s).dir))
 }
})
test('the settings panel respects per-frame height bounds and hides irrelevant controls',()=>{
 for(const airframe of ['jet','heavy','scout','transport']){
  const opt=optionsFrom({airframe,startHeight:1100})
  const settings=new Settings(null,opt,makeBindings(),()=>true)
  settings.tab='practice'
  const practice=settings.html(true)
  assert.equal(practice.includes('1100 m'),airframe==='jet')
  settings.tab='ballistics'
  const page=settings.html(true)
  assert.equal(page.includes('id="rangeScale"'),airframe!=='transport')
  assert.doesNotMatch(page,/-lockDistance"|-lockAngle"/)
  if(airframe==='scout'){
   opt.loadouts.scout=['cannon20','ground']
   const html=settings.html(true)
   assert(!html.includes('id="lockLimit"')&&html.includes('空对地导弹')&&html.includes('20 mm'))
   assert.match(html,/锁定距离\s+250 m\s+半角 ±12°/)
   assert.match(html,/id="feel-ground-lockDistance"/)
   assert.match(html,/id="feel-ground-lockAngle"/)
   assert(!html.includes('7.62 mm'))
  }else if(airframe==='jet'||airframe==='heavy'){
   opt.loadouts[airframe]=['','airMissile']
   assert.match(settings.html(true),/id="feel-airMissile-lockDistance"/)
   assert.match(settings.html(true),/id="feel-airMissile-lockAngle"/)
  }
 }
})

test('A1 through A3 compare independently using the active craft settings',async()=>{
 const {flightBaseline}=await import('../src/fit.js')
 const expected={
  scout:['17.31 m','18.34 m','0.807 s'],
  heavy:['19.21 m','11.78 m','0.975 s'],
  jet:['8.49 m','14.14 m','1.134 s'],
  transport:['17.09 m','8.52 m','2.658 s']
 }
 for(const [airframe,values] of Object.entries(expected)){
  const opt=optionsFrom({airframe,startHeight:600})
  const reference=flightBaseline(opt)
  assert.deepEqual(reference.map(r=>r.code),['A1','A2','A3'])
  assert.deepEqual(reference.map(r=>r.value),values,airframe)
  const adjusted=flightBaseline({...opt,rollSens:150})
  assert.deepEqual(adjusted.slice(0,2),reference.slice(0,2))
  assert(Number.parseFloat(adjusted[2].value)<Number.parseFloat(reference[2].value))
  const stronger=flightBaseline(optionsFrom({...opt,liftPower:120}))
  assert.deepEqual(stronger[0],reference[0])
  assert(Number.parseFloat(stronger[1].value)>Number.parseFloat(reference[1].value))
  assert.deepEqual(stronger[2],reference[2])
  assert.equal(opt.startHeight,600)
 }
})
