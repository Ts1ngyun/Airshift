import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene,Raycaster,Vector3} from 'three'
import {Flight,vec} from '../src/flight.js'
import {mapLayout,mapHeading,travelDirection} from '../src/chart.js'
import {pilotOptions} from '../src/settings.js'
import {makeBindings} from '../src/bindings.js'
import {seaCliffs} from '../src/coast-scene.js'
import {valley} from '../src/valley.js'
import {region} from '../src/region.js'
import {coastGround,coastFloor,coastField,fieldFor,strip,summit,port,roads,streets,coastStalls,districts,roadAt,roadSurface} from '../src/coast.js'
import {supplyHeight,stationsFor,supplyDelay,supplyCooldown,updateSupply} from '../src/supply.js'
import {courses,controlsFor,advance,makeSession} from '../src/syllabus.js'
import {visible,exercise} from '../src/exercise.js'

const root=new Scene(),map=seaCliffs(root)
const tiers=['low','auto','high']
const near=(a,b,t=1e-5)=>assert.ok(Math.abs(a-b)<=t,`${a} / ${b}`)
test('coast, slopes and the older valley have independent sampled floors',()=>{
 assert.equal(fieldFor({terrain:'valley'}).id,'valley')
 assert.equal(fieldFor(pilotOptions()),coastField)
 assert.equal(coastFloor(summit.x,summit.z),315)
 assert(coastGround(-1150,24)<0)
 assert.equal(coastFloor(-1150,24),0)
 assert.notEqual(coastFloor(0,355),fieldFor({terrain:'valley'}).floorAt(0,355))
 for(const frame of ['scout','heavy','jet','transport']){
  const s=new Flight(2,1,0,pilotOptions({airframe:frame}))
  near(s.pos.y-s.floor(s.pos.x,s.pos.z),frame==='jet'?600:400)
  assert.equal(s.supplySites,stationsFor(coastField))
  assert.equal(s.floor,coastFloor)
  for(const t of s.targets.filter(t=>!t.airframe&&!t.stationary)){
   near(t.pos.y-s.floor(t.pos.x,t.pos.z),2.45)
   assert.equal(map.collide(t.pos),false,'actor '+t.i)
  }
 }
})

test('the playable terrain and collision triangles match on all three quality levels',()=>{
 const ray=new Raycaster(new Vector3(),new Vector3(0,-1,0))
 const {x,z}=region
 const positions=[[x,z],[-x,-z],[x,-z],[-x,z],[-948.75,887.5],[66.08,-692.75],[104.88,-760.17],
  [217.32,-924.62],[-329.95,63.11],[-568.22,223.55],[915.26,-458.47],[0,55],[492,-72]]
 for(const q of tiers){
  map.setQuality(q)
  for(const [a,b] of positions){
   ray.ray.origin.set(a,1350,b)
   const hit=ray.intersectObject(map.terrain)[0]
   assert.ok(hit,q+' surface at '+a+','+b)
   near(hit.point.y,coastGround(a,b))
  }
 }
})

test('a straight sight line respects the mountain, an industrial building and open air',()=>{
 const s={blocked:map.blocked}
 assert(!visible(s,vec(-117,245,-830),vec(572,245,-830)))
 assert(visible(s,vec(-117,495,-830),vec(572,495,-830)))
 assert(!visible(s,vec(1050,23,-458),vec(1128,23,-458)))
 assert(visible(s,vec(1050,53,-458),vec(1128,53,-458)))
 assert(map.collide(vec(-114,54,-35)))
 assert(!map.collide(vec(-114,80,-35)))
 for(let i=0;i<=strip.length;i+=5){
  const z=strip.z-strip.length/2+i
  for(const x of [strip.x-25,strip.x,strip.x+25]){
   near(coastFloor(x,z),12)
   assert(!map.collide(vec(x,14.6,z)))
  }
 }
})
test('the western port has a solid deck, carrier and conveyor with space to pass beneath it',()=>{
 const {pier,ship,z}=port
 near(coastFloor(pier,z),0)
 for(const p of [vec(pier,6,z),vec(ship,10,z),vec(-710,28.8,z)])assert(map.collide(p))
 for(const p of [vec(ship-55,15,z),vec(-710,16,z),vec(pier,70,z)])assert(!map.collide(p))
 const west=vec(-1,0,0)
 assert(map.blocked(vec(pier-20,10,z),west,65))
 assert(!map.blocked(vec(pier-20,70,z),west,65))
})

