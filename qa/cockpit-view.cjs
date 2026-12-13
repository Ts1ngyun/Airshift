// Run from the project root with Playwright on NODE_PATH.
// All screenshots stay under .work/61cockpit. No demo state ships in the game.
const {chromium}=require('playwright')
const {buildSync}=require('esbuild')
const {mkdirSync}=require('node:fs')
const assert=require('node:assert/strict')
const channel=process.env.CHANNEL||'msedge'
const scene=buildSync({bundle:true,write:false,stdin:{resolveDir:process.cwd(),contents:`
import {Flight,defaults} from './src/flight.js'
import {World} from './src/world.js'
import {makeBindings} from './src/bindings.js'
import {drawCockpit} from './src/cockpit.js'
const view=new World(document.querySelector('#viewport'),document.querySelector('#over'),'low')
window.render=(airframe,mode)=>{
 const s=new Flight(mode,1,0,{...defaults,airframe,quality:'low',shake:false,modelDetail:'viewer'})
 s.bindings=makeBindings()
 s.pilot=true;s.time=16;s.bank=.09;s.pitch=-.143;s.throttle=.54;s.vel.y=3.2;s.yaw=-.217
 if(airframe==='jet')s.bank=.45
 if(airframe==='heavy')s.bank=-.21
 if(airframe==='transport'){s.bank=-.28;s.pitch=-.18}
 view.attach(s)
 view.draw(s,0)
}
window.inspectOverlay=()=>{
 const canvas=document.createElement('canvas'),ctx=canvas.getContext('2d',{willReadFrequently:true})
 const w=canvas.width=1366,h=canvas.height=768
 let frame
 const drawImage=ctx.drawImage.bind(ctx)
 ctx.drawImage=(image,...args)=>{frame=image;drawImage(image,...args)}
 function draw(s,opacity=1){
  ctx.clearRect(0,0,w,h)
  drawCockpit(ctx,s,w,h,opacity)
 }
 const marks=[]
 const pixels=(x,y,width,height)=>ctx.getImageData(x,y,width,height).data
 const checksum=(bytes)=>{
  let hash=1
  for(let j=0;j<bytes.length;j+=4)hash=Math.imul(hash,31)+bytes[j]
  return hash
 }
 for(const airframe of ['scout','heavy','transport','jet']){
  const s={airframe,vel:{y:0},bank:0,yaw:0,time:32}
  const previous=frame
  draw(s)
  if(!frame||frame===previous)throw Error('Stale frame after machine change')
  const cached=frame
  const centre=pixels(w/2-84,h/2-65,168,130)
  for(let i=3;i<centre.length;i+=4)if(centre[i]>65)throw Error('Centre sight obstructed')
  const glass=checksum(pixels(0,0,w,200))
  const face=checksum(pixels(0,h-140,w,140))
  draw({...s,throttle:.84,vel:{y:9},yaw:.46,bank:.4})
  if(frame!==cached)throw Error('Cabin reallocated on telemetry change')
  if(checksum(pixels(0,h-140,w,140))===face)throw Error('Frozen instrument faces')
  if(checksum(pixels(0,0,w,200))!==glass)throw Error('Unexpected redraw of static canopy')
  if(ctx.getTransform().e||ctx.globalAlpha!==1)throw Error('HUD state leak')
  draw(s,0)
  if(pixels(0,h-80,w,80).some(v=>v!==0))throw Error('Cockpit visible when zoomed')
  marks.push(glass)
 }
 return marks
}
`}}).outputFiles[0].text
;(async()=>{
 mkdirSync('.work/61cockpit',{recursive:true})
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const viewport={width:1440,height:900},errors=[]
  const page=await browser.newPage({offline:true,viewport})
  page.on('pageerror',e=>errors.push(e.message))
  page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  await page.setContent('<!doctype html><meta charset="utf-8"><style>body{margin:0}canvas{position:absolute;inset:0;width:100vw;height:100vh}</style><canvas id="viewport"></canvas><canvas id="over"></canvas>')
  await page.addScriptTag({content:scene})
  const hashes=await page.evaluate(()=>window.inspectOverlay())
  assert.equal(new Set(hashes).size,4)
  const shot=async(name,id,mode,width,height)=>{
   await page.setViewportSize({width,height})
   await page.evaluate(([id,mode])=>window.render(id,mode),[id,mode])
   await page.screenshot({path:'.work/61cockpit/'+name+'.jpg',quality:95})
  }
  for(const [id,mode] of [['scout',1],['heavy',2],['jet',3],['transport',0]]){
   await shot(id,id,mode,1440,900)
  }
  await shot('narrow','heavy',1,844,390)
  await shot('tiny','scout',1,390,844)
  await shot('wide','transport',1,1820,720)
  assert.deepEqual(errors,[])
  console.log('Four cabins, dynamic instruments, frame cache, clear reticle and zoom, desktop and narrow views OK')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
