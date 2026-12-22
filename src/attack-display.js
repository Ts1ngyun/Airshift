import * as T from 'three'
import {primaryAlert} from './alert-state.js'

// The supplied AH-64E screen section has a wide lower display, a narrow
// strip above and a small right console on a shared UV sheet.
export function attackDisplay(){
 const canvas=document.createElement('canvas')
 canvas.width=1024;canvas.height=1024
 const ctx=canvas.getContext('2d'),map=new T.CanvasTexture(canvas)
 map.colorSpace=T.SRGBColorSpace;map.flipY=false
 const material=new T.MeshBasicMaterial({map,side:T.DoubleSide,polygonOffset:true,polygonOffsetFactor:-2})
 let last=-1
 return {material,update(s){
  if(s.time>=last&&s.time-last<.09)return
  last=s.time
  const cue=primaryAlert(s)?.stage,hot=cue==='incoming'||cue==='locked'
  const ink=hot?'#ff654f':'#80f5c3'
  const hdg=Math.round((s.yaw*180/Math.PI%360+360)%360)%360
  const speed=Math.round(s.vel.length()*3.6),alt=Math.round(s.pos.y-s.floor(s.pos.x,s.pos.z))
  ctx.fillStyle='#0b1417';ctx.fillRect(0,0,1024,1024)
  ctx.strokeStyle='#337967';ctx.lineWidth=3
  for(const [x,y,w,h] of [[10,664,312,346],[335,664,354,346],[704,664,309,346],[10,462,1002,184],[12,217,532,225]]){
   ctx.strokeRect(x,y,w,h)
  }
  ctx.font='bold 48px monospace';ctx.fillStyle=ink;ctx.textAlign='center'
  ctx.fillText(hot?'!  WARNING  !':'HDG   '+String(hdg).padStart(3,'0'),511,535)
  ctx.font='bold 40px monospace'
  ctx.fillText(speed+' KM/H',211,610)
  ctx.fillText(alt+' M',814,610)
  ctx.fillText('SYS  '+Math.round(s.energy)+'%',280,348)
  ctx.fillText('NAV',163,978)
  ctx.save();ctx.translate(161,852);ctx.rotate(-s.yaw)
  for(const r of [45,87,131]){
   ctx.beginPath();ctx.arc(0,0,r,0,Math.PI*2);ctx.stroke()
  }
  ctx.fillRect(-2,-128,4,126);ctx.restore()
  ctx.save();ctx.beginPath();ctx.rect(341,670,342,334);ctx.clip()
  ctx.translate(512,836);ctx.rotate(-s.bank);ctx.translate(0,Math.sin(s.pitch)*145)
  ctx.fillStyle='#18424b';ctx.fillRect(-320,-480,640,480)
  ctx.fillStyle='#352f27';ctx.fillRect(-320,0,640,480)
  ctx.fillStyle=ink
  for(let i=-6;i<=6;i++)ctx.fillRect(i?-43:-320,i*36,i?86:640,4)
  ctx.restore()
  for(const [i,label] of ['PWR  '+Math.round((s.drivePower??s.throttle)*100),'FLR  '+(s.cool?Math.ceil(s.cool):'RDY'),'REP  '+(s.repairCool?Math.ceil(s.repairCool):'RDY')].entries()){
   ctx.fillText(label,858,754+i*100)
  }
  map.needsUpdate=true
 }}
}
