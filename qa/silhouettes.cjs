// Compare all nine game meshes under the valley's light at low quality.
// This is a controlled gallery shot. Offsets and labels are never added to the HUD.
const {chromium}=require('playwright')
const {buildSync}=require('esbuild')
const assert=require('node:assert/strict')
const {mkdirSync}=require('node:fs')
const channel=process.env.CHANNEL||'msedge'
const script=buildSync({bundle:true,write:false,stdin:{resolveDir:process.cwd(),contents:`
import {Flight,defaults,vec} from './src/flight.js'
import {World} from './src/world.js'
import {flightEffect} from './src/flight-fx.js'
import {incomingModels} from './src/trail-styles.js'
import {incoming} from './src/tuning.js'
import {makeBindings} from './src/bindings.js'

const s=new Flight(0,1,0,{...defaults,quality:'low',shake:false})
s.bindings=makeBindings()
s.pilot=true
const game=new World(document.querySelector('#viewport'),document.querySelector('#over'),'low')
game.attach(s)
game.draw(s,0)
const {camera,renderer,scene}=game
scene.getObjectByName('Airshift supply zones').visible=false
for(const actor of game.cars)if(actor)actor.group.visible=false
camera.clearViewOffset()
camera.position.set(110,430,470)
camera.lookAt(110,215,-950)
camera.updateMatrixWorld()
game.map.tick(camera,s)
const base=document.createElement('canvas')
base.width=innerWidth
base.height=innerHeight
const c=base.getContext('2d',{willReadFrequently:true})
const frame=()=>{
 renderer.render(scene,camera)
 c.drawImage(renderer.domElement,0,0,innerWidth,innerHeight)
 return c.getImageData(0,0,innerWidth,innerHeight).data
}
const clear=frame()
const rows=[[.21,540,false],[.36,120,true],[.59,540,false],[.78,120,true]]
const threats=[]
const samples=[]
for(const [y,distance,side] of rows){
 const label=document.createElement('div')
 label.textContent=(side?'斜侧':'正面')+'  /  '+distance+' m'
 label.style.top=(100*y)+'%'
 document.body.append(label)
 incoming.slice(1).forEach((spec,i)=>{
  const x=(165+i*148+(side?18:0))/innerWidth
  if(y===rows[0][0]){
   const item=document.createElement('span')
   item.textContent=String(i+1).padStart(2,'0')+'  '+spec.name.replace(' 雷达导弹',' 雷达')
   item.style.left=(100*x)+'%'
   document.body.append(item)
  }
  const ray=vec(x*2-1,1-2*y,.5).unproject(camera).sub(camera.position).normalize()
  const pos=camera.position.clone().addScaledVector(ray,distance)
  const dir=ray.clone().negate()
  if(side)dir.applyAxisAngle(vec(0,1,0),1.12)
  threats.push({type:i+1,pos,dir,traveled:65,delay:0})
  samples.push([Math.round(x*innerWidth),Math.round(y*innerHeight)])
 })
}
game.drawStreaks({threats},{cam:camera.position,dir:camera.getWorldDirection(vec())})
game.projectiles.finish()
const painted=frame()
window.withLights=()=>{
 game.drawStreaks({threats,time:1.4},{cam:camera.position,dir:camera.getWorldDirection(vec())})
 game.projectiles.finish()
 return count(frame())
}
const count=image=>samples.map(([x,y])=>{
 let pixels=0
 for(let dy=-40;dy<=40;dy++)for(let dx=-58;dx<=58;dx++){
  const i=((y+dy)*innerWidth+x+dx)*4
  if(Math.abs(clear[i]-image[i])+Math.abs(clear[i+1]-image[i+1])+Math.abs(clear[i+2]-image[i+2])>55)pixels++
 }
 return pixels
})
window.count=count(painted)
window.points=threats.map(({type})=>flightEffect(incomingModels[incoming[type].style])==='point')
`}}).outputFiles[0].text
;(async()=>{
 mkdirSync('.work',{recursive:true})
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1440,height:900}}),errors=[]
  p.on('pageerror',e=>errors.push(String(e)))
  await p.setContent(`<!doctype html><html lang="zh-CN"><meta charset="utf-8">
  <style>
   body{margin:0;color:white;font:600 15px Arial,"PingFang SC",sans-serif;background:#122534}
   canvas{display:block;width:100vw;height:100vh}#over{display:none}
   header,footer,div,span{position:absolute;background:#0f2432ee}
   header,footer{box-sizing:border-box;width:100%;padding:17px 30px}
   header{top:0;letter-spacing:2px;height:100px;font-size:20px;color:#c3ff36}
   footer{bottom:0;color:#def1fa;font-weight:500}
   span{transform:translateX(-50%);top:60px;background:transparent}
   div{transform:translateY(-50%);padding:7px 10px;font-size:13px}
   em{float:right;color:#add0df;font:500 14px Arial,"PingFang SC",sans-serif}
  </style>
  <canvas id="viewport"></canvas><canvas id="over"></canvas>
  <header>AIRSHIFT　/　来袭模型<em>云脊峡谷　　低画质　　1440 × 900</em></header>
  <footer>同款模型在天空与地景前的显示效果。为方便对照，本图将九种模型并排放置，隐藏仪表、其他载具和补给点。<em>视野 65°</em></footer></html>`)
  await p.addScriptTag({content:script})
  const pixels=await p.evaluate(()=>window.count)
  assert.deepEqual(errors,[])
  assert.equal(pixels.length,36)
  console.log('Visible pixels per sample against the same background',pixels)
  await p.screenshot({path:'.work/'+channel+'-silhouettes.jpg',quality:97})
  // Bare geometry must be visible but compact. With effects on, test
  // the bright mark separately, excluding smoke-only and flame styles.
  assert(pixels.every(n=>n>=6&&n<250))
  const [lit,points]=await p.evaluate(()=>[window.withLights(),window.points])
  assert(lit.every((n,i)=>!points[i]||n>=100))
  await p.screenshot({path:'.work/'+channel+'-gold-points.jpg',quality:97})
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
