import {magazineMode} from './magazine.js'
import {equipment,racks} from './tuning.js'

// Percentages are local to one item on one aircraft. Omit neutral records
// so an older profile, a reset page and a fresh installation agree.
const neutral=Object.freeze({speed:100,drop:100})
const limits={speed:[50,150],drop:[0,200],rate:[50,200],reload:[25,300],cooling:[25,300]}
const record=v=>v&&typeof v==='object'&&!Array.isArray(v)
const allowed=(frame,id)=>Object.hasOwn(racks,frame)&&racks[frame].some(slot=>slot.includes(id))
export function hasDrop(id){
 const p=equipment[id]
 return p.drop>0&&!p.lock&&!p.wire
}
const cycle=id=>magazineMode(id)==='ammo'?'reload':'cooling'
function clean(id,raw){
 const percent=axis=>{
  const [min,max]=limits[axis],n=raw?.[axis]
  return Number.isInteger(n)&&n>=min&&n<=max?n:100
 }
 const values={speed:percent('speed'),drop:hasDrop(id)?percent('drop'):100}
 for(const axis of ['rate',cycle(id)])if(percent(axis)!==100)values[axis]=percent(axis)
 return values
}
export function feelFrom(saved){
 const result={}
 if(!record(saved))return result
 for(const [frame,slots] of Object.entries(racks)){
  const source=saved[frame]
  if(!record(source))continue
  for(const id of slots.flat()){
   if(!record(source[id]))continue
   const values=clean(id,source[id])
   if(Object.values(values).every(v=>v===100))continue
   result[frame]??={}
   result[frame][id]=values
  }
 }
 return result
}
export function setFeel(opt,id,axis,value){
 const frame=opt.airframe
 if(!allowed(frame,id))return
 const items={...opt.feel?.[frame]}
 if(axis===undefined)delete items[id]
 else{
  if(!Object.hasOwn(limits,axis)||(axis==='drop'&&!hasDrop(id)))return
  items[id]={...items[id],[axis]:value}
 }
 opt.feel=feelFrom({...opt.feel,[frame]:items})
}
export function feelFields(opt,id){
 const current=opt.feel?.[opt.airframe]?.[id]||neutral
 const labels={speed:'弹体速度',drop:'下坠力度',rate:'射速',reload:'装填速度',cooling:'散热速度'}
 return ['speed','rate',...(hasDrop(id)?['drop']:[]),cycle(id)].map(axis=>{
  const [min,max]=limits[axis]
  return {id:'feel-'+id+'-'+axis,item:id,axis,label:labels[axis],value:current[axis]??100,min,max,unit:'%'}
 })
}
