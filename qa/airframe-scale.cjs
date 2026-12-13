// Draw the four embedded models in one orthographic view, without normalising
// each silhouette independently as in the catalogue. Run from the game root.
const {chromium}=require('playwright')
const {buildSync}=require('esbuild')
const {mkdirSync}=require('node:fs')
const assert=require('node:assert/strict')
const channel=process.env.CHANNEL||'msedge',dir='.work/63art'
mkdirSync(dir,{recursive:true})
const bundle=buildSync({bundle:true,write:false,stdin:{resolveDir:process.cwd(),contents:`
import * as T from 'three'
import {instanceFor} from './src/local-model.js'
const renderer=new T.WebGLRenderer({canvas:document.querySelector('canvas'),antialias:true,alpha:true,preserveDrawingBuffer:true})
renderer.setSize(1640,940)
const scene=new T.Scene(),cam=new T.OrthographicCamera(-41,41,23.5,-23.5,.1,160)
cam.position.set(0,90,0);cam.up.set(0,0,-1);cam.lookAt(0,0,0)
const key=new T.DirectionalLight(0xffeed8,2.85)
key.position.set(5,8,-4)
scene.add(new T.HemisphereLight(0xe7f7ff,0xdce4e7,2.05),key)
const map=new Map()
for(const [id,x,z] of [['scout',-28,-13],['heavy',-27,6],['jet',-10,-6],['transport',17,-2]]){
 const model=instanceFor(id,{modelDetail:'viewer'}),box=new T.Box3()
 for(let i=0;i<60;i++){
  model.animate({time:i/60,vtolBlend:id==='jet'?0:1,throttle:0})
  box.expandByObject(model.group,true)
 }
 model.animate({time:.015,vtolBlend:id==='jet'?0:1,throttle:.1})
 scene.add(model.group)
 model.group.position.set(x,0,z)
 const size=box.getSize(new T.Vector3())
 document.getElementById(id).lastElementChild.textContent=size.x.toFixed(1)+' × '+size.z.toFixed(1)
 map.set(id,size)
}
window.paint=()=>renderer.render(scene,cam)
window.extents=Object.fromEntries(map)
`}}).outputFiles[0].text
;(async()=>{
 const b=await chromium.launch({channel,args:['--enable-unsafe-swiftshader']})
 try{
  const p=await b.newPage({viewport:{width:1640,height:1072},offline:true})
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  await p.setContent(`<!doctype html><meta charset="utf-8"><style>
  *{margin:0;box-sizing:border-box} body{color:#0e2b35;font-family:Arial,'PingFang SC',sans-serif;background:#e5edee}
  header,footer{display:flex;align-items:center;justify-content:space-between;padding:0 45px}
  header{height:84px;background:#102432;color:white;font-size:20px}h1{font-size:28px}em{color:#ceff58;margin-right:30px;font-weight:900;letter-spacing:2px}
  main{position:relative;background:linear-gradient(#64869917 1px,transparent 1px),linear-gradient(90deg,#64869917 1px,transparent 1px);background-size:100px 100px}
  canvas{display:block;filter:drop-shadow(-7px 11px 6px #0a323333)}div{position:absolute;transform:translateX(-50%);text-align:center;white-space:nowrap;font-size:21px;font-weight:700}
  b{display:block;color:#34636c;font:600 18px/1.8 Arial;letter-spacing:.8px}
  #scout{left:260px;top:371px}#heavy{left:280px;top:806px}#jet{left:620px;top:529px}#transport{left:1160px;top:788px}
  footer{height:48px;border-top:1px solid #aac0cc;font-size:16px;color:#385860}
  </style><header><h1><em>AIRSHIFT</em>四机型比例对照</h1>三角洲模型　 /　同一正交镜头</header>
  <main><canvas></canvas><div id="scout">MH-33D　小鸟<b></b></div><div id="heavy">AH-1035D　武直<b></b></div>
  <div id="jet">F-45A　固定翼<b></b></div><div id="transport">CSV-35　运直<b></b></div></main>
  <footer>宽 × 长　/　游戏场景单位　/　含旋翼转过一圈的范围<span>每格 5 个单位</span></footer>`)
  await p.addScriptTag({content:bundle})
  await p.waitForFunction(()=>window.extents&&performance.getEntriesByType('resource').every(r=>r.duration>=0))
  await p.waitForTimeout(300)
  const sizes=await p.evaluate(()=>{window.paint();return window.extents})
  assert(sizes.transport.x>3*sizes.scout.x)
  await p.screenshot({path:dir+'/airframe-scale.jpg',quality:95})
  assert.deepEqual(errors,[])
  console.log(sizes)
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
