import {sprite} from './seat-art.js'
// Bottom instrument strip for the wide desktop HUD. Keep the reticle,
// warning plate and supply timer clear even when the cockpit is hidden.
import {enhanced} from './client212.js'
import {skillsFor} from './client210.js'
import {equipment} from './tuning.js'
import {paintIcon} from './pictograms.js'

const paper='#f0f4f3',secondary='#c4d3d8',mint='#8cf8d8',warn='#ff865c'
const tenth=n=>(Math.ceil(n*10-1e-8)/10).toFixed(1)+' s'
const clamp=v=>Math.min(1,Math.max(0,v))

function planform(s,{ctx,line,circle},x,y){
 const wing=s.airframe==='jet',twin=s.airframe==='transport'
 ctx.save();ctx.translate(x,y)
 const tint=s.energy<=30?warn:'#e4eaea'
 ctx.globalAlpha*=.78
 if(enhanced(s.opt)&&!wing&&!twin){
  const bird=s.airframe==='scout'
  if(sprite(ctx,'HUD_ArmedDriverView_Icon_'+(bird?'0104':'0101'),0,0,56,56)){
   ctx.translate(0,bird?-3:-5)
   ctx.rotate(s.time*8)
   sprite(ctx,'HUD_ArmedDriverView_Icon_'+(bird?'0103':'0201'),0,0,49,49)
   ctx.restore();return
  }
 }
 if(wing){
  ctx.beginPath()
  for(const [a,b] of [[0,-24],[3,-10],[18,7],[18,10],[5,9],[7,17],[11,21],[1,19],[-1,19],[-11,21],[-7,17],[-5,9],[-18,10],[-18,7],[-3,-10]])ctx.lineTo(a,b)
  ctx.fillStyle=tint;ctx.closePath();ctx.fill()
 }else{
  line(0,1,0,21,tint,2.9);line(-6,19,6,19,tint,2.8)
  line(-11,-2,11,-2,tint,3.5)
  line(0,-12,0,3,tint,8)
  circle(0,-11,4,tint,1,0,Math.PI*2,true)
  if(twin){
   line(-16,-4,16,-4,tint,4)
   for(const side of [-1,1])circle(side*15,-4,9,tint,1)
  }else{
   ctx.translate(0,-5)
   ctx.rotate(.73)
   for(let i=0;i<4;i++){
    line(0,0,0,19,tint,2.3);ctx.rotate(Math.PI/2)
   }
   circle(0,0,3,'#4c555d',1)
  }
 }
 ctx.restore()
}
export function flightDeck(s,ui,far){
 const {w,h,x,ctx,line,text,rect,key}=ui
 const bare=s.pilot&&s.zoom<.68&&s.opt.cockpit!==false
 const width=bare?Math.min(238,w*.181):Math.min(375,w*.305)
 const x0=w-(bare?22:27)-width,y=h-85,end=x0+width
 const tool=bare?width/2:Math.round(width*.195),main=bare?x0:x0+tool*2,span=end-main
 const health=s.energy<=30?warn:s.energy<57?'#ffd388':paper
 ctx.save()
 ctx.shadowBlur=4
 ctx.shadowColor='#030e13'
 ctx.save()
 if(bare&&enhanced(s.opt)){
  ctx.translate(0,21)
  rect(x-173,h-82,380,51,'#06111ac4')
 }
 planform(s,ui,x,h-53)
 const caption=Number(s.energy.toFixed(2))+'%'
 text('机体耐久',x+35,h-66,11,secondary,'left',500)
 text(caption,x+35,h-46,15,health,'left',650,66)
 rect(x+100,h-48,94,4,'#f3ffff40')
 rect(x+100,h-48,94*clamp(s.energy/100),4,health)
 for(let i=1;i<4;i++)rect(x+100+i*23.5,h-48,1,4,'#34414973')
 // Smaller left strip with the current airframe and flight state.
 text(s.frame.model||s.frame.name,x-34,h-65,13,paper,'right',700)
 const flying=s.vtolBlend>0&&s.vtolBlend<1?'转换中':s.vertical?'垂直':s.boost?'加力':'平飞'
 text(s.frame.vtol?flying+'   '+key('KeyZ'):s.frame.name,x-34,h-46,12,secondary,'right',500,132)
 ctx.restore()
 const tile=(i,id,label,cool,remaining,span)=>{
  const a=x0+i*tool,c=a+(tool-2)/2,on=remaining>0
  const tint=on?mint:cool>0?'#d4d8d699':paper
  if(bare){
   const b=y-(enhanced(s.opt)&&!s.armed?0:40)
   rect(a,b,tool-3,35,'#0913199c')
   paintIcon(ctx,id,a+16,b+17,61,tint)
   text(key(id),a+38,b+18,12,paper,'center',650,16)
   text(on?tenth(remaining):cool>0?tenth(cool):label,a+tool-9,b+18,12,on?mint:paper,'right',520,tool-57)
   if(cool||on)rect(a,b+33,(tool-3)*clamp(on?remaining/span:1-cool/skillsFor(s.opt)[i?'repair':'flare'].cooldown),2,on?mint:paper)
   return
  }
  rect(a,y,tool-3,54,'#0e1a21a1')
  paintIcon(ctx,id,c,y+15,79,tint)
  const state=on?tenth(remaining):cool>0?tenth(cool):label
  text(state,c,y+40,12,on?mint:paper,'center',530,tool-7)
  if(cool||on)rect(a,y+52,(tool-3)*clamp(on?remaining/span:1-cool/skillsFor(s.opt)[i?'repair':'flare'].cooldown),2,on?mint:paper)
  text(key(id),c,y+67,12,secondary,'center',700,tool-5)
 }
 if(s.opt.defense)tile(0,'Flare','热诱',s.cool,s.phase,skillsFor(s.opt).flare.seconds)
 else tile(0,'KeyR','返回起点',0,0,0)
 tile(1,'Repair','快修',s.repairCool,s.repairLeft,skillsFor(s.opt).repair.seconds)
 if(s.armed){
  const info=s.profile,mag=s.magazines[s.slot],heat=mag.mode==='heat'
  const a=main+10,b=end-10
  const wait=s.recharge[s.slot]
  rect(main,y,span,54,bare?'#101e25ab':'#0b1820ac')
  paintIcon(ctx,info.id,b-Math.min(span*.215,49),y+16,Math.min(span*.42,95),paper)
  const amount=heat?'弹药 ∞':mag.rounds+' / '+mag.capacity
  text(amount,a,y+16,heat?18:22,!heat&&!mag.rounds?warn:paper,'left',560,span*.4)
  const tint=heat?mag.hot?warn:mag.heat>.72?'#ffdd86':paper:mag.reload?mint:paper
  const label=heat?mag.hot?'过热 '+tenth(mag.heat*mag.coolTime):'热量 '+Math.round(mag.heat*100)+'%':
   mag.reload?'自动装填 '+tenth(mag.reload):'已装满'
  text(label,a,y+37,12,tint,'left',500,span*.62)
  if(!heat)text('备弹 ∞',b,y+37,12,secondary,'right')
  rect(a,y+48,b-a,2.5,'#cde4ee42')
  rect(a,y+48,(b-a)*clamp(heat?mag.heat:1-mag.reload/mag.reloadTime),2.5,tint)
  const status=wait>.15?'冷却  '+tenth(wait):
    info.terminal?'末段制导 '+info.terminal+' M':(info.lock?'锁定 ':'射程 ')+(info.lock||info.range)+' M'
  text(key('Digit'+(s.slot+1))+'  '+info.name,main+2,y+67,12,paper,'left',550,span*.54)
  text(status,end,y+67,12,far?warn:secondary,'right',500,span*.44)
  const other=1-s.slot
  text(key('Digit'+(other+1))+'  '+equipment[s.loadout[other]].name,end,y-(bare?54:13),11,secondary,'right',500,span)
 }else if(!bare||!enhanced(s.opt))text('无武器',end,y+27,14,secondary,'right')
 ctx.restore()
}
