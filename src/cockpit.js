// Windshield ribs are cubic curves in local half-screen coordinates. The same
// curve locates each fastener, including when the window changes aspect ratio.
const cabins={
 scout:{accent:'#bce753',metal:'#485962',width:25,rib:[1.34,-.08,.21,.19,.21,.64,.91,.94]},
 heavy:{accent:'#ffa25e',metal:'#53595c',width:47,rib:[1.84,-.08,1.15,.22,.66,.56,.47,.94]},
 jet:{accent:'#62dfef',metal:'#37505e',width:35,rib:[2.73,-.09,.06,.045,-.08,.43,.58,.94]},
 transport:{accent:'#ffda64',metal:'#52606a',width:44,rib:[1.03,-.08,1.03,.24,.87,.61,.79,.94]}
}
const frames=new WeakMap()
const pi=Math.PI
const clamp=(n,a,b)=>Math.max(a,Math.min(b,n))
function gradient(c,x0,y0,x1,y1,...colors){
 const g=c.createLinearGradient(x0,y0,x1,y1)
 colors.forEach((color,i)=>g.addColorStop(i/(colors.length-1),color))
 return g
}
function rect(c,x,y,w,h,color){
 c.fillStyle=color;c.fillRect(x,y,w,h)
}
function box(c,x,y,w,h,r,color){
 c.fillStyle=color;c.beginPath();c.roundRect(x,y,w,h,r);c.fill()
}
function stroke(c,path,color,width=1){
 c.lineWidth=width;c.strokeStyle=color;c.stroke(path)
}
function circle(c,x,y,r,color){
 c.fillStyle=color;c.beginPath();c.arc(x,y,r,0,2*pi);c.fill()
}
function line(c,a,b,x,y,color,width=1){
 c.beginPath();c.moveTo(a,b);c.lineTo(x,y)
 c.strokeStyle=color;c.lineWidth=width;c.stroke()
}
function bolt(c,x,y,r){
 circle(c,x,y+1,r+1,'#85959c7a')
 circle(c,x,y,r+1,'#080e13')
 circle(c,x,y-.4,r*.82,'#4a565a')
 line(c,x-r*.55,y+r*.25,x+r*.55,y-r*.25,'#0a1014',r*.53)
}
function rib(c,id,p,w,h,k){
 const u=Math.min(w*.117,h*.225,218),t=p.width*k
 const [x0,y0,a,b,d,e,x,y]=p.rib.map((v,i)=>v*(i%2?h:u))
 const strut=new Path2D()
 strut.moveTo(x0,y0);strut.bezierCurveTo(a,b,d,e,x,y)
 const side=new Path2D(strut)
 side.lineTo(-5,h);side.lineTo(-5,-5);side.closePath()
 c.fillStyle=gradient(c,0,0,u*1.4,0,'#0a253557','#327b952a','#aedfee18')
 c.fill(side)
 // The transport has flat eyebrow windows. The heavy cabin has a short
 // overhanging roof, leaving both rotorcraft a clear view above the nose.
 if(id==='heavy'||id==='transport'){
  const brow=new Path2D()
  brow.moveTo(-8,h*(id==='heavy'?.23:.17))
  brow.lineTo(u*(id==='heavy'?1.55:.98),h*.075)
  brow.lineTo(Math.min(w*.49,u*2.4),h*.019)
  brow.lineTo(w*.5+1,-6)
  stroke(c,brow,'#cbe7f379',t*.57)
  stroke(c,brow,'#0d151a',t*.51)
  stroke(c,brow,'#45535c',t*.31)
  stroke(c,brow,'#222f39',t*.19)
  brow.lineTo(-8,-8)
  c.fillStyle=gradient(c,0,0,0,h*.22,'#07121bef','#17222ac0');c.fill(brow)
 }
 c.save()
 c.translate(t*.33,0)
 stroke(c,strut,'#d3faff17',t*1.37)
 c.restore()
 stroke(c,strut,'#e0f4fa94',t+3)
 stroke(c,strut,'#080f15',t+1)
 stroke(c,strut,gradient(c,0,0,0,h,'#182129',p.metal,'#202c34','#0d161c'),t*.8)
 c.save()
 c.translate(t*.14,0)
 stroke(c,strut,'#9cacb46e',t*.46)
 stroke(c,strut,gradient(c,0,0,0,h,'#37464f','#192834','#10181e'),t*.39)
 c.translate(-t*.4,0)
 stroke(c,strut,'#0a121a',t*.14)
 c.restore()
 const cubic=(q,r,s,v,z)=>q*(1-z)**3+3*r*z*(1-z)**2+3*s*z*z*(1-z)+v*z**3
 for(const f of [.17,.36,.56,.73]){
  const cx=z=>cubic(x0,a,d,x,z)
  const cy=z=>cubic(y0,b,e,y,z)
  c.save()
  c.translate(cx(f),cy(f))
  c.rotate(-Math.atan2(cx(f+.001)-cx(f),cy(f+.001)-cy(f)))
  bolt(c,t*.12,0,t*.073)
  if(f===.73){
   box(c,-t*.44,9*k,t*.88,t*.85,3*k,'#0a1219')
   rect(c,-t*.405,10*k,t*.81,t*.52,p.accent)
   rect(c,-t*.405,10*k+t*.63,t*.81,t*.09,p.accent)
   rect(c,-t*.405,10*k,t*.81,t*.75,gradient(c,-t*.4,0,t*.4,0,'#101c2769','#fffff523','#0c171f66'))
  }
  c.restore()
 }
}
function cowling(c,id,p,w,h,depth){
 const x=w/2,y=h-depth
 const edge=new Path2D()
 edge.moveTo(-4,h*.645)
 if(id==='jet'){
  edge.quadraticCurveTo(x*.16,h*.89,x*.38,h-depth*.59)
  edge.lineTo(x*.5,y+depth*.13);edge.lineTo(x*.64,y)
 }else if(id==='scout'){
  edge.bezierCurveTo(x*.21,h*.91,x*.29,y,x*.64,y)
 }else{
  edge.lineTo(x*.17,h-depth*.78)
  edge.lineTo(x*.29,h-depth*.78)
  edge.lineTo(x*.35,y+4);edge.lineTo(x*.63,y)
 }
 edge.lineTo(x+1,y)
 stroke(c,edge,'#d7ecfa95',6)
 stroke(c,edge,'#091016',4)
 const base=new Path2D(edge)
 base.lineTo(x+1,h+2);base.lineTo(-5,h+2);base.closePath()
 c.fillStyle=gradient(c,0,y-10,0,h,'#3c4b54','#142029','#0b141c','#081015')
 c.fill(base)
 c.save()
 c.clip(base)
 c.translate(0,depth*.04);stroke(c,edge,'#738693',depth*.084)
 c.translate(0,depth*.016);stroke(c,edge,'#1e2b35',depth*.1)
 c.translate(0,depth*.042);stroke(c,edge,'#050b0e',depth*.029)
 c.translate(0,depth*.021);stroke(c,edge,'#435159',depth*.009)
 c.restore()
}
function consolePlate(c,x,y,k,p){
 c.save();c.translate(x,y);c.scale(k,k)
 box(c,-94,-53,188,110,10,'#060c10')
 box(c,-92,-52,184,106,9,gradient(c,0,-52,0,54,'#51606a','#21303b','#101b22'))
 box(c,-90,-49,180,101,8,'#131d24')
 box(c,-84,-44,168,88,5,'#3e5059')
 box(c,-84,-45,168,88,5,'#060c0f')
 box(c,-81,-42,162,82,4,gradient(c,-10,-42,12,38,'#172d38','#0a1b22','#09141b'))
 for(const i of [-1,1])for(const j of [-1,1])bolt(c,i*87,j*46,1.56)
 rect(c,-19,-50,38,2,p.accent)
 c.restore()
}
function shell(c,id,p,w,h,depth,panel){
 c.lineJoin='round'
 const k=Math.min(1.25,w/1100,h/690)
 for(const side of [1,-1]){
  c.save()
  if(side===-1){c.translate(w,0);c.scale(-1,1)}
  rib(c,id,p,w,h,k)
  cowling(c,id,p,w,h,depth)
  c.restore()
 }
 if(panel)for(const side of [1,-1])consolePlate(c,w/2+panel.x*side,panel.y,panel.k,p)
}
function bake(ctx,id,w,h,scale){
 const px=Math.max(1,Math.round(w*scale)),py=Math.max(1,Math.round(h*scale))
 const surface=typeof OffscreenCanvas==='function'?new OffscreenCanvas(px,py):document.createElement('canvas')
 surface.width=px;surface.height=py
 const c=surface.getContext('2d')
 c.scale(px/w,py/h)
 // Preserve the middle 440px for the existing flight HUD. Narrow layouts
 // keep the window and coaming but omit dials that would collide with it.
 const depth=Math.min(162,h*.204,w*.13)
 const space=w/2-220-277
 const k=Math.min(1.06,space/220,depth/146)
 const panel=k>.64?{x:Math.min(385,220+space/2),y:h-depth*.446,k}:null
 shell(c,id,cabins[id],w,h,depth,panel)
 return {surface,panel,w,h,id,scale}
}

