import {Flight,cameraView} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {exercise} from '../src/exercise.js'
import assert from 'node:assert/strict'
let seed=210, ticks=0, waves=0, sorties=0
Math.random=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296)
for(const terrain of ['coast','valley'])for(const airframe of ['scout','heavy','transport','jet'])for(const type of [0,1,2,3,4,5,6,7,8,9]){
 const s=new Flight(2,1,0,{...pilotOptions({airframe,startHeight:180,terrain,duration:0}),exercise:type?exercise([type]):exercise()})
 sorties++
 let n=0
 const ctl={dx:0,dy:0,lift:0,pitch:0,yaw:0,roll:0,key:k=>+(k==='Fire'||k==='Space'&&airframe!=='jet'||k==='KeyD'&&n%900<90)}
 for(n=0;n<3600;n++){
  if(s.death)s.returnToBattle()
  if(n===880)s.special()
  if(n===2300)s.repair()
  if(n%300===0){s.cycleSlot();s.setPilot(!s.pilot)}
  s.step(1/120,ctl)
  ticks++
  if(n%30===0){
   assert(Number.isFinite(s.energy+s.vel.length()+s.pos.length()+cameraView(s).cam.length()))
   for(const o of s.threats)assert(Number.isFinite(o.pos.length()+o.traveled))
   for(const p of s.pulses)assert(Number.isFinite(p.pos.length()+p.travel))
  }
 }
 waves+=s.wave
}
console.log({sorties,ticks,waves})
