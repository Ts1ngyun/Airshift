import test from 'node:test'
import assert from 'node:assert/strict'
import {Vector3,Box3,Euler} from 'three'
import {Flight,aim,cameraView,arcTarget,vec} from '../src/flight.js'
import {terrainChecks} from '../src/valley.js'
import {pilotOptions} from '../src/settings.js'
import {courseRows} from '../src/course-length.js'
import {hoverReference} from './hover-reference.mjs'

const rad=Math.PI/180
const controls=(...pressed)=>({key:k=>+pressed.includes(k),dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0})
function make(frame='heavy',config={}){
 const s=new Flight(0,1,0,pilotOptions({airframe:frame,duration:0,...config}))
 s.targets=[];s.pos.set(0,480,380);s.floor=()=>0
 if(frame==='heavy')s.setSlot(1)
 return s
}
const near=(a,b,tol=1e-6)=>assert(Math.abs(a-b)<tol,a+' vs '+b)
const shoot=s=>{s.fire();return s.pulses.at(-1)}
const testPath=(s,o,change,hz=120)=>{
 const origin=o.pos.clone(),previous=o.pos.clone()
 let path=0,ticks=0
 while(s.pulses.includes(o)){
  assert(++ticks<hz*50)
  change?.(ticks/hz)
  s.time+=1/hz;s.advanceShots(1/hz)
  path+=previous.distanceTo(o.pos)
  previous.copy(o.pos)
  near(o.travel,path,1e-7)
  assert(o.travel<=o.p.range)
 }
 return {path,chord:origin.distanceTo(o.pos)}
}

test('the wire cursor stays on a clear 1000 m scene mark in both views and across FOV changes',()=>{
 for(const pilot of [false,true])for(const range of [600,800,900,975,1000,1010])for(const fov of [45,65,110]){
  const s=make('heavy',{fov})
  s.setPilot(pilot);s.pitch=-.32
  const view=aim(s),offset=view.cam.clone().sub(s.pos),along=offset.dot(view.dir)
  const z=Math.sqrt(range*range-offset.lengthSq()+along*along)-along
  const t={kind:'tank',category:'armor',full:100,hp:100,respawn:0,pos:view.cam.clone().addScaledVector(view.dir,z)}
  s.targets=[t]
  near(t.pos.distanceTo(s.pos),range)
  assert.equal(arcTarget(s,view)===t,range<=1000)
  const o=shoot(s)
  const {path}=testPath(s,o)
  if(range<=1000){
   assert.equal(s.hits,1);assert.equal(o.course.reason,'命中')
   assert(path<range&&path>range-8)
  }else{
   assert.equal(s.hits,0);assert.equal(o.course.reason,'到达射程');near(path,1000)
  }
 }
})