function label(c,value,x,y,size,color){
 c.font='600 '+size+'px "Bahnschrift",Arial,sans-serif'
 c.textBaseline='middle';c.textAlign='center';c.fillStyle=color;c.fillText(value,x,y)
}
function attitude(c,s,p){
 const bank=s.bank||0,pitch=s.pitch||0
 c.save();c.translate(-37,-1)
 circle(c,0,0,39,'#000b10')
 circle(c,0,0,37,'#5c7278')
 c.save()
 c.beginPath();c.arc(0,0,36,0,2*pi);c.clip()
 c.rotate(-bank)
 c.translate(0,clamp(pitch*56,-46,46))
 rect(c,-40,-90,80,90,'#386f86')
 rect(c,-40,0,80,90,'#786048')
 rect(c,-37,-.8,74,1.6,'#f3f7eb')
 for(let i=-7;i<=7;i++)if(i){
  const r=i%2===0?11:5
  rect(c,-r,i*5-1,r*2,1,'#effdffc2')
 }
 c.restore()
 for(let i=-3;i<=3;i++){
  c.save();c.rotate(i*pi/12);rect(c,-.7,-35,1.4,i%2?3:5,'#ebfdff');c.restore()
 }
 for(const dir of [-1,1]){
  rect(c,7*dir,-1,dir*15,2.5,p.accent)
  rect(c,7*dir,-1,dir*2.5,6,p.accent)
 }
 circle(c,0,0,2,p.accent)
 c.restore()
 const deg=r=>Math.round(r*180/pi)+'°'
 label(c,'PITCH',40,-28,10,'#98b9c7')
 label(c,deg(pitch),40,-12,16,'#d8f5fe')
 label(c,'BANK',40,8,10,'#98b9c7')
 label(c,deg(bank),40,24,16,p.accent)
}
function controls(c,s,p){
 const throttle=clamp(s.throttle||0,-1,1)
 const angle=throttle*pi*.72
 c.save();c.translate(-37,0)
 for(let i=-10;i<=10;i++){
  c.save();c.rotate(i*pi*.072)
  const active=Math.abs(i)<=Math.abs(throttle*10)&&i*throttle>=0
  rect(c,-1.6,-34,3.2,i%5?5:9,active?p.accent:'#49616b')
  c.restore()
 }
 c.rotate(angle)
 rect(c,-1.35,-34,2.7,13,'#f0fffc')
 c.restore()
 label(c,Math.round(throttle*100)+'%',-37,0,15,'#ecfcfa')
 label(c,s.vtolBlend>.5?'LIFT':'THR',-37,21,10,p.accent)
 // Angular response is shown in body axes. This cue also works with mouse,
 // keyboard and touch input without a second controller state.
 const dx=Math.tanh((s.rollRate||0)*.9)*24
 const dy=Math.tanh((s.pitchRate||0)*1.25)*24
 const yaw=Math.tanh((s.turn||0)*1.2)*24
 c.translate(41,-6)
 c.lineWidth=1;c.strokeStyle='#53737e';c.strokeRect(-25,-25,50,50)
 line(c,-24,0,24,0,'#486670');line(c,0,-24,0,24,'#486670')
 line(c,0,0,dx,dy,'#d3f4ff',1.6);circle(c,dx,dy,3.5,p.accent)
 line(c,-25,34,25,34,'#486670',2)
 rect(c,yaw-1.5,30,3,8,p.accent)
}
export function drawCockpit(ctx,s,w,h,alpha=1){
 if(!(alpha>0&&w>0&&h>0))return
 const id=Object.hasOwn(cabins,s.airframe)?s.airframe:'scout'
 const scale=Math.min(1.7,Math.abs(ctx.getTransform().a)||1,Math.sqrt(4e6/(w*h)))
 let frame=frames.get(ctx)
 if(!frame||frame.w!==w||frame.h!==h||frame.id!==id||frame.scale!==scale){
  frame=bake(ctx,id,w,h,scale)
  frames.set(ctx,frame)
 }
 ctx.save()
 ctx.globalAlpha*=Math.min(1,alpha)
 ctx.shadowColor='transparent';ctx.shadowBlur=0
 ctx.drawImage(frame.surface,0,0,w,h)
 const panel=frame.panel
 if(panel)for(const dir of [-1,1]){
  ctx.save()
  ctx.translate(w/2+dir*panel.x,panel.y)
  ctx.scale(panel.k,panel.k)
  if(dir<0)attitude(ctx,s,cabins[id])
  else controls(ctx,s,cabins[id])
  ctx.restore()
 }
 ctx.restore()
}
