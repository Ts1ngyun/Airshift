// Offline model sheets. Run with node qa/fleet.cjs after installing the
// game dependencies and Playwright in .work or on the normal Node path.
const assert=require('node:assert/strict')
const fs=require('node:fs')
const path=require('node:path')
const {buildSync}=require('esbuild')
const root=path.resolve(__dirname,'..'),out=path.join(root,'.work')
const {chromium}=require(require.resolve('playwright',{paths:[out,root]}))
const channel=process.env.CHANNEL||'msedge'
const version=require('../package.json').version.split('.').slice(0,2).join('.')
const mark=fs.readFileSync(path.join(root,'assets/mark.svg'),'utf8')
const viewport={width:2304,height:1160}

const sheet=`<!doctype html><html lang="zh-CN"><meta charset="UTF-8">
<style>
*{box-sizing:border-box;margin:0}
body{color:#112635;background:#edf2f1;font-family:Arial,"PingFang SC","Microsoft YaHei",sans-serif}
header{height:132px;background:#102432;color:#f6faf9;display:flex;align-items:center;padding:0 62px;gap:22px}
header svg{width:73px}
b{font-size:49px;font-weight:900;letter-spacing:1.5px;transform:skew(-9deg)}
h1{font-size:34px;font-weight:600;border-left:1px solid #ffffff48;line-height:46px;letter-spacing:4px;padding-left:37px;margin-left:14px}
#density{margin-left:auto;display:flex;align-items:center;gap:14px;color:#d1ff67;font-size:25px;font-weight:600}
#density i{width:12px;height:25px;background:currentColor;transform:skewX(-24deg);margin-right:-9px}
#density.low i:not(:first-child){opacity:.25}
#density span{margin-left:16px}
main{padding:18px 64px 0}
section:first-child{height:518px}
section:last-child{height:406px}
h2{height:68px;display:flex;align-items:center;gap:17px;font-size:24px;letter-spacing:2px}
h2::before{content:"";width:6px;height:22px;background:#00887d;transform:skewX(-18deg)}
h2::after{content:"";flex:1;height:1px;background:#a8baba}
small{font:700 16px Arial;letter-spacing:3px;color:#4d7479}
.row{display:grid;grid-template-columns:repeat(4,minmax(0,1fr))}
#ground{grid-template-columns:repeat(6,minmax(0,1fr))}
figure{position:relative;text-align:center;padding-bottom:18px;background:radial-gradient(ellipse at 50% 38%,#ffffffc7,transparent 72%)}
figure+figure::before{position:absolute;content:"";left:0;top:14px;bottom:18px;width:1px;background:#c5d3d4}
canvas{width:100%;height:auto;display:block}
figcaption{font-weight:650;font-size:28px;line-height:42px;letter-spacing:.4px}
.detail{font-size:17px;line-height:30px;letter-spacing:1px;color:#48616b;font-variant-numeric:tabular-nums}
footer{height:78px;margin:8px 64px 0;border-top:1px solid #a8baba;display:flex;align-items:center;justify-content:space-between;font-size:18px;letter-spacing:1px;color:#526d77}
</style>
<header>${mark}<b>AIRSHIFT</b><h1>载具图鉴</h1><div id="density"><i></i><i></i><i></i><span></span></div></header>
<main>
<section><h2>空中载具<small>AIR</small></h2><div class="row" id="air"></div></section>
<section><h2>地面载具<small>GROUND</small></h2><div class="row" id="ground"></div></section>
</main>
<footer><span>AIRSHIFT　/　${version}</span><span>各模型按展示区域缩放，尺寸比例不同</span></footer>
</html>`

