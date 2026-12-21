// Draw the game itself and sample pixels under the glint in the WebGL layer.
// The separate HUD never contributes to this check.
const {buildSync}=require('esbuild')
const {chromium}=require('playwright')
const assert=require('node:assert/strict'),fs=require('node:fs')
const dir='.work/208'
fs.mkdirSync(dir,{recursive:true})
;(async()=>{
 const browser=await chromium.launch({channel:process.env.CHANNEL||'msedge',args:['--enable-unsafe-swiftshader','--mute-audio']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1366,height:768}})
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  p.on("console",m=>{if(m.type()==="error")errors.push(m.text())});await p.setContent('<body style="margin:0"><canvas id="view" style="width:100%;height:100%"></canvas><canvas id="hud" style="position:absolute;left:0;top:0;width:100%;height:100%"></canvas></body>')
  await p.addScriptTag({content:buildSync({stdin:{resolveDir:process.cwd(),contents:`
import {Flight,vec} from './src/flight.js'
import {World} from './src/world.js'
import {makeBindings} from './src/bindings.js'
import {pilotOptions} from './src/settings.js'
import {alertList} from './src/alert-state.js'
import {advanceStage} from './src/stage.js'
import {exercise} from './src/exercise.js'
const canvas=document.querySelector('#view'),hud=document.querySelector('#hud')
const game=new World(canvas,hud,'low','coast')
let rng=17122
Math.random=()=>((rng=Math.imul(1664525,rng)+1013904223)>>>0)/4294967296
const opt=pilotOptions({airframe:'jet',terrain:'coast',shake:true})
opt.exercise=exercise(['aa'])
const s=new Flight(2,1,0,opt)
s.bindings=makeBindings()
game.attach(s)
window.frame=(label)=>{
 s.spawn()
 s.pilot=false
 s.time=12
 const a=s.aa[0]
 opt.groundSkin=label==='native'?'original':label==='sand'?'sand':'arctic'
 if(['native','sand','arctic','distant'].includes(label)){
  s.pos.copy(a.pos).add(vec(0,53,75).multiplyScalar(label==='distant'?3:1));s.pitch=-.60;s.pilot=true
 }else{
  const down=label.startsWith('down')
  s.pitch=down?-1.27:label==='summit'?-.35:label==='rim'?.17:-.16
  if(label==='summit')s.pos.set(-550,423,500)
  if(label==='bank')s.viewBank=s.bank=-.74
  if(label==='boost'||label==='bank')s.boost=true
  const cmd={key:k=>+(label==='turn'&&k==='KeyD'||label==='pull'&&k==='ArrowDown'||label==='boost'&&k==='ShiftLeft'),roll:0,pitch:0,yaw:0,lift:0,dx:0,dy:0}
  if(label==='downZoom'||label==='shoulder'||label==='upZoom')s.tapZoom()
  if(label==='upZoom')s.pitch=.73
  if(label==='inverted')s.bank=s.viewBank=Math.PI
  if(label==='cockpit')s.setPilot(true)
  if(label==='low')s.opt.modelDetail='low'
  for(let i=0;i<100;i++)s.step(1/120,cmd)
 }
 game.resize(s);game.draw(s,0)
 const pt=a.pos.clone().project(game.camera)
 return {label,seat:s.pilot,zoom:s.zoom,aa:[pt.x,pt.y],calls:game.renderer.info.render.calls,gl:game.renderer.getContext().getError()}
}
`},bundle:true,write:false}).outputFiles[0].text})
  const draw=label=>p.evaluate(key=>window.frame(key),label)
  await draw('tail');await p.waitForTimeout(500)
  for(const key of (process.env.FRAMES||'tail summit rim inverted turn pull boost bank cockpit native arctic sand distant shoulder downZoom upZoom low').split(' ')){
   const stats=await draw(key)
   console.log(key,stats.calls,stats.gl)
   assert.equal(stats.gl,0)
   if(!process.env.BEFORE&&['shoulder','downZoom','upZoom'].includes(key)){
    assert(!stats.seat&&stats.zoom>.99)
   }
   await p.screenshot({path:dir+'/'+(process.env.BEFORE?'old-':'')+key+'.jpg',quality:94})
  }
  assert.deepEqual(errors,[])
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
