import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,aim,arcTarget,defaults,prediction,targetAt} from '../src/flight.js'
import {optionsFrom,Settings} from '../src/settings.js'
import {makeBindings} from '../src/bindings.js'
import {craft,incoming,lockSeconds,openingSeconds} from '../src/tuning.js'

const tick=1/120
const near=(a,b,eps=1e-7)=>assert(Math.abs(a-b)<=eps,a+' should be within '+eps+' of '+b)
function fresh(airframe='scout',overrides={},mode=0,variant=0,notify){
 return new Flight(mode,1,variant,{...defaults,scoring:'classic',airframe,...overrides},notify)
}
function run(s,seconds,...keys){
 const input={key:k=>Number(keys.includes(k)),yaw:0,roll:0,pitch:0,lift:0,dx:0,dy:0}
 for(let n=0;n<Math.round(seconds/tick);n++)s.step(tick,input)
 return s
}
const frames=['scout','heavy','jet','transport']
test('same stick and lift inputs give four distinct aircraft responses',()=>{
 const [scout,heavy,jet,transport]=frames.map(name=>run(fresh(name),1.25,'KeyW'))
 assert(scout.vel.y>heavy.vel.y&&heavy.vel.y>transport.vel.y&&transport.vel.y>0)
 assert(-jet.vel.z>jet.frame.cruise)
 near(jet.vel.y,0)
 const [a,b,c,d]=frames.map(name=>run(fresh(name),.4,'KeyE').bank)
 assert(a>b&&b>d&&c>b&&d>0)
 assert(run(fresh('scout'),.4,'KeyD').yaw>run(fresh('heavy'),.4,'KeyD').yaw)
 for(const s of [scout,heavy]){
  s.toggleMode()
  assert(s.vertical&&s.vtolBlend===1)
 }
})

for(const name of ['jet','transport']){
 test(name+' blends both ways, preserves velocity on toggle and changes the Space action',()=>{
  const s=run(fresh(name),1.25,'KeyW'),secs=craft[name].transition
  assert.equal(s.vertical,name==='transport')
  if(s.vertical){s.toggleMode();run(s,secs+.05,'KeyW')}
  near(s.vtolBlend,0)
  const initial=-s.vel.z
  run(s,1,'KeyW','Space')
  assert.equal(s.boost,name==='jet')
  assert(!s.assisted&&-s.vel.z>initial)
  const pos=s.pos.clone(),vel=s.vel.clone()
  s.toggleMode()
  assert.deepEqual(s.pos,pos);assert.deepEqual(s.vel,vel)
  run(s,secs/2,'Space')
  near(s.vtolBlend,.5,.01)
  assert(s.assisted&&!s.boost&&s.vel.z<0)
  run(s,secs/2+1.5,'Space')
  near(s.vtolBlend,1)
  assert(s.vel.length()<.1)
  s.toggleMode();run(s,secs/2,'KeyW')
  near(s.vtolBlend,.5,.01)
  run(s,secs/2+2,'KeyW')
  near(s.vtolBlend,0)
  assert(!s.assisted&&-s.vel.z>s.frame.cruise)
  assert.equal(s.crashes,0)
  s.reset()
  assert.equal(s.vtolBlend,name==='jet'?0:1)
 })
}

test('the chase camera passes through vertical in either direction without a one-frame flip',()=>{
 for(const name of frames)for(const key of ['ArrowUp','ArrowDown']){
  const s=fresh(name,{level:0})
  s.pos.y=275
  let last=aim(s).rot,inverted=false
  const framesToCheck=name==='transport'?432:360
  for(let i=0;i<framesToCheck;i++){
   run(s,tick,key)
   const next=aim(s).rot
   const limit=Math.abs(Math.cos(s.pitch))<.05?.05:.18
   assert(next.angleTo(last)<limit,name+' camera jumped at '+s.time)
   inverted ||= Math.cos(s.bank)<-.95
   last=next
  }
  assert(inverted&&s.crashes===0)
 }
})

const tracking={startHeight:45,loadouts:{scout:['mg762','ground']}}
function lockFixture(notify){
 const s=fresh('scout',{sink:0,level:0,...tracking},0,0,notify)
 s.targets=[s.targets[0]]
 s.pos.z=s.targets[0].pos.z+200
 s.setSlot(1);s.pitch=-.201
 return s
}
test('lock requires continuous sight within acquisition range, independently of flight range',()=>{
 const events=[],s=lockFixture(e=>events.push(e)),target=s.targets[0]
 s.opt.rangeScale=50;s.pos.z+=100
 const distance=target.pos.distanceTo(s.pos)
 assert(distance>s.profile.lock&&distance<s.profile.range)
 assert.equal(targetAt(s,aim(s),true),target)
 run(s,1.2,'Fire')
 assert.equal(s.locked,null);assert.equal(s.shots,0)
 s.pos.z-=100
 run(s,.5,'Fire')
 assert(s.lockTime>0&&s.lockTime<1&&s.shots===0)
 s.blocked=()=>true
 run(s,tick)
 assert.equal(s.locked,null);assert.equal(s.lockTime,0)
 s.blocked=null
 run(s,.6)
 assert(s.lockTime<1)
 run(s,.5)
 assert.equal(s.locked,target);assert.equal(s.lockTime,1)
 assert.equal(events.filter(e=>e==='acquired').length,1)
 // Recheck distance on release even before the next simulation tick.
 s.pos.z+=100
 s.fire()
 assert.equal(s.shots,0)
 s.setSlot(0)
 assert.equal(s.locked,null);assert.equal(s.lockTime,0)
})

