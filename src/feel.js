import {weaponBase} from './client210.js'
import {magazineMode} from './magazine.js'
import {equipment,racks} from './tuning.js'

// Per-airframe controls share the same defaults, units and limits in both
// panels. Angles and distances are absolute, the other values are percentages.
const ranges={
 speed:['弹体速度',50,150],drop:['下坠力度',0,200],rate:['射速',50,200],
 reload:['装填速度',25,300],cooling:['散热速度',25,300],
 lockAngle:['锁定半角',2,30,'°'],lockDistance:['锁定距离',50,800,'m']
}
const record=v=>v&&typeof v==='object'&&!Array.isArray(v)
const allowed=(frame,id)=>Object.hasOwn(racks,frame)&&racks[frame].some(slot=>slot.includes(id))
export function hasDrop(id){
 const p=equipment[id]
 return p.drop>0&&!p.lock&&!p.wire
}
function axes(id){
 return ['speed','rate',...(hasDrop(id)?['drop']:[]),magazineMode(id)==='ammo'?'reload':'cooling',
  ...(equipment[id].lock?['lockAngle','lockDistance']:[])]
}
function field(id,axis,opt){
 const [label,min,limit,unit='%']=ranges[axis],p=weaponBase(opt,id,equipment[id])
 const max=axis==='lockDistance'?Math.min(p.range,limit):limit
 const initial=axis==='lockDistance'?p.lock:axis==='lockAngle'?p.lockAngle:100
 return {label,min,max,unit,initial}
}
export function feelFrom(saved,data210=false){
 const result={}
 if(!record(saved))return result
 for(const [frame,slots] of Object.entries(racks)){
  const source=saved[frame]
  if(!record(source))continue
  for(const id of slots.flat()){
   if(!record(source[id]))continue
   for(const axis of axes(id)){
    const n=source[id][axis],{min,max,initial}=field(id,axis,{airframe:frame,data210})
    if(!Number.isInteger(n)||n<min||n>max||n===initial)continue
    result[frame]??={}
    result[frame][id]??={speed:100,drop:100}
    result[frame][id][axis]=n
   }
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
  if(!axes(id).includes(axis))return
  items[id]={...items[id],[axis]:value}
 }
 opt.feel=feelFrom({...opt.feel,[frame]:items},opt.data210)
}
export function feelFields(opt,id){
 const current=opt.feel?.[opt.airframe]?.[id]
 return axes(id).map(axis=>{
  const {min,max,label,unit,initial}=field(id,axis,opt)
  return {id:'feel-'+id+'-'+axis,item:id,axis,label,value:current?.[axis]??initial,min,max,unit}
 })
}
