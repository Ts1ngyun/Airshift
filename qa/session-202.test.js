import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,floorAt,vec} from '../src/flight.js'
import {optionsFrom,quickPanel} from '../src/settings.js'
import {exercise,presets,choices} from '../src/exercise.js'
import {queueWave,advanceWave} from '../src/arcade.js'
import {incoming,showsAlert} from '../src/tuning.js'
import {alertList} from '../src/alert-state.js'
import {recording} from '../src/recordings.js'

const fresh=(options={})=>new Flight(2,1,0,{...defaults,startHeight:135,exercise:exercise([1,2]),...options})
test('upright rotorcraft retain lift through +15 degrees while the hovering jet keeps its original pitch response',()=>{
 for(const airframe of ['jet','transport','scout','heavy']){
  for(const pitch of [-.5,-Math.PI/12,-.001,0,.001,Math.PI/12,Math.PI/9,.5]){
   const s=fresh({airframe})
   Object.assign(s,{pitch,vertical:true,vtolBlend:1})
   s.vel.set(0,0,0)
   const y=s.pos.y
   for(let i=0;i<120;i++)s.fly(1/120,{key:k=>Number(k==='KeyW'),lift:0})
   const climbs=airframe==='jet'?pitch<=0:pitch<=Math.PI/12
   assert.equal(Math.sign(s.pos.y-y),climbs?1:-1,airframe+' '+pitch)
  }
 }
})
test('strength and FOV are bounded, persisted and accessible for transport',()=>{
 const settings=optionsFrom({lockStrength:145,fov:102})
 assert.equal(settings.lockStrength,145);assert.equal(settings.fov,102)
 const html=quickPanel(settings,false)
 assert(html.includes('id="lockStrength"')&&html.includes('id="fov"'))
 assert.equal(optionsFrom({lockStrength:999}).lockStrength,100)
 assert.equal(optionsFrom({fov:0}).fov,65)
})
test('custom presets include laser by itself and distinguish the two AA options',()=>{
 assert.equal(choices.length,12)
 assert.deepEqual(presets[1][1],[1,2,3,5,6,'aa','laser'])
 assert.deepEqual(presets[2][1],[1,2,6,'laser'])
 const s=fresh({exercise:exercise(['laser'])})
 s.time=8;s.laser.pos.copy(s.pos).add(vec(50,-50,0))
 assert.equal(s.waveType,0)
 assert.equal(alertList(s)[0].stage,'laser')
 s.special();assert.deepEqual(alertList(s),[])
})
test('arcade lock slider changes next animation only and preserves the default speed order',()=>{
 const drift=strength=>{
  const s=fresh({lockStrength:strength});s.time=6
  assert(queueWave(s,1,0,floorAt))
  advanceWave(s,.01,floorAt)
  const first=s.threats[0]
  s.opt.lockStrength=100;s.pos.x+=20
  advanceWave(s,.25,floorAt)
  return first.cursor.distanceTo(s.pos)
 }
 assert(drift(150)<drift(50))
 assert(incoming[1].span/incoming[1].seconds<incoming[3].span/incoming[3].seconds)
})
test('X clears own progress and all current alerts without removing moving objects',()=>{
 const s=fresh();s.time=6
 assert(queueWave(s,1,0,floorAt))
 advanceWave(s,.02,floorAt)
 const o=s.threats[0]
 s.lockTime=1;s.locked=s.targets[0]
 assert(s.special()&&s.threats.includes(o))
 assert.equal(s.locked,null);assert.equal(s.lockTime,0)
 assert.deepEqual(alertList(s),[])
 s.phase=0;assert(!showsAlert(o))
})
test('new short mixed samples have headroom, fades and distinct lengths',()=>{
 const ctx={createBuffer:(_,n,hz)=>{const pcm=new Float32Array(n);return {duration:n/hz,getChannelData:()=>pcm}}}
 const [a,b]=['hit','destroy'].map(id=>{
  const {buffer}=recording(ctx,id),x=buffer.getChannelData()
  assert(x.some(n=>Math.abs(n)>.35))
  assert(x.every(n=>Math.abs(n)<1))
  assert(x[0]===0&&x.at(-1)===0)
  return buffer
 })
 assert(a.duration<b.duration)
})
