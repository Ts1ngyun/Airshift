// Offline contact sheet for the game's opaque models and remaining tracers.
// Run node qa/trail-view.cjs with Playwright available in .work or the project.
const assert=require('node:assert/strict')
const fs=require('node:fs')
const path=require('node:path')
const {buildSync}=require('esbuild')
const root=path.resolve(__dirname,'..'),out=path.join(root,'.work')
const {chromium}=require(require.resolve('playwright',{paths:[out,root]}))
const channel=process.env.CHANNEL||'msedge'
const version=require('../package.json').version
const mark=fs.readFileSync(path.join(root,'assets/mark.svg'),'utf8')
const sheet=`<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>外观图鉴</title>
<style>
*{box-sizing:border-box;margin:0}
body{background:#0c1925;color:#f4fbfe;font:500 24px Arial,"PingFang SC","Microsoft YaHei",sans-serif}
header,footer,h2,figure{display:flex;align-items:center}
header{height:124px;padding:0 64px;background:#112c3b;border-bottom:1px solid #315061;gap:22px}
header svg{width:74px}
header b{font:900 49px Arial;letter-spacing:1.5px;transform:skew(-9deg)}
h1{font-size:36px;letter-spacing:5px;padding-left:36px;margin-left:14px;border-left:1px solid #567180}
header span{color:#b9d3df;margin-left:auto;font-size:23px;letter-spacing:1px}
header i{color:#c3ff36;font-size:22px;font-style:normal;font-weight:bold}
main{padding:0 64px}
h2{height:78px;gap:15px;letter-spacing:2px;font-size:27px}
h2::before{content:'';width:6px;height:24px;background:var(--accent);transform:skewX(-18deg)}
h2 span{color:var(--accent);font:bold 17px Arial;letter-spacing:3px}
h2 i{height:1px;flex:1;background:#315061;margin:0 9px}
h2 small{font-size:20px;color:#a4c2ce;letter-spacing:.6px;font-weight:500}
section{--accent:#ff7c7e}
section:nth-child(2){--accent:#ffbd68}
section:nth-child(3){--accent:#77eaff}
.row{display:grid;background:#264454;gap:1px;grid-auto-flow:column;grid-auto-columns:1fr}
#incoming{grid-template-columns:repeat(3,minmax(0,1fr));grid-auto-flow:row}
figure{background:#112534;justify-content:center;flex-direction:column;height:126px;min-width:0;gap:5px}
canvas{display:block;width:284px;height:58px}
figcaption{font-size:23px;font-weight:600;letter-spacing:.35px}
#incoming figure{height:141px;display:grid;grid-template-columns:1fr 124px 124px;grid-template-rows:36px 94px;padding:5px 24px;gap:0 12px}
#incoming figcaption{font-size:24px;display:flex;align-items:center;grid-column:1/-1;gap:14px}
#incoming em{color:#f0a99c;font-style:normal;font-size:21px;font-weight:600;margin-left:auto}
#incoming b{color:#a4c3d3;font:bold 19px Arial;letter-spacing:1.5px}
#incoming canvas{width:100%;height:94px}
#incoming canvas+canvas{border-left:1px solid #32505d}
#player{gap:1px;display:grid;background:#264454}
#player figure{height:115px}
footer{height:90px;padding:0 64px;justify-content:space-between;font-size:20px;letter-spacing:.6px;color:#a4c2ce}
footer strong{color:#c3ff36;font:700 18px Arial;letter-spacing:2px}
</style>
<header>${mark}<b>AIRSHIFT</b><h1>外观图鉴</h1><span>飞行训练场</span><i>V ${version}</i></header>
<main>
<section><h2>来袭模型<span>09</span><i></i><small>从左到右为侧上方、正面、背面。右上角为练习代号。</small></h2><div id="incoming" class="row"></div></section>
<section><h2>地面载具<span>05</span><i></i><small>按车型查看曳光</small></h2><div id="ground" class="row"></div></section>
<section><h2>机载配装<span>11</span><i></i><small>机枪与机炮　/　火箭弹　/　导弹</small></h2><div id="player"></div></section>
</main>
<footer><span>使用游戏内模型和材质，各视图独立缩放。同一模型在警报前后保持原有配色，HUD 单独显示警报。</span><strong>AIRSHIFT　 /　 3D</strong></footer>
</html>`

