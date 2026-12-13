const {chromium}=require('playwright')
const {buildSync}=require('esbuild')
const path=require('node:path')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const fs=require('node:fs')
fs.writeFileSync('.work/map-view.html','<!doctype html><meta charset="UTF-8"><style>*{margin:0}canvas{position:absolute;inset:0;width:100%;height:100%;}</style><canvas id="viewport"></canvas><canvas id="over"></canvas><script src="map-view.js"></script>')
buildSync({stdin:{resolveDir:process.cwd(),contents:`
import {Flight,defaults,floorAt} from './src/flight.js'
import {World} from './src/world.js'
import {makeBindings} from './src/bindings.js'
const s=new Flight(0,1,0,{...defaults,airframe:'transport',quality:'low',shake:false})
s.bindings=makeBindings();s.time=16
const view=new World(document.getElementById('viewport'),document.getElementById('over'),'low')
view.attach(s)
window.frame=(x,y,z,a,p,q)=>{
 s.pos.set(x,y,z);s.peak=Math.max(s.peak,y-floorAt(x,z));s.yaw=a;s.pitch=p;s.opt.quality=q;view.resize(s)
 view.draw(s,.016)
 const {calls,triangles}=view.renderer.info.render
 return {calls,triangles,clearance:y-floorAt(x,z)}
}
`},bundle:true,outfile:'.work/map-view.js'})
;(async()=>{
 const browser=await chromium.launch({channel:process.env.CHANNEL||'msedge',headless:true,args:['--enable-unsafe-swiftshader']})
 try{
 const p=await browser.newPage({offline:true,viewport:{width:1440,height:900}}),errors=[]
 p.on('pageerror',e=>errors.push(String(e)))
 await p.goto(pathToFileURL(path.resolve('.work/map-view.html')).href)
 for(const [name,pos] of [['runway',[815,167,228,.235,-.34]],['bay',[-184,142,-924,-.76,-.22]],['canyon',[61,315,348,-.24,-.39]],['bridge',[-330,185,-521,.265,-.12]]]){
  const counts=[]
  for(const q of ['low','auto','high']){
   const result=await p.evaluate(tuple=>window.frame(...tuple),[...pos,q])
   assert(result.clearance>20,'camera too close to the ground in '+name)
   counts.push(result.triangles)
   console.log(name,q,{calls:result.calls,triangles:result.triangles})
   await p.screenshot({path:'.work/'+(process.env.CHANNEL||'msedge')+'-'+name+'-'+q+'.jpg',quality:93})
  }
  assert(counts[0]<counts[1]&&counts[1]<counts[2]&&counts[0]<counts[2]*.5)
 }
 assert.deepEqual(errors,[])
 }finally{await browser.close()}
})()
