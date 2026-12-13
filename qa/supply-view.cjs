// Run from the project root with Playwright on NODE_PATH. This loads the
// source into an offline Edge page without modifying the standalone build.
const {chromium}=require('playwright')
const {buildSync}=require('esbuild')
const {mkdirSync}=require('node:fs')
const assert=require('node:assert/strict')
const channel=process.env.CHANNEL||'msedge'
const scene=buildSync({bundle:true,write:false,stdin:{resolveDir:process.cwd(),contents:`
import {PerspectiveCamera} from 'three'
import {Flight,defaults,vec} from './src/flight.js'
import {World} from './src/world.js'
import {makeBindings} from './src/bindings.js'
import {supplySites,supplyRadius,supplyDelay,supplyHeal} from './src/supply.js'
import {takeRound} from './src/magazine.js'

const hud=document.querySelector('#over')
const view=new World(document.querySelector('#viewport'),hud,'high')
const labels=[],ctx=hud.getContext('2d'),fillText=ctx.fillText
ctx.fillText=function(value,...args){
 labels.push(String(value))
 return fillText.call(this,value,...args)
}
const centre=supplySites[0]
const input={key:()=>0,dx:0,dy:0,yaw:0,pitch:0,roll:0,lift:0}
const step=1/120
function flight(airframe,quality){
 const s=new Flight(0,1,0,{...defaults,airframe,quality,shake:false})
 s.bindings=makeBindings()
 view.attach(s)
 return s
}
window.panorama=()=>{
 // An independent camera frames the centre beacon, the river and the surrounding valley.
 const s=flight('transport','high')
 s.pilot=true
 s.time=2.15
 const camera=new PerspectiveCamera(43,innerWidth/innerHeight,.35,5200)
 camera.position.copy(centre).add(vec(205,136,207))
 camera.lookAt(centre.x,centre.y+6,centre.z)
 s.pos.copy(camera.position)
 hud.hidden=true
 view.draw(s,0)
 view.map.tick(camera,s)
 view.supplies.tick(s,camera)
 view.renderer.render(view.scene,camera)
}
let s,mag
function state(){
 labels.length=0
 view.draw(s,step)
 return {labels,inside:s.supplySite===centre,ready:s.supplyReady,dwell:s.supplyTime,
  distance:s.pos.distanceTo(centre),radius:supplyRadius,delay:supplyDelay,heal:supplyHeal,
  energy:s.energy,rounds:mag.rounds,capacity:mag.capacity,reload:mag.reload,
  width:view.renderer.domElement.width,time:s.time}
}
window.approach=()=>{
 hud.hidden=false
 s=flight('jet','low')
 s.energy=62
 s.time=16
 s.pos.copy(centre).add(vec(-103,75,110))
 s.yaw=.76
 s.pitch=-.16
 s.vel.set(Math.sin(s.yaw),0,-Math.cos(s.yaw)).multiplyScalar(s.frame.cruise)
 s.setSlot(1)
 mag=s.magazines[1]
 for(let i=0;i<5;i++)takeRound(mag)
 return state()
}
window.fly=phase=>{
 const done=()=>phase==='entered'?s.supplySite===centre:
  phase==='active'?s.supplyReady:!s.supplySite
 for(let i=0;i<600&&!done();i++)s.step(step,input)
 if(!done())throw Error('supply flight did not reach '+phase)
 if(phase==='active')for(let i=0;i<42;i++)s.step(step,input)
 if(phase==='left')for(let i=0;i<60;i++)s.step(step,input)
 return state()
}
`}}).outputFiles[0].text

;(async()=>{
 mkdirSync('.work',{recursive:true})
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const viewport={width:1440,height:900},errors=[]
  const page=await browser.newPage({offline:true,viewport})
  page.on('pageerror',e=>errors.push(e.message))
  await page.setContent('<!doctype html><meta charset="utf-8"><style>body{margin:0}canvas{position:absolute;inset:0;width:100vw;height:100vh}</style><canvas id="viewport"></canvas><canvas id="over"></canvas>')
  await page.addScriptTag({content:scene})
  const shot=name=>page.screenshot({path:'.work/'+channel+'-'+name+'.jpg',quality:95})
  await page.evaluate(()=>window.panorama())
  await shot('supply')
  const start=await page.evaluate(()=>window.approach())
  assert(start.distance>start.radius&&!start.inside)
  assert(start.width===viewport.width&&start.rounds===11&&start.capacity===16)
  const fly=phase=>page.evaluate(phase=>window.fly(phase),phase)
  const entering=await fly('entered')
  assert(entering.inside&&!entering.ready&&entering.dwell<entering.delay)
  assert.equal(entering.energy,start.energy)
  assert(entering.labels.some(t=>t.includes('正在补给')))
  assert(entering.rounds<entering.capacity)
  const active=await fly('active')
  assert(active.inside&&active.ready&&active.distance<active.radius)
  assert.equal(active.dwell,.5)
  assert.equal(active.rounds,active.capacity)
  assert(active.labels.some(t=>t.includes('北湾补给')&&t.includes('持续修复')))
  assert(active.labels.includes(active.capacity+' / '+active.capacity))
  assert.equal(active.reload,0)
  assert(Math.abs(active.energy-start.energy-42/120*active.heal)<1e-6)
  await shot('supply-active')
  const left=await fly('left')
  assert(left.distance>left.radius&&!left.inside&&!left.ready&&!left.dwell)
  assert(left.energy>active.energy)
  assert(!left.labels.some(t=>t.includes('持续修复')))
  assert(left.labels.some(t=>t.includes('补给冷却')))
  await shot('supply-cooldown')
  const away=await fly('left')
  assert.equal(away.energy,left.energy)
  assert.deepEqual(errors,[])
  console.log(channel,'supply flight, time / range / rounds / energy',
   [start,entering,active,left].map(t=>[t.time,t.distance,t.rounds,t.energy].map(n=>+n.toFixed(2))))
 }finally{await browser.close()}
})()
