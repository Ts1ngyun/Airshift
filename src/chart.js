import {region,roadX,roadZ,depots,tanks,runway,crossing,conveyor,ground} from './region.js'
import {supplySites} from './supply.js'
import {keyName} from './bindings.js'
import {coastLabels,pads,streets,strip,summit,port} from './coast.js'
import {stampStation} from './supply-models.js'

const tau=Math.PI*2,white='#eff6fb',teal='#68efe0',gold='#ffba52'
const tiles=new Map()
// Bake the playable mesh, including the riverbed, into a single reusable tile.
function bake(field){
 const height=field?.ground??ground
 const tile=document.createElement('canvas'),step=4
 const w=tile.width=region.x*2/step,h=tile.height=region.z*2/step
 const ctx=tile.getContext('2d'),img=ctx.createImageData(w,h)
 const hgt=new Float32Array(w*h)
 for(let j=0;j<h;j++)for(let i=0;i<w;i++)hgt[j*w+i]=height(i*step-region.x,j*step-region.z)
 let seed=2371
 for(let k=0;k<hgt.length;k++){
  const y=hgt[k],u=k%w
  const dx=(u<w-1?hgt[k+1]:y)-(u?hgt[k-1]:y)
  const dz=(hgt[k+w]??y)-(hgt[k-w]??y)
  seed=(Math.imul(seed,1664525)+1013904223)>>>0
  const noise=seed/4294967296-.5
  const light=(dx*.66+dz*.77)/Math.hypot(8,dx,dz)
  const c=Math.min(162,Math.max(40,83+y*.084+light*83+noise*27))
  const water=y<=0
  const a=4*k
  img.data[a]=water?26+noise*6:c-6
  img.data[a+1]=water?48+noise*6:c+4
  img.data[a+2]=water?64+noise*6:c+6
  img.data[a+3]=255
 }
 ctx.putImageData(img,0,0)
 ctx.scale(1/step,1/step);ctx.translate(region.x,region.z)
 const path=(x,z,u,v,width,col)=>{
  ctx.lineWidth=width;ctx.strokeStyle=col;ctx.beginPath();ctx.moveTo(x,z);ctx.lineTo(u,v);ctx.stroke()
 }
 if(field?.id==='coast'){
  ctx.lineJoin=ctx.lineCap='round'
  for(const {samples,width} of streets){
   ctx.beginPath()
   for(const p of samples)ctx.lineTo(p.x,p.z)
   ctx.strokeStyle='#29333c';ctx.lineWidth=width+6;ctx.stroke()
   ctx.strokeStyle='#a5a9a3';ctx.lineWidth=width*.8;ctx.stroke()
  }
  for(const [x,z,a,b] of pads.slice(0,13)){
   ctx.fillStyle='#343e45bc';ctx.fillRect(x-a,z-b,2*a,2*b)
   if(x===strip.x+49)continue
   ctx.fillStyle='#a3adb0'
   if(x===492||x===30){
    for(let i=-1;i<=1;i++){
     ctx.beginPath();ctx.arc(x+i*a*.58,z,a*.23,0,tau);ctx.fill()
    }
   }else{
    ctx.fillRect(x-a*.67,z-b*.72,a*.85,1.35*b)
    ctx.fillRect(x+a*.34,z-b*.64,a*.44,.7*b)
   }
  }
  path(strip.x,strip.z-strip.length/2,strip.x,strip.z+strip.length/2,63,'#293640')
  path(strip.x,strip.z-strip.length/2,strip.x,strip.z+strip.length/2,5,'#ddd')
  path(252,-814,293,-319,12,'#e3e1c7')
  path(293,-319,262,-70,12,'#e3e1c7')
  path(485,351,1172,356,13,'#e3e1c7')
  path(port.arm,port.z,port.pier,port.z,12,'#bac4bd')
  path(port.pier,port.z-86,port.pier,port.z+86,34,'#788995')
  path(port.ship,port.z-port.length*.43,port.ship,port.z+port.length*.43,36,'#647c83')
  for(let i=-2;i<=2;i++)path(port.ship-12,port.z+26*i,port.ship+12,port.z+26*i,14,'#384853')
  return tile
 }
 ctx.fillStyle='#334651'
 for(const x of roadX)ctx.fillRect(x-14,-650,28,1365)
 for(const z of roadZ)ctx.fillRect(-530,z-14,1220,28)
 for(const x of roadX)path(x,-645,x,710,9,'#c6cecfb8')
 for(const z of roadZ)path(-530,z,690,z,9,'#c6cecfb8')
 path(crossing.left,crossing.z,crossing.right,crossing.z,16,'#e6e9e3')
 for(let x=crossing.left;x<=crossing.right;x+=42)path(x,crossing.z-18,x,crossing.z+18,7,'#c3cccc')
 path(conveyor.x,conveyor.z0,conveyor.x,conveyor.z1,11,'#bdc6c4')
 const {x,z,length}=runway
 ctx.fillStyle='#2c4148';ctx.fillRect(x-35,z-length/2,70,length)
 for(const d of [-1,1])path(x+30*d,z-length/2,x+30*d,z+length/2,6,'#ced1d2')
 ctx.setLineDash([25,22]);path(x,z-length/2,x,z+length/2,5,'#dae2e8');ctx.setLineDash([])
 for(const [x,z,d] of depots)for(let i=-1;i<2;i++){
  ctx.fillStyle='#252f38';ctx.fillRect(x+i*35-7,z-30*d-19,26,58)
  ctx.fillStyle='#bbc4c7';ctx.fillRect(x+i*35-12,z-30*d-24,24,48)
 }
 for(const [x,z] of tanks)for(const u of [-20,20])for(const v of [-20,20]){
  ctx.fillStyle='#b6bec3';ctx.beginPath();ctx.arc(x+u,z+v,14,0,tau);ctx.fill()
 }
 return tile
}

