import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,variants,vec,floorAt} from '../src/flight.js'
import {touchesHull,rememberPose,advanceWave} from '../src/arcade.js'
import {incoming} from '../src/tuning.js'
import {Sounds} from '../src/audio.js'
import {alertBearing} from '../src/alert-hud.js'

const fresh=(type=1,opt={},notify,mode=1)=>Object.assign(new Flight(mode,1,type,{...defaults,scoring:'classic',startHeight:260,wavePace:50,...opt},notify),{time:5})
const dt=1/120
function run(s,seconds,...keys){
 const i={key:k=>Number(keys.includes(k)),dx:0,dy:0,pitch:0,roll:0,lift:0,yaw:0}
 for(let n=0;n<Math.round(seconds*120);n++)s.step(dt,i)
}
test('repair caps at full health, cooldown clock advances only in simulated seconds',()=>{
 const events=[],s=fresh(1,{},(e,n)=>events.push([e,n]),0)
 assert(!s.repair());assert.equal(s.repairCool,0)
 s.energy=8
 assert(s.repair());assert.equal(s.energy,8)
 assert.deepEqual(events.at(-1),['repair',35])
 run(s,1,'Space');assert(Math.abs(s.energy-25.5)<1e-8)
 run(s,18.99,'Space')
 assert(!s.repair());assert.equal(s.energy,43)
 run(s,dt,'Space')
 s.energy=91
 assert(s.repair());assert.equal(s.energy,91)
 assert.deepEqual(events.at(-1),['repair',9])
 assert.equal(s.repairCool,20)
 s.reset();assert.equal(s.repairCool,20)
})
test('X prevents new locks without cancelling collision damage for five seconds, independent 30 and 20 second timers survive reset',()=>{
 const s=fresh(2,{},undefined,0)
 s.energy=20;assert(s.special()&&s.repair())
 assert.equal(s.phase,5);assert.equal(s.cool,30)
 run(s,5-dt,'Space');assert(s.lockProtected);s.damagePlayer(10);assert.equal(s.energy,45)
 run(s,dt,'Space');assert(!s.lockProtected);run(s,.15,'Space');s.damagePlayer(10);assert.equal(s.energy,35)
 assert.equal(s.phase,0);assert(!s.special())
 s.reset();assert(Math.abs(s.cool-24.85)<.00001)
 run(s,14.85,'Space');assert.equal(s.repairCool,0);assert(!s.special())
 run(s,10,'Space');assert(s.special())
})
test('nine exercises share a red cue, laser countdown is two seconds',()=>{
 assert.deepEqual(variants,['混合','毒刺','镭射 AT4','防空导弹','标枪','AA 雷达导弹','AT4','步兵线控','F-45A 雷达导弹','空空导弹'])
 assert.deepEqual([...new Set(incoming.slice(1).map(item=>item.color))],['#ff4248'])
 const events=[],s=fresh(2,{},e=>events.push([e,s.time]))
 run(s,1.2,'Space')
 const o=s.threats[0]
 assert(!o.started&&Math.abs(o.delay-2)<1e-6)
 const origin=o.pos.clone()
 run(s,2-dt,'Space');assert.deepEqual(o.pos,origin);assert.equal(o.traveled,0)
 run(s,dt,'Space')
 assert(o.started&&o.traveled>0)
 assert.deepEqual(events.map(e=>e[0]),['warning','wave'])
 assert(Math.abs(events[1][1]-events[0][1]-2)<1e-6)
})
test('both pair members have independent start and contact times',()=>{
 const hits=[],s=fresh(3,{},name=>{if(name==='impact')hits.push(s.time)})
 run(s,3.4,'Space')
 assert(s.threats[0].started&&!s.threats[1].started)
 run(s,2.5,'Space')
 assert.equal(hits.length,2)
 assert(Math.abs(hits[1]-hits[0]-incoming[3].gap)<.04)
 assert.equal(s.energy,50)
})
test('hulls distinguish all four models, empty space, orientation and swept motion',()=>{
 for(const id of ['scout','heavy','transport','jet']){
  const s=fresh(1,{airframe:id})
  const point=(...xyz)=>s.pos.clone().add(vec(...xyz))
  assert(touchesHull(s,point(0,0,-18),point(0,0,16)))
  assert(!touchesHull(s,point(-12,5,0),point(12,5,0)))
  assert(!touchesHull(s,point(6,0,-6),point(6,0,-4)))
  assert.equal(touchesHull(s,point(4,-4,.75),point(4,4,.75)),id!=='scout')
  const centre=s.pos.clone()
  s.launchWave();s.pos.x-=12;rememberPose(s);s.pos.x+=24
  assert(touchesHull(s,centre,centre))
 }
 const jet=fresh(1,{airframe:'jet'})
 const a=jet.pos.clone().add(vec(5,.02,2))
 assert(touchesHull(jet,a,a))
 jet.bank=Math.PI/2;assert(!touchesHull(jet,a,a))
})
test('crossing centre plane alone neither removes the object nor awards a dodge',()=>{
 const s=fresh(6)
 s.launchWave();s.invulnerable=0
 run(s,1,'Space');s.pos.x+=10
 run(s,incoming[6].seconds-1+.04,'Space')
 const o=s.threats[0]
 assert(o.passed&&!o.diverted&&o.traveled>0)
 assert.equal(s.dodges,0);assert.equal(s.damage,0)
 run(s,.28,'Space')
 assert.equal(s.threats.length,1);assert.equal(s.score,0)
 run(s,.3,'Space')
 assert(s.threats.includes(o)&&o.traveled<incoming[6].range)
 const left=(incoming[6].range-o.traveled)/o.speed
 run(s,left+dt,'Space')
 assert.equal(o.traveled,incoming[6].range)
 assert.equal(s.threats.length,0);assert.equal(s.dodges,1);assert.equal(s.score,250)
})
test('a late swept overlap still counts before a fly-by clears the player',()=>{
 const s=fresh(1);s.invulnerable=0;s.launchWave()
 const o=s.threats[0]
 o.started=true;o.passed=true;o.pos.copy(s.pos).add(vec(-6,0,0));o.dir.set(1,0,0)
 advanceWave(s,.12,floorAt)
 assert.equal(s.damage,1);assert.equal(s.dodges,0)
})
test('direct animation curves down, ground and high arcs are distinct, loft holds through a turn',()=>{
 const sample=type=>{const s=fresh(type);s.launchWave();run(s,incoming[type].seconds*.5,'Space');return s}
 const drop=sample(6),arc=drop.threats[0]
 assert(arc.origin.y<10&&arc.pos.y>(drop.pos.y+arc.origin.y)/2&&arc.pos.y<drop.pos.y)
 const low=sample(5)
 assert(low.threats[0].pos.y<low.pos.y)
 for(const [type,expected] of [[1,0],[2,0],[4,1]]){
  const s=fresh(type);run(s,3.4,'Space');run(s,.4,'KeyE','KeyW');run(s,6.6,type===4?'Space':'KeyW')
  assert.equal(s.damage,expected,'card '+type)
 }
 const s=fresh(4);run(s,4,'Space');s.special();run(s,10,'Space')
 assert.equal(s.phase,0);assert.equal(s.damage,0);assert.equal(s.shields,1)
})
test('switching view flips warning bearings and stereo position and stops a cleared cue',()=>{
 const audio=new Sounds(),s=fresh(1),notes=[]
 // Keep this stereo fixture away from the sector boundary.
 s.castAngle=0
 audio.ctx={currentTime:0}
 audio.signal=(stage,pan)=>{
  notes.push({stage,pan})
  return {pan:{setTargetAtTime(value){notes.push({stage,pan:value})}}}
 }
 run(s,2,'Space')
 const o=s.threats[0]
 assert.equal(alertBearing(s,o.pos).label,'左前')
 audio.alerts(s);assert(notes.at(-1).pan<0)
 run(s,.5,'Space','Rear')
 assert.equal(alertBearing(s,o.pos).label,'右后')
 audio.alerts(s);assert(notes.at(-1).pan>0)
 run(s,.4,'Space')
 audio.alerts(s);assert.equal(notes.length,3)
 run(s,.4,'Space')
 audio.alerts(s);assert.equal(notes.length,4)
 o.passed=true;run(s,.5,'Space')
 audio.alerts(s);assert.equal(notes.length,4)
 assert.equal(audio.alertStage,null)
 run(s,(incoming[1].range-o.traveled)/o.speed+dt,'Space')
 audio.alerts(s);assert.equal(audio.alertStage,null);assert.equal(notes.length,4)
})
