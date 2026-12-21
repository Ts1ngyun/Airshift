import {combinePad} from './flight-pad.js'

// Resolve flight keys at simulation time. Two edges of a tap may arrive
// before the next draw. The key display and menu actions stay immediate.
const axes=new Set(['KeyW','KeyS','KeyA','KeyD','KeyQ','KeyE',
 'ArrowUp','ArrowDown','Space','ShiftLeft','Balance'])
export class MotionKeys{
 constructor(live){
  this.live=live
  this.down=new Set()
  this.pending=[]
  this.pointer=[]
  this.key=id=>+(axes.has(id)?this.down.has(id):!!live(id))
 }
 clear(){
  this.pending.length=0
  this.pointer.length=0
  this.down.clear()
 }
 // Called after resolving alternate bindings. Only changes to a flight
 // action survive until its next tick. Nothing goes into saved settings.
 changed(id,time){
  if(!axes.has(id))return
  const pressed=!!this.live(id)
  const prev=this.pending.at(-1)
  if(prev?.id===id&&prev.pressed===pressed)return
  // Older event sources can use wall-clock rather than page-relative ms.
  if(!Number.isFinite(time)||time<=0||time>1e12)time=performance.now()
  this.pending.push({id,pressed,time:Math.max(time,prev?.time??0)})
 }
 // Keep incoming relative motion in order. Aggregate only within the same
 // simulation tick, so a key edge or reversal can split a slow draw frame.
 move(dx,dy,time){
  if(!dx&&!dy)return
  if(!Number.isFinite(time)||time<=0||time>1e12)time=performance.now()
  this.pointer.push({dx,dy,time:Math.max(time,this.pointer.at(-1)?.time??0)})
 }
 takePointer(ms,input){
  input.dx=input.dy=0
  while(this.pointer.length&&this.pointer[0].time<=ms+1e-7){
   const {dx,dy}=this.pointer.shift()
   input.dx+=dx;input.dy+=dy
  }
 }
 sample(ms){
  while(this.pending.length&&this.pending[0].time<=ms){
   const {id,pressed}=this.pending.shift()
   if(pressed)this.down.add(id)
   else this.down.delete(id)
  }
 }
 // The visible clock is capped after a stall. Apply older changes at
 // the start, split this frame at its edges, leave later events queued.
 frame(end,dt,run){
  let cursor=end-dt*1000
  this.sample(cursor)
  while(cursor<end){
   const next=Math.min(this.pending[0]?.time??end,end)
   if(next>cursor&&run((next-cursor)*.001,cursor)===false)return
   cursor=next
   this.sample(cursor)
  }
 }
}

// Untimed streams retain the original uniform distribution.
export function stepFlight(s,motion,input,end,dt,pad=null){
 const {dx,dy}=input
 const timed=motion.pointer.length>0
 motion.frame(end,dt,(span,start)=>{
  const steps=Math.max(1,Math.ceil(span*120-1e-8))
  const h=span/steps
  const control=combinePad(input,pad,s.airframe)
  control.dx=dx*h/dt
  control.dy=dy*h/dt
  for(let i=0;i<steps;i++){
   if(timed)motion.takePointer(start+(i+1)*1000*h,control)
   s.step(h,control)
   if(s.death||s.ended)return false
  }
 })
 input.dx=input.dy=0
}
