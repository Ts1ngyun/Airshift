// Render both panels on real terrain without touching a saved pilot.
// The last live frame and the first retired frame should agree with the HUD.
const {buildSync}=require('esbuild')
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs')
const dir='.work/209'
fs.mkdirSync(dir,{recursive:true})
;(async()=>{
 const browser=await chromium.launch({channel:process.env.CHANNEL||'msedge',args:['--enable-unsafe-swiftshader','--mute-audio']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1366,height:768}})
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  await p.setContent('<style>body{margin:0}canvas{position:absolute;inset:0;width:100%;height:100%}</style><canvas id="view"></canvas><canvas id="hud"></canvas>')
  await p.addScriptTag({content:buildSync({stdin:{resolveDir:process.cwd(),contents:`
import {Flight} from './src/flight.js'
import {World} from './src/world.js'
import {authorBindings} from './src/bindings.js'
import {pilotOptions} from './src/settings.js'
import {courseRows} from './src/course-length.js'
import {advanceMagazine} from './src/magazine.js'
const game=new World(document.getElementById('view'),document.getElementById('hud'),'low','coast')
let s,labels=[],rng=343
Math.random=()=>((rng=Math.imul(1664525,rng)+1013904223)>>>0)/4294967296
const fill=CanvasRenderingContext2D.prototype.fillText
CanvasRenderingContext2D.prototype.fillText=function(t,...args){
 if(this.canvas.id==='hud')labels.push(String(t))
 return fill.call(this,t,...args)
}
window.frame=(test)=>{
 const {pilot,airframe,terrain,distance,two,release,shoulder,impact,quality}=test
 const opt=pilotOptions({airframe,terrain,quality,duration:0,shake:false})
 s=new Flight(0,1,0,opt)
 s.targets=[];s.bindings=authorBindings();s.time=9
 s.pos.set(0,525,350);s.pitch=impact?-.87:-.18
 game.attach(s)
 if(airframe==='heavy'){
  s.setPilot(pilot)
  s.setSlot(1)
  s.fire()
  const a=s.pulses[0]
  const travel=d=>{
   while(s.pulses.length&&a.travel<d-1e-7){
    const delta=Math.min(1/120,(d-a.travel)/a.p.speed)
    s.time+=delta
    s.recharge[1]=Math.max(0,s.recharge[1]-delta)
    s.fired=Math.max(0,s.fired-delta)
    advanceMagazine(s.magazines[1],delta)
    s.advanceShots(delta)
   }
  }
  if(two){
   travel(435)
   s.yaw=.08;s.fire();s.yaw=.01
  }
  if(release){travel(468);s.setSlot(0)}
  travel(distance)
 }else{
  s.pitch=-1.28;s.bank=s.viewBank=.61
  s.vertical=true;s.vtolBlend=1
  s.setPilot(pilot)
  if(shoulder){s.zoom=1;s.zoomLatch=true}
  const input={key:k=>+(k==='KeyQ'||k==='KeyA'),pitch:0,roll:0,lift:0,yaw:0,dx:0,dy:0}
  for(let i=0;i<56;i++)s.step(1/120,input)
 }
 labels=[]
 game.resize(s);game.draw(s,0)
 const visible=game.scene.children.filter(o=>o.name==='AIRSHIFT • wire flame'&&o.visible).length
 return {rows:courseRows(s),visible,count:s.pulses.length,gl:game.renderer.getContext().getError(),labels}
}
`},bundle:true,write:false}).outputFiles[0].text})
  const check=async(name,config={},width=1366,height=768)=>{
   await p.setViewportSize({width,height})
   const o={airframe:'heavy',terrain:'coast',distance:999.25,pilot:false,quality:'low',...config}
   const q=await p.evaluate(test=>window.frame(test),o)
   assert.equal(q.gl,0)
   assert.equal(q.visible,q.count)
   if(o.airframe==='heavy'){
    assert.equal(q.rows.length,o.two?2:1)
    for(const r of q.rows){
     assert(q.labels.includes(r.amount)&&q.labels.includes(r.status),JSON.stringify(q))
    }
    if(o.impact)assert(['地形','建筑'].includes(q.rows[0].status))
    else if(o.distance>=1000){
     assert.equal(q.rows[0].amount,'1000 / 1000 m')
     assert.equal(q.rows[0].status,'到达射程')
     assert.equal(q.count,0)
    }else{
     assert.equal(q.rows[0].amount,Math.floor(o.distance)+' / 1000 m')
     assert.equal(q.rows[0].status,o.release?'直飞':'引导中')
     assert.equal(q.count,o.two?2:1)
    }
   }
   console.log(name,q.count,q.rows.map(r=>r.amount+' '+r.status).join(' | '))
   if(name!=='warm')await p.screenshot({path:dir+'/'+name+'.jpg',quality:94})
  }
  await check('warm')
  await p.waitForTimeout(400)
  await check('tail-live')
  await check('tail-end',{distance:1000})
  await check('seat-live',{pilot:true,terrain:'valley'})
  await check('seat-end',{pilot:true,distance:1000,terrain:'valley'})
  await check('seat-two',{pilot:true,two:true,distance:791})
  await check('tail-wide',{two:true,distance:746},1920,1080)
  await check('tail-step',{two:true,distance:880,release:true},1024,675)
  await check('tail-compact',{two:true,distance:850},900,520)
  await check('tail-small',{two:true,distance:850},640,360)
  await check('tail-floor',{impact:true,distance:1000})
  await check('wind-tail',{airframe:'jet'})
  await check('wind-shoulder',{airframe:'jet',shoulder:true})
  await check('wind-seat',{airframe:'jet',pilot:true})
  assert.deepEqual(errors,[])
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
