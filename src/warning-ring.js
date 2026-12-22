import {sprite} from './seat-art.js'
import {enhanced,warning} from './client212.js'
import {alertBearing,originName} from './alert-hud.js'
import {incoming} from './tuning.js'
import {alertList,wideTitles} from './alert-state.js'

const tau=2*Math.PI,wrap=a=>Math.atan2(Math.sin(a),Math.cos(a))
const [amberColor,lockColor,attackColor]=warning.colors
const captured={laser:amberColor,pending:amberColor,locked:lockColor,incoming:attackColor}
const legacy={laser:'#ffdb57',pending:'#ffe271',locked:'#e63340',incoming:'#f02636'}

// The recorded 720p ring is centred on the viewport (r ≈ 209), independent
// of chase-camera crop. Split close bearings on the circumference, not radially.
export function ringLayout(s,alerts,w,h){
 const radius=Math.min(h*.29,w*.35)
 const size=Math.max(6.5,Math.min(13,h*.0128))
 const gap=Math.min(.32,2.8*size/radius)
 const slots=[]
 for(const cue of alerts){
  const {stage,object}=cue
  // Both members share a single launcher cue until the first is airborne.
  if(!object.started&&object.member&&slots.some(t=>!t.cue.object.started&&
     t.cue.object.source===object.source&&t.cue.object.wave===object.wave))continue
  const a=wrap(alertBearing(s,cue.pos).a-Math.PI/2)
  const close=slots.find(t=>Math.abs(wrap(t.bearing-a))<gap)
  if(stage==='laser'&&close?.cue.stage==='laser')continue
  const capacity=Math.floor(tau/gap)
  let angle=a
  if(close){
   const side=wrap(a-close.bearing)<0?-1:1
   // Expand a pair about the actual bearing. Keep other markers independent.
   if(slots.length===1){
    const mid=close.bearing+wrap(a-close.bearing)*.5
    close.angle=mid-side*gap*.5
    angle=mid+side*gap*.5
   }else{
    for(let n=1;n<=capacity;n++){
     angle=a+(n%2?side:-side)*Math.ceil(n/2)*gap
     if(slots.every(t=>Math.abs(wrap(t.angle-angle))>gap*.86))break
    }
   }
  }
  slots.push({angle,bearing:a,cue})
 }
 return {cx:w/2,cy:h/2,radius,size,slots}
}

function glyph(ctx,x,y,angle,stage,d,color,width){
 ctx.save()
 ctx.translate(x,y)
 ctx.rotate(angle+Math.PI/2)
 ctx.lineWidth=width;ctx.strokeStyle=color
 ctx.beginPath()
 if(stage==='laser'){
  ctx.arc(0,0,d*.65,0,tau)
  for(const sign of [-1,1]){
   ctx.moveTo(d*.48*sign,0);ctx.lineTo(d*1.2*sign,0)
   ctx.moveTo(0,d*.48*sign);ctx.lineTo(0,d*1.2*sign)
  }
 }else{
  const extension=stage==='pending'?0:d*.24
  for(const i of [-1,1])for(const j of [-1,1]){
   ctx.moveTo(i*(d+extension),-j*extension)
   ctx.lineTo(-i*extension,j*(d+extension))
  }
 }
 ctx.stroke();ctx.restore()
}