test('a released tracking pulse follows a moving mark after the sight changes',()=>{
 const events=[],s=lockFixture(e=>events.push(e)),target=s.targets[0]
 target.dx=44
 run(s,lockSeconds)
 assert.equal(s.lockTime,1)
 const start=target.pos.clone()
 s.fire()
 assert.equal(s.pulses.length,1);assert.equal(s.pulses[0].target,target)
 assert.equal(s.lockTime,1);assert.equal(s.locked,target)
 s.setSlot(0);s.yaw=Math.PI
 assert.equal(s.lockTime,0);assert.equal(s.locked,null)
 run(s,.8)
 assert.equal(s.hits,0);assert.equal(s.score,0)
 run(s,1.3)
 assert(target.pos.distanceTo(start)>7)
 assert.equal(s.hits,1);assert.equal(s.kills,1);assert.equal(s.score,500)
 assert.deepEqual(events.filter(e=>e!=='message'),['acquired','pulse','hit','destroy'])
})

test('tracking expires without scoring when its mark moves beyond the flight limit',()=>{
 const s=run(lockFixture(),lockSeconds)
 s.fire()
 const o=s.pulses[0]
 o.target.pos.z=-650
 for(let i=0;i<800&&s.pulses.length;i++)s.advanceShots(tick)
 assert.equal(s.pulses.length,0);assert.equal(s.hits,0)
 near(o.travel,o.p.range)
})

test('downward curvature, speed, and distance scales use the settings at release',()=>{
 function sample(dropScale,travelScale){
  const s=fresh('scout',{dropScale,travelScale,rangeScale:75})
  s.targets=[];s.setSlot(1);s.pos.y=300;s.fire()
  const shot=s.pulses[0],start=shot.pos.clone()
  // Pause edits should apply to later shots and leave this one unchanged.
  s.opt.dropScale=0;s.opt.travelScale=100;s.opt.rangeScale=150
  for(let j=0;j<60;j++)s.advanceShots(tick)
  near(shot.time,.5);near(shot.p.range*2,s.profile.range,1)
  const drop=start.y+shot.dir.y*shot.travel-shot.pos.y
  near(drop,.5*shot.p.drop*.5**2)
  return {drop,travel:shot.travel}
 }
 const a=sample(100,100),b=sample(200,50),c=sample(0,150)
 assert(a.drop>0);near(b.drop,2*a.drop);near(c.drop,0)
 near(b.travel,a.travel*.5);near(c.travel,a.travel*1.5)
})

for(const slot of [0,1]){
 test('slot '+slot+' cannot score beyond range, even on the last partial tick',()=>{
  for(const offset of [-12,12]){
   const s=fresh('scout',{rangeScale:50,dropScale:0})
   s.targets=[s.targets[0]];s.pos.y=250;s.setSlot(slot);s.fire()
   const o=s.pulses[0]
   s.targets[0].pos.copy(o.pos).addScaledVector(o.dir,o.p.range+offset)
   for(let i=0;i<300&&s.pulses.length;i++)s.advanceShots(tick)
   assert.equal(s.pulses.length,0)
   assert.equal(s.hits,Number(offset<0))
   if(offset>0)near(o.travel,o.p.range)
  }
 })
 test('slot '+slot+' forecast and actual landing agree within one simulation tick',()=>{
  let landing
  const s=fresh('scout',{startHeight:70},0,0,(e,p)=>{if(e==='dust')landing=p})
  s.targets=[];s.setSlot(slot);s.pitch=-.15
  const estimate=prediction(s,aim(s))
  assert(estimate&&estimate.distance<s.profile.range)
  s.fire()
  for(let i=0;i<400&&!landing;i++)run(s,tick)
  assert(landing)
  near(s.time,estimate.seconds,tick+.001)
  assert(landing.distanceTo(estimate.pos)<s.profile.speed*tick+.3)
 })
}

