import {supplySites,supplyDelay} from './supply.js'
import {concealed} from './stage.js'
import {unitName} from './units.js'
import {drawCockpit} from './cockpit.js'
import {alertList,danger,yellow} from './alert-state.js'
import {drawAlerts} from './alert-hud.js'
import {concise} from './scoring.js'
import {region,runway,island} from './region.js'
import {openingSeconds,equipment,supports,selectable,craft} from './tuning.js'
import {cameraView,arcTarget,prediction,targetAt,clamp,levels,floorAt,jetBoost} from './flight.js'
import {keyName} from './bindings.js'
const lime='#c4ff43',white='#f4fcff',red='#ff7047',cyan='#7ffaff',ink='rgba(5,23,32,.73)',thin='#e9fcffa1'
const marker={tank:'#ffc769',lightTank:'#7bfcd0',laser:'#ffe167',aa:'#ffa544',runner:'#70eaff',hauler:'#ffaf43',standard:red,air:'#20f2c2',dummy:'#ffdc29'}
const pi=Math.PI,tau=pi*2
const pad=v=>String(v).padStart(2,'0')
export const clock=t=>pad(Math.floor(t/60))+':'+pad(Math.floor(t%60))
export class Hud{
 constructor(canvas){this.canvas=canvas;this.ctx=canvas.getContext('2d')}
 reset(){this.message='';this.until=0}
 resize(){
  const d=Math.min(devicePixelRatio,1.6)
  this.canvas.width=innerWidth*d;this.canvas.height=innerHeight*d
  this.scale=clamp(Math.min(innerWidth/1350,innerHeight/790),.72,1.65)
  this.w=innerWidth/this.scale;this.h=innerHeight/this.scale
  this.ctx.setTransform(d*this.scale,0,0,d*this.scale,0,0)
 }
 event(name,data,s){
  const label=({destroy:s.duel?'击落对手   +500':'靶标已清除   +500',evade:(s.lastEvade||'规避成功')+'   +250',crash:'机体重置   −200',impact:'受到冲击',message:data,shift:'热诱启动',repair:'快速修理中   +'+concise(Number(data))+'%  /  2 s'})[name]
  if(typeof label==='string'){this.message=label;this.until=s.time+1.4}
 }
 draw(s,camera,look=cameraView(s)){
  const ctx=this.ctx,w=this.w,h=this.h,x=w/2,compact=w<990||h<610,touch=matchMedia('(pointer:coarse)').matches
  const y=h*(.5-look.offset),sx=x+h*look.offsetX
  const key=id=>keyName(s.bindings[id][0])
  const text=(t,px,py,size=15,color=white,align='center',weight=600,maxWidth=w)=>{
   ctx.font=weight+' '+size+'px "Bahnschrift","Arial","Microsoft YaHei",sans-serif'
   ctx.textAlign=align;ctx.fillStyle=color;ctx.fillText(t,px,py,maxWidth)
  }
  const rect=(x,y,w,h,c)=>{ctx.fillStyle=c;ctx.fillRect(x,y,w,h)}
  const line=(x,y,a,b,c=white,t=1.6)=>{
   ctx.strokeStyle=c;ctx.lineWidth=t;ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(a,b);ctx.stroke()
  }
  const circle=(x,y,r,c=white,t=1.6,start=0,end=tau,fill=false)=>{
   ctx.strokeStyle=c;ctx.lineWidth=t;ctx.beginPath();ctx.arc(x,y,r,start,end)
   if(fill){ctx.fillStyle=c;ctx.fill()}else ctx.stroke()
  }
  const pt=p=>{
   const a=p.clone().project(camera)
   return {x:x+a.x*x,y:h*(1-a.y)/2,inside:a.z<1&&a.z>0}
  }
  const bearing=p=>Math.atan2(p.x-s.pos.x,s.pos.z-p.z)-s.yaw
  ctx.clearRect(0,0,w,h)
  ctx.save();ctx.textBaseline='middle';ctx.lineJoin='round'
  const gradient=ctx.createLinearGradient(0,0,0,h)
  gradient.addColorStop(0,'#04142680');gradient.addColorStop(.16,'#05112200')
  gradient.addColorStop(.8,'#05112200');gradient.addColorStop(1,'#05111e70')
  rect(0,0,w,h,gradient)
  if(!s.rear&&s.pilot&&s.opt.cockpit!==false)drawCockpit(ctx,s,w,h,1-s.zoom)
  if(s.flash>0){
   const g=ctx.createRadialGradient(x,h/2,h*.22,x,h/2,Math.hypot(x,h/2))
   g.addColorStop(0,'#00000000');g.addColorStop(1,'rgba(255,58,12,'+s.flash+')')
   rect(0,0,w,h,g)
  }
  ctx.shadowColor='rgba(1,10,17,.9)';ctx.shadowBlur=3
  const agl=Math.round(s.pos.y-floorAt(s.pos.x,s.pos.z))
  const speed=Math.round(Math.hypot(s.vel.x,s.vel.z)*3.6)
  const time=clock(s.duration?Math.ceil(s.duration-s.time):s.time)
  const cues=alertList(s)
  const alerts=()=>drawAlerts(s,{alerts:cues,ctx,w,h,compact,touch,cx:sx,cy:y,rect,text,line,circle})
  // Hollow cyan diamonds belong to aircraft, independently of the red ring.
  // Clamp off-screen actors to a safe frame, also in the rear view.
  const occupied=[]
  const locator=(t,showTag,offscreenOnly=false)=>{
   const p=pt(t.pos),d=s.pos.distanceTo(t.pos)
   let a=p.x,b=p.y
   const marginX=compact?52:75,top=compact?110:136,base=h-(compact?108:148)
   const inside=p.inside&&a>marginX&&a<w-marginX&&b>65&&b<h-82
   if(offscreenOnly&&inside)return
   if(!inside){
    const ang=bearing(t.pos)-(s.rear?pi:0)
    let dx=p.inside?a-sx:Math.sin(ang),dy=p.inside?b-y:-Math.cos(ang)
    if(!p.inside&&dy<.25)dy=.25
    const scale=Math.min((dx>0?w-marginX-sx:sx-marginX)/Math.max(.0001,Math.abs(dx)),
     (dy>0?base-y:y-top)/Math.max(.0001,Math.abs(dy)))
    a=clamp(sx+scale*dx,marginX,w-marginX);b=clamp(y+scale*dy,top,base)
   }
   if(occupied.some(q=>Math.abs(q.x-a)<100&&Math.abs(q.y-b)<40))b+=b>y?-43:43
   occupied.push({x:a,y:b})
   const r=inside?13:8
   for(const u of [-1,1])for(const v of [-1,1]){
    line(a+u*r,b,a+u*r*.54,b+v*r*.46,cyan,2)
    if(!inside)line(a+u*r*.54,b+v*r*.46,a,b+v*r,cyan,2)
   }
   if(!showTag)return
   const label=(t.kind==='jet'?'F-45A':'武直')+'  '+Math.round(d)+' M'
   const row=b+(b>y?-1:1)*(r+13)
   rect(a-48,row-10,96,20,ink)
   text(label,a,row,12,cyan,'center',600,90)
  }
  for(const aircraft of s.airPatrol)locator(aircraft,true)
  const defense=s.opt.defense
  const statusWidth=compact?176:236
  const health=()=>{
   if(touch)return
   const width=statusWidth,a=w-width-(compact?12:31),b=h-(compact?106:133)
   rect(a,b,width,compact?94:106,ink)
   text('机体耐久',a+12,b+17,14,white,'left')
   text(Number(s.energy.toFixed(2))+'%',a+width-12,b+17,17,s.energy>30?white:red,'right')
   for(let i=0;i<20;i++)rect(a+12+i*(width-22)/20,b+30,(width-22)/20-2,6,i*5<s.energy?(s.energy>30?lime:red):'#7e9298')
   const col=width/2,mid=b+(compact?57:62)
   const action=(index,code,name,cool,remaining=0)=>{
    const cx=a+col*(index+.5)
    const active=remaining>0
    const label=active?'生效 '+(Math.ceil(remaining*10-1e-8)/10).toFixed(1)+' s':cool>0?'冷却 '+(Math.ceil(cool*10-1e-8)/10).toFixed(1)+' s':'就绪'
    text(key(code)+'  '+name,cx,mid,14,white,'center',600,col-14)
    text(label,cx,mid+21,14,active?cyan:cool>0?thin:lime,'center',600,col-14)
    if(active)rect(cx-col/2+8,mid+32,(col-16)*clamp(remaining/(index===1?2:5),0,1),2,cyan)
   }
   line(a+col,mid-10,a+col,mid+30,'#ffffff44',1)
   if(defense)action(0,'Flare','热诱',s.cool,s.phase)
   else{
    text(key('KeyR'),a+col/2,mid,14,white,'center',600,col-14)
    text('返回起点',a+col/2,mid+21,14,thin)
   }
   action(1,'Repair','快修',s.repairCool,s.repairLeft)
  }
  if(s.rear){
   const top=compact?32:52
   const returnKey=key('Rear')
   rect(x-126,top-19,252,38,ink)
   rect(x-126,top-19,3,38,cyan)
   text('后视   /   松开 '+returnKey+' 返回',x,top+1,16,cyan,'center',600,230)
   alerts()
   health()
   const bottom=h-(touch?144:compact?w<710?135:40:72)
   rect(x-159,bottom-19,318,38,ink)
   text(speed+' KM/H',x-101,bottom+1,16)
   text(time,x,bottom+1,18,lime)
   text(agl+' M',x+101,bottom+1,16,agl<12?red:white)
   if(this.until>s.time)text(this.message,x,bottom-42,18,lime)
   ctx.restore()
   return
  }
  const profile=s.profile
  const lockColor=s.lockTime>=1?danger:yellow
  const candidate=profile&&targetAt(s,look,!!profile.lock,profile)
  const best=!profile?null:profile.lock?(candidate&&s.pos.distanceTo(candidate.pos)<=profile.lock?candidate:null):arcTarget(s,look)
  const dialOffset=compact?Math.min(x*.71,150):Math.min(x*.55,Math.max(248,h*.25))
  const airframe=pt(s.pos)
  const size=h/Math.tan(camera.fov*Math.PI/360)
  const mint='#69ffcb'
  // Only the nearest visible station gets a text plate. All five remain on the map.
  let beacon=null,nearStation=1200
  for(const site of supplySites){
   const distance=s.pos.distanceTo(site)
   if(distance>=nearStation||s.supplySite)continue
   const pixel=pt(s.pos.clone().copy(site))
   if(!pixel.inside||pixel.x<92||pixel.x>w-92||pixel.y<114||pixel.y>h-140)continue
   beacon={...pixel,site}
   nearStation=distance
  }
  if(beacon){
   const {x:a,y:b,site}=beacon
   const row=b+(Math.abs(a-sx)<105&&Math.abs(b-y)<88?97:32)
   if(row<h-120&&row>105&&!(Math.abs(Math.abs(a-x)-dialOffset)<115&&Math.abs(row-y)<85)){
    rect(a-74,row-12,148,24,ink)
    rect(a-64,row-1,10,2,mint);rect(a-60,row-5,2,10,mint)
    text(site.name+'补给  '+Math.round(nearStation)+' M',a+10,row+1,13,mint,'center',600,119)
   }
  }
  // Keep distance tags off the instruments and skip duplicate labels in
  // a crowded part of the view. A selected target gets first priority.
  const tags=[]
  const distanceTag=(dist,a,b,align='center',priority=false)=>{
   const cx=a+(align==='left'?25:align==='right'?-25:0)
   if(!priority&&(Math.abs(Math.abs(cx-x)-dialOffset)<82&&Math.abs(b-y)<85||
     Math.abs(cx-sx)<57&&Math.abs(b-y)<48||
     tags.some(t=>Math.abs(t.x-cx)<58&&Math.abs(t.y-b)<20)))return
   tags.push({x:cx,y:b})
   text(Math.floor(dist)+' M',a,b,13,white,align)
  }
  let nearest=null,nearDist=Infinity,shown=0
  for(const t of s.targets){
   if(t.respawn>0)continue
   if(t.kind==='laser'&&s.pos.distanceTo(t.pos)>100&&candidate!==t)continue
   const point=pt(t.pos),dist=s.pos.distanceTo(t.pos)
   const valid=selectable(profile,t)
   if(valid&&dist<nearDist){nearest=t;nearDist=dist}
   if(!point.inside||point.x<52||point.x>w-52||point.y<91||point.y>h-54||dist>Math.max(1100,profile.range+80))continue
   const a=point.x,b=point.y
   const side=s.duel?clamp(size*4.3/dist,20,90):clamp(5000/dist,11,62),focus=best===t,c=focus?(profile.lock?lockColor:lime):valid?marker[t.kind]:'#b0bcc6'
   const d=t.pos.clone().sub(look.cam)
   const covered=s.blocked?.(look.cam,d.normalize(),look.cam.distanceTo(t.pos))
   ctx.globalAlpha=covered?.4:valid?1:.55
   // Omit markers hidden by the aircraft or an instrument.
   const overShip=!s.pilot&&s.zoom<.16&&Math.abs(a-airframe.x)<size*(s.frame.vtol?.145:.09)&&Math.abs(b-airframe.y)<size*.085
   const overDial=Math.abs(Math.abs(a-x)-dialOffset)<50+side&&Math.abs(b-y)<54+side
   if(!focus&&(overShip||overDial)){
    ctx.globalAlpha=1
    continue
   }
   if(!covered&&(valid||s.duel))shown++
   for(const i of [-1,1])for(const j of [-1,1]){
    line(a+i*side,b+j*side,a+i*side*.49,b+j*side,c,2)
    line(a+i*side,b+j*side,a+i*side,b+j*side*.49,c,2)
   }
   const offsetTag=Math.abs(a-sx)<42&&Math.abs(b-y)<60
   if(focus||(!covered&&valid&&(!compact||dist<500))){
    if(offsetTag)distanceTag(dist,a-side-21,b-12,'right',focus)
    else if(!(this.until>s.time&&Math.abs(b+side+14-y+90)<22&&Math.abs(a-x)<135))distanceTag(dist,a,b+side+14,'center',focus)
   }
   if(!covered&&(focus||t.hp<t.full)){
    const width=44
    rect(a-width/2-1,b-side-11,width+2,6,ink)
    rect(a-width/2,b-side-10,width*t.hp/t.full,4,c)
   }
   const cycle=t.sceneTurn?.mag
   if(t.kind==='aa'&&!covered&&cycle?.heat>0){
    rect(a-20,b-side-19,40,5,ink)
    rect(a-19,b-side-18,38*cycle.heat,3,cycle.hot?red:yellow)
    if(cycle.hot&&focus&&!compact)text('机炮过热',a,b-side-29,12,red)
   }
   if(!covered&&(focus||offsetTag)&&!compact){
    const label=(s.duel?craft[t.airframe].alias:unitName(t))+'  '+(valid?concise(t.hp)+(profile.viewer?'%':' HP'):supports(profile,t)?'仅碰撞':'无伤害')
    const px=offsetTag?Math.max(a+side+14,sx+50):a+side+14
    text(label,px,b-12,13,c,'left')
   }
   ctx.globalAlpha=1
  }
  if(s.duel){
   const t=s.targets[0],hidden=t.respawn>0
   const diff=Math.round(t.pos.y-s.pos.y)
   const altitude=Math.abs(diff)<5?'同高':(diff>0?'高 ':'低 ')+Math.abs(diff)+' M'
   const label=hidden?'下一架入场  '+Math.ceil(t.respawn)+' s':'对手  '+(t.airframe==='jet'?'F-45A':craft[t.airframe].alias)+'  '+Math.round(s.pos.distanceTo(t.pos))+' M  ·  '+altitude
   if(!hidden&&!shown)locator(t,false)
   const a=compact?15:31,b=compact?82:118,bw=compact?165:215
   rect(a,b,bw,29,ink);text(label,a+bw/2,b+14,14,cyan,'center',600,bw-16)
   if(!hidden)rect(a,b+27,bw*t.hp/t.full,2,cyan)
  }
  if(!s.duel&&!shown&&nearest)locator(nearest,false,true)
  const alertsBottom=alerts()
  // The pitch scale is fixed to the horizon. Account for the downward
  // camera trim, and keep the scale outside the central flight marker.
  if(s.pilot&&s.opt.cockpit!==false&&!compact&&s.zoom<.9){
   ctx.save()
   ctx.translate(sx,y+Math.tan(.021)*size*.5)
   ctx.rotate(-s.bank)
   for(let deg=-90;deg<=90;deg+=15){
    const delta=s.pitch-deg*pi/180
    if(Math.abs(delta)>=pi/2)continue
    const v=Math.tan(delta)*size*.5
    const fade=clamp((h*.255-Math.abs(v))/40,0,1)
    if(!fade)continue
    ctx.globalAlpha=.75*fade*(1-s.zoom)
    for(const d of [-1,1]){
     const c=deg===0?cyan:white
     const end=deg===0?134:120
     if(deg<0)ctx.setLineDash([5,4])
     line(92*d,v,end*d,v,c,1.5)
     ctx.setLineDash([])
     if(deg)line(end*d,v,end*d,v+Math.sign(deg)*5,c,1.5)
     text(String(deg),d*(end+18),v,12,c)
    }
   }
   ctx.restore()
  }
  // Bank cue and fixed flight reticle
  ctx.save();ctx.translate(sx,y);ctx.rotate(-s.bank+s.viewBank)
  const wide=compact?56:83
  for(const d of [-1,1]){
   line(d*wide,0,d*42,0,thin,1.5);line(d*42,0,d*42,6,thin,1.5)
   for(let i=1;i<3;i++)for(const dir of [-1,1])line(d*61,i*dir*27,d*74,i*dir*27,'#e7ffff93',1)
  }
  ctx.restore()
  const col=best?(profile.lock?lockColor:lime):white
  circle(sx,y,12,col,1.6);circle(sx,y,1.75,col,1,0,tau,true)
  for(let j=0;j<4;j++){
   const a=j*pi/2,b=a+pi/4
   line(sx+Math.cos(a)*15,y+Math.sin(a)*15,sx+Math.cos(a)*23,y+Math.sin(a)*23,col,2)
   if(s.hit>0)line(sx+Math.cos(b)*17,y+Math.sin(b)*17,sx+Math.cos(b)*26,y+Math.sin(b)*26,lime,3)
  }
  // Sight and impact marker share the same camera and pulse model.
  if(s.armed){
   if(s.lastHit?.until>s.time)text('−'+concise(s.lastHit.value)+(s.lastHit.viewer?'%':''),sx+35,y+32,17,lime,'left')
   const info=profile,selected=candidate
   const limit=info.lock||info.range
   const far=selected&&s.pos.distanceTo(selected.pos)>limit
   const impact=s.opt.showArc&&prediction(s,look)
   if(impact){
    const p=pt(impact.pos)
    if(p.inside&&p.y<h-70&&Math.hypot(p.x-sx,p.y-y)>7){
     line(sx,y,p.x,p.y,'#99f9ff96',1)
     circle(p.x,p.y,6,cyan,1.5)
     if(!compact&&s.slot===1)text(impact.seconds.toFixed(2)+' s',p.x+14,p.y,12,cyan,'left')
    }
   }
   if(info.lock){
    circle(sx,y,32,far?thin:lockColor,1.4)
    if(s.lockTime>0)circle(sx,y,32,lockColor,3,-pi/2,-pi/2+tau*s.lockTime)
   }
   if(far||info.lock){
    const label=far?(info.lock?'超出锁定距离':'超出射程'):s.lockTime===1?'已锁定':s.locked?'锁定中 '+Math.round(s.lockTime*100)+'%':info.lockTargets?.includes('air')?'等待空中目标':'等待地面目标'
    rect(sx-63,y-68,126,24,ink);text(label,sx,y-56,14,far?red:lockColor)
   }
   // Leave the centre of the top row for warnings and the bottom corners
   // for flight controls. Portrait touch screens have room below the alerts.
   const full=!touch&&!compact,strip=touch&&(w>=785||w<600&&h>=740)
   let ww=full?448:Math.min(340,w-212),top=h-(full?s.time<12?130:86:72)
   if(touch){
    if(w>=785){ww=Math.min(530,w-(compact?382:512));top=compact?58:69}
    else if(w>=600){ww=Math.min(330,w-376);top=18}
    else if(strip){ww=Math.min(440,w-28);top=176}
    else{ww=Math.max(194,w*.62-76);top=h-140}
   }
   const a=compact&&!touch?Math.min(x-ww/2,w-ww-statusWidth-22):x-ww/2
   const titleWidth=strip?ww*.31:ww
   rect(a,top,ww,strip?36:58,ink)
   if(full){
    for(const [i,id] of s.loadout.entries()){
     const left=a+12+i*155,selected=s.slot===i
     rect(left,top+4,24,21,selected?lime:'#f5ffff21')
     text(key('Digit'+(i+1)),left+12,top+15,13,selected?'#101b18':white,'center',600,22)
     text(equipment[id].name,left+33,top+15,14,selected?lime:thin,'left',600,116)
    }
   }else text(info.name,a+10,top+(strip?11:15),14,lime,'left',600,titleWidth*(strip?1:.56)-16)
   const cd=s.recharge[s.slot]
   const wire=info.wire&&s.pulses.some(o=>o.p.wire)
   const status=wire?'引导中'+(cd>.15?'  '+cd.toFixed(1)+' s':''):cd>.15?'冷却  '+cd.toFixed(1)+' s':info.terminal?'末段制导 '+info.terminal+' M':(info.lock?'锁定 ':'射程 ')+limit+' M'
   text(status,strip?a+10:a+ww-10,top+(strip?26:15),13,cd>.15?cyan:far?red:white,strip?'left':'right',600,strip?titleWidth-16:full?112:ww*.44-12)
   if(strip)rect(a+titleWidth,top+5,1,26,'#ffffff42')
   else rect(a+9,top+28,ww-18,1,'#ffffff30')
   if(cd>0)rect(a,top+(strip?34:27),titleWidth*clamp(1-cd/info.interval,0,1),2,lime)
   const mag=s.magazines[s.slot]
   const left=a+(strip?titleWidth:0)+9,span=a+ww-9-left
   const stack=strip||ww<310,mid=top+(strip?15:41)
   const heat=mag.mode==='heat',amount=span*(stack?.29:heat?.22:.35)
   const gap=span>300?16:8,bar=left+amount+gap,bw=span-amount-gap
   const seconds=v=>(Math.ceil(v*10-1e-8)/10).toFixed(1)+' s'
   const meter=(label,value,tint)=>{
    text(label,bar+bw/2,mid,13,tint,'center',600,bw)
    rect(bar,mid+9,bw,3,'#effbff42')
    rect(bar,mid+9,bw*clamp(value,0,1),3,tint)
   }
   if(heat){
    text('弹药 ∞',left+amount/2,mid+2,stack?14:16,white,'center',700,amount)
    const label=mag.hot?'过热 '+seconds(mag.heat*mag.coolTime):'热量 '+Math.round(mag.heat*100)+'%'
    meter(label,mag.heat,mag.hot?red:mag.heat>.72?'#ffd080':white)
   }else{
    text(mag.rounds+' / '+mag.capacity,stack?left+amount/2:left,mid+(stack?-5:2),stack?14:17,mag.rounds?white:red,stack?'center':'left',700,stack?amount:amount*.55)
    text('备弹 ∞',left+amount*(stack?.5:1),mid+(stack?10:2),stack?12:14,thin,stack?'center':'right',600,stack?amount:amount*.43)
    meter(mag.reload?'自动装填 '+seconds(mag.reload):'已装满',1-mag.reload/mag.reloadTime,mag.reload?cyan:lime)
   }
  }
  const ceiling=s.frame.ceiling,nearCeiling=agl>=ceiling-25
  const climb=s.vel.y, sink=climb < -.15
  const vertical=s.assisted?'悬停辅助':s.grounded?'已着陆':(sink?'↓ ':climb>.15?'↑ ':'')+Math.abs(climb).toFixed(1)+' M/S'
  for(const d of [-1,1]){
   const a=x+dialOffset*d,v=d===1?agl:speed
   text(d===1?'高度  M':'地速  KM/H',a,y-33,13)
   if(d===1&&!compact)text('限高  '+ceiling,a,y+58,12,nearCeiling?'#ffd080':white)
   rect(a-33,y-17,66,34,ink)
   text(v,a,y+1,24,agl<12&&d===1?red:white)
   if(d===1){
    const alert=sink&&(agl<-climb*2+5||climb< -13)
    rect(a-38,y+20,76,22,ink)
    text(vertical,a,y+32,13,alert?red:sink?'#ffce84':lime)
   }else{
    const power=Math.round(s.throttle*100)
    rect(a-38,y+20,76,22,ink)
    text((s.vertical?'升力 ':'推力 ')+(power>0?'+':'')+power+'%',a,y+32,12,power<0?'#ffce84':lime)
   }
   if(!compact)for(let j=-6;j<=6;j++){
    const len=j%3===0?13:6
    line(a-d*42,y+j*13,a-d*(42+len),y+j*13,j===0?lime:thin,1.4)
   }
  }
  if(!compact){
   const deg=((s.yaw*180/pi)%360+360)%360
   for(let j=-42;j<=42;j++){
    const v=Math.round(deg)+j;if(v%5!==0)continue
    const a=x+(v-deg)*6
    line(a,25,a,v%15===0?37:31,white,1.5)
    if(v%15===0)text(v%90===0?['N','E','S','W'][((v+360)%360)/90]:(v+360)%360,a,50,14)
   }
   line(x,18,x,35,lime,3);rect(x-24,39,48,24,ink)
   text(String(Math.round(deg)%360).padStart(3,'0'),x,52,17,lime)
  }
  const left=compact?15:31,top=compact?16:26
  rect(left,top,compact?165:215,64,ink);rect(left,top,3,64,lime)
  text(s.modeName+'   /   '+levels[s.difficulty],left+17,top+17,14,white,'left',600,touch&&compact?92:184)
  if(touch){
   const span=compact?165:215,colour=s.energy<=30?red:s.energy<65?'#ffd370':lime
   text(Number(s.energy.toFixed(2))+'%',left+span-12,top+17,14,colour,'right')
   rect(left,top+62,span*s.energy/100,3,colour)
  }
  text(time,left+16,top+45,24,s.duration&&s.duration-s.time<10?red:lime,'left')
  text(!s.armed&&s.mode===0?'最高 '+Math.round(s.peak)+' M':s.score+' 分',left+(compact?153:199),top+45,17,white,'right')
  if(!compact){
   const state=s.vtolBlend>0&&s.vtolBlend<1?'转换中':s.vertical?'垂直':s.boost?'加力':'平飞'
   const caption=s.frame.name+(s.frame.vtol?'   /   '+state+'   '+key('KeyZ'):'')
   rect(left,top+66,215,26,ink);text(caption,left+17,top+80,14,cyan,'left',600,189)
   const label=s.duel?'击落  '+s.kills+'      规避  '+s.dodges:!s.armed&&s.mode===0?'自由飞行  /  无武器':s.mode===0?'清靶  '+s.kills+'      命中率  '+s.accuracy+'%':s.mode===1?'规避  '+s.dodges+'      受击  '+s.damage:'清靶  '+s.kills+'      规避  '+s.dodges
   text(label,w-92,39,17,white,'right')
   text(key('KeyP')+'  暂停     /     '+key('KeyH')+'  操作指南',w-92,67,13,white,'right',400,211)
  }else text(s.duel?'击落 '+s.kills:s.mode===1?'规避 '+s.dodges:s.armed?'清靶 '+s.kills:'无武器',w-85,37,16,white,'right')
  if(s.mode!==0&&s.openingProtected){
   const leftTime=Math.ceil((openingSeconds-s.time)*10-1e-8)/10
   const bx=w-(compact?85:92),by=compact?65:91
   rect(bx-118,by-12,118,24,ink)
   text('免锁定   '+leftTime.toFixed(1)+' s',bx-59,by+1,13,cyan)
   rect(bx-118,by+11,118*leftTime/openingSeconds,2,cyan)
  }
  if(s.balancing){
   const centre=compact?sx:left+107
   const row=compact?y+65:top+110+(s.duel?32:0)+(!touch&&s.opt.telemetry?118:0)
   rect(centre-49,row-12,98,24,ink)
   text('平衡辅助',centre,row+1,14,cyan)
  }
  if(s.airframe==='jet'&&(!s.vertical||s.boostHeat>0)){
   const a=x-dialOffset,b=y+61
   const colour=s.boostHot?red:s.boostHeat>.76?'#ffd080':s.boost?lime:cyan
   const label=s.boostHot?'加力过热 '+(Math.ceil(s.boostHeat*jetBoost.coolTime*10)/10).toFixed(1)+' s':'加力热量 '+Math.floor(s.boostHeat*100)+'%'
   rect(a-56,b-13,112,29,ink)
   text(label,a,b-2,13,colour,'center',600,103)
   rect(a-48,b+8,96,3,thin);rect(a-48,b+8,s.boostHeat*96,3,colour)
  }
  if(s.lowSpeed)text('低速　↓',x-dialOffset,y+(s.airframe==='jet'?92:63),16,'#ffd080')
  if(!compact&&s.opt.telemetry&&!touch){
   const a=left,b=top+104+(s.duel?32:0),w=215,values=s.altitudeTrail
   rect(a,b,w,114,ink)
   text('俯仰 '+Math.round(s.pitch*180/pi)+'°',a+14,b+19,14,white,'left')
   text('横滚 '+Math.round(s.bank*180/pi)+'°',a+w-12,b+19,14,white,'right')
   line(a+14,b+58,a+w-12,b+58,'#cbecff35',1)
   let hi=Math.max(...values),lo=Math.min(...values)
   if(values.length>=2){
    const top=(hi+lo+Math.max(10,hi-lo))/2
    const ypos=v=>b+36+(top-v)/Math.max(10,hi-lo)*44
    for(let i=1;i<values.length;i++){
     const xx=a+w-12-(values.length-1-i)*2.5
     line(xx-2.5,ypos(values[i-1]),xx,ypos(values[i]),cyan,1.7)
    }
   }
   text('离地高度  '+agl+' M',a+14,b+97,13,cyan,'left')
   text('近 6 秒',a+w-12,b+97,12,thin,'right')
  }
  const limit=Math.abs(s.pos.x)>region.x-122||Math.abs(s.pos.z)>region.z-110
  const limitY=Math.max(alertsBottom+21,compact?103:144)
  if(s.supplySite){
   const ready=s.supplyReady,paused=ready&&s.supplyPause>0
   const note=!ready?'正在补给':paused?'回血暂停 '+(Math.ceil(s.supplyPause*10)/10).toFixed(1)+' s':s.energy<100?'持续修复中':'耐久已满'
   const color=paused?'#ffb374':mint
   const row=y+(compact?57:71)
   const progress=ready?s.energy/100:s.supplyTime/supplyDelay
   rect(x-106,row-15,212,32,ink)
   rect(x-94,row-3,10,3,color);rect(x-90.5,row-6.5,3,10,color)
   text(s.supplySite.name+'补给  /  '+note,x+8,row-1,14,color,'center',600,170)
   rect(x-100,row+11,200,2,thin);rect(x-100,row+11,200*progress,2,color)
  }
  if(concealed(s)){
   const row=touch&&compact&&w<785?y+92:y+68
   rect(x-45,row-12,90,24,ink);text('近地隐匿',x,row,14,cyan)
  }
  if(nearCeiling)text((agl>=ceiling?'已达限高':'接近限高')+'  ·  '+ceiling+' M',x,limitY,16,'#ffd080')
  else if(limit)text('接近训练场边界  ·  '+key('KeyR')+' 返回起点',x,limitY,16,lime,'center',600,w-36)
  if(s.lastSource?.until>s.time&&!touch&&!compact){
   const px=w-31-statusWidth
   rect(px,h-162,statusWidth,26,ink)
   text(s.lastSource.name,px+11,h-149,14,white,'left',600,statusWidth-85)
   text('−'+s.lastSource.value+'%',w-42,h-149,14,'#ffbc92','right',600,74)
  }
  if(this.until>s.time){
   const below=touch||y-90<alertsBottom+21||((nearCeiling||limit)&&Math.abs(y-90-limitY)<27)
   text(this.message,x,below?y+93:y-90,19,lime,'center',600,w-36)
  }
  // Range display, heading up
  if(!compact&&!touch){
   const a=112,b=h-116,r=76
   circle(a,b,r,ink,1,0,tau,true)
   circle(a,b,r,'#b5d3dca8',1.3);circle(a,b,r*.5,'#d3f8ff55',1)
   ctx.save();ctx.translate(a,b);ctx.rotate(-s.yaw)
   ctx.beginPath();ctx.arc(0,0,r,0,tau);ctx.clip()
   for(let j=-2;j<=2;j++){
    line(j*33,-r,j*33,r,'#c0e2dd2e',1);line(-r,j*33,r,j*33,'#c0e2dd2e',1)
   }
   const map=p=>{const dx=(p.x-s.pos.x)*.108,dz=(p.z-s.pos.z)*.108,ratio=Math.max(1,Math.hypot(dx,dz)/71);return [dx/ratio,dz/ratio]}
   // Landmarks use true coordinates and clip at the radar rim.
   const rx=(runway.x-s.pos.x)*.108,rz=(runway.z-s.pos.z)*.108,half=runway.length*.054
   line(rx,rz-half,rx,rz+half,'#8dd5fcaa',5)
   ctx.setLineDash([4,4]);line(rx,rz-half,rx,rz+half,white,1);ctx.setLineDash([])
   circle((island.x-s.pos.x)*.108,(island.z-s.pos.z)*.108,4,'#ffd967',2)
   for(const site of supplySites){
    const [i,j]=map(site)
    circle(i,j,6,'#073632',1,0,tau,true)
    circle(i,j,6,mint,1)
    line(i-3.5,j,i+3.5,j,mint,2);line(i,j-3.5,i,j+3.5,mint,2)
   }
   for(const t of s.targets)if(t.respawn<=0&&t.kind!=='laser'){
    const [i,j]=map(t.pos)
    if(t.kind==='aa'){
     rect(i-4,j-4,8,8,marker.aa);rect(i-2,j-2,4,4,ink)
    }else rect(i-3,j-3,6,6,selectable(profile,t)?marker[t.kind]:thin)
   }
   for(const t of s.airPatrol){
    const [i,j]=map(t.pos)
    for(const u of [-1,1])for(const v of [-1,1])line(i+u*5,j,i,j+v*5,cyan,1.6)
   }
   const origins=new Set()
   for(const {object,stage,pos,color:colour} of cues){
    const entity=stage==='laser'?object:object.source
    if(entity&&!origins.has(entity)){
     origins.add(entity)
     const [px,pz]=map(entity.pos)
     rect(px-5,pz-5,10,10,colour)
     rect(px-3,pz-3,6,6,ink)
    }
    if(stage==='incoming'){
     const [i,j]=map(pos)
     circle(i,j,4,colour,2,0,tau,true)
    }
   }
   ctx.restore()
   text('N',a-r*1.14*Math.sin(s.yaw),b-r*1.14*Math.cos(s.yaw),13,lime)
   line(a,b-8,a-6,b+6,lime,3);line(a,b-8,a+6,b+6,lime,3)
  }
  health()
  if(s.time<12&&!touch&&!compact){
   const pair=(a,b)=>key(a)+' / '+key(b)
   const helper=s.vertical?key('Space')+' 悬停':s.airframe==='transport'?key('KeyZ')+' 垂直模式':key('ShiftLeft')+' 加力'
   const hint=pair('KeyW','KeyS')+(s.vertical?' 升降    ':' 变速    ')+pair('KeyA','KeyD')+' 转向    '+(!s.armed?pair('KeyQ','KeyE')+' 横滚':key('Fire')+' 开火    '+key('Zoom')+' 放大')+'    '+helper+'    '+key('KeyV')+' 视角'+(s.pilot?'':'    '+key('Rear')+' 后视')
   ctx.font='600 15px "Bahnschrift","Arial","Microsoft YaHei",sans-serif'
   const width=Math.min(w-520,ctx.measureText(hint).width+48)
   rect(x-width/2,h-64,width,36,ink)
   ctx.fillStyle=white;ctx.textAlign='center';ctx.fillText(hint,x,h-46,width-22)
  }
  ctx.restore()
 }
}
