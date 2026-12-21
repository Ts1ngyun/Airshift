// Draw the game itself and sample pixels under the glint in the WebGL layer.
// The separate HUD never contributes to this check.
const {buildSync}=require('esbuild')
const {chromium}=require('playwright')
const assert=require('node:assert/strict'),fs=require('node:fs')
const dir='.work/207'
fs.mkdirSync(dir,{recursive:true})
;(async()=>{
 const browser=await chromium.launch({channel:process.env.CHANNEL||'msedge',args:['--enable-unsafe-swiftshader','--mute-audio']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1366,height:768}})
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  await p.setContent('<body style="margin:0"><canvas id="view" style="width:100%;height:100%"></canvas><canvas id="hud" style="position:absolute;left:0;top:0;width:100%;height:100%"></canvas></body>')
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
const opt=pilotOptions({airframe:'scout',terrain:'coast',shake:false})
opt.exercise=exercise(['laser'])
let rng=17122
Math.random=()=>((rng=Math.imul(1664525,rng)+1013904223)>>>0)/4294967296
const s=new Flight(2,1,0,opt)
s.bindings=makeBindings()
game.attach(s)
s.pilot=true
s.time=8*Math.PI/3.6
const a=s.lasers[0]
s.pos.copy(a.pos).add(vec(-53,157,209))
s.pitch=-.58
s.yaw=.08
s.aaTime=s.roadTime=Infinity
window.glow=mode=>{
 if(mode==='open')s.time=0
 else s.time=8*Math.PI/3.6
 if(mode==='clear')s.special()
 if(mode==='restore')s.phase=0
 advanceStage(s,1/120)
 game.draw(s,0)
 const pt=a.pos.clone().project(game.camera)
 const gl=game.renderer.getContext(),w=gl.drawingBufferWidth,h=gl.drawingBufferHeight
 const x=Math.floor(w*.5*(1+pt.x)),y=Math.floor(h*.5*(1+pt.y))
 const buf=new Uint8Array(4*7*7)
 gl.readPixels(x-3,y-3,7,7,gl.RGBA,gl.UNSIGNED_BYTE,buf)
 const red=buf.filter((v,i)=>i%4===0).reduce((a,b)=>a+b,0)/49
 const alert=alertList(s).some(item=>item.object===a)
 return {x,y,red,alert,visible:game.glint.visible,inScene:game.sources.seen.has(a),gl:gl.getError()}
}
window.horizon=enabled=>{
 const opt=pilotOptions({airframe:'heavy',cameraReturn:enabled,shake:false})
 opt.exercise=exercise([])
 const s=new Flight(2,1,0,opt)
 s.bindings=makeBindings()
 game.attach(s)
 s.yaw=Math.PI
 const ctl={key:k=>+(k==='ArrowUp'),pitch:0,roll:0,yaw:0,lift:0,dx:0,dy:0}
 let pitch=0
 while(pitch<Math.PI){
  s.time+=1/120;s.steer(1/120,ctl);pitch+=Math.abs(s.appliedPitch)/120
 }
 game.draw(s,0)
 return {attitude:[s.yaw,s.pitch,s.bank],up:vec(0,1,0).applyQuaternion(game.camera.quaternion).y}
}
`},bundle:true,write:false}).outputFiles[0].text})
  const snap=async label=>p.screenshot({path:dir+'/'+label+'.jpg',quality:92})
  const observe=async label=>{
   const row=await p.evaluate(value=>window.glow(value),label)
   console.log(label,row)
   assert.equal(row.gl,0);assert.equal(row.inScene,true)
   assert.equal(row.visible,row.alert)
   await snap('glint-'+label)
   return row
  }
  const a=await observe('open'),b=await observe('on'),c=await observe('clear'),d=await observe('restore')
  assert(!a.visible&&b.visible&&!c.visible&&d.visible)
  assert(b.red>c.red+70&&d.red>c.red+70)
  const original=await p.evaluate(()=>window.horizon(false))
  await snap('horizon-off')
  const level=await p.evaluate(()=>window.horizon(true))
  await snap('horizon-on')
  console.log({original,level})
  assert.deepEqual(original.attitude,level.attitude)
  assert(original.up<-.97&&level.up>.97)
  assert.deepEqual(errors,[])
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