test('turns, camera changes and repeated slot switches all spend only the measured game distance',()=>{
 for(const hz of [30,60,120,240])for(const [rangeScale,travelScale] of [[100,100],[50,150],[150,75]]){
  const s=make('heavy',{rangeScale,travelScale})
  s.pitch=.04
  const o=shoot(s)
  const range=10*rangeScale
  s.opt.rangeScale=70;s.opt.travelScale=130
  const {path,chord}=testPath(s,o,t=>{
   s.yaw=.57*Math.sin(2.85*t)
   s.setPilot(t>.55&&t<1.2)
   s.setSlot((t>.22&&t<.48||t>1.15&&t<1.5)?0:1)
   s.pos.x+=1/hz
  },hz)
  near(path,range)
  assert(chord<path*.985)
  near(o.time,range/o.p.speed)
  assert.deepEqual(courseRows(s),[{id:1,status:'到达射程',amount:range+' / '+range+' m',ratio:1,ended:true}])
  s.time+=2
  assert.deepEqual(courseRows(s),[])
 }
})
test('partial contact ticks end at the actual terrain and building surfaces',()=>{
 for(const obstruction of ['地形','建筑']){
  const s=make()
  s.setPilot(true);s.pitch=obstruction==='地形'?-.58:.021
  const o=shoot(s),start=o.pos.clone()
  const obstacle=new Box3(vec(-4,475,start.z-730.6),vec(4,490,start.z-727.25))
  s.blocked=terrainChecks([obstacle],s.floor).blocked
  const {path}=testPath(s,o,null,30)
  assert.equal(o.course.reason,obstruction)
  near(path,obstruction==='地形'?start.y/-o.dir.y:727.25,.00025)
  near(o.time,path/o.p.speed)
  assert.equal(courseRows(s)[0].ended,true)
 }
})
test('two wire paths have separate feedback and do not inherit a changed range setting',()=>{
 const s=make()
 const a=shoot(s)
 for(let i=0;i<300;i++)s.step(1/120,controls('Space'))
 s.opt.rangeScale=125
 const b=shoot(s)
 s.setSlot(0)
 assert.equal(s.courses.length,2)
 assert.deepEqual(courseRows(s).map(r=>r.status),['直飞','直飞'])
 s.advanceShots(.03);s.setSlot(1)
 assert.deepEqual(courseRows(s).map(r=>r.status),['引导中','引导中'])
 assert.equal(a.course.limit,1000);assert.equal(b.course.limit,1250)
 while(s.pulses.includes(a))s.advanceShots(1/120)
 assert.equal(a.course.reason,'到达射程');assert(!b.course.reason&&s.pulses.includes(b))
 assert.equal(b.course.id,2)
 s.spawn()
 assert.deepEqual(courseRows(s),[]);assert.equal(s.pulses.length,0)
})

test('hover A/D moves the nose on the body axis at every bank, including the vertical pole',()=>{
 for(const key of ['KeyA','KeyD'])for(const camera of ['tail','seat','shoulder'])for(const pitch of [-90,-83,-61,12,89])for(const bank of [-148,-92,0,70,175]){
  const s=make('jet')
  s.pitch=pitch*rad;s.bank=s.viewBank=bank*rad;s.vtolBlend=1;s.vertical=true
  if(camera==='seat')s.setPilot(true)
  if(camera==='shoulder'){s.zoomLatch=true;s.zoom=1}
  const attitude=new Euler(s.pitch,-s.yaw,-s.bank,'YXZ')
  const right=new Vector3(1,0,0).applyEuler(attitude),up=new Vector3(0,1,0).applyEuler(attitude)
  const cmd=controls(key)
  for(let i=0;i<55;i++)s.steer(1/120,cmd)
  const after=new Euler(s.pitch,-s.yaw,-s.bank,'YXZ')
  near(new Vector3(0,1,0).applyEuler(after).distanceTo(up),0)
  const delta=cameraView(s).dir.dot(right)*(key==='KeyA'?-1:1)
  assert(delta>.075&&delta<.19,[key,camera,pitch,bank,delta].join(' '))
  near(s.appliedRoll,0);near(s.appliedPitch,0)
 }
})

test('hover replay follows the recorded Q+A taps, without requiring a particular render rate',()=>{
 for(const hz of [60,120,240]){
  const m=hoverReference(hz)
  assert.equal(m.samples,23)
  assert(m.screen<3.5&&m.heading<6&&m.peak<16)
 }
 for(const pitch of [-81,-79,-77])for(const bank of [28,35,42])assert(hoverReference(120,pitch,bank).heading<14)
})
test('both directions work throughout Z transitions and the first cockpit frame does not reset a roll',()=>{
 const s=make('jet')
 s.bank=s.viewBank=1.1;s.pitch=-.44
 const cmd=controls('KeyQ','KeyD')
 for(let phase=0;phase<2;phase++){
  s.toggleMode()
  let previous=aim(s).rot
  for(let i=0;i<220;i++){
   s.step(1/120,cmd)
   assert(aim(s).rot.angleTo(previous)<.065)
   if(i===64){
    s.setPilot(true)
    near(aim(s).rot.angleTo(cameraView(s).rot),0)
    s.setPilot(false)
   }
   previous=aim(s).rot
  }
  assert.equal(s.vtolBlend,1-phase)
 }
})

