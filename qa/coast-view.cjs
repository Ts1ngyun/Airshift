// Repeatable, offline screenshots of the same range, outside normal play.
const {chromium}=require('playwright')
const {buildSync}=require('esbuild')
const path=require('node:path')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const fs=require('node:fs')
const output='.work/206'
fs.mkdirSync(output,{recursive:true})
fs.writeFileSync(output+'/coast-view.html','<!doctype html><meta charset="UTF-8"><style>*{margin:0}canvas{position:absolute;inset:0;width:100%;height:100%}</style><canvas id="viewport"></canvas><canvas id="over"></canvas><script src="coast-view.js"></script>')
buildSync({stdin:{resolveDir:process.cwd(),contents:`
import {Flight,vec,cameraView} from './src/flight.js'
import {pilotOptions} from './src/settings.js'
import {World} from './src/world.js'
import {makeBindings} from './src/bindings.js'
import {exercise} from './src/exercise.js'
let boot=0
Math.random=()=>{boot=(Math.imul(boot,1664525)+1013904223)>>>0;return boot/4294967296}
const over=document.getElementById('over')
const view=new World(document.getElementById('viewport'),over,'low','coast')
const controls={key:()=>0,dx:0,dy:0,yaw:0,lift:0,roll:0,pitch:0}
window.frame=({x=0,y=430,z=355,a=0,p=0,b=0,q='low',map=false,hud=true,jet=false,seat=false,zoom=0,terrain='coast',scene='',kind='scout'})=>{
 const opt=pilotOptions({terrain,quality:q,airframe:jet?'jet':kind,shake:false,loadouts:{scout:['cannon20','infantry']}})
 opt.exercise=exercise([])
 const s=new Flight(2,1,0,opt,(name,detail)=>view.event(name,detail,s))
 s.bindings=makeBindings();s.time=21
 view.attach(s)
 s.pos.set(x,y,z);s.peak=y
 s.yaw=a;s.pitch=p;s.bank=b;s.viewBank=b*.18;s.pilot=seat;s.zoom=zoom
 s.mapOpen=map
 if(!hud){s.pilot=true;s.tutor=true;s.targets.forEach(t=>t.respawn=1);s.airPatrol.length=0;s.lasers=[];s.aa=[];over.style.display='none'}else over.style.display='block'
 if(scene==='supply'||scene==='cool'||scene==='ready'){
  s.pos.copy(s.supplySites[3]);s.pos.z+=scene==='cool'?126:86
  s.pos.x+=25
  if(scene==='cool')s.supplyCool=17
  if(scene==='supply'){s.supplySite=s.supplySites[3];s.supplyTime=.23}
  if(scene==='ready')s.energy=77
  for(let i=0;i<(scene==='ready'?64:1);i++)s.step(1/120,controls)
 }
 if(['hit','burst','kill','smoke','combo','dust'].includes(scene)){
  const t=s.targets[0]
  s.pilot=true
  s.pos.copy(t.pos).add(vec(0,28,96))
  s.pitch=-Math.atan2(28.8,96)+.021
  if(['kill','smoke','combo'].includes(scene))t.hp=1
  if(scene==='combo'){
   for(let i=1;i<=2;i++){
    const v=s.targets[i];v.hp=1;v.pos.copy(t.pos);v.pos.x+=16*(i===1?1:-1)
    s.registerHit(v,{p:s.profile});s.time+=.3
   }
  }
  if(scene==='burst'||scene==='dust')view.event(scene,t.pos.clone(),s)
  else s.registerHit(t,{p:s.profile})
  if(scene==='smoke')s.time+=.49
  for(let i=0;i<5;i++){s.time+=.016;view.draw(s,.016)}
 }
 view.draw(s,.016)
 const {calls,triangles}=view.renderer.info.render
 return {calls,triangles,field:view.mapId,clearance:s.pos.y-s.floor(s.pos.x,s.pos.z),lost:view.renderer.getContext().isContextLost()}
}
`},bundle:true,outfile:output+'/coast-view.js'})
const frames={
 port:{x:-599,y:135,z:830,a:-.692,p:-.438,q:'high',hud:false},
 quay:{x:-1028,y:138,z:398,a:2.30,p:-.32,q:'low',hud:false},
 crane:{x:-854,y:87,z:756,a:.47,p:-.36,q:'low',hud:false},
 horizon:{x:-417,y:333,z:-333,a:-1.812,p:-.18,seat:true},
 intro:{},bay:{x:-351,y:224,z:763,p:-.32,a:.163,jet:true},
 shore:{x:-462,y:186,z:-388,p:-.46,a:-2.91,seat:true,b:.3},
 cliff:{x:-67,y:338,z:-218,p:-.105,a:.37,q:'high',seat:true},
 sector:{x:-290,y:228,z:372,a:.68,p:-.37,seat:true},
 drift:{x:-162,y:122,z:291,a:.53,p:-.245,b:-.38,seat:true},
 approach:{x:951,y:211,z:545,p:-.165,jet:true},
 survey:{x:0,y:746,z:522,a:.175,p:-.84,hud:false},
 cover:{x:-251,y:357,z:490,a:.25,p:-.277,hud:false,q:'high'},
 ridge:{x:-574,y:311,z:265,a:.19,p:-.226,hud:false,q:'high'},
 deck:{x:-447,y:287,z:302,a:.344,p:-.195,hud:false,q:'high'},
 harbour:{x:-109,y:369,z:181,a:-.11,p:-.31,hud:false,q:'high'},
 cranes:{x:527,y:201,z:160,a:-.686,p:-.112,hud:false,q:'high'},
 coast:{x:-25,y:382,z:460,a:-.6,p:-.4,hud:false,q:'high'},
 summit:{x:-213,y:383,z:-145,a:.505,p:-.21,hud:false,q:'high'},
 sea:{x:2,y:186,z:-196,a:-1.39,p:-.12,hud:false,q:'low'},
 west:{x:-914,y:237,z:437,a:1.241,p:-.26,hud:false,q:'high'},
 field:{map:true},
 smoke:{scene:'smoke'},combo:{scene:'combo'},dust:{scene:'dust'},hit:{scene:'hit'},burst:{scene:'burst'},kill:{scene:'kill'},supply:{scene:'supply'},ready:{scene:'ready'},cool:{scene:'cool'},
 previous:{terrain:'valley',seat:true,p:-.27},returned:{a:.36,p:-.18,b:.35,seat:true}
}
;(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const w=Number(process.env.WIDTH)||1366,h=Math.round(w*9/16)
  const p=await browser.newPage({offline:true,viewport:{width:w,height:h}})
  const errors=[]
  p.on('pageerror',e=>errors.push(String(e)))
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text().slice(0,1080))})
  await p.goto(pathToFileURL(path.resolve(output,'coast-view.html')).href)
  // The first scene allocates all meshes and starts decoding fleet textures.
  await p.evaluate(()=>window.frame({}))
  await p.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve()))))
  for(const [name,opts] of Object.entries(frames)){
   if(process.argv.length>2&&!process.argv.includes(name))continue
   const data=await p.evaluate(v=>window.frame(v),opts)
   assert.equal(data.lost,false)
   assert.equal(data.field,opts.terrain||'coast')
   console.log(name,data.calls,data.triangles,Math.round(data.clearance))
   await p.screenshot({path:output+'/coast-'+name+'.jpg',quality:94})
   assert.deepEqual(errors,[])
  }
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
