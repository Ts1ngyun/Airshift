// Screen-space stability at five adjacent camera heights. Reproject the
// actual curved, graded roads, not points from a flat plane.
const {chromium}=require('playwright'),{buildSync}=require('esbuild')
const fs=require('node:fs'),assert=require('node:assert/strict')
;(async()=>{
 const browser=await chromium.launch({channel:process.env.CHANNEL||'msedge',args:['--enable-unsafe-swiftshader']})
 const root='.work/206/coast-stability'
 fs.mkdirSync(root,{recursive:true})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1280,height:800}})
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text().slice(0,460))})
  await p.setContent('<body style="margin:0"><canvas></canvas></body>')
  const source=buildSync({stdin:{resolveDir:process.cwd(),contents:`
import * as T from 'three'
import {roads,roadAt,coastGround,strip} from './src/coast.js'
import {nearAt} from './src/pavement.js'
import {seaCliffs} from './src/coast-scene.js'
const canvas=document.querySelector('canvas'),w=1280,h=800
const renderer=new T.WebGLRenderer({canvas,antialias:true,preserveDrawingBuffer:true})
renderer.setSize(w,h)
const scene=new T.Scene(),field=seaCliffs(scene,'low')
const camera=new T.PerspectiveCamera(65,w/h,.35,5200)
const ctx=document.createElement('canvas').getContext('2d',{willReadFrequently:true})
ctx.canvas.width=w;ctx.canvas.height=h
const road=[],airport=[]
const push=(layer,x,z)=>layer.push(new T.Vector3(x,coastGround(x,z)+.06,z))
for(const [id,r]of roads.entries()){
 for(let s=0;s<=r.length;s+=2.5){
  const {x,z,angle}=roadAt(id,s)
  for(const dx of [-3,-1,1,3])push(road,x+dx*Math.cos(angle),z-dx*Math.sin(angle))
 }
}
for(let z=-strip.length/2;z<strip.length/2;z+=2)for(let x=-30;x<=30;x+=2)push(airport,strip.x+x,strip.z+z)
window.check=({height,quality,runway})=>{
 field.setQuality(quality)
 const x=runway?strip.x:57,z=runway?475:830
 camera.near=nearAt(height);camera.updateProjectionMatrix()
 camera.rotation.set(-.82,.063,0,'YXZ')
 const indices=new Set(),projected=new T.Vector3(),ray=new T.Vector3()
 let prev,total=0,changed=0,max=0
 for(let i=0;i<5;i++){
  camera.position.set(x,coastGround(x,z)+height+.05*i,z)
  field.tick(camera,{time:0,pos:camera.position})
  renderer.render(scene,camera)
  if(!i)for(const pt of (runway?airport:road)){
   projected.copy(pt).project(camera)
   if(Math.abs(projected.x)>=.998||Math.abs(projected.y)>=.998||projected.z>1||projected.z<0)continue
   const col=Math.floor((1+projected.x)*w*.5),row=Math.floor((1-projected.y)*h*.5)
   const index=(col+row*w)*4+1
   if(indices.has(index))continue
   ray.subVectors(pt,camera.position)
   const d=ray.length()
   if(field.blocked(camera.position,ray.normalize(),d,.75))continue
   indices.add(index)
  }
  ctx.drawImage(canvas,0,0)
  const data=ctx.getImageData(0,0,w,h).data
  if(prev)for(const j of indices){
   const diff=Math.abs(prev[j]-data[j])
   total+=diff
   if(diff>=20)changed++
   max=Math.max(max,diff)
  }
  prev=data
 }
 const n=indices.size
 return {height,quality,area:runway?'strip':'roads',pixels:n,mean:+(total/n/4).toFixed(4),
  changedPct:+(changed/n/4*100).toFixed(4),max,lost:renderer.getContext().isContextLost()}
}`},bundle:true,write:false}).outputFiles[0].text
  await p.addScriptTag({content:source})
  const rows=[]
  for(const [height,quality='low',runway=false]of [[401],[600],[800],[1100],[650,'low',true],[620,'auto'],[900,'high']]){
   const row=await p.evaluate(data=>window.check(data),{height,quality,runway})
   rows.push(row);console.log(JSON.stringify(row))
   assert(!row.lost&&row.pixels>1000)
   assert.deepEqual(errors,[])
   await p.screenshot({path:root+'/'+height+'.jpg',quality:93})
  }
  fs.writeFileSync(root+'/metrics.json',JSON.stringify(rows,null,2))
  for(const row of rows)assert(row.mean<1.5&&row.changedPct<.25,JSON.stringify(row))
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