test('all driving paths clear the gantries, equipment decks, parking and supports',()=>{
 assert.equal(roads.length,13)
 assert.equal(streets.length,25)
 let count=0
 for(const [id,road] of roads.entries()){
  let last
  for(let m=0;m<road.length;m++){
   const pos=roadAt(id,m)
   assert(!map.collide(vec(pos.x,pos.y+2.45,pos.z)),id+' at '+m)
   assert(roadSurface(pos.x,pos.z)?.distance<1e-6)
   if(last!=null)assert(Math.abs(last-pos.y)<.36,'road '+id+' m '+m)
   last=pos.y;count++
  }
 }
 assert.ok(count>12000)
 for(const [x,z] of [...coastStalls,...districts.flat()]){
  assert(!map.collide(vec(x,coastFloor(x,z)+2.45,z)))
  assert(coastFloor(x,z)>12)
 }
 for(const [x,z] of coastStalls)assert(coastStalls.some(([u,v])=>Math.hypot(x-u,z-v)>500))
})
test('road finish has no repeated end caps and is painted on the terrain itself',()=>{
 const {material}=map.terrain
 const shader={uniforms:{},vertexShader:'#include <begin_vertex>',fragmentShader:'#include <map_fragment>\n#include <color_fragment>'}
 material.onBeforeCompile(shader)
 const mapData=shader.uniforms.coastAtlas.value
 assert(mapData.generateMipmaps)
 const {data,width:w,height:h}=mapData.image
 const color=(x,z)=>{
  const i=Math.floor((x/(region.x*2)+.5)*w),j=Math.floor((z/(region.z*2)+.5)*h)
  return data.slice((i+w*j)*4,(i+w*j)*4+4)
 }
 let bright=0,n=0
 for(const [id,road] of roads.entries()){
  for(let d=15;d<road.length-15;d+=4){
   const p=roadAt(id,d)
   const pixel=color(p.x,p.z)
   assert(pixel[3]>=226)
   if(pixel[0]>160)bright++
   n++
  }
 }
 assert(bright/n<.01)
})
test('one scene is reused across tier changes and the low setting reduces detail',()=>{
 let total=null
 const records=new Map()
 for(const q of [...tiers,...tiers]){
  map.setQuality(q)
  const count=[]
  root.traverse(o=>count.push(o))
  total??=count.length
  assert.equal(total,count.length)
  let n=0
  root.traverseVisible(o=>{
   if(o.isMesh)n+=(o.geometry.index?.count??o.geometry.attributes.position.count)*(o.isInstancedMesh?o.count:1)/3
  })
  if(records.has(q))assert.equal(n,records.get(q))
  records.set(q,n)
 }
 assert(records.get('low')<records.get('auto')&&records.get('auto')<records.get('high'))
})
test('four peripheral beacons use the active field, 0.5 second entry and one shared clock',()=>{
 const opt=pilotOptions({airframe:'heavy'});opt.exercise=exercise([])
 const s=new Flight(2,1,0,opt)
 const sites=stationsFor(coastField)
 assert.equal(sites.length,4)
 for(const p of sites){
  near(p.y-coastFloor(p.x,p.z),supplyHeight)
  assert(Math.hypot(p.x,p.z)>750)
  assert(!map.collide(vec().copy(p)))
 }
 const m=s.magazines[0]
 s.pos.copy(sites[0]);m.rounds=0;m.reload=1
 updateSupply(s,supplyDelay-.01)
 assert(!s.supplyReady);assert.equal(m.rounds,0)
 updateSupply(s,.01)
 assert(s.supplyReady);assert.equal(m.rounds,m.capacity);near(s.supplyCool,supplyCooldown)
 s.pos.copy(sites[1]);m.rounds=0;updateSupply(s,30)
 assert(!s.supplyReady);assert.equal(m.rounds,0)
 updateSupply(s,.5)
 assert(s.supplyReady);assert.equal(m.rounds,m.capacity)
})
test('north-up and heading-up projection separate movement from orientation',()=>{
 const s=new Flight(0,1,0,pilotOptions())
 s.pos.set(170,500,-120);s.yaw=Math.PI/2
 let m=mapLayout(s,1440,900)
 const east=vec(270,400,-120)
 near(m.project(east)[0],100*m.scale);near(m.project(east)[1],0)
 assert.equal(m.project(vec(-800,0,100)),null)
 near(Math.hypot(...m.project(vec(-800,0,100),true)),m.r-8)
 s.opt.mapNorth=false;m=mapLayout(s,1440,900)
 near(m.project(east)[0],0);near(m.project(east)[1],-100*m.scale)
 m=mapLayout(s,1440,900,false,true)
 assert.equal(m.turn,0)
 near(m.project(east)[0],270*m.scale);near(m.project(east)[1],-120*m.scale)
})
for(const id of ['coast','valley'])test('all courses clear built obstacles and terrain on '+id,()=>{
 const region=id==='coast'?map:valley(new Scene())
 const failures=[]
 for(const c of courses){
  const run=makeSession(c,pilotOptions({airframe:c.frame,terrain:id}),makeBindings())
  for(const s of [run.s,run.s.trainingPeer].filter(Boolean)){
   s.collide=region.collide;s.blocked=region.blocked
   assert.equal(s.field.id,id)
  }
  for(let i=0;i<120*65&&!run.finished&&!run.s.death;i++)advance(run,controlsFor(run))
  if(!run.finished||run.s.death||run.s.trainingPeer?.death)failures.push([c.id,run.index,run.s.pos.toArray().map(Math.round)])
 }
 assert.equal(courses.length,33)
 assert.deepEqual(failures,[])
})

test('rotating map icons show the actual vehicle heading independently of travel',()=>{
 near(mapHeading({angle:0}),Math.PI)
 near(mapHeading({angle:Math.PI/2}),Math.PI/2)
 near(mapHeading({angle:Math.PI}),0)
 near(mapHeading({yaw:.82},.32),.5)
 const s={yaw:Math.PI/2,vel:vec(0,3,-30)}
 const motion=travelDirection(s,s.yaw)
 near(motion.x,-1);near(motion.y,0)
 s.vel.set(0,24,0)
 assert.equal(travelDirection(s,s.yaw),null)
})
