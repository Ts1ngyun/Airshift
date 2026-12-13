import {units,unitName} from './units.js'

// HUD time follows simulation time, including pause and late hits. A manual
// pin and recent hits have independent lifetimes even on the same vehicle.
export const spotDuration=10,hitDuration=4
const alive=t=>t?.hp>0 && t.full>0 && !(t.respawn>0) && Object.hasOwn(units,t.airframe||t.kind)
const clearView=(s,cam,v)=>!s.blocked?.(cam,v.clone().normalize(),v.length())

// The sight is offset in chase view. Use its camera axis, not the player's
// position or the middle of the screen. Marking is independent of loadout.
export function vehicleAtSight(s,{cam,dir}){
 if(s.rear)return null
 const tolerance=.019*Math.tan(s.opt.fov*(1-.49*s.zoom)*Math.PI/360)
 let best=null,score=Infinity,depth=Infinity
 const vehicles=s.mode===1?[...s.groundUnits,...s.airPatrol]:s.targets
 for(const t of vehicles){
  if(!alive(t))continue
  const v=t.pos.clone().sub(cam),z=v.dot(dir)
  if(z<=0)continue
  const distance=Math.sqrt(Math.max(0,v.lengthSq()-z*z))
  const radius=t.airframe==='transport'?11:t.airframe==='scout'?5:t.airframe?7:4.8
  // If the centre actually touches a model, prefer the nearer one.
  const edge=Math.max(0,distance-radius)/z
  if(edge>tolerance||edge>score||edge===score&&z>=depth)continue
  if(!clearView(s,cam,v))continue
  best=t;score=edge;depth=z
 }
 return best
}

export class VehicleTags{
 constructor(){
  this.recent=new Map()
  this.pin=null
 }
 toggle(s,look){
  const target=vehicleAtSight(s,look)
  if(!target)return 'empty'
  if(this.pin?.target===target&&this.pin.until>s.time){
   this.pin=null
   return 'cleared'
  }
  this.pin={target,until:s.time+spotDuration}
  return 'marked'
 }
 hit(t,previous,time){
  if(!alive(t)){
   if(this.pin?.target===t)this.pin=null
   this.recent.delete(t)
   return
  }
  if(t.hp<previous)this.recent.set(t,{previous,until:time+hitDuration})
 }
 visible(s,cam){
  if(this.pin&&(s.time>=this.pin.until||!alive(this.pin.target)))this.pin=null
  if(!this.pin&&!this.recent.size)return []
  const entries=[]
  const add=(t,pinned,hit)=>{
   if(s.rear||!clearView(s,cam,t.pos.clone().sub(cam)))return
   const left=Math.max(pinned?this.pin.until-s.time:0,hit?hit.until-s.time:0)
   const flash=hit?Math.max(0,1-(s.time-hit.until+hitDuration)/.55):0
   const ratio=t.hp/t.full
   entries.push({t,pinned,ratio,ghost:ratio+(hit?(hit.previous-t.hp)/t.full*flash:0),alpha:Math.min(1,left/.28)})
  }
  for(const [t,hit] of this.recent){
   if(s.time>=hit.until||!alive(t))this.recent.delete(t)
   else if(t!==this.pin?.target)add(t,false,hit)
  }
  if(this.pin)add(this.pin.target,true,this.recent.get(this.pin.target))
  return entries
 }
}

const captions={
 standard:'战术车',runner:'突击车',hauler:'步战车',aa:'防空车',tank:'主战坦克',lightTank:'轻坦',
 scout:'小鸟',heavy:'武直',transport:'运直',jet:'F-45A'
}
export function drawVehicleTags(s,{camera,pt,ctx,w,h,compact,sx,y,text,rect,line}){
 const tags=s.vehicleTags?.visible(s,camera.position)
 if(!tags?.length)return
 const occupied=[]
 for(const tag of tags.reverse()){
  const {t,pinned,ratio,ghost,alpha}=tag
  const p=pt(t.pos)
  if(!p.inside||p.x<0||p.x>w||p.y<0||p.y>h)continue
  const width=compact?166:217
  const a=Math.max(5,Math.min(w-width-5,p.x-width/2))
  // Keep the body, sight and current lock status clear. Prefer the space
  // above the model, with a short notch pointing back at the vehicle.
  const lift=Math.max(33,Math.min(108,h*(t.airframe?5:3.2)/
   (2*Math.tan(camera.fov*Math.PI/360)*Math.max(1,camera.position.distanceTo(t.pos)))+16))
  const central=Math.abs(p.x-sx)<width*.5+60&&Math.abs(p.y-y)<76
  const top=central?Math.min(p.y-lift-24,y-(s.profile?.lock?105:69)):p.y-lift-24
  const row=[top,top-34,p.y+lift,p.y+lift+34].find(b=>b>8&&b+31<h&&
   (!central||b+26<y-36||b>y+39)&&!occupied.some(q=>Math.abs(q.a-a)<width+5&&Math.abs(q.b-b)<32))
  if(row===undefined)continue
  occupied.push({a,b:row})
  const color=ratio<=.25?'#ff7357':ratio<=.55?'#ffbf51':'#81f7d3'
  const accent=pinned?'#ffcf5c':'#f2fcff'
  const cx=Math.max(a+6,Math.min(a+width-6,p.x)),up=row<p.y
  const tip=up?row+27:row-1,sign=up?1:-1
  ctx.save()
  ctx.globalAlpha*=alpha
  rect(a,row,width,25,'rgba(4,20,29,.87)')
  const tx=a+7+(pinned?13:0)
  if(pinned){
   ctx.save()
   ctx.translate(a+10,row+10)
   ctx.rotate(Math.PI/4)
   rect(-3.4,-3.4,6.8,6.8,accent)
   ctx.restore()
  }
  const range=Math.round(t.pos.distanceTo(s.pos))
  const name=t.airframe?unitName(t).split(' ')[0]:unitName(t)
  text(compact?captions[t.airframe||t.kind]:name,tx,row+10,compact?12:13,accent,'left',650,width-110-(tx-a))
  text(range+' m',a+width-65,row+10,compact?11:12,'#c3d6de','right',600,43)
  const pct=Math.max(.01,Number((100*ratio).toFixed(2)))
  text(pct+'%',a+width-6,row+10,compact?13:14,'#f6fcff','right',700,55)
  rect(a,row+21,width,4,'#50606a')
  if(ghost>ratio)rect(a,row+21,width*ghost,4,'#fff3df')
  rect(a,row+21,Math.max(1,width*ratio),4,color)
  for(let i=1;i<4;i++)rect(a+i*width/4,row+21,1,4,'#061820bb')
  for(const d of [-1,1])line(cx+5*d,tip,cx,tip+4*sign,accent,2)
  ctx.restore()
 }
}
