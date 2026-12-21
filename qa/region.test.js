import test from 'node:test'
import assert from 'node:assert/strict'
import {Raycaster,Scene,Vector3} from 'three'
import {region,river,roadX,roadZ,ground,floorAt,island,runway,crossing,conveyor,yards} from '../src/region.js'
import {Flight,defaults} from '../src/flight.js'
import {valley} from '../src/valley.js'

const scene=new Scene(),map=valley(scene)
const tiers=['low','auto','high']

test('the expanded valley keeps the central range, roads and bridge decks',()=>{
 assert.deepEqual(region,{x:1200,z:1500})
 assert.deepEqual(roadX,[-392,0,280,533])
 assert.deepEqual(roadZ,[-645,-300,55,380,710])
 for(const z of roadZ){
  assert.equal(floorAt(river(z),z),4.6)
  for(const x of roadX)assert.equal(ground(x,z),4)
 }
 for(const z of [355,698,55,-300])assert.equal(floorAt(0,z),4)
 for(let z=-region.z;z<=region.z;z+=15)assert.ok(ground(river(z),z)<0)
 assert.equal(floorAt(river(0),0),0)
})

test('a pilot can reach the outer ring and is stopped at each new boundary',()=>{
 const state=new Flight(0,0,0,{...defaults})
 const input={key:()=>0,dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0}
 for(const [axis,limit] of Object.entries(region))for(const direction of [-1,1]){
  for(const distance of [limit-95,limit+4]){
   state.pos.set(0,460,0)
   state.pos[axis]=direction*distance
   state.step(1/120,input)
   assert.equal(state.pos[axis],direction*Math.min(distance,limit))
  }
 }
})

test('rendered triangles and ground height agree all the way to the four boundaries',()=>{
 const ray=new Raycaster(new Vector3(),new Vector3(0,-1,0))
 const {x,z}=region
 const samples=[[x,z],[-x,z],[x,-z],[-x,-z],[-1019.3,677.8],[963.1,936.8],[-407.2,-1135.5],[river(42)+55,42]]
 for(const quality of tiers){
  map.setQuality(quality)
  for(const [px,pz] of samples){
   ray.ray.origin.set(px,1500,pz)
   const hit=ray.intersectObject(map.terrain)[0]
   assert.ok(hit&&Math.abs(hit.point.y-ground(px,pz))<1e-6,quality+' at '+px+','+pz)
  }
 }
})

test('the runway remains level and clear, and new landmarks collide at every quality',()=>{
 const {x,z,length}=runway
 assert.ok(x>792&&length>1200)
 assert.equal(floorAt(-650,-1150),0)
 assert.ok(ground(island.x,island.z)>25)
 for(const quality of tiers){
  map.setQuality(quality)
  for(let pz=z-length/2;pz<=z+length/2;pz+=15){
   for(const offset of [-32,0,32]){
    assert.equal(floorAt(x+offset,pz),4)
    assert.ok(!map.collide(new Vector3(x+offset,6.6,pz)))
   }
  }
  for(const pz of [-708,-540,-372])assert.ok(map.collide(new Vector3(1050,12,pz)))
  assert.ok(map.collide(new Vector3(1044,48,-210)))
  assert.ok(map.collide(new Vector3(island.x,54,island.z)))
  assert.ok(map.blocked(new Vector3(x,12,-540),new Vector3(1,0,0),225))
  assert.ok(!map.blocked(new Vector3(x,12,z-length/2),new Vector3(0,0,1),length))
 }
})

test('quality changes reuse the scene and reduce actual visible triangle counts',()=>{
 const objects=[],indices=new Map(),triangles={}
 scene.traverse(o=>objects.push(o))
 for(const quality of [...tiers,...tiers]){
  map.setQuality(quality)
  const current=[]
  scene.traverse(o=>current.push(o))
  assert.equal(current.length,objects.length)
  current.forEach((o,i)=>assert.equal(o,objects[i]))
  const index=map.terrain.geometry.index
  if(indices.has(quality))assert.equal(index,indices.get(quality))
  indices.set(quality,index)
  let count=0
  scene.traverseVisible(o=>{
   if(o.isMesh)count+=(o.geometry.index?.count??o.geometry.attributes.position.count)*(o.count??1)/3
  })
  if(quality in triangles)assert.equal(count,triangles[quality])
  triangles[quality]=count
 }
 assert.ok(triangles.low<triangles.high*.5)
 assert.ok(triangles.low<triangles.auto&&triangles.auto<triangles.high)
})

