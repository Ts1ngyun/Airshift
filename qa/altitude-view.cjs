// Reproduce high-angle pavement shimmer with a subpixel camera displacement.
// Measure only projected highway pixels. The river, props and sky are excluded.
const {chromium}=require('playwright'),{buildSync}=require('esbuild')
const fs=require('node:fs'),assert=require('node:assert/strict')
;(async()=>{
 const browser=await chromium.launch({channel:'msedge',args:['--enable-unsafe-swiftshader']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1280,height:800}})
  const errors=[]
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  p.on('pageerror',e=>errors.push(e.message))
  const folder='.work/205/'+(process.argv[2]||'current')
  fs.mkdirSync(folder,{recursive:true})
  await p.setContent('<body style="margin:0"><canvas></canvas></body>')
  const js=buildSync({stdin:{resolveDir:process.cwd(),contents:`
   import * as T from 'three'
   import {nearAt} from './src/pavement.js'
   import {valley} from './src/valley.js'
   import {roadX,roadZ} from './src/region.js'
   const canvas=document.querySelector('canvas'),w=1280,h=800
   const r=new T.WebGLRenderer({canvas,antialias:true,preserveDrawingBuffer:true})
   r.setSize(w,h)
   const scene=new T.Scene(),map=valley(scene,'low')
   const camera=new T.PerspectiveCamera(65,w/h,.35,5200)
   const ctx=document.createElement('canvas').getContext('2d',{willReadFrequently:true})
   ctx.canvas.width=w;ctx.canvas.height=h
   window.check=({alt,airport,quality})=>{
    map.setQuality(quality)
    camera.near=nearAt(alt);camera.updateProjectionMatrix()
    const x=airport?880:36,z=airport?451:860
    camera.rotation.set(-.82,.063,0,'YXZ')
    const ids=[],v=new T.Vector3()
    let prev,total=0,changes=0,max=0
    for(let i=0;i<5;i++){
     camera.position.set(x,alt+4+i*.05,z)
     map.tick(camera,{time:0,pos:camera.position})
     r.render(scene,camera)
     if(!i)for(let j=0;j<h;j++)for(let k=0;k<w;k++){
      v.set((k+.5)/w*2-1,1-(j+.5)/h*2,0).unproject(camera).sub(camera.position)
      const u=(4.23-camera.position.y)/v.y
      if(u<=0)continue
      const a=x+v.x*u,b=z+v.z*u
      if(airport?Math.abs(a-876)<32&&Math.abs(b+480)<620:
       (Math.abs(b)<760&&roadX.some(r=>Math.abs(a-r)<8.9)||Math.abs(a)<565&&(a< -305||a> -90)&&roadZ.some(r=>Math.abs(b-r)<8.9)))ids.push((j*w+k)*4)
     }
     ctx.drawImage(canvas,0,0)
     const data=ctx.getImageData(0,0,w,h).data
     if(prev)for(const k of ids){
      const d=Math.abs(data[k+1]-prev[k+1])
      total+=d;max=Math.max(max,d);if(d>=20)changes++
     }
     prev=data
    }
    return {alt,quality,airport,pixels:ids.length,mean:+(total/ids.length/4).toFixed(3),changed:+(100*changes/ids.length/4).toFixed(3),max,calls:r.info.render.calls,triangles:r.info.render.triangles}
   }`},bundle:true,write:false}).outputFiles[0].text
  await p.addScriptTag({content:js})
  const results=[]
  for(const [alt,airport=false,quality='low'] of [[350],[401],[600],[800],[1100],[650,true],[620,false,'auto'],[900,false,'high']]){
   const row=await p.evaluate(opts=>window.check(opts),{alt,airport,quality})
   results.push(row)
   await p.screenshot({path:folder+'/'+alt+'.jpg',quality:96})
  }
  fs.writeFileSync(folder+'/metrics.json',JSON.stringify(results,null,2))
  console.table(results)
  assert.deepEqual(errors,[])
  for(const row of results){
   assert(row.pixels>10000)
   assert(row.mean<1.5&&row.changed<.25,JSON.stringify(row))
  }
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
