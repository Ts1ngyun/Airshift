import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,aim,targetAt,defaults,presets,ground,river,floorAt} from '../src/flight.js'
import {incoming,openingSeconds} from '../src/tuning.js'

const fresh=(mode=0,d=1,v=0,opt={})=>new Flight(mode,d,v,{...defaults,scoring:'classic',...opt})
const input=(...keys)=>({key:k=>Number(keys.includes(k)),dx:0,dy:0,lift:0,pitch:0,roll:0,yaw:0})
function run(s,t,...keys){
 const k=input(...keys)
 for(let i=0;i<Math.round(t*120);i++)s.step(1/120,k)
}
test('first render at zero delta keeps a finite position',()=>{
 const s=fresh()
 s.step(0,input())
 assert.deepEqual(s.pos.toArray(),[0,404,355])
 run(s,1)
 assert(Number.isFinite(s.pos.y)&&s.pos.y<404)
})
test('pitch onto the first target in either camera and at full zoom',()=>{
 for(const level of [0,1,2])for(const pilot of [false,true])for(const zoom of [0,1]){
  const s=fresh(0,level,0,{startHeight:70})
  s.pilot=pilot;s.zoom=zoom
  assert.equal(targetAt(s,aim(s)),null)
  s.pitch=-.201
  assert.equal(targetAt(s,aim(s))?.i,0)
  run(s,.39,'Fire',zoom?'Zoom':'')
  assert.equal(s.score,0);assert.equal(s.shots,4);assert.equal(s.hits,0)
  run(s,.55)
  assert.equal(s.score,500);assert.equal(s.kills,1);assert.equal(s.accuracy,100)
  run(s,8);assert.equal(s.targets[0].hp,40)
 }
})
test('a blocked target or a miss cannot be scored',()=>{
 const s=fresh(0,1,0,{startHeight:70});s.pitch=-.201
 assert.equal(targetAt(s,aim(s)),s.targets[0])
 s.blocked=()=>true;run(s,1,'Fire')
 assert.equal(s.hits,0);assert(s.shots>=9)
 s.blocked=null;s.yaw=-2;run(s,.25,'Fire')
 assert.equal(s.hits,0)
})
test('first target starts patrolling after a standard-mode respawn',()=>{
 const s=fresh(0,1,0,{startHeight:70})
 s.pitch=-.201
 run(s,.39,'Fire');run(s,8)
 assert(s.targets[0].respawn<=0&&Math.abs(s.targets[0].pos.x)>30)
})
test('manual keeps bank, assisted mode recovers, space levels both',()=>{
 for(const name of ['stable','manual']){
  const s=fresh(0,1,0,presets[name])
  run(s,.4,'KeyE');run(s,1.8)
  assert(name==='manual'?s.bank>.6:s.bank<.04)
  run(s,1.4,'Space');assert(Math.abs(s.bank)<.005)
 }
})
test('pitch drives forward flight, inertia persists, brake restores hover',()=>{
 const s=fresh()
 run(s,.32,'ArrowUp','KeyW');run(s,.75,'KeyW')
 assert(s.vel.z< -8);assert(s.pos.z<352)
 run(s,2,'Space')
 assert(s.vel.length()<.1&&Math.abs(s.pitch)<.001)
 const h=s.pos.y
 run(s,1,'KeyW');assert(s.pos.y>h+2)
 run(s,1.5,'KeyS');assert(s.pos.y<h-2)
})
test('mouse axis, inverse pitch and sensitivity are applied',()=>{
 const a=fresh(0,1,0,{axis:'yaw',reverse:false}),b=fresh(0,1,0,{axis:'roll'}),c=fresh(0,1,0,{axis:'yaw',sensitivity:50})
 for(const s of [a,b,c]){
  for(let j=0;j<12;j++)s.step(1/120,{...input(),dx:4,dy:3})
 }
 assert(a.yaw>b.yaw&&b.bank>a.bank);assert(a.pitch<0&&b.pitch>0);assert(c.yaw<a.yaw)
})
test('assisted tilt, turn, brake and reset keep flight inside the valley',()=>{
 const s=fresh(0,1,0,{startHeight:70,autoCorrect:true})
 run(s,.6,'KeyD','KeyE');assert(s.yaw>0&&s.bank>0)
 run(s,10,'KeyW','ShiftLeft');assert(s.pos.y-floorAt(s.pos.x,s.pos.z)<=s.frame.ceiling)
 s.reset();assert.equal(s.time>10,true);assert.equal(s.pos.y,74)
 run(s,4,'KeyS');assert(s.crashes===1)
 assert(ground(river(-300),-300)<0)
})
for(const difficulty of [0,1,2])for(const variant of [1,2,3,4,5,6,7,8,9]){
 test('stationary contact and scored fly-by '+difficulty+'/'+variant,t=>{
  const opt={startHeight:70,wavePace:50}
  const idle=fresh(1,difficulty,variant,opt)
  idle.time=openingSeconds
  run(idle,12,'Fire','Space')
  assert(idle.damage>=1&&idle.energy<100)
  assert.equal(idle.shots,0)
  const active=fresh(1,difficulty,variant,opt)
  active.time=openingSeconds
  const spec=incoming[variant],guided=!!(spec.lock||spec.terminal)
  if(guided){
   for(let i=0;i<12*120;i++){
    if(active.threats[0]?.pos.distanceTo(active.pos)<85)break
    active.step(1/120,input('Space'))
   }
   assert(active.threats.length&&active.threats.every(o=>o.started))
   if(spec.terminal)assert(active.threats[0].radarCue)
   // Fix only the random turn for this successful fly-by. A different
   // turn may intersect the player and correctly register damage.
   const random=t.mock.method(Math,'random',()=>.5)
   assert(active.special())
   random.mock.restore()
  }else{
   // X alone has no effect on these two animations without a lock.
   const stationary=fresh(1,difficulty,variant,opt)
   stationary.time=openingSeconds
   for(const s of [stationary,active]){
    run(s,3.3,'Space')
    assert(s.threats[0].started)
    assert(s.special())
    assert(!s.threats[0].diverted)
   }
   run(stationary,8.7,'Space')
   assert.equal(stationary.damage,idle.damage)
   assert.equal(stationary.energy,idle.energy)
   run(active,.36,'KeyE','KeyW');run(active,4.3,'KeyW')
  }
  // Finish only this wave. A slow, missed object can still be visible
  // when a second wave would otherwise start.
  active.next=Infinity
  for(let i=0;i<2400&&active.threats.length;i++)active.step(1/120,input('Space'))
  assert.equal(active.threats.length,0)
  assert.equal(active.damage,0);assert.equal(active.dodges,variant===3?2:1)
  assert.equal(active.shields,guided?active.dodges:0)
  assert.equal(active.score,active.dodges*250)
 })
}
test('flight alone can avoid a wave and flare has a cooldown',()=>{
 const s=fresh(1,1,2,{startHeight:70})
 s.time=openingSeconds
 run(s,3.6);run(s,.36,'KeyE','KeyW');run(s,3.14,'KeyW')
 assert.equal(s.dodges,0);assert(s.threats[0].passed)
 for(let i=0;i<1200&&!s.dodges;i++)s.step(1/120,input('Space'))
 assert.equal(s.dodges,1);assert.equal(s.damage,0);assert.equal(s.crashes,0)
 s.special();const speed=s.vel.x;s.special();assert.equal(s.vel.x,speed)
})
test('mixed waves use the nearest AA card at eligible altitude and timed rounds end',()=>{
 const s=fresh(2,1,0,{startHeight:70});const waves=[]
 s.aaTime=s.roadTime=Infinity
 s.pitch=-.201
 s.event=(name,n)=>{if(name==='wave')waves.push(n)}
 run(s,.4,'Fire')
 for(let i=0;i<120*120;i++){
  if(s.death)assert(s.returnToBattle())
  s.step(1/120,input('Space'))
 }
 assert.deepEqual(waves.slice(0,9),[1,2,s.aa[0].secondary,4,s.aa[0].secondary,6,7,8,9]);assert(s.ended&&s.damage>0&&s.kills===1)
 const loop=fresh(0,1,0,{duration:0});run(loop,320);assert(!loop.ended)
})
