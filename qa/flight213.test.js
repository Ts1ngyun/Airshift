import test from 'node:test'
import assert from 'node:assert/strict'
import {initialKeys,keyScheme,flightAction,authorBindings,makeBindings} from '../src/bindings.js'
import {mediaId,mediaDuration,recording} from '../src/recordings.js'
import media from '../assets/audio/alerts213.json' with {type:'json'}
import seats from '../assets/seats213.json' with {type:'json'}
import {incomingModels,playerModels} from '../src/projectile-models.js'
import {roundGeometry,roundFor} from '../src/rounds.js'
import {pilotOptions} from '../src/settings.js'

test('fresh PC pilot gets keyboard pitch and independent boost with old and author bindings preserved',()=>{
 const b=initialKeys()
 assert.equal(keyScheme(b),'pc213')
 for(const frame of ['scout','heavy','transport','jet']){
  for(const [key,action] of Object.entries({ShiftLeft:'ArrowDown',ControlLeft:'ArrowUp',Space:'Space',ShiftRight:'ShiftLeft',KeyC:'KeyV',KeyZ:'KeyZ',KeyX:'Flare',KeyG:'Repair',KeyA:'KeyA',KeyD:'KeyD'}))
   assert.equal(flightAction(b,key,frame),action)
 }
 const physical=Object.values(b).flat().filter(Boolean)
 assert.equal(new Set(physical).size,physical.length)
 for(const keys of [b,authorBindings(),makeBindings()])assert.deepEqual(initialKeys(structuredClone(keys)),keys)
})
test('nine media samples decode to the declared frame count, with independent attack and lock loops',()=>{
 const ctx={createBuffer(ch,n,hz){
  const pcm=new Float32Array(n)
  return {duration:n/hz,getChannelData:()=>pcm}
 }}
 const ids=new Set()
 for(const bank of ['client','alternate']){
  for(const stage of ['incoming','locked','pending','laserHeld','seek','ready']){
   const id=mediaId(stage,bank),m=media[id],clip=recording(ctx,stage,bank)
   ids.add(id)
   assert.equal(clip.buffer.duration,mediaDuration(stage,bank))
   const a=clip.buffer.getChannelData(0)
   assert.equal(a.length,m.n)
   assert.equal(a[0],0);assert.equal(a.at(-1),0)
   assert(a.some(x=>Math.abs(x)>.4))
   assert(a.every(x=>Math.abs(x)<.94))
  }
 }
 assert.equal(ids.size,9)
 assert.deepEqual(['pending','locked','incoming'].map(s=>mediaId(s,'client')),[875881470,426771474,65960749])
 assert.equal(mediaId('pending','recorded'),null)
})
test('attack seat and native sprites are offline and all seven display meshes use a common longitudinal scale',()=>{
 assert.equal(seats.heavy.reduce((n,p)=>n+p.faces,0),35345)
 for(const v of Object.values({...seats.screens,...seats.surface,...seats.sprites}))
  assert.equal(Buffer.from(v,'base64').toString('ascii',8,12),'WEBP')
 for(const id of ['at4','stinger','javelin','wire','rocket','howitzer','shell']){
  const g=roundGeometry(id)
  g.computeBoundingBox()
  assert.equal(g.boundingBox.min.y,-1)
  assert.equal(g.boundingBox.max.y,0)
  assert.equal(g.index.count%3,0)
  assert(g.getAttribute('normal').array.every(Number.isFinite))
 }
 const opt=pilotOptions()
 assert.equal(roundFor(incomingModels.drift,opt),roundGeometry('stinger'))
 assert.equal(roundFor(playerModels.wire,opt),roundGeometry('wire'))
 assert.equal(roundFor(playerModels.wire,{...opt,modelDetail:'low'}),null)
 assert.equal(roundFor(incomingModels.low,opt),null)
})
