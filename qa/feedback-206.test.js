import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene,PerspectiveCamera,Matrix4} from 'three'
import {contactEffects} from '../src/contact-fx.js'
import {accumulateContact} from '../src/contact-readout.js'
import {Flight,vec} from '../src/flight.js'
import {reportHTML} from '../src/debrief.js'
import {pilotOptions} from '../src/settings.js'
import {makeBindings,keyName} from '../src/bindings.js'
import {loadoutPanel} from '../src/loadout.js'
import {flightClips} from '../assets/audio/flight-clips.js'
import {recording} from '../src/recordings.js'
import {ringLayout,drawWarningRing} from '../src/warning-ring.js'
import {makeSupplyModels,supplyDisplayRange} from '../src/supply-models.js'
import {exercise} from '../src/exercise.js'
import {alertList} from '../src/alert-state.js'

function game(types=[],event){
 const o=pilotOptions({startHeight:180})
 o.exercise=exercise(types)
 return new Flight(2,1,0,o,event)
}
test('impact art is two bounded draws, independent of gameplay and reusable',()=>{
 const scene=new Scene()
 const pool=contactEffects(scene)
 const [spark,dust]=scene.children
 assert.equal(scene.children.length,2)
 const before=vec(12,80,-150)
 for(let i=0;i<800;i++)pool.play(['dust','hit','burst','evade','destroy'][i%5],before,12+i*.0001)
 pool.tick(12.13)
 assert.equal(spark.geometry.instanceCount,384)
 assert.equal(dust.geometry.instanceCount,104)
 assert.deepEqual(before.toArray(),[12,80,-150])
 for(const obj of scene.children){
  assert(obj.visible&&!obj.material.depthWrite&&obj.material.depthTest)
  assert.equal(obj.material.uniforms.clock.value,12.13)
  for(const a of ['launch','drift','config'])assert(obj.geometry.attributes[a].array.every(Number.isFinite))
 }
 pool.tick(15)
 assert(scene.children.every(o=>!o.visible&&o.geometry.instanceCount===0))
 pool.play('hit',before,1);pool.tick(1.1)
 assert(spark.visible&&dust.visible)
 pool.clear()
 assert.equal(scene.children.length,2)
 assert(scene.children.every(o=>!o.visible))
})
test('rapid clears retain badges and cap reported loss at previous durability',()=>{
 let a
 const s=game([],(name,_,s0)=>{if(['hit','destroy'].includes(name))a=accumulateContact(a,s,name)})
 for(let i=0;i<3;i++){
  const t=s.targets[i]
  t.hp=1
  s.registerHit(t,{p:s.profile})
  s.time+=.31
 }
 assert.equal(a.hits,3);assert.equal(a.clears,3)
 assert.equal(a.score,s.score)
 assert.equal(a.loss,3);assert.equal(s.lastHit.loss,1)
 s.time+=2
 const t=s.targets[4]
 s.registerHit(t,{p:s.profile})
 assert.equal(a.hits,1);assert.equal(a.clears,0);assert.equal(a.score,0)
 assert.equal(a.loss,s.lastHit.loss)
})
test('only the fatal event selects the picture, with AA taking priority',()=>{
 for(const [kind,lock,name] of [['aa',true,'aaqu.jpg'],['aa',false,'aaqu.jpg'],['ground',true,'ddlx.png'],
  ['jet',true,'ddlx.png'],['tank',false,''],[null,false,'']]){
  const s=game()
  s.time=8;s.invulnerable=0
  s.damagePlayer(35,{kind:'aa'},'AA','第一条')
  s.time=9;s.invulnerable=0
  if(kind)s.damagePlayer(200,{kind},'游戏事件','第二条',lock)
  else s.crash('撞击地形')
  const doc=reportHTML(s.death)
  assert.equal(s.death.total,100)
  assert.equal(s.death.entries.at(-1).value,65)
  if(name)assert(doc.includes('assets/debrief/'+name));else assert(!doc.includes('lossPicture'))
  assert(s.returnToBattle());assert(!s.returnToBattle())
  assert.equal(s.energy,100);assert.equal(s.reports.length,1)
  assert.equal(reportHTML(s.reports[0]),doc)
 }
})
test('the captured loadout uses distinct pictograms and actual utility bindings',()=>{
 const keys=makeBindings()
 keys.Repair=['KeyJ',''];keys.Flare=['KeyN','']
 for(const frame of ['scout','heavy','jet']){
  const html=loadoutPanel(pilotOptions({airframe:frame}),id=>keyName(keys[id][0]))
  assert.match(html,/<kbd>J<\/kbd>/);assert.match(html,/<kbd>N<\/kbd>/)
  assert.equal(html.match(/aria-pressed="true"/g).length,2)
  const paths=[...html.matchAll(/fill-rule="evenodd" d="([^"]+)"/g)].map(m=>m[1])
  assert.equal(paths.length,html.match(/data-pick=/g).length+3)
  assert.equal(new Set(paths).size,paths.length)
 }
})
test('six updated game samples play at the trimmed length with no hard cut',()=>{
 const ctx={createBuffer:(channels,n,hz)=>{
  assert.equal(channels,1);assert.equal(hz,24000)
  const pcm=new Float32Array(n)
  return {duration:n/hz,getChannelData:()=>pcm}
 }}
 const clips={vehicle:.403,wire:.414,cannon20:.158,infantry:.279,cannon30:.088,rocket70:.216}
 for(const [id,duration] of Object.entries(clips)){
  const {buffer}=recording(ctx,id),x=buffer.getChannelData(0)
  assert.equal(buffer.duration,duration)
  assert.equal(x.at(-1),0);assert.equal(x[0],0)
  const peak=x.reduce((a,s)=>Math.max(Math.abs(s),a),0)
  assert.ok(peak>.87&&peak<.9)
  assert(Math.max(...x.slice(0,1200).map(Math.abs))>.10)
 }
 assert.equal(new Set(Object.values(flightClips)).size,Object.keys(flightClips).length)
})
test('both members of the same wave split only once they appear in flight',()=>{
 const s=game()
 const source={pos:s.pos.clone().add(vec(12,-22,-100))}
 const pair=[0,1].map(member=>({stage:'pending',pos:source.pos,object:{source,type:3,wave:7,member,started:false}}))
 const first=ringLayout(s,pair,1280,720)
 assert.equal(first.slots.length,1)
 assert.ok(Math.abs(first.radius-209)<1)
 const close=pair.map(o=>({...o,stage:'incoming',object:{...o.object,started:true}}))
 const {slots}=ringLayout(s,close,1280,720)
 assert.equal(slots.length,2)
 assert(slots[1].angle-slots[0].angle>.1)
 s.rear=true
 const rear=ringLayout(s,close,1280,720)
 assert(Math.abs(Math.abs(slots[0].bearing-rear.slots[0].bearing)-Math.PI)<.001)
})
test('wide warning text follows its priority and no type names appear by default',()=>{
 const s=game(),noop=()=>{}
 s.time=17
 for(const [stage,label] of [['laser','镭射锁定'],['pending','即将锁定'],['locked','锁定警告'],['incoming','导弹来袭']]){
  const labels=[]
  const ctx=new Proxy({},{get:(obj,p)=>obj[p]??noop})
  drawWarningRing(s,{ctx,w:1280,h:720,alerts:[{object:{type:1},stage,progress:.5,pos:vec(130,3,5)}],text:t=>labels.push(t),rect:noop,circle:noop})
  assert.deepEqual(labels,[label])
 }
 s.phase=1
 assert.deepEqual(alertList(s),[])
})
test('passing the close-up threshold hands the tiny world beacon to the HUD',()=>{
 const scene=new Scene(),models=makeSupplyModels(scene),s=game()
 const camera=new PerspectiveCamera(65,1,.3,5200),m=new Matrix4()
 const pos=s.supplySites[0]
 const scale=(n,cool)=>{
  s.pos.set(pos.x,pos.y,pos.z+n)
  camera.position.copy(s.pos);s.supplyCool=cool
  models.tick(s,camera)
  scene.children[0].getMatrixAt(0,m)
  return m.getMaxScaleOnAxis()
 }
 assert(scale(supplyDisplayRange+1,0)>0)
 assert.equal(scale(supplyDisplayRange-1,0),0)
 assert(scale(520,30)>0)
 assert.equal(scene.children[0].count,4)
 s.tutor=true;models.tick(s,camera)
 assert(!scene.children[0].visible)
})