// Render both procedural detail settings and the supplied fleet offline.
const bundle=buildSync({bundle:true,write:false,stdin:{resolveDir:root,contents:`
import * as T from 'three'
import {instanceFor} from './src/local-model.js'
import {makeTarget} from './src/targets.js'
import {makeAirframe} from './src/airframes.js'
import {SourceModels} from './src/source-models.js'
import {units} from './src/units.js'

const width=480,height=316
const renderer=new T.WebGLRenderer({antialias:true,alpha:true,preserveDrawingBuffer:true})
renderer.setPixelRatio(2)
renderer.setSize(width,height)
renderer.shadowMap.enabled=true
renderer.shadowMap.type=T.PCFShadowMap
const scene=new T.Scene(),camera=new T.OrthographicCamera(-1,1,1,-1,.1,180)
const sun=new T.DirectionalLight(0xfff3dc,2.54)
sun.position.set(-23,62,29)
sun.castShadow=true
sun.shadow.mapSize.set(1024,1024)
Object.assign(sun.shadow.camera,{left:-16,right:16,top:16,bottom:-16,near:5,far:130})
sun.shadow.normalBias=.018
sun.shadow.bias=-.0002
sun.shadow.radius=3.5
const rim=new T.DirectionalLight(0xc2ebff,1.75)
rim.position.set(18,11,-32)
const fill=new T.DirectionalLight(0xeaf9ff,.75)
fill.position.set(5,5,17)
const floor=new T.Mesh(new T.PlaneGeometry(80,80),new T.ShadowMaterial({color:0x1a394b}))
floor.rotation.x=-Math.PI/2
floor.receiveShadow=true
scene.add(sun,sun.target,rim,fill,new T.HemisphereLight(0xe8f4ff,0xb3bdc1,1.27),floor)

function model(id,quality,air){
 if(quality==='viewer'){
  const actor=instanceFor(id,{modelDetail:'viewer'})
  actor.animate({time:.105,throttle:.56,vtolBlend:id==='jet'?0:1})
  return actor.group
 }
 if(air){
  const frame=makeAirframe(id,quality)
  frame.animate({time:.105,throttle:.56,vtolBlend:id==='jet'?0:id==='transport'?.73:1})
  return frame.group
 }
 if(id==='aa'){
  const layer=new T.Group()
  new SourceModels(layer).draw({time:0,opt:{quality},threats:[{source:{kind:'aa',pos:new T.Vector3()}}]})
  return layer
 }
 return makeTarget(id,quality)
}

function draw(id,quality,air){
 const group=model(id,quality,air)
 const yaw=id==='scout'?63:id==='jet'?51:id==='transport'?46:56
 const angle=id==='jet'?36:air?19:23
 group.rotation.y=(air||id==='aa'||quality==='viewer'?Math.PI:0)-T.MathUtils.degToRad(yaw)
 scene.add(group)
 group.updateMatrixWorld(true)
 const pitch=T.MathUtils.degToRad(angle)
 camera.position.set(0,70*Math.sin(pitch),70*Math.cos(pitch))
 camera.lookAt(0,0,0)
 camera.updateMatrixWorld(true)

 // Project actual vertices, including the tilting rotors, to centre each
 // silhouette. A world-aligned bounding box made diagonal models too small.
 const bounds=new T.Box3(),point=new T.Vector3()
 let triangles=0,base=Infinity
 group.traverseVisible(o=>{
  if(!o.isMesh)return
  const geometry=o.geometry,p=geometry.attributes.position
  triangles+=(geometry.index?.count??p.count)/3
  for(let i=0;i<p.count;i++){
   point.fromBufferAttribute(p,i).applyMatrix4(o.matrixWorld)
   base=Math.min(base,point.y)
   bounds.expandByPoint(point.applyMatrix4(camera.matrixWorldInverse))
  }
 })
 const centre=bounds.getCenter(new T.Vector3()),size=bounds.getSize(new T.Vector3())
 const pixel=Math.max(size.x/(air?432:384),size.y/(air?254:239))
 const halfW=width*pixel*.5,halfH=height*pixel*.5
 const cy=centre.y-6*pixel
 Object.assign(camera,{left:centre.x-halfW,right:centre.x+halfW,top:cy+halfH,bottom:cy-halfH})
 camera.updateProjectionMatrix()
 sun.position.x=air?-6:-23
 floor.position.y=base-(air?1.08:.01)
 floor.material.opacity=air?.105:.24
 renderer.render(scene,camera)
 const canvas=document.createElement('canvas')
 canvas.width=width*2;canvas.height=height*2
 canvas.getContext('2d').drawImage(renderer.domElement,0,0)
 scene.remove(group)
 const figure=document.createElement('figure'),caption=document.createElement('figcaption'),detail=document.createElement('div')
 caption.textContent=units[id]
 detail.className='detail'
 detail.textContent=triangles.toLocaleString('en-US')+' 个三角面'
 figure.append(canvas,caption,detail)
 document.getElementById(air?'air':'ground').append(figure)
 return triangles
}
window.renderFleet=async quality=>{
 if(quality==='viewer'){
  const ready=[]
  for(const id of Object.keys(units))model(id,quality).traverse(m=>{
   const tex=m.material?.map
   if(tex)ready.push(tex.image?tex.image.decode():new Promise((resolve,reject)=>{
    const until=performance.now()+8000
    function wait(){
     if(tex.image)resolve()
     else if(performance.now()>until)reject(new Error('Texture load failed: '+id))
     else requestAnimationFrame(wait)
    }
    wait()
   }))
  })
  await Promise.all(ready)
 }
 const density=document.getElementById('density')
 density.className=quality
 density.querySelector('span').textContent=quality==='viewer'?'三角洲　/　载具模型':quality==='low'?'低面模型　LOW':'高面模型　HIGH'
 for(const row of document.querySelectorAll('.row'))row.replaceChildren()
 const counts={}
 for(const id of ['scout','heavy','transport','jet'])counts[id]=draw(id,quality,true)
 for(const id of ['standard','runner','hauler','aa','tank','lightTank'])counts[id]=draw(id,quality,false)
 return counts
}
`}}).outputFiles[0].text

async function main(){
 fs.mkdirSync(out,{recursive:true})
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const page=await browser.newPage({viewport,offline:true}),errors=[]
  page.on('pageerror',e=>errors.push(String(e)))
  page.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  await page.setContent(sheet)
  await page.addScriptTag({content:bundle})
  let low
  for(const quality of ['low','high','viewer']){
   const counts=await page.evaluate(q=>window.renderFleet(q),quality)
   await page.evaluate(()=>document.fonts.ready.then(()=>true))
   const names=await page.locator('figcaption').allTextContents()
   assert.equal(new Set(names).size,10)
   assert(names.every(Boolean))
   assert.equal(await page.evaluate(()=>document.documentElement.scrollHeight),viewport.height)
   for(const [id,n] of Object.entries(counts)){
    assert(n>0&&Number.isInteger(n))
    if(quality==='high')assert(n>low[id],id+' detail did not increase')
   }
   if(quality==='low')low=counts
   assert.deepEqual(errors,[])
   const file=path.join(out,channel+'-fleet-'+quality+'.jpg')
   await page.screenshot({path:file,quality:96})
   console.log(file,counts)
  }
 }finally{await browser.close()}
}
main().catch(error=>{console.error(error);process.exitCode=1})
