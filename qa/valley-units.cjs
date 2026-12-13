// Run from the project root with Playwright on NODE_PATH. The source bundle
// stays in memory. Only the three high-detail photographs are written.
const {chromium}=require('playwright')
const {buildSync}=require('esbuild')
const assert=require('node:assert/strict')
const {mkdirSync}=require('node:fs')
const channel=process.env.CHANNEL||'msedge'
const script=buildSync({bundle:true,write:false,stdin:{resolveDir:process.cwd(),contents:`
import {PerspectiveCamera} from 'three'
import {Flight,defaults,vec,floorAt} from './src/flight.js'
import {stalls} from './src/stage.js'
import {World} from './src/world.js'
import {makeBindings} from './src/bindings.js'

const s=new Flight(2,1,0,{...defaults,quality:'low',shake:false})
const view=new World(document.querySelector('#viewport'),document.querySelector('#over'),'low')
s.bindings=makeBindings()
s.pilot=true
s.time=8*Math.PI/3.6
view.attach(s)
const start=s.pos.clone()
const road=s.targets.find(t=>t.kind==='runner')
const roadModel=()=>view.cars[s.targets.indexOf(road)].group
const visible=kind=>Array.from(view.sources.pools)
 .flatMap(([key,pool])=>key.startsWith(kind+':')?pool.items:[])
 .map(m=>m.group).filter(m=>m.visible)
function count(group){
 let triangles=0
 group.traverseVisible(obj=>{
  const g=obj.geometry
  if(g)triangles+=(g.index?.count??g.attributes.position.count)/3
 })
 return triangles
}
window.details=q=>{
 s.opt.quality=s.opt.modelDetail=q
 view.resize(s)
 view.draw(s,0)
 return {aa:count(visible('aa')[0]),road:count(roadModel()),laser:count(visible('laser')[0])}
}
// The camera uses the game's terrain, shadows and lighting. Place the existing
// patrol models together for the road portrait, then restore their positions.
window.photo=name=>{
 const saved=[]
 function frame(origin,offset,target,fov){
  const camera=new PerspectiveCamera(fov,innerWidth/innerHeight,.08,5200)
  camera.position.copy(origin).add(vec(...offset))
  camera.lookAt(origin.clone().add(vec(...target)))
  s.pos.copy(camera.position)
  view.draw(s,0)
  view.map.tick(camera,s)
  view.renderer.render(view.scene,camera)
  s.pos.copy(start)
 }
 if(name==='aa-park')frame(s.aa[0].pos,[17.3,2.5,.4],[0,-1.95,0],31)
 if(name==='laser-glint')frame(s.laser.pos,[4.65,-.1,2.25],[.3,-.42,-.63],35)
 if(name==='road'){
  for(const [kind,x,z] of [['runner',284,174],['lightTank',276,158],['hauler',284,146]]){
   const t=s.targets.find(t=>t.kind===kind)
   saved.push([t,t.pos.clone(),t.angle])
   t.pos.set(x,6.45,z);t.angle=0
  }
  frame(road.pos,[8.5,8.8,18],[-1.7,-.85,-4.4],34)
  for(const [t,pos,angle] of saved){t.pos.copy(pos);t.angle=angle}
 }
}
const input={key:()=>0,dx:0,dy:0,yaw:0,pitch:0,roll:0,lift:0}
s.aaTime=s.roadTime=s.next=100
window.snapshot=(ticks=0,remove=false)=>{
 if(remove)for(const t of [road,s.laser,s.aa[0]]){
  s.registerHit(t,{p:{viewer:false,targets:[t.category],damage:t.full}})
 }
 for(let i=0;i<ticks;i++)s.step(.125,input)
 view.draw(s,0)
 return {
  parked:visible('aa').map(m=>m.position.toArray()),
  obstructed:stalls.filter(([x,z])=>view.map.collide(vec(x,floorAt(x,z)+4,z))),
  road:roadModel().visible,laser:visible('laser').length,glints:view.glints.filter(g=>g.visible).length,glint:view.glint.visible,
  aligned:view.glint.position.equals(s.laser.pos)
 }
}
`}}).outputFiles[0].text

;(async()=>{
 mkdirSync('.work',{recursive:true})
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const page=await browser.newPage({offline:true,viewport:{width:1440,height:900}}),errors=[]
  page.on('pageerror',e=>errors.push(String(e)))
  await page.setContent('<!doctype html><style>body{margin:0}canvas{display:block;width:100vw;height:100vh}#over{display:none}</style><canvas id="viewport"></canvas><canvas id="over"></canvas>')
  await page.addScriptTag({content:script})
  const high=await page.evaluate(()=>window.details('high'))
  const low=await page.evaluate(()=>window.details('low'))
  for(const kind of Object.keys(low))assert(high[kind]>low[kind]&&low[kind]>0,kind)
  assert.deepEqual(await page.evaluate(()=>window.details('high')),high)
  console.log('triangles',{low,high})
  for(const name of ['aa-park','road','laser-glint']){
   await page.evaluate(name=>window.photo(name),name)
   await page.screenshot({path:'.work/'+channel+'-'+name+'.jpg',quality:95})
  }
  const snapshot=(ticks=0,remove=false)=>page.evaluate(([n,r])=>window.snapshot(n,r),[ticks,remove])
  const initial=await snapshot()
  console.log('initial',initial)
  assert.equal(initial.parked.length,2)
  assert.notDeepEqual(...initial.parked)
  assert(initial.road&&initial.laser===6&&initial.glints===6&&initial.glint&&initial.aligned)
  assert.deepEqual(await snapshot(8),initial)
  for(const [ticks,remove,road] of [[0,true,false],[59,false,false],[1,false,true],[99,false,true]]){
   const state=await snapshot(ticks,remove)
   assert.deepEqual(state.parked,[initial.parked[1]])
   assert.equal(state.laser,5)
   assert.equal(state.glints,5)
   assert.equal(state.glint,false)
   assert.equal(state.road,road)
  }
  const returned=await snapshot(1)
  console.log('after 20s',returned)
  assert.equal(returned.parked.length,2)
  assert.notDeepEqual(...returned.parked)
  assert.deepEqual(returned.parked[1],initial.parked[1])
  assert.notDeepEqual(returned.parked[0],initial.parked[0])
  assert(!returned.glint&&returned.laser===5&&returned.road)
  assert.deepEqual(returned.obstructed,[])
  assert.deepEqual(initial.obstructed,[])
  assert.deepEqual(errors,[])
 }finally{await browser.close()}
})()
