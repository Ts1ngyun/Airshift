import test from 'node:test'
import assert from 'node:assert/strict'
import {Box3,Scene,Vector3} from 'three'
import {instanceFor} from '../src/local-model.js'
import {SourceModels} from '../src/source-models.js'
import {optionsFrom} from '../src/settings.js'
import {units} from '../src/units.js'
import fleet from '../assets/fleet.json' with {type:'json'}
const opt=optionsFrom({modelDetail:'viewer',quality:'low'})
test('all ten supplied vehicles are embedded independently of scenery quality',()=>{
 assert.equal(opt.modelDetail,'viewer')
 assert.equal(opt.quality,'low')
 assert.deepEqual(Object.keys(fleet.frames).sort(),Object.keys(units).sort())
 for(const id of Object.keys(units)){
  const {group,animate}=instanceFor(id,opt)
  assert.equal(group.name,'viewer:'+id)
  let faces=0
  for(const p of fleet.frames[id].parts){
   faces+=p.faces
   if(p.map>=0)assert.equal(Buffer.from(fleet.textures[p.map],'base64').toString('ascii',8,12),'WEBP')
  }
  assert.ok(faces>10000&&faces<=55000)
  animate({time:1,vtolBlend:1})
  const bounds=new Box3().setFromObject(group,true)
  const size=bounds.getSize(new Vector3())
  assert.ok(size.z>5&&size.z<30&&size.y>1&&size.x>2,id)
  if(!['scout','heavy','jet','transport'].includes(id)){
   assert.ok(Math.abs(bounds.min.y+(id==='aa'?4:2.35))<.001,id)
  }
 }
 assert.equal(instanceFor('dummy',opt),null)
})
test('animated viewer copies share vertex buffers but have independent poses',()=>{
 for(const [id,part,axis] of [['scout','tail','z'],['heavy','rotor','y'],['transport','pod1','x'],['jet','exhaust','x']]){
  const a=instanceFor(id,opt),b=instanceFor(id,opt)
  a.animate({time:1,vtolBlend:1})
  b.animate({time:0,vtolBlend:0})
  const mesh=a.group.getObjectByName(part),other=b.group.getObjectByName(part)
  assert.notEqual(mesh.rotation[axis],other.rotation[axis])
  assert.equal(a.group.children[0].children[0].children[0].geometry,b.group.children[0].children[0].children[0].geometry)
 }
})
test('switching scene participants preserves distinct models and reuses the viewer pool',()=>{
 const scene=new Scene(),pool=new SourceModels(scene)
 const s={time:1,opt:{...opt},groundUnits:[{kind:'aa',pos:new Vector3()}],airPatrol:[{kind:'jet',pos:new Vector3()}],threats:[]}
 pool.draw(s)
 const visible=()=>scene.children.filter(c=>c.visible)
 const original=visible()
 assert.deepEqual(original.map(o=>o.name),['viewer:aa','viewer:jet'])
 s.opt.modelDetail='low'
 pool.draw(s)
 assert.equal(visible().length,2)
 assert.ok(original.every(o=>!o.visible))
 s.opt.modelDetail='viewer'
 pool.draw(s)
 assert.deepEqual(visible(),original)
})
test('scout hubs remain seated on the body sockets, including animated copies',()=>{
 const model=instanceFor('scout',opt),body=model.group.children[0].children[0].children[0]
 const sockets={rotor:[.4,2.54,0],tail:[-4.305,1.49,-.17]}
 for(const [name,xyz] of Object.entries(sockets)){
  const part=model.group.getObjectByName(name)
  assert.ok(part.position.distanceTo(new Vector3(...xyz))<.001)
  const p=body.geometry.attributes.position,v=new Vector3()
  let gap=Infinity
  for(let i=0;i<p.count;i++)gap=Math.min(gap,v.fromBufferAttribute(p,i).distanceTo(part.position))
  assert.ok(gap<.075,name+' disconnected from its socket')
  const centre=part.getWorldPosition(new Vector3())
  model.animate({time:5})
  assert.ok(part.getWorldPosition(new Vector3()).distanceTo(centre)<.001)
 }
})
test('the loaded transport spans about three scouts in each model family',async()=>{
 const {makeAirframe}=await import('../src/airframes.js')
 for(const level of ['viewer','low','auto','high']){
  const extent=id=>{
   const model=level==='viewer'?instanceFor(id,opt):makeAirframe(id,level)
   const box=new Box3()
   for(let i=0;i<24;i++){
    model.animate({time:i/24,vtolBlend:id==='jet'?0:1,throttle:0})
    box.expandByObject(model.group,true)
   }
   return box.getSize(new Vector3())
  }
  const cargo=extent('transport'),small=extent('scout')
  assert(cargo.x>small.x*2.9&&cargo.x<small.x*3.4,level)
  assert(cargo.z>small.z*1.8&&cargo.z>extent('heavy').z*1.3&&cargo.z>extent('jet').z*1.5,level)
 }
})
