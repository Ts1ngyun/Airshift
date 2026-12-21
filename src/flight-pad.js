// The input tables in pad.json are independent of vehicle physics.
// Axes [yaw, lift, roll, pitch] use the W3C "standard" mapping.
// -1 denotes the signed difference of the two analog triggers.
export const padLayouts={
 standard:{helicopter:[0,1,2,3],jet:[0,1,2,3],seat:11,assist:10},
 left:{helicopter:[2,3,0,1],jet:[2,3,0,1],seat:10,assist:11},
 traditional:{helicopter:[0,-1,2,3],jet:[2,-1,0,3],seat:11,assist:10}
}
export const padDefaults={padLayout:'off',padDeadzone:12,padPitch:'push'}
const clamp=n=>Number.isFinite(n)?Math.max(-1,Math.min(1,n)):0
const button=(p,i)=>Boolean(p.buttons?.[i]?.pressed)
const pressure=(p,i)=>Math.max(0,clamp(p.buttons?.[i]?.value))
const normal=(x,dead)=>Math.sign(x)*Math.max(0,Math.abs(x)-dead)/(1-dead)||0
export const layoutFor=(opt,frame)=>padLayouts[opt.padLayout]?.[frame==='jet'?'jet':'helicopter']
const supported=p=>p?.connected!==false&&p?.mapping==='standard'&&p.axes?.length>=4&&p.buttons?.length>=12
export function readPad(nav=globalThis.navigator){
 try{
  return Array.from(nav?.getGamepads?.()||[]).find(supported)??null
 }catch{return null}
}
export function padValues(device,opt,frame){
 const values={yaw:0,lift:0,roll:0,pitch:0,seat:false,assist:false,mode:false}
 if(!supported(device)||!Object.hasOwn(padLayouts,opt.padLayout))return values
 const layout=padLayouts[opt.padLayout]
 const dead=Math.min(.4,Math.max(0,opt.padDeadzone??12)*.01)
 const [yaw,lift,roll,pitch]=layoutFor(opt,frame)
 const axis=i=>normal(clamp(device.axes?.[i]),dead)
 values.yaw=axis(yaw)
 values.lift=lift===-1?normal(pressure(device,7)-pressure(device,6),dead):(-axis(lift)||0)
 values.roll=axis(roll)
 values.pitch=axis(pitch)*(opt.padPitch==='pull'?1:-1)||0
 values.seat=button(device,layout.seat)
 values.assist=button(device,layout.assist)
 values.mode=(frame==='jet'||frame==='transport')&&button(device,1)
 return values
}

// Do not reuse button edges or stick deflections across focus, reconnect,
// profile changes, or a pause. Wait for a neutral reading before arming.
export class FlightPad{
 constructor(){this.reset()}
 reset(){this.device=null;this.armed=false;this.last=null}
 sample(device,opt,frame){
  if(!supported(device)||!Object.hasOwn(padLayouts,opt.padLayout)){
   this.reset()
   return null
  }
  const current=padValues(device,opt,frame)
  const id=[device.index,device.id,opt.padLayout,opt.padPitch,opt.padDeadzone,frame].join('|')
  if(id!==this.device){
   this.reset()
   this.device=id
  }
  if(!this.armed){
   this.armed=!Object.values(current).some(Boolean)
   this.last=current
   return null
  }
  const last=this.last
  this.last=current
  return {...current,mode:current.mode&&!last.mode,seat:current.seat&&!last.seat}
 }
}
// Return a per-frame input without leaving any state in the touch/keyboard
// source. A physical keyboard direction takes priority on its own axis.
export function combinePad(input,pad,frame){
 if(!pad)return input
 const key=input.key
 const assist=frame==='jet'?'ShiftLeft':'Balance'
 const out={...input,key:id=>key(id)||(id===assist&&pad.assist?1:0)}
 const axis=(field,negative,positive)=>input[field]||((key(negative)||key(positive))?0:pad[field])
 out.lift=axis('lift','KeyS','KeyW')
 out.yaw=axis('yaw','KeyA','KeyD')
 out.roll=axis('roll','KeyQ','KeyE')
 out.pitch=axis('pitch','ArrowDown','ArrowUp')
 return out
}
