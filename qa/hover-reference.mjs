// Ring offsets in 1080p screen pixels and minimap headings from
// 01-39-07. Times are indexed by original 60 fps video frames.
// The shoulder view has no attitude ladder. The starting pose is an
// estimate. No raw mouse counts were recorded; only keys are replayed.
import {Flight,cameraView} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {pathToFileURL} from 'node:url'

const deg=Math.PI/180
const period=[[10073,10078],[10140,10152],[10189,10193],[10207,10212],[10230,10239],
 [10248,10268],[10300,10307],[10339,10348],[10369,10380],[10401,10413],[10426,10436],
 [10456,10471],[10473,10481],[10486,10497]]
const ring=new Map([[10068,-3],[10080,-7],[10092,-18],[10104,-13],[10116,-6],[10128,10],
 [10140,10],[10152,-9],[10164,-24],[10176,-17],[10188,-8],[10200,-9],[10212,-11],
 [10224,-15],[10272,-45],[10284,-38],[10296,-22],[10332,-12],[10368,-16],[10416,-22],
 [10428,-26],[10452,-30],[10476,-30]])
const map=new Map([292,284,280,272,264,250,234,218,206,190,176,166,154,146,130,114].map((h,i)=>[10080+24*i,h]))
const avg=a=>a.reduce((x,y)=>x+y,0)/a.length
export function hoverReference(hz=120,pitch=-80,bank=35){
 const opt=pilotOptions({airframe:'jet',duration:0})
 const s=new Flight(0,1,0,opt)
 s.armed=false;s.targets=[]
 s.yaw=290*deg;s.pitch=pitch*deg;s.bank=s.viewBank=bank*deg
 s.vertical=true;s.vtolBlend=1;s.zoom=1;s.zoomLatch=true
 s.pos.y=620;s.vel.set(-6,-18,-22)
 let frame
 const key=k=>+(k==='KeyQ'&&frame>=10122||k==='KeyD'&&frame>=10114&&frame<10117||
  k==='KeyA'&&period.some(([start,end])=>frame>=start&&frame<end))
 const controls={key,dx:0,dy:0,roll:0,pitch:0,lift:0,yaw:0}
 const horizontal=[],heading=[]
 for(frame=10065;frame<=10476;frame++){
  if(ring.has(frame))horizontal.push(Math.abs(1080*cameraView(s).offsetX-ring.get(frame)))
  if(map.has(frame)){
   const delta=s.yaw-map.get(frame)*deg
   heading.push(Math.abs(Math.atan2(Math.sin(delta),Math.cos(delta)))/deg)
  }
  for(let i=0;i<hz/60;i++)s.step(1/hz,controls)
 }
 return {screen:avg(horizontal),heading:avg(heading),peak:Math.max(...heading),samples:horizontal.length}
}
if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
 for(const hz of [60,120,240])console.log('Jet hover key replay',hz,hoverReference(hz))
}