// Present the same geometry and material as the offline game. Use one
// renderer for the sheet. A different orthographic camera frames each view.
const bundle=buildSync({bundle:true,write:false,stdin:{resolveDir:root,contents:`
import * as T from 'three'
import {World} from './src/world.js'
import {projectilePool,groundLights,playerStyles,incomingModels} from './src/trail-styles.js'
import {incoming,equipment} from './src/tuning.js'
import {units} from './src/units.js'

const el=tag=>document.createElement(tag)
const renderer=new T.WebGLRenderer({antialias:true,alpha:true})
renderer.setPixelRatio(2)
renderer.setClearColor(0x112534,0)
const camera=new T.OrthographicCamera(-1,1,1,-1,.1,140)
camera.up.set(0,0,1)
const scene=new T.Scene(),projectiles=projectilePool(scene)
const sun=new T.DirectionalLight(0xffedc7,2.87)
sun.position.set(400,392,590)
const fill=new T.DirectionalLight(0xd9ecff,2.4)
fill.position.set(-170,-430,148)
scene.add(new T.HemisphereLight(0xd6edff,0x99a5ad,1.26),sun,fill)
const stage={scene,projectiles,streaks:[],sparks:[]}
const pos=new T.Vector3(),dir=new T.Vector3(0,1,0)
const cam=new T.Vector3(65,0,0)
const info={models:0,tracers:0,views:0}
function present(style,type){
 if(type){
  const threats=[{type,delay:0,pos,dir,traveled:60}]
  World.prototype.drawStreaks.call(stage,{threats},{cam,dir})
  if(stage.streaks.length)throw Error('Unexpected incoming light or ribbon')
 }else projectiles.paint(style,pos,dir,style.draw?65:230,60)
 projectiles.finish()
 const active=scene.children.filter(o=>o.visible&&o.isMesh)
 if(active.length!==1)throw Error('Expected one visible mesh')
 const model=active[0]
 if(style.draw){
  if(!model.material.isMeshLambertMaterial||model.material.transparent)throw Error('Unexpected model material')
  info.models++
 }else info.tracers++
 return model
}
function view(model,x,y,z,width,height){
 camera.position.set(x,y,z)
 camera.lookAt(0,0,0)
 camera.updateMatrixWorld()
 model.updateMatrixWorld()
 const transform=new T.Matrix4().multiplyMatrices(camera.matrixWorldInverse,model.matrixWorld)
 const bounds=new T.Box3(),v=new T.Vector3(),positions=model.geometry.attributes.position
 for(let i=0;i<positions.count;i++)bounds.expandByPoint(v.fromBufferAttribute(positions,i).applyMatrix4(transform))
 const centre=bounds.getCenter(v)
 const scale=Math.max((bounds.max.x-bounds.min.x)/width,(bounds.max.y-bounds.min.y)/height)*.565
 Object.assign(camera,{left:centre.x-width*scale,right:centre.x+width*scale,top:centre.y+height*scale,bottom:centre.y-height*scale})
 camera.updateProjectionMatrix()
 renderer.setSize(width,height)
 renderer.render(scene,camera)
 const c=el('canvas')
 c.width=renderer.domElement.width;c.height=renderer.domElement.height
 c.getContext('2d').drawImage(renderer.domElement,0,0)
 info.views++
 return c
}
function body(style){
 const obj=present(style)
 return style.draw?view(obj,48,17,30,284,58):view(obj,48,0,0,284,58)
}
function label(figure,tag,value){
 const text=el(tag)
 text.textContent=value
 figure.append(text)
}
// Store one side/front pair per row for the lobby. The game only needs a
// transparent image in its menu, so it creates no second WebGL context.
const strip=el('canvas')
strip.width=320;strip.height=100*(incoming.length-1)
const thumbnail=strip.getContext('2d')
for(let type=1;type<incoming.length;type++){
 const spec=incoming[type],figure=el('figure')
 const caption=el('figcaption')
 label(caption,'b',String(type).padStart(2,'0'))
 label(caption,'span',spec.name)
 label(caption,'em',spec.code)
 const obj=present(incomingModels[spec.style],type)
 const angle=view(obj,48,16,33,355,94),front=view(obj,0,60,0,124,94)
 figure.append(caption,angle,front,view(obj,0,-60,0,124,94))
 const y=100*(type-1)
 // Reframe the two views independently to fill a compact selector.
 for(const [img,left,width] of [[angle,0,212],[front,220,100]]){
  const {data}=img.getContext('2d').getImageData(0,0,img.width,img.height)
  let x1=img.width,y1=img.height,x2=-1,y2=-1
  for(let i=0;i<data.length;i+=4)if(data[i+3]){
   const x=i/4%img.width,v=Math.floor(i/4/img.width)
   x1=Math.min(x1,x);x2=Math.max(x2,x);y1=Math.min(y1,v);y2=Math.max(y2,v)
  }
  if(x1>x2||y1>y2)throw Error('Empty lobby view')
  const w=x2-x1+1,h=y2-y1+1,k=Math.min((width-6)/w,88/h)
  thumbnail.drawImage(img,x1,y1,w,h,left+(width-w*k)/2,y+(100-h*k)/2,w*k,h*k)
 }
 document.getElementById('incoming').append(figure)
}
function group(row,items,styles,name){
 for(const key of items){
  const figure=el('figure')
  figure.append(body(styles[key]))
  label(figure,'figcaption',name(key))
  row.append(figure)
 }
}
group(document.getElementById('ground'),Object.keys(groundLights),groundLights,id=>id==='aa'?'LAV-AA · 30 mm 机炮':units[id])
for(const keys of [['mg762','cannon20','cannon25','cannon30'],['infantry','vehicle','rocket70'],['wire','ground','airMissile','jetRadar']]){
 const row=el('div')
 row.className='row'
 group(row,keys,playerStyles,id=>equipment[id].name)
 document.getElementById('player').append(row)
}
window.lobbyStrip=strip.toDataURL()
window.guide=info
`}}).outputFiles[0].text