export function mapLayout(s,w,h,compact=false,expanded=false){
 const r=expanded?Math.min(w*.43*region.z/region.x,h*.405):
  Math.round(Math.min(w*.103,h*(compact?.088:.118),compact?71:112))
 const x=expanded?w/2:r+(compact?13:26)
 const y=expanded?h/2:r+(compact?(s.duel?125:89):30)
 const turn=expanded||s.opt.mapNorth?0:s.yaw
 const scale=r/(expanded?region.z:(s.opt.mapSpan||300))
 const ox=expanded?0:s.pos.x,oz=expanded?0:s.pos.z
 const c=Math.cos(turn),a=Math.sin(turn)
 function project(p,clamp=false){
  const dx=(p.x-ox)*scale,dz=(p.z-oz)*scale
  const edge=Math.max(1,r-8)
  const outside=!expanded&&dx*dx+dz*dz>edge*edge
  if(outside&&!clamp)return null
  const factor=outside?edge/Math.hypot(dx,dz):1
  return [(dx*c+dz*a)*factor,(dz*c-dx*a)*factor]
 }
 return {r,x,y,turn,scale,ox,oz,project}
}

// Patrol routes measure an angle from +Z. Flight yaw is measured from
// north (-Z). In both cases the map icon points in the model's direction.
export function mapHeading(t,turn=0){
 const heading=t.yaw??(Number.isFinite(t.angle)?Math.PI-t.angle:0)
 return Math.atan2(Math.sin(heading-turn),Math.cos(heading-turn))
}
export function travelDirection(s,turn=0){
 const speed=Math.hypot(s.vel.x,s.vel.z)
 if(speed<1)return null
 const angle=Math.atan2(s.vel.x,-s.vel.z)-turn
 return {x:Math.sin(angle),y:-Math.cos(angle),speed}
}