export function drawWarningRing(s,{ctx,w,h,touch,compact,alerts=alertList(s),text,rect,circle}){
 if(!alerts.length)return 0
 const updated=enhanced(s.opt)
 const ink=updated?captured:legacy
 const {cx,cy,radius:r,slots,size:d}=ringLayout(s,alerts,w,h)
 const step=d*1.52/r
 const stroke=Math.max(1.5,h*.0033)
 ctx.save();ctx.shadowBlur=0;ctx.lineCap='butt'
 // Stop each arc before any adjacent symbol. Draw urgent colours last.
 for(let j=slots.length-1;j>=0;j--){
  const {angle:a,cue}=slots[j],{stage}=cue
  const span=stage==='pending'?.36+.085*cue.progress:.41
  for(const sign of [-1,1]){
   let extent=span
   for(const other of slots){
    const distance=wrap(other.angle-a)*sign
    if(distance>0)extent=Math.min(extent,distance*.5)
   }
   if(extent<=step)continue
   const from=a+(sign>0?step:-extent),to=a+(sign>0?extent:-step)
   circle(cx,cy,r,'#120e196b',stroke+1.1,from,to)
   circle(cx,cy,r,ink[stage],stage==='pending'?stroke*.63:stroke,from,to)
  }
 }
 for(const {angle:a,cue} of slots){
  const x=cx+r*Math.cos(a),y=cy+r*Math.sin(a)
  glyph(ctx,x,y,a,cue.stage,d,'#130e1b66',stroke+1)
  glyph(ctx,x,y,a,cue.stage,d,ink[cue.stage],stroke*.7)
 }
 const {stage}=alerts[0],c=ink[stage]
 const amber=stage==='laser'||stage==='pending'
 const {LockWarning:root,DFCanvasPanel_0:plate,LockBg:bg,DFImage_Icon:icon}=warning.layout
 const scale=Math.min(1.15,Math.max(.4,Math.min(w/2560,h/1440)))
 const height=Math.round(updated?scale*bg.Bottom:Math.max(20,Math.min(29,h*.027)))
 const width=Math.round(updated?Math.min(w-20,plate.Right*scale):height*5.1),x=Math.round(cx-width/2)
 const bottom=touch?h-153:s.rear?h-80:s.armed?h-(compact?76:s.time<12?135:90):h-45
 // The child is bottom-aligned at the centre of the parent.
 const anchor=h+(root.Top+plate.Top-plate.Bottom*.5)*scale
 let y=Math.min(Math.floor(updated&&!compact?anchor:h*.80),bottom-height*.5)
 // Very short touch views reserve the lower band for on-screen controls.
 if(y<h*.62)y=Math.max(53,h*.23)
 const top=Math.round(y-height/2)
 ctx.shadowBlur=0
 if(updated){
  rect(x,top,width,height,'#110e14b8')
  if(!sprite(ctx,'HUD_ArmedDriverView_Bg_0'+(amber?'2':'3'),cx,y,width,height))rect(x,top,width,height,c+'ea')
  const dark=amber?'#342813':'#fff'
  const ix=x+(icon.Left+icon.Right/2)*scale
  if(!sprite(ctx,'HUD_Vehicle_Icon_0'+(stage==='laser'?'4':stage==='pending'?'2':'1'),ix,y,height*.83,height*.83))
   glyph(ctx,ix,y,-Math.PI/2,stage,icon.Bottom*scale*.285,dark,1.7)
  rect(ix+height*.62,top+4,1,height-8,amber?'#7c632f':'#ffcdbe99')
  if(stage==='pending')rect(x,top+height-2,width*alerts[0].progress,2,'#fff5c5')
 }else{
  rect(x,top,width,height,amber?'#855e18ce':'#811b1fd9')
  rect(x,top,height,height,c)
  glyph(ctx,x+height/2,y,-Math.PI/2,stage,height*.295,amber?'#51360d':'#490e15',1.65)
 }
 if(stage==='incoming'){
  const flash=.45+.55*Math.cos(s.time*9)**2
  ctx.fillStyle='rgba(255,60,49,'+flash+')'
  for(const i of [-1,1])for(const j of [-1,1]){
   const l=cx+i*(width*.5+4),v=y+j*(height*.5+1)
   ctx.beginPath();ctx.moveTo(l,v);ctx.lineTo(l+i*5,v+j*2);ctx.lineTo(l+i*4,v-j*4);ctx.closePath();ctx.fill()
  }
 }
 ctx.shadowColor='#0d101891';ctx.shadowBlur=2
 text(updated&&alerts[0].label?alerts[0].label:wideTitles[stage],cx+height/2,y,Math.round(height*(updated?.63:.72)),'#fff','center',updated?700:550,width-height-4)
 if(s.opt.showTypes){
  const names=[...new Set(alerts.filter(a=>a.stage!=='laser').map(({object:o})=>originName(o)+' · '+incoming[o.type].name))]
  if(names.length){
   const line=names.slice(0,2).join('　'),limit=Math.min(w-20,Math.max(200,line.length*14))
   rect(cx-limit/2,top-23,limit,21,'#061723d9')
   text(line,cx,top-12,13,'#fff','center',600,limit-12)
  }
 }
 ctx.restore()
 return y<h*.5?top+height:0
}
