import test from 'node:test'
import assert from 'node:assert/strict'
import {Box3,Group,Raycaster,Scene,Vector3} from 'three'
import {SourceModels} from '../src/source-models.js'

const source=kind=>({kind,pos:new Vector3(15,8,-23),yaw:.74,pitch:0,bank:0})
const state=(threats,quality='low')=>({time:1.25,threats,opt:{quality}})
const active=scene=>scene.children.filter(m=>m.visible)

test('one physical source persists through both markers and their fly-by',()=>{
 const scene=new Scene(),models=new SourceModels(scene)
 const aa=source('aa'),first={source:aa,delay:1.2},second={source:aa,delay:1.58}
 const s=state([first,second])
 models.draw(s)
 assert.equal(active(scene).length,1)
 const model=active(scene)[0]
 first.delay=0
 models.draw(s)
 assert.deepEqual(active(scene),[model])
 s.threats.shift();second.delay=0;second.passed=true
 models.draw(s)
 assert.deepEqual(active(scene),[model])
 s.threats.length=0;models.draw(s)
 assert.equal(active(scene).length,0)
})

test('the two-metre mannequin and eight-wheel vehicle share a four-metre label anchor',()=>{
 for(const quality of ['low','auto','high']){
  const scene=new Scene(),models=new SourceModels(scene)
  const s=state([{source:source('ground'),type:6,delay:.5},{source:source('aa'),delay:0}],quality)
  models.draw(s)
  assert.equal(active(scene).length,2)
  const widths=scene.children.map((group,index)=>{
   const bounds=new Box3().setFromObject(group,true)
   assert.equal(group.position.y,8)
   assert.ok(Math.abs(bounds.min.y-4)<1e-5&&Math.abs(bounds.max.y-(index?8:6))<1e-5)
   assert.ok(group.children.length<=3)
   const contacts=new Set()
   for(const mesh of group.children){
    const p=mesh.geometry.getAttribute('position')
    for(let i=0;i<p.count;i++)if(Math.abs(p.getY(i)+4)<1e-5){
     const side=Math.sign(p.getX(i))
     contacts.add(index?side+':'+p.getZ(i).toFixed(2):side)
    }
   }
   assert.equal(contacts.size,index?8:2)
   return bounds.max.x-bounds.min.x
  })
  assert.ok(widths[1]>widths[0])
 }
})

test('both A glyphs have open counters and solid crossbars on the roof',()=>{
 const scene=new Scene(),models=new SourceModels(scene)
 const aa=source('aa')
 aa.pos.set(0,0,0);aa.yaw=0
 models.draw(state([{source:aa}]))
 function height(x,z){
  const ray=new Raycaster(new Vector3(x,1,z),new Vector3(0,-1,0))
  return ray.intersectObject(scene.children[0])[0].point.y
 }
 for(const centre of [-.92,.92]){
  assert(height(centre,1)<-.04)
  assert(height(centre,.54)>-.01)
  assert(height(centre,.08)<-.04)
  for(const side of [-1,1])assert(height(centre+side*.54,.08)>-.01)
 }
})

test('model detail overrides scene quality and reuses each batch on return',()=>{
 const scene=new Scene(),models=new SourceModels(scene)
 const s=state([{source:source('ground')},{source:source('aa')}])
 const triangles=group=>group.children.reduce((n,child)=>n+child.geometry.index.count/3,0)
 models.draw(s)
 const low=active(scene)
 s.opt.modelDetail='high'
 models.draw(s)
 const high=active(scene)
 s.opt.quality='auto';s.opt.modelDetail='auto'
 models.draw(s)
 const automatic=active(scene)
 for(let i=0;i<2;i++){
  assert(triangles(high[i])>triangles(automatic[i]))
  assert(triangles(automatic[i])>triangles(low[i]))
 }
 s.opt.quality='high';s.opt.modelDetail='low'
 models.draw(s)
 assert.deepEqual(active(scene),low)
 delete s.opt.modelDetail
 models.draw(s)
 assert.deepEqual(active(scene),high)
 assert.equal(scene.children.length,6)
})

test('overlapping aircraft follow independent poses without taking the duel or player model',()=>{
 const scene=new Scene(),models=new SourceModels(scene)
 const pilot=new Group(),rival=new Group()
 scene.add(pilot,rival)
 const jet=source('jet'),heavy=source('heavy'),other=source('jet')
 other.pos.x=-45;heavy.bank=.41;heavy.pitch=.1
 const s=state([{source:jet},{source:heavy},{source:other},{source:source('rival')},{}])
 models.draw(s)
 assert.equal(active(scene).length,5)
 const [a,b,c]=scene.children.slice(2)
 assert.ok(a.position.equals(jet.pos)&&c.position.equals(other.pos))
 assert.equal(b.rotation.x,heavy.pitch)
 assert.equal(b.rotation.z,-heavy.bank)
 jet.pos.x+=20;s.time+=.1;models.draw(s)
 assert.ok(a.position.equals(jet.pos)&&c.position.equals(other.pos))
 s.opt.quality='high';models.draw(s)
 assert.ok(!a.visible&&!b.visible&&!c.visible)
 assert.equal(active(scene).length,5)
 s.opt.quality='low';models.draw(s)
 assert.equal(scene.children.length,8)
 assert.ok(a.visible&&b.visible&&c.visible)
 models.reset()
 assert.deepEqual(active(scene),[pilot,rival])
 assert.ok(pilot.position.length()===0&&rival.position.length()===0)
})
