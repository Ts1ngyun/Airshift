// Exercise normal key sampling with a known hold, shifted within the draw
// frame. This is a numerical check. It does not measure device latency.
import {pathToFileURL} from 'node:url'
import {Flight} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {MotionKeys,stepFlight} from '../src/motion-keys.js'

export function tap(fps,phase,ms,exact=true){
 const s=new Flight(0,1,0,pilotOptions({airframe:'scout',duration:0}))
 const live=new Set(),motion=new MotionKeys(id=>live.has(id))
 // Use the actual steering input and integrator, isolating them from terrain.
 const plane={step:(h,k)=>{s.time+=h;s.steer(h,k)}}
 const input={key:exact?motion.key:id=>+live.has(id),dx:0,dy:0,pitch:0,yaw:0,roll:0,lift:0}
 const down=500+phase*1000/fps
 const edges=[[down,true],[down+ms,false]]
 let before=0
 for(let frame=1;frame<=fps*2;frame++){
  const now=frame*1000/fps
  while(edges.length&&edges[0][0]<=now){
   const [stamp,start]=edges.shift()
   if(start)live.add('KeyQ')
   else live.delete('KeyQ')
   if(exact)motion.changed('KeyQ',stamp)
  }
  stepFlight(plane,motion,input,now,(now-before)/1000)
  before=now
 }
 return -s.bank*180/Math.PI
}

export function span(fps,ms,exact=true){
 const results=Array.from({length:20},(_,i)=>tap(fps,(i+.45)/20,ms,exact))
 return [Math.min(...results),Math.max(...results)]
}

if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
 const range=arr=>arr.map(n=>n.toFixed(3)).join(' – ')
 const rows=[]
 for(const ms of [100,50,17])for(const fps of [24,30,60,75,90,144,165]){
  rows.push({ms,fps,'end of frame °':range(span(fps,ms,false)),'event timing °':range(span(fps,ms))})
 }
 console.table(rows)
}