test('only locking variants warn, all queue once and use the selected wave pace',t=>{
 for(const type of [1,2,3,4,5,6,7]){
  const events=[],s=fresh('scout',{startHeight:70,waveScale:120,wavePace:50},1,type,e=>events.push(e))
  s.time=openingSeconds
  run(s,3.3,'Space')
  const spawned=[...s.threats],spec=incoming[type]
  assert.deepEqual(events,spec.lock?['warning','wave']:['wave'])
  assert.equal(spawned.length,type===3?2:1)
  if(type===3)assert(spawned[0].traveled>0&&spawned[1].traveled===0)
  // Wait for both members of a pair to leave and for the radar cue to
  // appear. A premature X would cancel a pending member or block a cue.
  if(spec.lock||spec.terminal){
   for(let i=0;i<6*120&&spawned[0].pos.distanceTo(s.pos)>=85;i++)run(s,tick,'Space')
   if(spec.terminal)assert(spawned[0].radarCue)
  }
  assert(spawned.every(o=>o.started))
  // Pin a clean pass. Other random turns can still intersect the hull.
  const random=t.mock.method(Math,'random',()=>.5)
  assert(s.special())
  random.mock.restore()
  if(!spec.lock&&!spec.terminal){
   // These two exercises keep playing through X. Move the player to
   // exercise the same fly-by, score, and removal checks.
   run(s,.36,'KeyE','KeyW');run(s,4.3,'KeyW')
  }
  s.next=Infinity
  for(let frame=0;frame<20*120&&s.threats.length;frame++)run(s,tick,'Space')
  for(const o of spawned){
   near(o.duration,spec.seconds/1.2)
   assert.equal(o.diverted,!!(spec.lock||spec.terminal))
   assert(o.traveled>spec.span&&o.passed)
  }
  assert.equal(s.threats.length,0)
  assert.equal(s.damage,0);assert.equal(s.dodges,spawned.length)
 }
})

test('manual reset removes pending shots, contacts and lock state without a delayed score',()=>{
 const s=fresh('scout',{level:0,sink:0,...tracking,startRange:200},2,3)
 s.time=openingSeconds
 s.pitch=-.201;s.setSlot(1);run(s,lockSeconds);s.fire();s.launchWave()
 run(s,.25)
 assert(s.threats.length===2&&s.pulses.length===1&&s.lockTime>0)
 assert(s.recharge[1]>0)
 s.reset()
 assert.equal(s.locked,null);assert.equal(s.lockTime,0)
 assert.deepEqual(s.recharge,[0,0])
 assert.equal(s.pulses.length,0);assert.equal(s.threats.length,0)
 run(s,2.5,'Space')
 assert.equal(s.hits,0);assert.equal(s.dodges,0);assert.equal(s.score,0)
})

test('saved controls retain each airframe, validate scale boundaries and render calibrated panels',()=>{
 const values={rangeScale:50,travelScale:150,dropScale:0,waveScale:75,showArc:false}
 for(const airframe of frames){
  const opt=optionsFrom(JSON.parse(JSON.stringify({...values,airframe})))
  assert.deepEqual(opt,{...defaults,...values,airframe})
  const settings=new Settings(null,opt,makeBindings(),()=>true)
  for(const tab of ['flight','sensitivity','ballistics']){
   settings.tab=tab
   const markup=settings.html(true)
   assert(!/NaN|undefined/.test(markup))
   assert(markup.includes(tab==='ballistics'&&airframe!=='transport'?'300 m':craft[airframe].name))
  }
 }
 const corrupt={rangeScale:49,travelScale:151,dropScale:-1,waveScale:'100',showArc:1}
 for(const airframe of ['__proto__','toString',['jet'],null]){
  assert.deepEqual(optionsFrom({...corrupt,airframe}),defaults)
 }
})
test('configured restart distance and lock distance are independent',()=>{
 for(const startRange of [200,300,350,500,700,850]){
  const s=fresh('scout',{...tracking,startRange,lockLimit:350})
  const t=s.targets[0]
  near(s.pos.z-t.pos.z,startRange)
  s.setSlot(1)
  near(s.profile.lock,250)
  s.opt.rangeScale=150
  near(s.profile.lock,250)
  s.opt.startRange=200
  t.respawn=3;t.hp=0
  s.reset()
  near(s.pos.z-t.pos.z,200)
  assert(t.hp===40&&t.respawn===0)
 }
 const j=fresh('heavy',optionsFrom({airframe:'heavy',loadouts:{heavy:['vehicle','airMissile']},lockLimit:450}));j.setSlot(1)
 near(j.profile.lock,450)
 j.opt.feel.heavy.airMissile.lockDistance=700;j.opt.rangeScale=50
 near(j.profile.lock,j.profile.range)
})
test('the on-screen contact cue respects curvature at the first parked vehicle',()=>{
 const s=fresh('scout',{startHeight:70})
 s.pitch=-.201
 assert.equal(arcTarget(s,aim(s)),s.targets[0])
 s.setSlot(1)
 assert.equal(arcTarget(s,aim(s)),null)
 s.opt.dropScale=0
 assert.equal(arcTarget(s,aim(s)),s.targets[0])
})
test('a flare-assisted pass counts separately and never teleports the aircraft',()=>{
 const s=fresh('scout',{},1,1)
 s.time=openingSeconds
 run(s,3.2+incoming[1].seconds-.4,'Space')
 const before=s.pos.clone(),velocity=s.vel.clone()
 s.special()
 assert.deepEqual(before,s.pos);assert.deepEqual(velocity,s.vel)
 run(s,1.45,'Space')
 assert.equal(s.shields,0)
 assert.equal(s.threats.length,1)
 for(let i=0;i<1200&&s.threats.length;i++)run(s,tick,'Space')
 assert.equal(s.shields,1);assert.equal(s.dodges,1);assert.equal(s.damage,0)
})