test('fixed actor clearings stay free of trees in high detail and the sun covers the scene',async()=>{
 const {stalls,glintSite}=await import('../src/stage.js')
 const occupied=[...stalls,glintSite]
 map.setQuality('high')
 let checked=0
 scene.traverse(o=>{
  if(o.isDirectionalLight)assert(Math.abs(o.shadow.camera.projectionMatrix.elements[0]-1/335)<1e-8)
  if(o.isInstancedMesh&&o.geometry.type==='ConeGeometry'){
   const data=o.instanceMatrix.array
   for(let i=0;i<o.count;i++){
    const x=data[i*16+12],z=data[i*16+14]
    assert(occupied.every(([a,b])=>Math.hypot(a-x,b-z)>15.9))
    checked++
   }
  }
 })
 assert(checked>1000)
})


test('new benches are level, roads stay exposed and the western gorge is continuous',()=>{
 for(const [x,z,w,d,y] of yards){
  for(const u of [-w,0,w])for(const v of [-d,0,d]){
   assert.ok(Math.abs(ground(x+u,z+v)-y)<.01,'yard at '+x+','+z)
  }
 }
 for(const offset of [-10,0,10]){
  for(const x of roadX)for(let z=-775;z<=775;z+=5)assert.equal(ground(x+offset,z),4)
  for(const z of roadZ)for(let x=-570;x<=570;x+=5)assert.ok(ground(x,z+offset)<=4)
 }
 assert.ok(ground(155,-450)-ground(0,-450)>130)
 assert.ok(ground(640,-450)-ground(runway.x,-450)>250)
 for(let z=-750;z<=750;z+=10)assert.ok(ground(-878+95*Math.sin(z*.0044),z)<56)
})

test('the north bridge blocks contact at deck height but has a flyable opening beneath it',()=>{
 const {z,y,towers}=crossing
 const towardBay=new Vector3(0,0,-1)
 for(const level of tiers){
  map.setQuality(level)
  for(const x of towers)assert(map.collide(new Vector3(x,y-30,z)))
  for(const h of [58,y-3,180]){
   const start=new Vector3(-173,h,z+115)
   assert.equal(map.blocked(start,towardBay,230),h===y-3)
   assert.equal(map.collide(new Vector3(-173,h,z)),h===y-3)
  }
 }
})

test('the high conveyor passes above the road and clears the adjacent ridge',()=>{
 const {x,z0,z1,y0,y1}=conveyor
 for(let z=z0;z<=z1;z++){
  const y=y0+(z-z0)/(z1-z0)*(y1-y0)
  for(const dx of [-6,0,6])assert.ok(ground(x+dx,z)<y-1)
  assert.ok(map.collide(new Vector3(x,y,z)))
 }
 assert(!map.collide(new Vector3(x,35,-300)))
})

test('a narrow crest blocks sight in either direction, even between coarse samples',()=>{
 const cam=new Vector3(-1160,332,-729),dir=new Vector3(1,0,0)
 for(const x of [-1160,-1148,-1132,-1120])assert(ground(x,cam.z)<cam.y)
 assert(ground(-1140,cam.z)>cam.y)
 assert(map.blocked(cam,dir,40))
 assert(map.blocked(cam.clone().addScaledVector(dir,40),dir.clone().negate(),40))
 assert(!map.blocked(cam,dir,12))
 cam.y=350
 assert(!map.blocked(cam,dir,40))
})

test('the diagonal inside one terrain cell can obscure two otherwise visible endpoints',()=>{
 const from=new Vector3(-1139,367,-875),to=new Vector3(-1129,367,-865)
 const dir=to.clone().sub(from).normalize(),d=from.distanceTo(to)
 assert(ground(from.x,from.z)<367&&ground(to.x,to.z)<367)
 assert(ground(-1134,-870)>367)
 assert(map.blocked(from,dir,d,0))
 assert(map.blocked(to,dir.clone().negate(),d,0))
 assert(!map.blocked(from,dir,d,10))
})
