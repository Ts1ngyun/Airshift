import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,shotLine,vec} from '../src/flight.js'
import {incoming,equipment,inRadarPatch,showsAlert} from '../src/tuning.js'
import {advanceWave,queueWave,touchesHull} from '../src/arcade.js'
import {Sounds} from '../src/audio.js'
import {samples} from '../assets/audio/samples.js'

const floor=()=>0,dt=1/120
function scene(type,airframe='scout'){
 const s=new Flight(1,1,type,{...defaults,airframe,startHeight:120})
 s.time=6;s.invulnerable=0
 assert(queueWave(s,type,0,floor))
 advanceWave(s,dt,floor)
 return {s,o:s.threats[0]}
}
test('game radar ignores side markers even inside the final circle, on player and both incoming cards',()=>{
 const axis=vec(0,0,-1)
 for(const a of [14,16,90,170]){
  const turn=axis.clone().applyAxisAngle(vec(0,1,0),a*Math.PI/180)
  assert.equal(inRadarPatch(turn,axis),a<15)
  for(const type of [5,8]){
   const {s,o}=scene(type)
   o.dir.copy(axis)
   o.pos.copy(s.pos).addScaledVector(turn,-85).addScaledVector(axis,-dt*o.speed)
   advanceWave(s,dt,floor)
   assert.equal(showsAlert(o),a<15)
   if(a>=15)assert(o.dir.distanceTo(axis)<1e-9)
  }
  const player=new Flight(0,1,0,{...defaults,airframe:'jet',loadouts:{jet:['','jetRadar']}})
  player.setSlot(1)
  const target=player.targets.find(t=>t.airframe)
  player.targets=[target]
  player.fire()
  const pulse=player.pulses[0]
  pulse.dir.copy(axis)
  target.pos.copy(pulse.pos).addScaledVector(turn,85)
  player.advanceShots(dt)
  assert.equal(pulse.target===target,a<15)
 }
})
test('the flare bend plays once and then coasts even after the pilot and the original marker move',()=>{
 const {s,o}=scene(1)
 const original=o.dir.clone()
 assert(s.special())
 assert(o.bend)
 const exit=o.bend.exit.clone()
 let previous=0
 for(let i=0;i<20;i++){
  s.pos.x+=2
  advanceWave(s,dt,floor)
  const tilt=original.angleTo(o.dir)
  assert(tilt>=previous-1e-8)
  previous=tilt
 }
 assert(previous>.1&&!o.bend)
 assert(o.dir.distanceTo(exit)<1e-8)
 assert(!showsAlert(o))
 s.phase=0
 const start=o.pos.clone()
 for(let i=0;i<60;i++)advanceWave(s,dt,floor)
 assert(start.addScaledVector(exit,.5*o.speed).distanceTo(o.pos)<1e-7)
 assert(o.diverted&&!showsAlert(o))
})
test('a gentle hover tilt still carries the large transport marker, a steep tilt only releases the animation',()=>{
 for(const angle of [.86,1.45]){
  const {s,o}=scene(1,'transport')
  s.bank=angle
  s.pos.x+=15
  advanceWave(s,dt,floor)
  assert.equal(o.cursor.equals(s.pos),angle<1)
  assert.equal(!!o.tilted,angle>1)
  // Being stationary in the overlap still awards a hit at either attitude.
  s.pos.x-=15
  for(let i=0;i<400&&s.threats.length;i++)advanceWave(s,dt,floor)
  assert.equal(s.damage,1)
 }
})
test('model bounds update with the scout and transport body art but omit the rotating discs',()=>{
 const s=new Flight(0,1,0,defaults)
 for(const [airframe,x,y,z,expected] of [
  ['scout',1.1,0,0,true],['scout',1.34,0,0,false],
  ['transport',2.7,0,0,true],['transport',10,2,0,true],['transport',15,3,0,false]
 ]){
  s.airframe=airframe
  const point=s.pos.clone().add(vec(x,y,z))
  assert.equal(touchesHull(s,point,point),expected)
 }
})
test('all unguided player slots vary around a stable reticle and settle after a pause',t=>{
 let phase=0
 t.mock.method(Math,'random',()=>((phase+=.33)%1))
 for(const [airframe,id,slot] of [['scout','mg762',0],['scout','cannon20',0],['scout','infantry',1],
   ['heavy','vehicle',0],['jet','cannon25',0],['jet','cannon30',0],['jet','rocket70',1]]){
  const ids=[];ids[slot]=id
  const s=new Flight(0,1,0,{...defaults,airframe,loadouts:{[airframe]:ids}})
  s.setSlot(slot)
  const axis=shotLine(s).dir
  assert.equal(s.profile.id,id)
  for(let i=0;i<6;i++){
   s.fire()
   const pulse=s.pulses.at(-1)
   const distance=axis.distanceTo(pulse.dir)
   assert(distance>0&&distance<equipment[id].spread)
   if(i===0||i===5)assert(distance<=equipment[id].spread*.1)
   if(i===3)assert(distance>equipment[id].spread*.1)
   assert.equal(s.pulses.length,i+1)
   assert(shotLine(s).dir.equals(axis))
   s.time+=s.profile.interval+(i===4?1:0)
   s.fired=s.recharge[slot]=0
  }
 }
 for(const id of ['wire','airMissile','ground','jetRadar'])assert(!equipment[id].spread)
 assert(equipment.cannon25.speed>680&&equipment.cannon25.interval<.105)
 assert(equipment.cannon30.speed<620&&equipment.cannon30.interval>.165)
})
test('the effects palette leaves recorded clips alone, reuses buffers and avoids repetitive identical playback',()=>{
 const audio=new Sounds(),heard=[]
 audio.ctx={
  createBuffer:(_,n,rate)=>{const x=new Float32Array(n);return {duration:n/rate,getChannelData:()=>x}},
  createBufferSource:()=>({playbackRate:{value:1}}),
  createGain:()=>({gain:{}})
 }
 audio.startVoice=(osc,amp,_,d)=>{heard.push({osc,level:amp.gain.value,d});return {osc}}
 for(const id of Object.keys(equipment)){
  if(id==='rocket70')continue
  const start=heard.length
  for(let i=0;i<2;i++)audio.event('pulse',{id})
  assert.equal(heard.length,start+2)
  const [a,b]=heard.slice(-2)
  assert.equal(a.osc.buffer,b.osc.buffer)
  assert.notEqual(a.d,b.d)
  assert(a.level>0&&a.level<.5)
  const x=a.osc.buffer.getChannelData()
  assert.equal(Math.abs(x[0]),0)
  assert.equal(Math.abs(x.at(-1)),0)
  assert(x.every(n=>Number.isFinite(n)&&Math.abs(n)<.95))
  const rms=Math.sqrt(x.reduce((sum,n)=>sum+n*n,0)/x.length)
  assert(rms>.05&&rms<.35)
 }
 for(const id of ['hit','dust','burst','destroy','shift'])audio.event(id)
 assert.equal(audio.effects.size,15)
 assert.equal(audio.builtins.size,0)
 assert(Object.keys(samples).every(id=>!audio.effects.has(id)))
})
