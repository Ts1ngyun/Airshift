import {incoming} from './tuning.js'
import {alertList,yellow} from './alert-state.js'

const pi=Math.PI,tau=2*pi
const directions=['正前','右前','右侧','右后','正后','左后','左侧','左前']
const labels={ground:'步兵',aa:'LAV-AA',jet:'F-45A',heavy:'武直'}
export const originName=o=>labels[o.source?.airframe||o.source?.kind]||incoming[o.type].originLabel

export function alertBearing(s,p){
 const a=Math.atan2(p.x-s.pos.x,s.pos.z-p.z)-s.yaw-(s.rear?pi:(s.freeLook||s.headReturn)?s.lookYaw:0)
 return {a,label:directions[(Math.round(a*4/pi)%8+8)%8]}
}

// Keep a single status plate clear of the compass and sight. The model
// names, when enabled, are a separate line of secondary information.
function banner(s,items,{ctx,w,h,compact,touch,rect,text,line,circle}){
 const cue=items[0],mid=Math.round(w/2),amber=cue.color===yellow
 // Keep the lower status plate off the cockpit, loadout and mobile controls.
 const lower=!s.rear&&!compact&&!touch&&!s.opt.showTypes&&h>=690
 const top=lower?Math.min(Math.round(h*.79),h-(s.armed?181:124)):
  s.rear?compact?58:80:compact?touch&&s.armed&&w>=600&&w<785?86:16:touch&&s.armed?113:78
 const count=items.filter(i=>i.stage==='incoming').length
 const caption=cue.label+(count>1?' ×'+count:'')
 const height=compact?30:36,width=(compact?148:178)+(count>1?32:0)
 const x=mid-width/2,y=top+height/2,icon=x+height/2
 const bg=amber?yellow:'#d51d35',fg=amber?'#241d0b':'#290b0e'
 ctx.shadowBlur=0
 rect(x-1,top-1,width+2,height+2,'#07151fbe')
 rect(x,top,width,height,bg)
 rect(x+height,top,width-height,height,amber?'#533711b8':'#560d20a5')
 rect(x+height,top,1,height,'#ffffff47')
 const d=compact?8:10
 if(cue.stage==='laser'){
  circle(icon,y,d*.63,fg,2)
  for(const sign of [-1,1]){
   line(icon+sign*4,y,icon+sign*(d+2),y,fg,2)
   line(icon,y+sign*4,icon,y+sign*(d+2),fg,2)
  }
 }else{
  for(const i of [-1,1])for(const j of [-1,1]){
   line(icon+i*d,y,icon,y+j*d,fg,2.5)
   if(cue.stage==='incoming')line(icon+i*8,y+j*8,icon+i*4,y+j*4,fg,2)
  }
  if(cue.stage!=='pending')rect(icon-2,y-2,4,4,fg)
 }
 text(caption,mid+height/2,y+.5,compact?16:19,'#fff','center',650,width-height-12)
 if(cue.stage==='pending')rect(x+height,top+height-3,(width-height)*cue.progress,3,yellow)
 if(lower)return 0
 let edge=top+height
 if(!s.opt.showTypes)return edge
 const names=new Set()
 for(const {stage,object,color} of items){
  if(stage==='laser')continue
  const label=originName(object),name=incoming[object.type].name,key=label+name
  if(names.has(key))continue
  names.add(key)
  const side=compact&&touch&&s.armed&&w>=785&&!s.rear
  const cx=side?mid+width/2+121:mid
  const row=side?top:edge+4
  rect(cx-106,row,212,22,'#091520e6')
  text(label,cx-96,row+11,13,'#fff','left',600,62)
  text(name,cx+96,row+11,13,color,'right',600,128)
  if(!side)edge=row+22
  if(compact||names.size>=2)break
 }
 return edge
}

export function drawAlerts(s,config){
 const {ctx,w,h,compact,cx=w/2,cy=h/2,line,circle}=config
 const list=config.alerts??alertList(s)
 if(!list.length)return 0
 const r=Math.min(compact?86:117,h*.157,w*.245)
 const occupied=[],glints=[]
 ctx.save()
 ctx.shadowBlur=0
 // Short neutral ticks leave open space between independent bearings.
 for(let i=0;i<8;i++){
  const a=i*pi/4
  circle(cx,cy,r,'#f5faff70',1,a-.038,a+.038)
 }
 // The fixed inner yellow arc remains visible when a red warning takes
 // priority. Overlapping members get separate lanes, never a false bearing.
 for(const {stage,color,pos,progress} of list){
  const angle=alertBearing(s,pos).a-pi/2
  const laser=stage==='laser',live=stage==='incoming'
  if(laser){
   if(glints.some(a=>Math.cos(a-angle)>Math.cos(.35)))continue
   glints.push(angle)
  }
  const half=laser?.31:stage==='pending'?.20+.32*progress:.55
  let lane=0
  if(!laser){
   while(occupied.some(a=>a.lane===lane&&Math.cos(a.angle-angle)>Math.cos(a.half+half+.09)))lane++
   occupied.push({angle,half,lane})
  }
  const radius=r+(laser?-1:lane)*(compact?11:14)
  const pulse=.5+.5*Math.sin((s.time||0)*16)
  ctx.save()
  ctx.globalAlpha=live?.85+.15*pulse:1
  ctx.lineCap='butt'
  const gap=Math.min(half*.56,10/radius)
  ctx.setLineDash?.([(half-gap)*radius,2*gap*radius])
  circle(cx,cy,radius,'#230c1599',live?10:6,angle-half,angle+half)
  circle(cx,cy,radius,color,live?7:4,angle-half,angle+half)
  ctx.setLineDash?.([])
  const x=cx+radius*Math.cos(angle),y=cy+radius*Math.sin(angle)
  const d=laser?5:live?8:6
  if(laser){
   circle(x,y,d,'#191311',4)
   circle(x,y,d,color,2)
   line(x-8,y,x+8,y,color,1.5);line(x,y-8,x,y+8,color,1.5)
  }else{
   for(const [c,weight] of [['#260f16c9',4.5],[color,2.4]]){
    for(const i of [-1,1])for(const j of [-1,1])line(x+i*d,y,x,y+j*d,c,weight)
   }
   if(live)line(x-2,y,x+2,y,'#fff0d6',4)
  }
  ctx.restore()
 }
 const edge=banner(s,list,config)
 ctx.restore()
 return edge
}
