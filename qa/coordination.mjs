// The tap trace uses captured keyboard timings. The mixed inputs below
// are reproducible stress cases, not observations from a physical mouse.
import {pathToFileURL} from 'node:url'
import {Flight,presets} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {tracks,replayKeys} from '../src/flight-comparison.js'

export function mixedRun(airframe,keyMouse,hz=120,held=.2){
 const sim=new Flight(0,1,0,pilotOptions({airframe,keyMouse}))
 sim.setPilot(true)
 sim.bank=.8;sim.pitch=-.43
 if(airframe==='jet'){sim.vertical=true;sim.vtolBlend=1}
 const dt=1/hz
 const keys=new Set(['KeyD','KeyQ','ArrowDown'])
 const input={key:k=>+keys.has(k),dx:-1250*dt,dy:-1250*dt,lift:0,yaw:0,roll:0,pitch:0}
 let yaw=0,pitch=0,roll=0
 for(let i=0;i<Math.round(held*hz);i++){
  sim.time+=dt;sim.steer(dt,input)
  yaw+=sim.turn*dt;pitch+=sim.pitchRate*dt;roll+=sim.rollRate*dt
 }
 const deg=v=>+(v*180/Math.PI).toFixed(4)
 return {yaw:deg(yaw),pitch:deg(pitch),roll:deg(roll)}
}
if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
 for(const hz of [60,120,240]){
  const rows=[]
  for(const keyMouse of [false,true]){
   const d=replayKeys(tracks.heavyTaps,{...presets.kiana,keyMouse},hz)
   rows.push({hz,keyMouse,'heading MAE °':+d.yaw.toFixed(3),'bank MAE °':+d.bank.toFixed(3)})
  }
  console.table(rows)
 }
 console.log('Synthetic, 0.2 s. D + Q + pitch up, opposite mouse. Positive yaw and pitch expected.')
 console.table(['scout','heavy','jet','transport'].flatMap(airframe=>[false,true].map(keyMouse=>({airframe,keyMouse,...mixedRun(airframe,keyMouse)}))))
}
