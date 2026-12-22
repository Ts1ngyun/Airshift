import {enhanced} from './client212.js'
import {rotorCabinActive} from './rotor-cabin.js'
import {cabinActive} from './f35n.js'
import {skillsFor} from './client210.js'
import {flightDeck} from './flight-deck.js'
import {accumulateContact,drawContact} from './contact-readout.js'
import {drawMap,mapLayout} from './chart.js'
import {drawStations} from './supply-models.js'
import {attitude,speedTape,sightLock} from './instruments.js'
import {supplyDelay,supplyCooldown} from './supply.js'
import {concealed} from './stage.js'
import {drawVehicleTags} from './vehicle-tags.js'
import {drawCockpit} from './cockpit.js'
import {alertList,danger,yellow} from './alert-state.js'
import {drawAlerts} from './alert-hud.js'
import {drawWarningRing} from './warning-ring.js'
import {concise} from './scoring.js'
import {region} from './region.js'
import {openingSeconds,equipment,craft,lockSlope} from './tuning.js'
import {drawCourses} from './course-length.js'
import {cameraView,arcTarget,prediction,targetAt,clamp,levels,floorAt,jetBoost,markedDuration} from './flight.js'
import {keyName} from './bindings.js'
const lime='#5affcb',white='#f4fcff',red='#ff7047',cyan='#8ce5de',ink='rgba(5,14,19,.59)',thin='#e9fcffa1'
const pi=Math.PI,tau=pi*2
const pad=v=>String(v).padStart(2,'0')
export const clock=t=>pad(Math.floor(t/60))+':'+pad(Math.floor(t%60))
export class Hud{
 constructor(canvas){this.canvas=canvas;this.ctx=canvas.getContext('2d')}
 reset(){this.contact=null;this.message='';this.until=0}
 resize(){
  const d=Math.min(devicePixelRatio,1.6)
  this.canvas.width=innerWidth*d;this.canvas.height=innerHeight*d
  this.scale=clamp(Math.min(innerWidth/1350,innerHeight/790),.72,1.65)
  this.w=innerWidth/this.scale;this.h=innerHeight/this.scale
  this.ctx.setTransform(d*this.scale,0,0,d*this.scale,0,0)
 }
 event(name,data,s){
  if(name==='hit'||name==='destroy'){
   this.contact=accumulateContact(this.contact,s,name)
   return
  }
  const label=({evade:(s.lastEvade||'规避成功')+'   +250',crash:'机体重置   −200',impact:'受到冲击',message:data,shift:'热诱启动',repair:'快速修理中   +'+concise(Number(data))+'%  /  2 s'})[name]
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
  ctx.clearRect(0,0,w,h)
  ctx.save();ctx.textBaseline='middle';ctx.lineJoin='round'
  const gradient=ctx.createLinearGradient(0,0,0,h)
  gradient.addColorStop(0,'#04142680');gradient.addColorStop(.16,'#05112200')
  gradient.addColorStop(.8,'#05112200');gradient.addColorStop(1,'#05111e70')
  rect(0,0,w,h,gradient)
  const wide=s.opt.alertLayout==='wide'
  const taped=wide&&!compact&&!touch&&s.pilot
  const glass={ctx,w,h,sx,x,y,line,circle,text,rect}
  if(!s.rear&&s.pilot&&s.opt.cockpit!==false&&!cabinActive(s)&&!rotorCabinActive(s))drawCockpit(ctx,s,w,h,1-s.zoom)
  const looking=s.freeLook||s.headReturn
  if(s.tutor){
   if(s.following)drawMap(s,{ctx,w,h,compact,touch,cues:[],text,rect,circle,line})
   if(!s.rear&&!looking&&!s.overview){
    ctx.shadowColor='#091a24';ctx.shadowBlur=3
    circle(sx,y,12,'#f4fdffbd',1);circle(sx,y,1.8,white,1,0,tau,true)
    if(taped){
     attitude(s,look,glass)
     speedTape(s,{...glass,agl:Math.round(s.pos.y-(s.floor??floorAt)(s.pos.x,s.pos.z)),speed:Math.round(s.vel.length()*3.6),vertical:s.vel.y.toFixed(1)+' M/S'})
     ctx.restore()
     return
    }
    const gap=Math.min(w*.19,h*.32)
    for(const d of [-1,1]){
     const axis=sx+d*gap
     const value=d<0?Math.round(s.vel.length()*3.6):Math.round(s.pos.y-(s.floor??floorAt)(s.pos.x,s.pos.z))
     text(d<0?'KPH':'ALT',axis,y-108,13)
     for(let i=-6;i<=6;i++)if(i)line(axis,y+i*14,axis+d*(i%3?7:14),y+i*14,'#ffffffb6',1.2)
     rect(axis-23,y-11,46,22,'#07172380');text(value,axis,y,16,'#ffe392')
     if(s.pilot)circle(sx,y,gap*.81,'#eeffff72',1,(d<0?pi:0)-.57,(d<0?pi:0)+.57)
    }
    if(s.pilot){
     ctx.save();ctx.translate(sx,y);ctx.rotate(-s.bank)
     for(let i=-90;i<=90;i+=15){
      const diff=s.pitch-i*pi/180
      if(Math.abs(diff)>.29)continue
      const y1=Math.tan(diff)*h*.5/Math.tan(camera.fov*pi/360)
      for(const d of [-1,1]){
       line(d*gap*.21,y1,d*gap*.51,y1,'#efffff99',1)
       text(i,d*gap*.59,y1,11,thin)
      }
     }
     ctx.restore()
    }
   }
   ctx.restore();return
  }
  if(s.flash>0){
   const g=ctx.createRadialGradient(x,h/2,h*.22,x,h/2,Math.hypot(x,h/2))
   g.addColorStop(0,'#00000000');g.addColorStop(1,'rgba(255,58,12,'+s.flash+')')
   rect(0,0,w,h,g)
  }
  ctx.shadowColor='rgba(1,10,17,.9)';ctx.shadowBlur=3
  const agl=Math.round(s.pos.y-(s.floor??floorAt)(s.pos.x,s.pos.z))
  const speed=Math.round((taped?s.vel.length():Math.hypot(s.vel.x,s.vel.z))*3.6)
  const time=clock(s.duration?Math.ceil(s.duration-s.time):s.time)
  const cues=alertList(s)
  const minimap=()=>drawMap(s,{ctx,w,h,compact,touch,cues,text,rect,circle,line})
  if(s.mapOpen){
   drawMap(s,{ctx,w,h,compact,touch,cues,text,rect,circle,line},true)
   ctx.restore()
   return
  }
  drawStations(s,{...glass,camera,pt})
  const paintAlert=s.opt.alertLayout==='classic'?drawAlerts:drawWarningRing
  const alerts=()=>paintAlert(s,{alerts:cues,ctx,w,h,compact,touch,cx:sx,cy:y,rect,text,line,circle})
  // No passive labels, bounding boxes or off-screen pointers.
  if(!s.rear&&!looking)drawVehicleTags(s,{camera,pt,ctx,w,h,compact,sx,y,text,rect,line})
  if(s.markedLeft>0){
   const remaining=Math.ceil(s.markedLeft-1e-8)
   const intro=s.markedLeft>markedDuration-3.9
   const narrow=w<600
   const width=narrow?138:compact?174:213
   const left=w-width-(compact?12:31)
   const top=narrow?90:compact?56:86
   const height=compact?29:35
   const mid=top+height/2
   const accent='#ff6747'
   rect(left,top,width,height,'#301418e8')
   rect(left,top,3,height,accent)
   const label=intro&&!narrow?'已被标记为高威胁目标':'高威胁目标'
   text(label,left+10,mid,compact?12:14,'#ffb397','left',700,width-63)
   text(clock(remaining),left+width-9,mid,compact?14:17,white,'right',700,46)
   rect(left,top+height-2,width,2,'#ff9b6433')
   rect(left,top+height-2,width*s.markedLeft/markedDuration,2,accent)
  }
  const defense=s.opt.defense
  const statusWidth=compact?176:236
  const deck=wide&&!compact&&!touch&&!s.rear&&!looking&&w>=1100
  if(s.courses?.length&&!s.rear&&!looking)drawCourses(s,{...glass,compact,touch,deck})
  let tooFar=false
  const health=()=>{
   if(touch)return
   if(deck){flightDeck(s,{...glass,key},tooFar);return}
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
    if(active)rect(cx-col/2+8,mid+32,(col-16)*clamp(remaining/skillsFor(s.opt)[index===1?'repair':'flare'].seconds,0,1),2,cyan)
   }
   line(a+col,mid-10,a+col,mid+30,'#ffffff44',1)
   if(defense)action(0,'Flare','热诱',s.cool,s.phase)
   else{
    text(key('KeyR'),a+col/2,mid,14,white,'center',600,col-14)
    text('返回起点',a+col/2,mid+21,14,thin)
   }
   action(1,'Repair','快修',s.repairCool,s.repairLeft)
  }
  if(looking){
   alerts()
   minimap()
   health()
   const label=s.headReturn?'视角回正':'自由观察   /   松开 '+key('Rear')+' 回正'
   const top=compact?64:40
   rect(x-112,top-16,224,32,ink)
   rect(x-112,top-16,3,32,cyan)
   text(label,x,top+1,15,white)
   const gaze=Math.round((s.lookYaw||0)*180/pi)
   line(x-82,top+25,x+82,top+25,thin,1)
   line(x,top+21,x,top+29,thin,1)
   const marker=x+clamp(gaze/125,-1,1)*82
   rect(marker-3,top+22,6,6,cyan)
   ctx.restore()
   return
  }
  if(s.rear){
   const top=compact?32:52
   const returnKey=key('Rear')
   rect(x-126,top-19,252,38,ink)
   rect(x-126,top-19,3,38,cyan)
   text('后视   /   松开 '+returnKey+' 返回',x,top+1,16,cyan,'center',600,230)
   alerts()
   minimap()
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
  const roomy=!compact&&!touch
  const profile=s.profile
  const lockColor=s.lockTime>=1?danger:yellow
  const candidate=profile&&targetAt(s,look,!!profile.lock,profile)
  const best=!profile?null:profile.lock?(candidate&&s.pos.distanceTo(candidate.pos)<=profile.lock?candidate:null):arcTarget(s,look)
  const dialOffset=compact?Math.min(x*.71,150):Math.min(x*.61,Math.max(248,h*(wide?.393:.25)))
  const size=h/Math.tan(camera.fov*Math.PI/360)
  const mint='#69ffcb'
  const cooling=s.supplyCool>0
  const cooldownLabel=cooling?'补给冷却  '+Math.ceil(s.supplyCool-1e-8)+' s':''
  const mini=mapLayout(s,w,h,compact)
  const mapEnd=roomy&&s.opt.mapSpan?mini.y+mini.r+40:98
  if(cooling&&!s.supplySite){
   const a=compact?w-80:roomy&&s.opt.mapSpan?mini.x:112,b=compact?(s.markedLeft>0?(w<600?135:100):98):mapEnd+(s.duel?68:14)
   rect(a-57,b-11,114,23,ink)
   text(cooldownLabel,a,b+1,13,'#b0dfdc')
  }
  if(s.duel){
   const t=s.targets[0],hidden=t.respawn>0
   const diff=Math.round(t.pos.y-s.pos.y)
   const altitude=Math.abs(diff)<5?'同高':(diff>0?'高 ':'低 ')+Math.abs(diff)+' M'
   const label=hidden?'下一架入场  '+Math.ceil(t.respawn)+' s':'对手  '+(t.airframe==='jet'?'F-45A':craft[t.airframe].alias)+'  '+Math.round(s.pos.distanceTo(t.pos))+' M  ·  '+altitude
   const a=compact?15:31,b=compact?82:roomy?mapEnd:118,bw=compact?165:215
   rect(a,b,bw,29,ink);text(label,a+bw/2,b+14,14,cyan,'center',600,bw-16)
   if(!hidden)rect(a,b+27,bw*t.hp/t.full,2,cyan)
   if(s.opt.enemyFire===false&&!compact)text('陪飞 · 对手不开火',a+bw/2,b+43,13,cyan)
  }
  const alertsBottom=alerts()
  // The pitch scale is fixed to the horizon. Account for the downward
  // camera trim, and keep the scale outside the central flight marker.
  if(taped)attitude(s,look,glass)
  else if(s.pilot&&s.opt.cockpit!==false&&!compact&&s.zoom<.9){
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
  if(roomy&&s.pilot&&!taped){
   const r=Math.min(h*.205,dialOffset-64)
   for(const side of [0,pi])circle(sx,y,r,'#edf6ff86',1.15,side-.65,side+.65)
  }
  // The third-person jet has one moving ring, without a second cross.
  const jetSight=s.airframe==='jet'&&!s.pilot
  if(taped){
   for(const d of [-1,1]){
    line(sx+d*13,y,sx+d*32,y,'#f4fbff91',2.5)
    line(sx+d*32,y,sx+d*44,y,'#f4fbffdb',2.5)
   }
  }else if(!jetSight){
   ctx.save();ctx.translate(sx,y);ctx.rotate(-s.bank+s.viewBank)
   const extent=compact?56:s.pilot?44:70
   for(const d of [-1,1]){
    line(d*extent,0,d*42,0,thin,1.5);line(d*42,0,d*42,6,thin,1.5)
    for(let i=1;i<3;i++)for(const dir of [-1,1])line(d*61,i*dir*27,d*74,i*dir*27,'#e7ffff93',1)
   }
   ctx.restore()
  }
  const col=best?(profile.lock?lockColor:lime):white
  if(!s.pilot||s.airframe==='jet')circle(sx,y,s.pilot?14:jetSight?Math.max(9,h*.018):10,jetSight&&!best?'#ecfaff99':col,jetSight?1:1.25);circle(sx,y,1.75,col,1,0,tau,true)
  for(let j=0;j<4;j++){
   const a=j*pi/2,b=a+pi/4
   if(!s.pilot&&!jetSight)line(sx+Math.cos(a)*15,y+Math.sin(a)*15,sx+Math.cos(a)*23,y+Math.sin(a)*23,col,2)
   if(s.hit>0){
    const d=11+s.hit*22,c=Math.cos(b),v=Math.sin(b)
    line(sx+c*d,y+v*d,sx+c*(d+8),y+v*(d+8),'#04090f9e',3.3)
    line(sx+c*d,y+v*d,sx+c*(d+8),y+v*(d+8),s.lastHit?.fatal?'#ff9766':white,1.9)
   }
  }
  // Sight and impact marker share the same camera and pulse model.
  if(s.armed){
   drawContact(this.contact,s,{...glass,compact,cues})
   const info=profile,selected=candidate
   const limit=info.lock||info.range
   const far=selected&&s.pos.distanceTo(selected.pos)>limit
   tooFar=!!far
   const impact=s.opt.showArc&&prediction(s,look)
   if(impact){
    const p=pt(impact.pos)
    if(p.inside&&p.y<h-70&&Math.hypot(p.x-sx,p.y-y)>7){
     line(sx,y,p.x,p.y,'#99f9ff96',1)
     circle(p.x,p.y,6,cyan,1.5)
     if(!compact&&s.slot===1)text(impact.seconds.toFixed(2)+' s',p.x+14,p.y,12,cyan,'left')
    }
   }
   if(info.lock&&s.phase<=0){
    // The corner marks are the selected angular limit projected through
    // the current FOV. The small central ring shows progress only.
    const radius=size*.5*lockSlope(info)
    if(radius>40){
     for(let j=0;j<4;j++){
      const centre=pi*(.25+j*.5),span=Math.min(.21,23/radius)
      circle(sx,y,radius,thin,1.5,centre-span,centre+span)
     }
    }
    if(wide)sightLock(s,{...glass,color:far||!s.locked?thin:lockColor})
    else{
     circle(sx,y,32,far?thin:lockColor,1.4)
     if(s.lockTime>0)circle(sx,y,32,lockColor,3,-pi/2,-pi/2+tau*s.lockTime)
    }
   }
   if((far||info.lock)&&s.phase<=0){
    const label=far?(info.lock?'超出锁定距离':'超出射程'):s.lockTime===1?'已锁定':s.locked?'锁定中 '+Math.round(s.lockTime*100)+'%':info.lockTargets?.includes('air')?'等待空中目标':'等待地面目标'
    rect(sx-63,y-68,126,24,ink);text(label,sx,y-56,14,far?red:lockColor)
   }
   if(!deck){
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
    const status=cd>.15?'冷却  '+cd.toFixed(1)+' s':info.terminal?'末段制导 '+info.terminal+' M':(info.lock?'锁定 ':'射程 ')+limit+' M'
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
  }
  const ceiling=s.frame.ceiling,nearCeiling=agl>=ceiling-25
  const climb=s.vel.y, sink=climb < -.15
  const vertical=s.assisted?'悬停辅助':s.grounded?'已着陆':(sink?'↓ ':climb>.15?'↑ ':'')+Math.abs(climb).toFixed(1)+' M/S'
  if(taped)speedTape(s,{...glass,speed,agl,nearCeiling,vertical})
  else for(const d of [-1,1]){
   const a=x+dialOffset*d,v=d===1?agl:speed
   if(roomy){
    const gold='#ffe395',axis=a-d*34
    text(d===1?'ALT':'KPH',axis,y-123,13,thin)
    for(let j=-8;j<=8;j++){
     const v1=Math.round(v/10)*10+j*10,yy=y-(v1-v)*1.3
     if(v1<0)continue
     line(axis,yy,axis+d*(v1%40===0?13:6),yy,thin,1)
     const covered=Math.abs(yy-y-28)<13||d===1&&nearCeiling&&Math.abs(yy-y-47)<13||
      d===-1&&s.airframe==='jet'&&Math.abs(yy-y-61)<22
     if(v1%40===0&&Math.abs(j)>1&&!covered)text(v1,axis+d*25,yy,12,'#f5fcffd9')
    }
    const p=a+d*24
    rect(p-30,y-11,60,22,'#09171b56')
    for(const sign of [-1,1]){
     line(p-d*30,y+sign*11,p+d*30,y+sign*11,gold,1)
     line(p-d*30,y+sign*11,p-d*42,y,gold,1)
    }
    line(p+d*30,y-11,p+d*30,y+11,gold,1)
    text(v,p,y+1,17,d===1&&agl<12?red:gold)
    text(d===1?'M':'KM/H',p+51*d,y,11,gold)
    text(d===1?vertical:(s.vertical?'升力 ':s.jetEngine?'油门 ':'推力 ')+Math.round((s.drivePower??s.throttle)*100)+'%',p,y+28,12,white)
    if(d===1&&nearCeiling)text('限高  '+ceiling,p,y+47,12,gold)
    continue
   }
   text(d===1?'高度  M':'地速  KM/H',a,y-33,13)
   if(d===1&&!compact)text('限高  '+ceiling,a,y+58,12,nearCeiling?'#ffd080':white)
   rect(a-33,y-17,66,34,ink)
   text(v,a,y+1,24,agl<12&&d===1?red:white)
   if(d===1){
    const alert=sink&&(agl<-climb*2+5||climb< -13)
    rect(a-38,y+20,76,22,ink)
    text(vertical,a,y+32,13,alert?red:sink?'#ffce84':lime)
   }else{
    const power=Math.round((s.drivePower??s.throttle)*100)
    rect(a-38,y+20,76,22,ink)
    text((s.vertical?'升力 ':s.jetEngine?'油门 ':'推力 ')+(power>0?'+':'')+power+'%',a,y+32,12,power<0?'#ffce84':lime)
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
  const left=compact?15:31,top=compact?16:roomy?h-(deck?109:s.opt.keyOverlay?304:135):26
  if(deck){
   const ramp=ctx.createLinearGradient(left,0,left+232,0)
   ramp.addColorStop(0,'#06162276');ramp.addColorStop(1,'#13263600')
   rect(left,top,232,85,ramp)
   rect(left,top+9,2,46,'#b2e6f8')
  }else{rect(left,top,compact?165:215,64,ink);rect(left,top,3,64,lime)}
  text(s.modeName+'   /   '+levels[s.difficulty],left+17,top+17,14,white,'left',600,touch&&compact?92:184)
  if(touch){
   const span=compact?165:215,colour=s.energy<=30?red:s.energy<65?'#ffd370':lime
   text(Number(s.energy.toFixed(2))+'%',left+span-12,top+17,14,colour,'right')
   rect(left,top+62,span*s.energy/100,3,colour)
  }
  text(time,left+16,top+45,24,s.duration&&s.duration-s.time<10?red:lime,'left')
  text(!s.armed&&s.mode===0?'最高 '+Math.round(s.peak)+' M':s.score+' 分',left+(compact?153:deck?163:199),top+45,17,white,'right')
  if(!compact){
   const state=s.vtolBlend>0&&s.vtolBlend<1?'转换中':s.vertical?'垂直':s.boost?'加力':'平飞'
   const caption=s.frame.name+(s.frame.vtol?'   /   '+state+'   '+key('KeyZ'):'')
   if(!deck){
    rect(left,top+66,215,26,ink)
    text(caption,left+17,top+80,14,cyan,'left',600,189)
   }
   const label=s.exercise&&!s.armed?'无武器  /  规避 '+s.dodges:s.duel?'击落  '+s.kills+'      规避  '+s.dodges:!s.armed&&s.mode===0?'自由飞行  /  无武器':s.mode===0?'清靶  '+s.kills+'      命中率  '+s.accuracy+'%':s.mode===1?'规避  '+s.dodges+'      受击  '+s.damage:'清靶  '+s.kills+'      规避  '+s.dodges
   text(label,w-92,39,17,white,'right')
   text(key('KeyP')+'  暂停     /     '+key('KeyH')+'  操作指南',w-92,67,13,white,'right',400,211)
  }else text(s.duel?'击落 '+s.kills:s.mode===1?'规避 '+s.dodges:s.armed?'清靶 '+s.kills:'无武器',w-85,37,16,white,'right')
  if(s.mode!==0&&(!s.duel||s.opt.enemyFire!==false)&&(!s.exercise||s.exercise.types.length)&&s.openingProtected){
   const leftTime=Math.ceil((openingSeconds-s.time)*10-1e-8)/10
   const bx=w-(compact?85:92),by=compact?65:91
   rect(bx-118,by-12,118,24,ink)
   text('免锁定   '+leftTime.toFixed(1)+' s',bx-59,by+1,13,cyan)
   rect(bx-118,by+11,118*leftTime/openingSeconds,2,cyan)
  }
  if(s.balancing){
   const centre=compact?sx:left+107
   const row=compact?y+65:top-21-(!touch&&s.opt.telemetry?126:0)
   rect(centre-49,row-12,98,24,ink)
   text('平衡辅助',centre,row+1,14,cyan)
  }
  if(s.airframe==='jet'&&(!s.vertical||s.boostHeat>0)){
   const a=x-dialOffset-(roomy?24:0),b=y+61
   const colour=s.boostHot?red:s.boostHeat>.76?'#ffd080':s.boost?lime:cyan
   const label=s.boostHot?'加力过热 '+(Math.ceil(s.boostHeat*jetBoost.coolTime*10)/10).toFixed(1)+' s':'加力热量 '+Math.floor(s.boostHeat*100)+'%'
   rect(a-56,b-13,112,29,ink)
   text(label,a,b-2,13,colour,'center',600,103)
   rect(a-48,b+8,96,3,thin);rect(a-48,b+8,s.boostHeat*96,3,colour)
  }
  if(s.lowSpeed)text('低速　↓',x-dialOffset,y+(s.airframe==='jet'?92:63),16,'#ffd080')
  if(!compact&&s.opt.telemetry&&!touch){
   const paired=deck&&s.opt.keyOverlay&&this.w/this.h<1.7
   const a=left+(paired?188:0),b=paired?h-129:top-126,w=paired?Math.min(215,x-a-171):215,values=s.altitudeTrail
   rect(a,b,w,114,ink)
   text('俯仰 '+Math.round(s.pitch*180/pi)+'°',a+14,b+19,14,white,'left')
   text('横滚 '+Math.round(s.bank*180/pi)+'°',a+w-12,b+19,14,white,'right')
   line(a+14,b+58,a+w-12,b+58,'#cbecff35',1)
   let hi=Math.max(...values),lo=Math.min(...values)
   if(values.length>=2){
    const top=(hi+lo+Math.max(10,hi-lo))/2
    const ypos=v=>b+36+(top-v)/Math.max(10,hi-lo)*44
    const step=(w-25)/75
    for(let i=1;i<values.length;i++){
     const xx=a+w-12-(values.length-1-i)*step
     line(xx-step,ypos(values[i-1]),xx,ypos(values[i]),cyan,1.7)
    }
   }
   text('离地高度  '+agl+' M',a+14,b+97,13,cyan,'left')
   const motor=s.jetEngine??s.rotorMotion
   text(motor?Math.round(motor.rpm)+' RPM':'近 6 秒',a+w-12,b+97,12,motor?white:thin,'right')
  }
  const limit=Math.abs(s.pos.x)>region.x-122||Math.abs(s.pos.z)>region.z-110
  const limitY=Math.max(alertsBottom+21,compact?103:144)
  if(s.supplySite&&wide){
   const active=s.supplyReady,remaining=Math.max(0,supplyDelay-s.supplyTime)
   const waiting=cooling&&!active
   const row=h*.65
   if(!active){
    const note=waiting?cooldownLabel:'载具补给中　'+(Math.ceil(remaining*10)/10).toFixed(1)+'秒'
    const progress=waiting?1-s.supplyCool/supplyCooldown:1-remaining/supplyDelay
    rect(x-100,row-17,200,36,'#10171ed6')
    rect(x-94,row+8,188,4,'#d4d9da58')
    rect(x-94,row+8,188*progress,4,waiting?'#95adb6':white)
    text(note,x,row-3,14,white,'center',500)
   }else{
    const paused=s.supplyPause>0,healing=s.energy<100
    const note=paused?'回血暂停　'+(Math.ceil(s.supplyPause*10)/10).toFixed(1)+' 秒':healing?'正在修复　'+Math.round(s.energy)+'%':'载具已整备'
    if(paused||healing||s.refilledUntil>s.time)text(note,x,row,15,paused?'#ffbd89':white,'center',550)
    text(cooldownLabel,x,row+19,12,thin)
   }
  }else if(s.supplySite){
   const ready=s.supplyReady,paused=ready&&s.supplyPause>0
   const waiting=cooling&&!ready
   const note=waiting?cooldownLabel:!ready?'正在补给':paused?'回血暂停 '+(Math.ceil(s.supplyPause*10)/10).toFixed(1)+' s':s.energy<100?'持续修复中':'耐久已满'
   const color=waiting?'#b0c4cc':paused?'#ffb374':mint
   const row=y+(compact?57:71)
   const progress=waiting?1-s.supplyCool/supplyCooldown:ready?s.energy/100:s.supplyTime/supplyDelay
   rect(x-106,row-15,212,32,ink)
   rect(x-94,row-3,10,3,color);rect(x-90.5,row-6.5,3,10,color)
   text(waiting?note:s.supplySite.name+'补给  /  '+note,x+8,row-1,14,color,'center',600,170)
   if(ready&&cooling)text(cooldownLabel,x,row+29,12,white)
   rect(x-100,row+11,200,2,thin);rect(x-100,row+11,200*progress,2,color)
  }
  if(concealed(s)){
   const row=touch&&compact&&w<785?y+92:y+68
   rect(x-45,row-12,90,24,ink);text('近地隐匿',x,row,14,cyan)
  }
  if(nearCeiling)text((agl>=ceiling?'已达限高':'接近限高')+'  ·  '+ceiling+' M',x,limitY,16,'#ffd080')
  else if(limit)text('接近训练场边界  ·  '+key('KeyR')+' 返回起点',x,limitY,16,lime,'center',600,w-36)
  if(s.lastSource?.until>s.time&&!touch&&!compact){
   const px=w-31-statusWidth,py=h-(deck&&s.pilot?169:149)
   rect(px,py-13,statusWidth,26,ink)
   text(s.lastSource.name,px+11,py,14,white,'left',600,statusWidth-85)
   text('−'+s.lastSource.value+'%',w-42,py,14,'#ffbc92','right',600,74)
  }
  if(this.until>s.time){
   const below=touch||y-90<alertsBottom+21||((nearCeiling||limit)&&Math.abs(y-90-limitY)<27)
   text(this.message,x,below?y+93:y-90,19,lime,'center',600,w-36)
  }
  minimap()
  health()
  if(s.time<12&&!touch&&!compact&&!s.opt.keyOverlay&&!(s.pilot&&enhanced(s.opt))){
   const pair=(a,b)=>key(a)+' / '+key(b)
   const helper=s.vertical?key('Space')+' 悬停':s.airframe==='transport'?key('KeyZ')+' 垂直模式':key('ShiftLeft')+' 加力'
   const hint=pair('KeyW','KeyS')+(s.vertical?' 升降    ':' 变速    ')+pair('KeyA','KeyD')+' 转向    '+(!s.armed?pair('KeyQ','KeyE')+' 横滚':key('Fire')+' 开火    '+key('Zoom')+(!s.pilot&&s.airframe==='jet'?' 越肩':s.opt.zoomMode==='tap'&&!s.pilot?' 进舱':' 放大'))+'    '+key('Spot')+' 标记    '+helper+'    '+key('KeyV')+' 视角'+'    '+key('Rear')+(s.frame.vtol&&s.pilot?' 观察':' 后视')
   ctx.font='600 15px "Bahnschrift","Arial","Microsoft YaHei",sans-serif'
   const width=Math.min(w-520,ctx.measureText(hint).width+48)
   const row=h-(deck?113:46)
   rect(x-width/2,row-18,width,36,ink)
   ctx.fillStyle=white;ctx.textAlign='center';ctx.fillText(hint,x,row,width-22)
  }
  ctx.restore()
 }
}
