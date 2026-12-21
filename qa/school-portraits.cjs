// Bake four static thumbnails from the same supplied fleet as the showroom.
// The school is usable without keeping four extra renderers active.
const {chromium}=require('playwright'),{buildSync}=require('esbuild'),fs=require('node:fs')
;(async()=>{
 const browser=await chromium.launch({channel:'msedge',args:['--enable-unsafe-swiftshader']})
 try{
  const p=await browser.newPage({offline:true})
  const result=buildSync({stdin:{resolveDir:process.cwd(),contents:`
   import * as T from 'three'
   import {instanceFor} from './src/local-model.js'
   const gl=new T.WebGLRenderer({alpha:true,antialias:true,preserveDrawingBuffer:true})
   gl.setSize(760,460)
   const cam=new T.OrthographicCamera(-380,380,230,-230,.1,5000)
   cam.position.set(0,0,1200)
   const stage=new T.Scene()
   stage.add(new T.HemisphereLight(0xe1f2ff,0xada78e,3))
   for(const [x,y,z,color,intensity] of [[-.8,1,1,0xffead7,3.8],[1,1,-.6,0x86ddff,6.4],[0,0,1,0xcdf5ff,1.7]]){
    const d=new T.DirectionalLight(color,intensity);d.position.set(x,y,z);stage.add(d)
   }
   window.portrait=async id=>{
    const ready=new Promise(resolve=>{T.DefaultLoadingManager.onLoad=resolve})
    const model=instanceFor(id,{modelDetail:'viewer'})
    await ready
    model.animate({time:.11,throttle:.1,vtolBlend:id==='jet'?0:1})
    const mount=new T.Group()
    mount.add(model.group)
    mount.rotation.set(id==='jet'?-.44:-.23,id==='transport'?2.37:2.12,id==='jet'?-.16:-.09,'YXZ')
    stage.add(mount)
    const box=new T.Box3().setFromObject(mount,true)
    const size=box.getSize(new T.Vector3()),scale=Math.min(710/size.x,418/size.y)
    mount.scale.setScalar(scale);mount.position.copy(box.getCenter(new T.Vector3())).multiplyScalar(-scale)
    gl.render(stage,cam);stage.remove(mount)
    return gl.domElement.toDataURL('image/webp',.94).split(',')[1]
   }`},bundle:true,write:false})
  await p.addScriptTag({content:result.outputFiles[0].text})
  for(const id of ['jet','scout','heavy','transport']){
   const data=await p.evaluate(id=>window.portrait(id),id)
   fs.writeFileSync('assets/school-'+id+'.webp',Buffer.from(data,'base64'))
  }
 }finally{await browser.close()}
})()
