// Each cockpit is drawn once at HUD resolution. Only the instrument faces,
// reflected light and head movement change from one flight tick to the next.
const cabins={
 scout:{name:'MH-33D',accent:'#d0ed93',metal:'#49504b',width:29,rib:[1.59,-.09,.13,.14,.02,.63,.98,.94]},
 heavy:{name:'AH-1035D',accent:'#ffc285',metal:'#50504b',width:51,rib:[1.93,-.08,1.19,.23,.64,.56,.45,.94]},
 jet:{name:'F-45A',accent:'#80edeb',metal:'#3d4c57',width:39,rib:[2.88,-.09,-.02,.032,.02,.53,.45,.95]},
 transport:{name:'CSV-35',accent:'#ffdc94',metal:'#586064',width:46,rib:[1.12,-.08,1.11,.21,.86,.57,.77,.94]}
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
function poly(c,points,color){
 const path=new Path2D()
 for(let i=0;i<points.length;i+=2)path.lineTo(points[i],points[i+1])
 path.closePath()
 c.fillStyle=color;c.fill(path)
 return path
}
function label(c,value,x,y,size,color){
 c.font='600 '+size+'px "Bahnschrift",Arial,sans-serif'
 c.textBaseline='middle';c.textAlign='center';c.fillStyle=color;c.fillText(value,x,y)
}
function bolt(c,x,y,r){
 circle(c,x,y+.75,r+1,'#b5c6cb61')
 circle(c,x,y,r+1,'#06090c')
 circle(c,x,y,r*.91,gradient(c,x-r,y-r,x+r,y+r,'#a4afb0','#38434b','#141a1e'))
 line(c,x-r*.63,y+r*.18,x+r*.63,y-r*.18,'#05090d',r*.47)
}
const canvas=(w,h)=>{
 if(typeof OffscreenCanvas==='function')return new OffscreenCanvas(w,h)
 const surface=document.createElement('canvas')
 surface.width=w;surface.height=h
 return surface
}

// A small, seamless grain plate gives cast metal and painted surfaces a
// different finish from the polished glass. No GPU readback is needed.
function grain(c,w,h){
 const sheet=canvas(128,128),g=sheet.getContext('2d')
 const noise=g.createImageData(128,128)
 let seed=4105
 for(let i=0;i<noise.data.length;i+=4){
  seed=(Math.imul(seed,1664525)+1013904223)>>>0
  noise.data[i]=noise.data[i+1]=noise.data[i+2]=seed>>31?0:255
  noise.data[i+3]=seed&15
 }
 g.putImageData(noise,0,0)
 c.save();c.globalCompositeOperation='source-atop'
 rect(c,-10,-10,w+20,h+20,c.createPattern(sheet,'repeat'))
 c.restore()
}
function glass(c,w,h){
 const shade=c.createRadialGradient(w/2,h*.44,h*.14,w/2,h*.46,Math.hypot(w,h)*.52)
 shade.addColorStop(0,'#608a9500');shade.addColorStop(.6,'#17425210');shade.addColorStop(.97,'#10202961')
 rect(c,-10,-10,w+20,h+20,shade)
 rect(c,-10,-10,w+20,h*.42,gradient(c,0,0,0,h*.38,'#16384944','#4e94ad0c','#5e879800'))
 // Only the outer edges catch the reflection of the instrument hood.
 for(const d of [-1,1]){
  c.save();c.translate(w/2,h*.64);c.scale(d,1)
  const x=w*.32
  const glint=gradient(c,x*.52,0,x*1.48,-h*.15,'#e6fffa00','#d4f3ff17','#96c7df00')
  poly(c,[x*.4,-h*.09,x*1.6,-h*.28,x*1.6,-h*.24,x*.4,-h*.084],glint)
  poly(c,[x*.6,-h*.112,x*1.5,-h*.245,x*1.5,-h*.239,x*.6,-h*.11],glint)
  c.translate(x,-h*.09);c.transform(1,-.25,.15,1,0,0)
  for(let i=0;i<8;i++)box(c,i*9,0,6,4,1,'#cdfbff19')
  for(let i=0;i<16;i++){
   const a=i*pi/8
   line(c,24*Math.cos(a),-42+24*Math.sin(a),28*Math.cos(a),-42+28*Math.sin(a),'#daf3ed12',2)
  }
  c.restore()
 }
}
function rib(c,id,p,w,h,k,panorama){
 const u=Math.min(w*.117,h*.225,218),t=p.width*k
 const [x0,y0,a,b,d,e,x,y]=p.rib.map((v,i)=>v*(i%2?h:u))
 const strut=new Path2D()
 strut.moveTo(x0,y0);strut.bezierCurveTo(a,b,d,e,x,y)
 const side=new Path2D(strut)
 side.lineTo(-9,h);side.lineTo(-9,-10);side.closePath()
 if(!panorama){
  c.fillStyle=gradient(c,0,0,u*1.4,0,'#0d243657','#327b952a','#aedfee18');c.fill(side)
 }
 if(id==='heavy'||id==='transport'){
  const brow=new Path2D()
  brow.moveTo(-12,h*(id==='heavy'?.25:.17))
  brow.lineTo(u*(id==='heavy'?1.55:.98),h*.083)
  brow.lineTo(Math.min(w*.49,u*2.4),h*.035)
  brow.lineTo(w*.5+1,h*.015)
  stroke(c,brow,'#cbe7f379',t*.70);stroke(c,brow,'#0b1117',t*.64)
  stroke(c,brow,'#74808a',t*.42);stroke(c,brow,'#27303a',t*.32)
  stroke(c,brow,'#0c151c',t*.21)
  brow.lineTo(w*.5+1,-9);brow.lineTo(-12,-9)
  c.fillStyle=gradient(c,0,0,0,h*.19,'#11181e','#353f44','#090f14');c.fill(brow)
  for(let i=0;i<4;i++)bolt(c,w*.5-(30+i*32)*k,6*k,1.75*k)
 }
 const cast=gradient(c,0,0,0,h,'#151d24',p.metal,'#242b2e','#10151a')
 // Multiple offset bands create the outer gasket, two lips of the
 // pressure frame and the recessed harness running along the inside.
 const layer=(dx,width,color)=>{
  c.save();c.translate(t*dx,0);stroke(c,strut,color,width*t);c.restore()
 }
 layer(.22,1.25,'#d6f1ff14')
 layer(0,1.19,'#d6eeff92');layer(0,1.14,'#091013')
 layer(.05,.91,'#879197');layer(.03,.87,cast)
 layer(.30,.14,'#0c1114');layer(.29,.041,'#46535b')
 layer(-.34,.23,'#080e13');layer(-.33,.119,'#282e33')
 layer(-.38,.018,'#84969b')
 if(id!=='jet'){
  layer(-.72,.13,'#0c1215');layer(-.745,.046,'#869295')
 }
 const cubic=(q,r,s,v,z)=>q*(1-z)**3+3*r*z*(1-z)**2+3*s*z*z*(1-z)+v*z**3
 const cx=z=>cubic(x0,a,d,x,z)
 const cy=z=>cubic(y0,b,e,y,z)
 for(const f of [.18,.275,.36,.455,.53,.64,.71,.79,.86]){
  c.save()
  c.translate(cx(f),cy(f));c.rotate(-Math.atan2(cx(f+.001)-cx(f),cy(f+.001)-cy(f)))
  c.scale(t/40,t/40)
  if(f===.275||f===.64||f===.79){
   const l=id==='jet'?-20:-34
   box(c,l-1,-11,23-l,25,4,'#080d11')
   box(c,l,-11,22-l,21,4,gradient(c,l,0,22,0,'#101418','#454e52','#1b2329','#525e61','#171b1d'))
   rect(c,l+3,-10,15-l,1,'#8b9398')
   bolt(c,-10,0,3);bolt(c,13,0,3)
   if(f===.64)rect(c,0,-8,3,15,p.accent)
  }else bolt(c,0,0,2.7)
  c.restore()
 }
}
function visor(c,id,w,h,depth,k){
 if((id!=='jet'&&id!=='heavy')||w<825||h<540)return
 const r=Math.min(201*k,w*.159),y=h-depth+20*k
 const top=h*(id==='jet'?.23:.298)
 c.save();c.translate(w*.5,0)
 const glass=poly(c,[-r,y,-r*.96,top+28*k,-r*.76,top,r*.76,top,r*.96,top+28*k,r,y],
  gradient(c,0,top,0,y,'#57777523','#ade0ca09','#184f4040'))
 stroke(c,glass,'#1036384d',3*k);stroke(c,glass,'#cffde5a6',1.3*k)
 c.translate(0,4*k);stroke(c,glass,'#d6fff653',1.1*k)
 for(const d of [-1,1]){
  c.save();c.scale(d,1)
  poly(c,[r*.85,y,r*.966,top+28*k,r,y],gradient(c,r*.86,0,r,0,'#b5faeb00','#e3fff042'))
  const support=poly(c,[r-13*k,y+1,r-8*k,y-87*k,r+5*k,y-94*k,r+18*k,y-9*k,r+48*k,y+6*k],
   gradient(c,r-10*k,0,r+18*k,0,'#202a2d','#6f7b7c','#293432','#0a0e0f'))
  stroke(c,support,'#080f15',2*k)
  bolt(c,r-1*k,y-73*k,2.9*k);bolt(c,r+2*k,y-37*k,2.9*k)
  c.restore()
 }
 c.restore()
}
function wiper(c,u,y,k){
 c.save();c.translate(u,y);c.scale(k,k);c.rotate(-.235)
 line(c,-6,0,105,-13,'#0d1214',10)
 line(c,0,-3,105,-15,'#505756',3)
 line(c,98,-13,139,-13,'#1b2327',5)
 line(c,78,-18,207,-18,'#0a1417',5)
 line(c,78,-20,207,-20,'#627176',1)
 bolt(c,4,-1,3.3);bolt(c,119,-14,2.45)
 c.restore()
}
function cowling(c,id,w,h,depth,k){
 const x=w/2,y=h-depth
 const edge=new Path2D()
 edge.moveTo(-10,h*.64)
 if(id==='jet'){
  edge.quadraticCurveTo(x*.15,h*.87,x*.31,y+depth*.26)
  edge.lineTo(x*.46,y+depth*.04);edge.lineTo(x*.63,y)
 }else if(id==='scout'){
  edge.bezierCurveTo(x*.28,h*.97,x*.27,y+depth*.04,x*.66,y)
 }else{
  edge.lineTo(x*.17,y+depth*.22);edge.lineTo(x*.27,y+depth*.22)
  edge.lineTo(x*.36,y+3);edge.lineTo(x*.62,y)
 }
 edge.lineTo(x+6,y)
 const base=new Path2D(edge)
 base.lineTo(x+6,h+12);base.lineTo(-10,h+12);base.closePath()
 c.fillStyle=gradient(c,0,y,0,h,'#454d51','#182127','#0e1418','#080d10');c.fill(base)
 stroke(c,edge,'#9fa9ab',2.6)
 const stripe=(dy,width,color)=>{
  c.save();c.translate(0,dy*depth);stroke(c,edge,color,width*depth);c.restore()
 }
 stripe(.083,.16,gradient(c,0,y,0,y+depth*.18,'#3f494e','#242c30','#11181b'))
 stripe(.017,.011,'#99a2a577');stripe(.127,.012,'#04070a')
 stripe(.171,.08,'#080e11');stripe(.166,.038,'#151c21')
 stripe(.212,.011,'#414a4c')
 c.save();c.clip(base)
 const slots=Math.floor(Math.min(15,x*.26/(k*12)))
 c.save();c.translate(x*.68,y+depth*.042);c.transform(1,0,-.65,1,0,0)
 for(let j=0;j<slots;j++){
  box(c,12*j*k,1,7*k,.049*depth,1.5,'#596369')
  box(c,12*j*k,0,7*k,.049*depth,1.5,'#0d1316')
 }
 c.restore()
 const guard=gradient(c,0,y,0,h,'#637076','#1f2b32','#090d0f')
 poly(c,[-8,h*.714,x*.17,h-.56*depth,x*.34,h+8,-8,h+8],guard)
 c.restore()
}
function panelPose(c,p,d,w){
 c.translate(w/2+d*p.x,p.y)
 c.scale(p.k,p.k)
 c.transform(1,d*.058,-d*.076,1,0,0)
}
function bezel(c,p){
 box(c,-111,-68,222,150,9,'#020609')
 box(c,-109,-67,218,146,8,gradient(c,-90,-65,76,64,'#7b8587','#202629','#596568','#21272a'))
 box(c,-107,-64,214,144,8,'#151a1e')
 box(c,-92,-48,184,98,6,'#546064')
 box(c,-92,-50,184,98,6,'#020507')
 box(c,-86,-45,172,88,4,gradient(c,-53,-47,10,40,'#142e31','#081719','#061013'))
 for(const d of [-1,1]){
  for(const j of [-1,1])bolt(c,d*99,j*57,3)
  for(let i=-2;i<=2;i++){
   const x=d*99,y=i*17
   box(c,x-5,y-6,10,14,2,'#07090b')
   box(c,x-4,y-6,8,12,1.6,gradient(c,0,y-6,0,y+6,'#566066','#222d31'))
   rect(c,x-2,y,4,1,p.accent)
   box(c,i*25-8,d*56-5,16,11,2,'#050809')
   box(c,i*25-7,d*56-5,14,8,2,'#30383d')
   rect(c,i*25-4,d*56-2,8,1,'#99a39f')
  }
  for(const sign of [-1,1]){
   const x=d*79,y=sign*56
   circle(c,x,y+1,9,'#020506')
   circle(c,x,y,7.5,gradient(c,x-8,y-8,x+8,y+8,'#a4adad','#22262a','#0b0d0e'))
   circle(c,x,y,5.9,'#252b2e')
   line(c,x+1,y-2,x+2,y-6,'#d9e3df',1.8)
  }
 }
}
function centerDeck(c,p,w,h,depth,k){
 const y=h-depth*.753
 const half=Math.min(214,w*.25)
 const unit=Math.min(k,.97,half/204)
 const legends=['ALT','SPD','NAV','SYS','COM','FMS','HDG','ATT','V/S','TRM','DIM','AUX','GPS','SEL']
 c.save();c.translate(w/2,y)
 box(c,-half,0,half*2,depth,5,'#05080a')
 box(c,-half+1,1,half*2-2,depth,5,gradient(c,0,0,0,depth*.65,'#384146','#161e21','#0e1416'))
 for(const d of [-1,1]){
  bolt(c,d*(half-8),8,2.8*k)
  for(let i=0;i<5;i++){
   const x=d*(half-26-18*i*k)
   box(c,x-8*k,6*k,16*k,7*k,1,'#06090b')
   rect(c,x-6*k,7*k,12*k,4*k,i===1?p.accent:i===2?'#98d3c6':'#35423f')
  }
  for(let i=0;i<7;i++){
   const x=d*(15+29*i)*unit
   c.save();c.translate(x,31*unit);c.scale(unit,unit)
   box(c,-13,-10,26,23,3,'#06090c')
   box(c,-12,-10,24,20,3,gradient(c,0,-10,0,10,'#586065','#222a2d','#171c20'))
   box(c,-10,-9,20,2,1,i===4?p.accent:'#727b75')
   label(c,legends[d<0?6-i:7+i],0,1,8.3,i===4?p.accent:'#c5cdc9')
   c.restore()
  }
 }
 label(c,p.name,0,11*k,10*k,'#bdc3b7')
 // A recessed, unlit section leaves space for the simulated loadout display.
 box(c,-half+7,48*unit,half*2-14,depth,4,'#080d12')
 c.restore()
}

function dial(c,x,y,r){
 c.save();c.translate(x,y);c.scale(r/40,r/40)
 box(c,-42,-42,84,86,9,'#070909')
 box(c,-40,-41,80,81,8,gradient(c,0,-43,0,43,'#444e4f','#101518'))
 for(const d of [-1,1])for(const t of [-1,1])bolt(c,34*d,33*t,2.7)
 circle(c,0,0,38,'#060708')
 circle(c,0,0,36,gradient(c,20,-36,0,40,'#909993','#343c3e','#1c2424'))
 circle(c,0,0,33,'#050a0d')
 circle(c,0,0,31,gradient(c,12,-32,-4,24,'#273132','#0a1112'))
 for(let i=-10;i<=10;i++){
  c.save();c.rotate(i*pi*.075)
  rect(c,-.65,-29,1.3,i%5?4:7,'#d7e4d8');c.restore()
 }
 label(c,'VSI',0,15,8,'#a5b3a8');label(c,'0',0,-16,8,'#d1dbcf')
 label(c,'−',-20,1,10,'#d1dbcf');label(c,'+',20,1,10,'#d1dbcf')
 c.restore()
}
function needle(c,s,{x,y,r}){
 c.save();c.translate(x,y);c.rotate(clamp((s.vel?.y||0)/20,-1,1)*pi*.75)
 line(c,0,8,0,-r*.65,'#e6dec6',2.3)
 line(c,0,-r*.5,0,-r*.67,'#ff8f45',2.4)
 circle(c,0,0,4,'#59605d');circle(c,0,0,2,'#101718')
 c.restore()
}
// In unarmed flight the central screen can show a heading tape. Armed modes
// and the starting hints put their own readouts in this part of the bezel.
function navigation(c,s,p,w,h,depth){
 const heading=((s.yaw||0)*180/pi+360)%360
 const unit=Math.min(1,depth/185)
 c.save();c.translate(w*.5,h-depth*.229);c.scale(unit,unit)
 box(c,-176,-32,352,63,4,gradient(c,-50,-32,30,30,'#101f21','#071818','#0e191b'))
 line(c,-99,-25,-99,23,'#475958');line(c,99,-25,99,23,'#475958')
 label(c,'GS',-137,-13,10,'#9dbbb9')
 label(c,Math.round(Math.hypot(s.vel?.x||0,s.vel?.z||0)*3.6),-137,7,19,p.accent)
 label(c,'V/S',137,-13,10,'#9dbbb9')
 label(c,(s.vel?.y||0).toFixed(1),137,7,17,p.accent)
 label(c,String(Math.round(heading)%360).padStart(3,'0')+'°',0,-16,14,p.accent)
 poly(c,[-4,-7,4,-7,0,0],p.accent)
 for(let i=Math.ceil(heading-42);i<=heading+42;i++){
  if(i%5)continue
  const x=(i-heading)*2.1
  rect(c,x,-1,1.2,i%15?5:10,'#a3c5bf')
  if(!(i%15))label(c,String((i+360)%360).padStart(3,'0'),x,17,9,'#d0e7da')
 }
 c.restore()
}
function attitude(c,s,p){
 const bank=s.bank||0,pitch=s.pitch||0
 c.save();c.translate(-34,-1)
 circle(c,0,0,41,'#030708')
 circle(c,0,0,39,'#607478')
 c.save()
 c.beginPath();c.arc(0,0,38,0,2*pi);c.clip()
 c.rotate(-bank)
 c.translate(0,clamp(pitch*56,-46,46))
 rect(c,-40,-90,80,90,'#39748d')
 rect(c,-40,0,80,90,'#845934')
 rect(c,-40,-.8,80,1.6,'#f3f7eb')
 for(let i=-7;i<=7;i++)if(i){
  const r=i%2===0?12:5
  rect(c,-r,i*5-1,r*2,1,'#effdffc2')
 }
 c.restore()
 for(let i=-4;i<=4;i++){
  c.save();c.rotate(i*pi/12);rect(c,-.7,-37,1.4,i%2?3:6,'#ebfdff');c.restore()
 }
 for(const dir of [-1,1]){
  rect(c,7*dir,-1,dir*15,2.5,p.accent)
  rect(c,7*dir,-1,dir*2.5,6,p.accent)
 }
 circle(c,0,0,2,p.accent)
 c.restore()
 const deg=r=>Math.round(r*180/pi)+'°'
 label(c,'PITCH',44,-29,10,'#98b9c7')
 label(c,deg(pitch),44,-14,16,'#d8f5fe')
 label(c,'BANK',44,7,10,'#98b9c7')
 label(c,deg(bank),44,22,16,p.accent)
}
function controls(c,s,p){
 const throttle=clamp(s.drivePower??s.throttle??0,-1,1)
 const angle=throttle*pi*.72
 c.save();c.translate(-39,0)
 for(let i=-10;i<=10;i++){
  c.save();c.rotate(i*pi*.072)
  const active=Math.abs(i)<=Math.abs(throttle*10)&&i*throttle>=0
  rect(c,-1.6,-37,3.2,i%5?5:9,active?p.accent:'#49616b')
  c.restore()
 }
 c.rotate(angle)
 rect(c,-1.35,-36,2.7,14,'#f0fffc')
 c.restore()
 label(c,Math.round(throttle*100)+'%',-39,0,15,'#ecfcfa')
 label(c,s.vtolBlend>.5?'LIFT':'THR',-39,21,9,p.accent)
 // Trim scales move with the flight model, independently of the input device.
 const dx=Math.tanh((s.rollRate||0)*.9)*24
 const dy=Math.tanh((s.pitchRate||0)*1.25)*24
 const yaw=Math.tanh((s.turn||0)*1.2)*24
 c.translate(41,-5)
 c.lineWidth=1;c.strokeStyle='#53737e';c.strokeRect(-25,-25,50,50)
 line(c,-24,0,24,0,'#486670');line(c,0,-24,0,24,'#486670')
 line(c,0,0,dx,dy,'#d3f4ff',1.6);circle(c,dx,dy,3.5,p.accent)
 line(c,-25,34,25,34,'#486670',2)
 rect(c,yaw-1.5,30,3,8,p.accent)
}
function bake(id,w,h,scale,panorama=false){
 const px=Math.max(1,Math.ceil((w+18)*scale)),py=Math.max(1,Math.ceil((h+18)*scale))
 const surface=canvas(px,py),c=surface.getContext('2d')
 c.scale(px/(w+18),py/(h+18));c.translate(9,9)
 c.lineJoin='round'
 const p=cabins[id],k=Math.min(1.27,w/1150,h/700)
 const depth=Math.min(204,h*(id==='scout'?.223:.244),w*.155)
 const space=w/2-224-272
 const unit=Math.min(1.12,space/235,depth/169)
 const panel=unit>.57?{x:Math.min(388,224+space/2),y:h-depth*.377,k:unit}:null
 if(!panorama)glass(c,w,h)
 visor(c,id,w,h,depth,k)
 for(const d of [-1,1]){
  c.save()
  if(d>0){c.translate(w,0);c.scale(-1,1)}
  rib(c,id,p,w,h,k,panorama)
  if(id!=='jet'&&id!=='scout')wiper(c,w*.115,h-depth*.79,Math.min(k,w/1300))
  cowling(c,id,w,h,depth,k)
  c.restore()
 }
 centerDeck(c,p,w,h,depth,k)
 const gap=panel?w/2-panel.x-116*panel.k-204:0
 const vsi=gap>56?{x:204+Math.min(gap/2,123),y:h-depth*.336,r:Math.min(gap*.39,depth*.22)}:null
 if(vsi)dial(c,vsi.x,vsi.y,vsi.r)
 if(panel)for(const d of [-1,1]){
  c.save();panelPose(c,panel,d,w);bezel(c,p);c.restore()
 }
 grain(c,w,h)
 return {surface,panel,vsi,depth,w,h,id,scale}
}
// A head turn moves the front instruments out of sight. The side window
// and sill are anchored to the same cabin and reveal no extra HUD targets.
function sideWindow(c,id,w,h,dx,dy){
 const cargo=id==='transport'
 if(dy<0)rect(c,-w,h-2,3*w,-dy+15,gradient(c,0,h,0,h-dy,'#0b1216','#111a1e','#030709'))
 if(dy>0&&cargo){
  rect(c,-w,-dy-12,3*w,dy+12,gradient(c,0,-dy,0,0,'#11171a','#1b2328','#11181e'))
  for(let j=-4;j<=9;j++){
   box(c,w*j*.174,-78,w*.166,50,4,'#0d1318')
   box(c,w*j*.174+3,-76,w*.166-6,46,4,'#232b32')
   for(const x of [7,w*.166-7])bolt(c,w*j*.174+x,-49,2.5)
  }
 }else if(dy>0){
  const x=Math.min(w*.117,h*.225,218)*1.66
  const hood=new Path2D()
  hood.moveTo(x,2);hood.bezierCurveTo(x+w*.16,-.18*h,w-x-w*.16,-.18*h,w-x,2)
  const width=cabins.jet.width*Math.min(1.27,w/1150,h/700)
  stroke(c,hood,'#080e13',width*1.14);stroke(c,hood,'#879197',width*.92)
  stroke(c,hood,'#23303b',width*.86);stroke(c,hood,'#121c22',width*.34)
 }
 if(Math.abs(dx)<3)return
 c.save()
 if(dx<0)c.translate(w,0)
 else c.scale(-1,1)
 const top=(cargo?.181:0)*h,base=h*.65
 const span=Math.abs(dx)+8
 c.beginPath();c.rect(0,-h,span,h*3);c.clip()
 const rim=new Path2D()
 rim.moveTo(-2,base)
 rim.bezierCurveTo(.12*w,h*.78,.32*w,h*.79,w,h*(cargo?.61:.73))
 const below=new Path2D(rim)
 below.lineTo(w,h+8);below.lineTo(-3,h+8)
 c.fillStyle=gradient(c,0,base,0,h,'#414e56','#222d35','#0b1116')
 c.fill(below)
 stroke(c,rim,'#929da0',15)
 stroke(c,rim,'#070d11',12)
 stroke(c,rim,'#39464e',4)
 if(cargo){
  const roof=new Path2D()
  roof.moveTo(-2,top);roof.lineTo(.46*w,.085*h);roof.lineTo(w,.25*h)
  const ceiling=new Path2D(roof)
  ceiling.lineTo(w,-h);ceiling.lineTo(-2,-h)
  c.fillStyle=gradient(c,0,0,0,h*.19,'#11181e','#353f44','#090f14');c.fill(ceiling)
  stroke(c,roof,'#a1acb2',16);stroke(c,roof,'#050c11',12);stroke(c,roof,'#364048',5)
  const pillar=poly(c,[w*.44,0,w*.58,0,w*.77,h,w*.56,h],
   gradient(c,w*.46,0,w*.61,-h*.03,'#0a1014','#455258','#1d262a','#070d12'))
  stroke(c,pillar,'#10181d',6)
  for(let i=0;i<=9;i++)bolt(c,w*(.459+.0116*i),h*(.04+.095*i),3)
 }
 const side=h*(cargo?.84:.86)
 for(let i=0;i<8;i++){
  const x=w*(.05+i*.095)
  bolt(c,x,side-16,3.2)
  if(i!==1)box(c,x-17,side,34,8,3,'#070e12')
 }
 box(c,w*.12,side-7,w*.15,24,6,'#090d12')
 box(c,w*.13,side-3,w*.13,14,4,gradient(c,0,side-3,0,side+11,'#899293','#475258','#212c32'))
 for(const x of [.138,.25])bolt(c,x*w,side+4,3)
 c.restore()
}
function sideJoin(c,id,w,h,pan){
 if(Math.abs(pan)<7)return
 c.save()
 if(pan<0)c.translate(w,0)
 c.scale(Math.min(1.24,w/1300),1)
 const hinge=(y,length)=>{
  box(c,-15,y,30,length,6,'#090d11')
  box(c,-12,y+2,24,length-4,4,gradient(c,-12,0,12,0,'#545d60','#1e282d','#333c42','#11191c'))
  for(const dy of [14,length-14])bolt(c,0,y+dy,3.7)
 }
 hinge(h*.628,h*.37)
 if(id==='transport')hinge(-8,h*.213)
 c.restore()
}
export function drawCockpit(ctx,s,w,h,alpha=1){
 if(!(alpha>0&&w>0&&h>0))return
 const id=Object.hasOwn(cabins,s.airframe)?s.airframe:'scout'
 const scale=Math.min(1.7,Math.abs(ctx.getTransform().a)||1,Math.sqrt(4e6/(w*h)))
 let frame=frames.get(ctx)
 if(!frame||frame.w!==w||frame.h!==h||frame.id!==id||frame.scale!==scale){
  frame=bake(id,w,h,scale)
  frames.set(ctx,frame)
 }
 ctx.save()
 ctx.globalAlpha*=Math.min(1,alpha)
 ctx.shadowColor='transparent';ctx.shadowBlur=0
 // A small amount of lateral inertia. Keep the actual sight fixed on the HUD.
 const dx=Math.tanh((s.rollRate||0)*.7+(s.turn||0)*.35)*4.8
 const dy=Math.tanh((s.pitchRate||0)*.85)*3.8
 const looking=s.freeLook||s.headReturn
 if(id==='jet'&&s.jetMotion&&s.opt?.motionCurve==='recorded'){
  // Pivot the instrument coaming around the pilot's line of sight.
  // Keep the collimated HUD and look controls in their own frames.
  const v=s.jetMotion
  const strength=(s.opt.follow??100)*.01*(1-s.zoom*.73)
  const weight=looking?1-clamp(Math.hypot(s.lookYaw,s.lookPitch)*2.2,0,1):1
  const movement=strength*weight
  const shake=s.opt.shake?(.14*v.burn+.32*v.shudder)*Math.sin(43*s.time):0
  let roll=clamp(.061*v.roll+.065*v.yaw,-.089,.089)*movement
  let offset=clamp(v.yaw*.105+.008*v.roll,-.056,.056)*w*movement
  let pitch=clamp(-.059*v.pitch,-.044,.044)*h*movement
  if(v.rig){
   const r=v.rig
   const lean=r.FPPRollTargetRotationOffset*r.FPPRollTargetRotationScalarOffsetWithPitch
   const nod=r.FPPPitchTargetRotationOffset+r['FPPPitchVelocityTargetRotationOffset[0]']
   roll+=(clamp((r.FPPCamRollRotOffset-.55*lean)*pi/360,-.081,.081)*movement-roll)*r.weight
   offset+=(-r.FPPRightTargetOffsetWithAngularVelocity*.007*w*movement-offset)*r.weight
   pitch+=(clamp(-nod*.006,-.04,.04)*h*movement-pitch)*r.weight
  }
  // Overscan covers the screen corners at maximum lean.
  const scale=1+movement*.14
  ctx.translate(w/2+offset,h/2+pitch+shake)
  ctx.rotate(roll)
  ctx.scale(scale,scale);ctx.translate(-w/2,-h/2)
 }else if(s.seatMotion){
  const v=s.seatMotion,k=s.opt.follow*.01*(1-s.zoom*.76)
  ctx.translate(w*.5-clamp(v.dx*h*.58*k,-8,8),h*.5+clamp(v.dy*h*.52*k,-8,8))
  const scale=1+clamp((.027+(v.dz||0)*.32)*k,0,.065)
  ctx.scale(scale,scale);ctx.translate(-w*.5,-h*.5)
 }else ctx.translate(dx,dy)
 const pan=looking?-w*.91*Math.tanh(s.lookYaw*.78):0
 if(looking){
  frame.panorama??=bake(id,w,h,scale,true)
  frame=frame.panorama
  const rise=h*.36*Math.sin(s.lookPitch)
  glass(ctx,w,h)
  ctx.translate(pan,rise)
  sideWindow(ctx,id,w,h,pan,rise)
  ctx.save()
  ctx.beginPath();ctx.rect(0,0,w,h);ctx.clip()
 }
 ctx.drawImage(frame.surface,-9,-9,w+18,h+18)
 if(frame.vsi)needle(ctx,s,frame.vsi)
 if(frame.panel&&!s.armed&&s.time>=12&&s.opt.alertLayout==='classic')navigation(ctx,s,cabins[id],w,h,frame.depth)
 const panel=frame.panel
 if(panel)for(const dir of [-1,1]){
  ctx.save();panelPose(ctx,panel,dir,w)
  ctx.save()
  if(dir<0)attitude(ctx,s,cabins[id])
  else controls(ctx,s,cabins[id])
  ctx.restore()
  poly(ctx,[-86,-45,86,-45,86,-29,-86,9],'#c7f4ff0c')
  ctx.restore()
 }
 if(looking){
  ctx.restore()
  sideJoin(ctx,id,w,h,pan)
 }
 ctx.restore()
}
