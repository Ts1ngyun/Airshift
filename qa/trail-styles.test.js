import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene,Vector3} from 'three'
import {equipment,incoming} from '../src/tuning.js'
import {cards} from '../src/stage.js'
import {World} from '../src/world.js'
import {incomingModels,groundLights,playerStyles,styleGeometry,projectilePool} from '../src/trail-styles.js'

const models=[...Object.values(incomingModels),...Object.values(playerStyles).filter(t=>t.draw)]
test('all 25 styles are covered, with solid models for all arrivals and seven player items',()=>{
 const sorted=table=>Object.keys(table).sort()
 assert.deepEqual(sorted(groundLights),sorted(cards))
 assert.deepEqual(sorted(playerStyles),sorted(equipment))
 assert.deepEqual(sorted(incomingModels),incoming.slice(1).map(t=>t.style).sort())
 assert(Object.values(incomingModels).every(t=>t.draw))
 assert.deepEqual(sorted(playerStyles).filter(id=>!playerStyles[id].draw),['cannon20','cannon25','cannon30','mg762'])
 assert(Object.values(groundLights).every(t=>!t.draw))
 assert.equal(new Set(models.map(t=>t.shape)).size,16)
 assert.equal(new Set(Object.values(groundLights).map(t=>t.shape)).size,5)
})

test('indexed geometry is compact, finite, and anchored at its leading point',()=>{
 const frontViews=new Set()
 for(const table of [incomingModels,groundLights,playerStyles])for(const style of Object.values(table)){
  const g=styleGeometry(style),{position,color,normal}=g.attributes
  assert(g.index.count>0&&g.index.count<=(style.draw?512*3:384))
  assert(g.index.array.every(i=>i<position.count))
  assert(position.array.every(Number.isFinite))
  assert.equal(color.itemSize,style.draw?3:4)
  assert.equal(color.count,position.count)
  assert(color.array.every(x=>x>=0&&x<=1))
  g.computeBoundingBox()
  assert(g.boundingBox.max.y===0)
  assert.equal(g.boundingBox.min.y,-1)
  assert(style.length>0)
  if(!style.draw){
   assert(style.radius>0)
   continue
  }
  assert.equal(normal.count,position.count)
  const projection=new Set(),palette=new Set()
  const v=new Vector3()
  for(let i=0;i<position.count;i++){
   assert(Math.abs(v.fromBufferAttribute(normal,i).lengthSq()-1)<1e-5,style.shape)
   projection.add([position.getX(i).toFixed(3),position.getZ(i).toFixed(3)].join(','))
   palette.add([color.getX(i),color.getY(i),color.getZ(i)].join(','))
  }
  assert(palette.size>=3,style.shape)
  // Check the mesh itself so a renamed or recoloured duplicate would fail.
  frontViews.add([...projection].sort().join('|'))
 }
 assert.equal(frontViews.size,16)
})

test('pooling reuses geometry and restores opaque or transparent materials between draws',()=>{
 const scene=new Scene(),pool=projectilePool(scene)
 const pos=new Vector3(2,3,4),dir=new Vector3(1,0,0)
 const draw=style=>pool.paint(style,pos,dir,300,2)
 draw(groundLights.runner)
 draw(groundLights.runner)
 pool.finish()
 const [a,b]=scene.children
 const first=a.geometry
 assert.equal(first,b.geometry)
 assert.equal(a.material,b.material)
 assert(a.position.equals(pos))
 assert.equal(a.scale.y,2)
 assert(new Vector3(0,1,0).applyQuaternion(a.quaternion).distanceTo(dir)<1e-8)
 for(let i=0;i<60;i++){
  draw(i%2?groundLights.runner:incomingModels.chase)
  pool.finish()
  assert.equal(a.geometry===first,i%2===1)
  assert.equal(a.material.transparent,i%2===1)
  assert.equal(a.material.depthWrite,i%2===0)
  assert(a.visible&&!b.visible)
 }
 pool.finish()
 assert(!a.visible&&!b.visible)
 assert.equal(scene.children.length,2)
})

