// Bake a clean valley vista from the game itself for the offline hangar.
const {chromium}=require('playwright'),{buildSync}=require('esbuild'),fs=require('node:fs')
;(async()=>{
 const browser=await chromium.launch({channel:'msedge',args:['--enable-unsafe-swiftshader']})
 try{
  const page=await browser.newPage({viewport:{width:2048,height:1240},offline:true})
  await page.setContent('<body style="margin:0"><canvas></canvas></body>')
  const code=buildSync({stdin:{resolveDir:process.cwd(),contents:`
   import * as T from 'three'
   import {valley} from './src/valley.js'
   const renderer=new T.WebGLRenderer({canvas:document.querySelector('canvas'),antialias:true,preserveDrawingBuffer:true})
   const camera=new T.PerspectiveCamera(55,2048/1240,.2,5400)
   renderer.setSize(2048,1240)
   const scene=new T.Scene(),terrain=valley(scene,'high')
   window.draw=(x,y,z,yaw,pitch)=>{
    camera.position.set(x,y,z)
    camera.rotation.set(pitch,yaw,.065,'YXZ')
    terrain.tick(camera,{time:100,pos:camera.position})
    renderer.render(scene,camera)
   }
  `},bundle:true,write:false}).outputFiles[0].text
  await page.addScriptTag({content:code})
  fs.mkdirSync('.work/204',{recursive:true})
  for(const [i,pos] of [[0,[75,385,645,.25,-.10]],[1,[-312,315,388,-.48,-.04]],[2,[427,353,-92,-.1,-.06]]]){
   await page.evaluate(p=>window.draw(...p),pos)
   await page.screenshot({path:'.work/204/vista'+i+'.jpg',quality:94})
  }
 }finally{await browser.close()}
})()