async function main(){
 fs.mkdirSync(out,{recursive:true})
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const page=await browser.newPage({viewport:{width:2160,height:1300},offline:true})
  const errors=[]
  page.on('pageerror',e=>errors.push(e.message))
  page.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  await page.setContent(sheet)
  await page.addScriptTag({content:bundle})
  await page.evaluate(()=>document.fonts.ready.then(()=>true))
  assert.deepEqual(errors,[])
  assert.deepEqual(await page.evaluate(()=>window.guide),{models:16,tracers:9,views:43})
  const summary=await page.evaluate(()=>{
   const figures=[...document.querySelectorAll('figure')]
   const canvases=[...document.querySelectorAll('canvas')]
   return {
    size:[document.documentElement.scrollWidth,document.documentElement.scrollHeight],
    groups:[...document.querySelectorAll('section')].map(s=>s.querySelectorAll('figure').length),
    clipped:figures.filter(f=>f.scrollWidth>f.clientWidth||f.scrollHeight>f.clientHeight).map(f=>f.innerText),
    blank:canvases.filter(c=>{
     const bytes=c.getContext('2d').getImageData(0,0,c.width,c.height).data
     let painted=0
     for(let i=0;i<bytes.length;i+=4){
      if(bytes[i+3]>80&&++painted>c.width*c.height*.005)return false
     }
     return true
    }).length
   }
  })
  const png=await page.evaluate(()=>window.lobbyStrip.split(',')[1])
  fs.writeFileSync(path.join(out,channel+'-arrival-views.png'),Buffer.from(png,'base64'))
  const file=path.join(out,channel+'-trail-guide.jpg')
  await page.screenshot({path:file,quality:96,fullPage:true})
  assert.deepEqual(summary,{size:[2160,1346],groups:[9,5,11],clipped:[],blank:0})
  console.log(file,summary)
 }finally{await browser.close()}
}
main().catch(e=>{console.error(e);process.exitCode=1})