test('all 16 solid models are matte, isotropic, capped in size and share one material',()=>{
 const scene=new Scene(),pool=projectilePool(scene)
 const pos=new Vector3(2,3,4),dir=new Vector3(1,0,0)
 const materials=new Set()
 for(const style of models){
  let previous=0
  for(const distance of [10,150,300,600,2000]){
   const mesh=pool.paint(style,pos,dir,distance,50)
   materials.add(mesh.material)
   assert(mesh.material.isMeshLambertMaterial)
   assert(!mesh.material.transparent&&mesh.material.depthWrite)
   assert.equal(mesh.material.emissive.getHex(),0)
   assert.equal(mesh.scale.x,mesh.scale.y)
   assert.equal(mesh.scale.y,mesh.scale.z)
   if(distance===2000)assert.equal(mesh.scale.y,previous)
   else assert(mesh.scale.y>previous)
   previous=mesh.scale.y
   pool.finish()
  }
  assert.equal(pool.paint(style,pos,dir,300,.3).scale.y,.3)
  pool.finish()
 }
 assert.equal(materials.size,1)
 assert.equal(scene.children.length,1)
})

test('static previews contain only the original meshes, independent of alerts',()=>{
 const scene=new Scene(),projectiles=projectilePool(scene)
 const world={scene,projectiles,streaks:[],sparks:[]}
 const pos=new Vector3(),dir=new Vector3(0,1,0),cam=new Vector3(0,140,0)
 const threats=incoming.slice(1).map((_,i)=>({type:i+1,pos,dir,traveled:55,delay:0}))
 function render(){
  World.prototype.drawStreaks.call(world,{threats},{cam,dir})
  projectiles.finish()
  assert.equal(world.streaks.length,0)
  assert(scene.children.every(o=>o.isMesh))
  return scene.children.filter(o=>o.visible).map(o=>[o.geometry.uuid,o.material.uuid,o.scale.y])
 }
 const first=render()
 assert.equal(new Set(first.map(row=>row[0])).size,9)
 for(const t of threats)Object.assign(t,{passed:true,diverted:true,radarCue:true})
 assert.deepEqual(render(),first)
 for(const t of threats)t.delay=1
 assert.deepEqual(render(),[])
})

test('side profiles stay slender and a distant end view gains only uniform scale',()=>{
 const scene=new Scene(),pool=projectilePool(scene)
 const origin=new Vector3(),dir=new Vector3(0,1,0)
 for(const style of models){
  const draw=(x,y)=>{
   const cam=new Vector3(x,y,0)
   const m=pool.paint(style,origin,dir,cam.length(),100,cam)
   assert.equal(m.scale.x,m.scale.y)
   assert.equal(m.scale.z,m.scale.y)
   pool.finish()
   return m.scale.y
  }
  const {position}=styleGeometry(style).attributes
  let radius=0
  for(let i=0;i<position.count;i++){
   radius=Math.max(radius,Math.hypot(position.getX(i),position.getZ(i)))
  }
  assert(radius<.185,style.shape)
  assert.equal(draw(20,0),draw(0,20))
  const side=draw(540,0),end=draw(0,540)
  const narrow=style===incomingModels.drop||style===incomingModels.float
  assert(end>side&&end<side*(narrow?2.3:1.6))
  if(narrow)assert(end>side*2)
  assert.equal(end,draw(0,2000))
  assert.equal(side,draw(0,-540))
  assert(side<4.2*style.length)
 }
})

test('two flying models leave separate faint tracks, never on tracers or static previews',()=>{
 const scene=new Scene(),pool=projectilePool(scene)
 const cam=new Vector3(0,0,120),dir=new Vector3(1,0,0),pos=new Vector3()
 const a={},b={}
 for(let i=0;i<6;i++){
  pos.x=i*3
  pool.paint(incomingModels.loft,pos,dir,120,45,cam,a,i/60)
  pool.paint(playerStyles.ground,pos,dir,120,45,cam,b,i/60)
  pool.paint(groundLights.aa,pos,dir,120,45,cam,{},i/60)
  pool.paint(incomingModels.chase,pos,dir,120,45)
  pool.finish()
 }
 assert.equal(scene.children.filter(m=>m.visible&&m.material.isMeshLambertMaterial).length,3)
 assert.equal(scene.children.filter(m=>m.isSprite&&m.visible).length,2)
 const traces=scene.children.filter(m=>m.isMesh&&m.visible&&m.material.transparent)
 assert.equal(traces.length,3)
 assert.equal(traces.filter(m=>m.material===traces[1].material).length,2)
 pool.finish()
 assert(scene.children.every(m=>!m.visible))
})
