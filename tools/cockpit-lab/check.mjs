import {build} from 'esbuild'
import {experiment} from './build.mjs'
import {readFile} from 'node:fs/promises'
import assert from 'node:assert/strict'
import {fileURLToPath} from 'node:url'
import {simulate as original} from './run.js'
const bundle=await build({entryPoints:[fileURLToPath(new URL('run.js',import.meta.url))],bundle:true,plugins:[experiment],write:false,format:'esm',platform:'node'})
const {simulate,sample,trials}=await import('data:application/javascript;base64,'+Buffer.from(bundle.outputFiles[0].contents).toString('base64'))
const degrees=x=>x*180/Math.PI
const numbers=p=>[p.time,p.bank,p.pitch,p.yaw,...p.pos.toArray(),p.zoom,...p.vel.toArray()]
const compare=(a,b)=>assert.deepEqual(a.map(numbers),b.map(numbers))
for(const airframe of ['scout','heavy','jet','transport']){
 const clip=sample({airframe,reverse:true})
 const [a,b,c,d]=trials.map(t=>simulate(clip,t))
 compare(a,original(clip,'A'))
 const end=a.length-1
 console.log(airframe,'final pitch, yaw, bank', [a,b,c,d].map(t=>[t[end].pitch,t[end].yaw,t[end].bank].map(r=>+degrees(r).toFixed(2))))
 for(const v of [b,c,d])assert(v.some((p,i)=>Math.hypot(p.pitch-a[i].pitch,p.yaw-a[i].yaw)>1e-4))
 for(const fps of [60,120,144]){
  const rows=Array.from({length:fps*3},(_,i)=>({dt:1/fps,pilot:i>fps*.42,vertical:airframe!=='jet',
   keys:['KeyE',...(i>fps?['Mouse2','ArrowDown']:[])],dx:4,dy:-5}))
  const run={...clip,rows}
  compare(simulate(run,'A'),original(run,'A'))
  const keysOnly={...clip,rows:rows.map(r=>({...r,dx:0,dy:0,keys:[...r.keys,'KeyD']}))}
  for(const t of trials)compare(simulate(keysOnly,t),original(keysOnly,'A'))
  const outside={...clip,rows:rows.map(r=>({...r,pilot:false}))}
  compare(simulate(outside,'B'),original(outside,'A'))
 }
}
for(const file of process.argv.slice(2)){
 const clip=JSON.parse(await readFile(file,'utf8'))
 assert.equal(clip.format,'airshift-input-2.0.5-1')
 const replay=simulate(clip,clip.recorded)
 assert.equal(replay.length,clip.poses.length)
 const maxError=Math.max(...replay.map((p,i)=>Math.max(...numbers(p).map((x,j)=>Math.abs(clip.poses[i][j]-x)))))
 console.log(file,'frames',clip.rows.length,'maximum scalar error (without building collisions)',maxError)
 assert(maxError<1e-8)
}