export function drawMap(s,{ctx,w,h,compact,touch,cues,text,rect,circle,line},expanded=false){
 if(!ctx.drawImage||typeof document==='undefined')return
 if(!expanded&&(!s.opt.mapSpan||w<430||h<430||touch&&w<780))return
 const {r,x,y,turn,scale,ox,oz,project}=mapLayout(s,w,h,compact,expanded)
 const rw=expanded?region.x*scale:r
 if(!expanded&&compact&&y+r>h*.55)return
 const field=s.field?.id??'valley'
 if(!tiles.has(field))tiles.set(field,bake(s.field))
 const terrain=tiles.get(field)
 ctx.save();ctx.shadowBlur=0
 if(expanded)rect(0,0,w,h,'#04131fce')
 ctx.translate(x,y)
 ctx.save()
 ctx.beginPath()
 if(expanded)ctx.rect(-rw,-r,rw*2,r*2)
 else ctx.arc(0,0,r,0,tau)
 ctx.clip()
 rect(-rw,-r,2*rw,2*r,'#122734ed')
 ctx.save()
 ctx.rotate(-turn);ctx.scale(scale,scale);ctx.translate(-ox,-oz)
 ctx.globalAlpha=expanded?1:.89
 ctx.drawImage(terrain,-region.x,-region.z,region.x*2,region.z*2)
 ctx.strokeStyle='#ddeafa1a';ctx.lineWidth=.75/scale
 ctx.beginPath()
 for(let n=-1500;n<=1500;n+=300){
  ctx.moveTo(n,-region.z);ctx.lineTo(n,region.z)
  ctx.moveTo(-region.x,n);ctx.lineTo(region.x,n)
 }
 ctx.stroke()
 ctx.strokeStyle='#9ac9c780';ctx.lineWidth=1.2/scale
 ctx.strokeRect(-region.x,-region.z,region.x*2,region.z*2)
 if((expanded||s.opt.telemetry)&&s.mapTrail?.length>1){
  ctx.beginPath()
  for(let i=0;i<s.mapTrail.length;i++){
   const p=s.mapTrail[i]
   if(!i)ctx.moveTo(p.x,p.z)
   else ctx.lineTo(p.x,p.z)
  }
  ctx.lineTo(s.pos.x,s.pos.z)
  ctx.strokeStyle='#081425aa';ctx.lineWidth=3.5/scale;ctx.stroke()
  ctx.strokeStyle='#94ffe0';ctx.lineWidth=1.6/scale;ctx.stroke()
 }
 ctx.restore()
 const [px,py]=project(s.pos)
 const head=s.yaw-turn
 const gaze=head+(s.rear?Math.PI:(s.freeLook||s.headReturn)?s.lookYaw:0)-Math.PI/2
 const half=Math.atan(Math.tan(s.opt.fov*(s.rear?1:1-s.zoom*.49)*Math.PI/360)*w/h)
 const cone=expanded?Math.min(94,r*.36):r*.64
 ctx.beginPath();ctx.moveTo(px,py);ctx.arc(px,py,cone,gaze-half,gaze+half);ctx.closePath()
 ctx.fillStyle='#9ce0fa30';ctx.fill();ctx.lineWidth=.8;ctx.strokeStyle='#edffff60';ctx.stroke()
 if(!expanded){
  for(const f of [.21,.43])circle(0,0,r*f,'#e0e8ea50',.8)
 }
 const dot=(a,b,d,tint)=>{circle(a,b,d+1,'#162632d0',1,0,tau,true);circle(a,b,d,tint,1,0,tau,true)}
 if(field==='coast'){
  for(const [code,,u,v] of coastLabels){
   const point=project({x:u,z:v})
   if(!point||!expanded&&Math.hypot(...point)<18)continue
   const [a,b]=point
   rect(a-9,b-8,18,16,'#0a1821cf')
   text(code,a,b+.4,10.5,'#c6dfe2','center',600)
  }
  if(expanded){
   const [a,b]=project(summit)
   text('主峰',a,b,12,'#ffebb6')
  }
 }
 for(const site of s.supplySites||supplySites){
  const [a,b]=project(site,true),tint=s.supplyCool>0?'#aab5bf':'#e3fbf5'
  stampStation(ctx,a,b,expanded?9:6.7,tint,s.supplyCool/30)
  if(expanded)text(site.name,a,b+18,12,white)
 }
 const pin=s.vehicleTags?.pin
 const actors=new Set([...s.targets,...s.airPatrol,...s.aa||[]])
 for(const t of actors){
  if(t.respawn>0||t.kind==='laser')continue
  const pinned=t===pin?.target&&pin.until>s.time
  const xy=project(t.pos,pinned||!!s.duel)
  if(!xy)continue
  const [a,b]=xy
  if(t.airframe||t.category==='air'||s.duel){
   ctx.save();ctx.translate(a,b);ctx.rotate(mapHeading(t,turn))
   const color=s.duel?'#ff5367':'#a3e2f8'
   line(-4,3,0,-5,'#182f3f',4);line(4,3,0,-5,'#182f3f',4)
   line(-4,3,0,-5,color,2);line(4,3,0,-5,color,2)
   ctx.restore()
  }else if(t.kind==='aa'){
   rect(a-4,b-4,8,8,'#311d16');rect(a-3,b-3,6,6,'#ff9465')
   if(expanded)text('AA',a,b-13,12,white)
  }else if(t.kind==='dummy')dot(a,b,1.6,'#c3d9e3')
  else{
   // A short bonnet follows the vehicle even through its turn in place.
   ctx.save();ctx.translate(a,b);ctx.rotate(mapHeading(t,turn))
   const r=expanded?2.25:2.75
   const fill=t.category==='armor'?'#e2bf87':'#c9dde1'
   rect(-r-.75,-r-1,2*r+1.5,2*r+2,'#101f25bd')
   rect(-r,-r,2*r,2*r,fill)
   line(0,-r,0,-r-2.4,'#fff',1.7)
   ctx.restore()
  }
  if(pinned){circle(a,b,8,gold,1.6);circle(a,b,10+Math.sin(s.time*5)*1.5,'#ffbd736b',1)}
 }
 const seen=new Set()
 for(const {object,pos,color,stage} of cues){
  const unit=stage==='laser'?object:object.source
  if(unit&&!seen.has(unit)){
   seen.add(unit)
   const [a,b]=project(unit.pos,true)
   ctx.strokeStyle=color;ctx.lineWidth=1.6
   ctx.strokeRect(a-5.5,b-5.5,11,11)
  }
  if(stage==='incoming'){
   const [a,b]=project(pos,true);dot(a,b,3.2,color)
  }
 }
 const velocity=expanded||s.opt.telemetry?travelDirection(s,turn):null
 if(velocity){
  const length=Math.min(r*.55,15+velocity.speed*.49)
  const a=px+velocity.x*length,b=py+velocity.y*length
  line(px,py,a,b,'#091925c4',3.8)
  line(px,py,a,b,gold,1.6)
  for(const sign of [-1,1]){
   line(a,b,a-velocity.x*5-velocity.y*3*sign,b-velocity.y*5+velocity.x*3*sign,gold,1.65)
  }
 }
 ctx.restore()
 ctx.shadowColor='#03131e';ctx.shadowBlur=3
 if(!expanded){
  circle(0,0,r+3,'#ebfeff38',1.3)
  for(let i=0;i<4;i++){
   const a=i*Math.PI/2-turn
   line((r-2)*Math.sin(a),-(r-2)*Math.cos(a),(r+4)*Math.sin(a),-(r+4)*Math.cos(a),'#dae9eaad',1.25)
  }
  text('N',-(r+8)*Math.sin(turn),-(r+8)*Math.cos(turn),11,white)
  if(!touch&&!compact){
   rect(-42,r+16,84,18,'#0b1c28a6')
   text((s.following?'':keyName(s.bindings.Map[0])+'   ')+s.opt.mapSpan+' m',0,r+25,12,'#e4eff3')
  }
 }else{
  ctx.strokeStyle='#a2c1c9';ctx.lineWidth=1.4;ctx.strokeRect(-rw,-r,rw*2,r*2)
  text((s.field?.name||'训练空域')+'　 /　 北向上',-rw,-r-21,15,white,'left')
  text('松开 '+keyName(s.bindings.Map[0])+' 返回',rw,-r-21,13,teal,'right')
  text('△ 机头　黄线 移动方向　绿线 近 6 秒航迹　⊗ 补给　■ AA　○ 标记　□ 告警来源',0,r+21,13,white,'center',500,w-18)
 }
 ctx.translate(px,py);ctx.rotate(head)
 ctx.beginPath();ctx.moveTo(0,-8);ctx.lineTo(5.5,6);ctx.lineTo(0,3);ctx.lineTo(-5.5,6);ctx.closePath()
 ctx.fillStyle=teal;ctx.fill();ctx.strokeStyle='#083942';ctx.lineWidth=1.2;ctx.stroke()
 ctx.restore()
}
