import {sprite} from './seat-art.js'
// Screen-space instruments. The 15° pitch ticks stay equally spaced when
// zoom changes. A banked horizon rotates around the pilot's eye, while the
// central sight and the speed and altitude tapes stay on the glass.
import {enhanced,seatView,warning} from './client212.js'
const pi=Math.PI
const snow='#f1f9fada',pale='#e3eef2ad'
export function gaugeLayout(w,h){
 const span=Math.min(h,w*1.45/2)
 return {span,radius:span*.284,tick:span*.043,readout:span*.433,tape:span*.355}
}
export function attitude(s,look,{ctx,sx,y,h,w,line,text,circle}){
 const {span,radius:r,tick}=gaugeLayout(w,h)
 const degrees=s.pitch*180/pi
 const bank=-s.bank
 ctx.save()
 ctx.translate(sx,y)
 ctx.lineCap='butt'
 ctx.shadowBlur=2
 ctx.shadowColor='#081f29a6'
 for(const a of [0,pi]){
  for(const d of [-1,1]){
   const start=d>0?.036:-.66,end=d>0?.66:-.036
   circle(0,0,r,'#eaf7fd77',1.1,start+a,end+a)
  }
  line(Math.cos(a)*r*.98,0,Math.cos(a)*r,0,pale,1.2)
 }
 for(let j=-3;j<=3;j++){
  const t=j*pi/12
  line(Math.sin(t)*r,-Math.cos(t)*r,Math.sin(t)*(r-(j%3?5:10)),-Math.cos(t)*(r-(j%3?5:10)),pale,1.1)
 }
 ctx.rotate(bank)
 for(const d of [-1,1])line(d*r*.78,0,d*r*.98,0,snow,2.6)
 const label=Math.round(bank*180/pi)
 const tip=-r*.94
 ctx.fillStyle=snow
 ctx.beginPath();ctx.moveTo(0,tip-3);ctx.lineTo(-4,tip+4);ctx.lineTo(4,tip+4);ctx.closePath();ctx.fill()
 text(label,0,tip+13,12,snow,'center',500)
 for(let deg=-120;deg<=120;deg+=15){
  const v=(degrees-deg)/15*tick
  if(Math.abs(v)>tick*3.3)continue
  ctx.globalAlpha=.86*Math.min(1,3.3-Math.abs(v)/tick)
  for(const d of [-1,1]){
   if(deg<0)ctx.setLineDash([2.7,2.8])
   line(d*span*.091,v,d*span*.174,v,snow,deg?1.1:1.65)
   ctx.setLineDash([])
   text(deg,d*span*.195,v,Math.max(11,span*.014),snow,'center',500)
  }
 }
 ctx.restore()
}
export function speedTape(s,{ctx,w,h,x,y,speed,agl,nearCeiling,vertical,line,text}){
 const {span,readout,tape}=gaugeLayout(w,h)
 const style=enhanced(s.opt)?seatView(s.airframe):null
 const gold=style?warning.colors[0]:'#ffdf86'
 ctx.save()
 ctx.shadowColor='#0d1827c7';ctx.shadowBlur=2.5
 for(const sign of [-1,1]){
  const altitude=sign===1,label=altitude?'ALT':'KPH',unit=altitude?'M':'KM/H'
  const pitch=style?Math.min(26,span*(altitude?style.height:style.speed)/48000):Math.min(span*.025,23)
  const v=altitude?agl:speed
  const axis=x+sign*tape,p=x+sign*readout
  if(style){
   line(axis+sign*18,y-span*.21,axis+sign*18,y+span*.21,'#ddf1fa65',1)
   line(axis+sign*10,y,axis+sign*23,y,gold,2.1)
  }
  const major=altitude?150:100,step=major/3
  text(label,axis,y-span*.25,14,snow,'center',500)
  line(axis-sign*22,y-span*.234,axis+sign*17,y-span*.234,snow,1)
  line(axis+sign*17,y-span*.234,axis+sign*24,y-span*.242,snow,1)
  for(let i=-8;i<=8;i++){
   const j=Math.round(v/step)+i
   if(j<0)continue
   const offset=(v/step-j)*pitch
   if(Math.abs(offset)>span*.218)continue
   if(j%3===0)text(Math.round(j*step),axis,y+offset,12,pale,'center',500)
   else line(axis-4,y+offset,axis+4,y+offset,pale,1.2)
  }
  const tint=altitude&&agl<12?'#ff8f65':gold
  const width=span*.033,tip=width+10,hh=Math.max(10,span*.013)
  ctx.beginPath()
  ctx.moveTo(p-sign*tip,y)
  ctx.lineTo(p-sign*width,y-hh)
  ctx.lineTo(p+sign*width,y-hh)
  ctx.lineTo(p+sign*width,y+hh)
  ctx.lineTo(p-sign*width,y+hh)
  ctx.closePath();ctx.fillStyle='#0c1e2b65';ctx.fill()
  ctx.save()
  ctx.translate(p,y);ctx.scale(-sign,1)
  const native=style&&!nearCeiling&&!(altitude&&agl<12)&&sprite(ctx,'HUD_Vehicle_TankView_De_25',0,0,width*2+10,hh*2)
  ctx.restore()
  if(!native){ctx.strokeStyle=tint;ctx.lineWidth=1.15;ctx.stroke()}
  text(v,p,y+1,17,tint,'center',500)
  text(unit,p+sign*(width+9),y,11,tint,altitude?'left':'right',500)
  if(altitude&&nearCeiling)text('限高  '+s.frame.ceiling,p,y+48,13,tint)
  const state=altitude?vertical:(s.vertical?'升力 ':s.jetEngine?'油门 ':'推力 ')+Math.round((s.drivePower??s.throttle)*100)+'%'
  text(state,p,y+26,12,snow)
 }
 ctx.restore()
}
export function sightLock(s,{ctx,sx,y,color,circle,line}){
 const t=s.lockTime,locked=t>=1
 ctx.save()
 ctx.translate(sx,y)
 const width=enhanced(s.opt)?seatView(s.airframe).sight.Right:260
 const radius=(locked?19:25+(1-t)*5)*Math.min(1.27,Math.sqrt(width/260))
 ctx.lineCap='square'
 for(let j=0;j<4;j++){
  ctx.rotate(pi/2)
  const len=locked?8:6
  line(-len,-radius+len,0,-radius,color,locked?2.6:1.65)
  line(len,-radius+len,0,-radius,color,locked?2.6:1.65)
 }
 if(t>0&&!locked)circle(0,0,Math.max(34,radius+4),color,2,-pi/2,-pi/2+2*pi*t)
 ctx.restore()
}
