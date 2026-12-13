import test from 'node:test'
import assert from 'node:assert/strict'
import {Vector3} from 'three'
import {Flight,defaults} from '../src/flight.js'
import {floorAt,ground,river,roadX,roadZ,runway} from '../src/region.js'
import {movePatrol} from '../src/patrol.js'

const game=(difficulty=1,groundPace=100)=>({mode:2,time:0,difficulty,opt:{groundPace}})
const car=(kind,x,z,dx=0,dz=0)=>({kind,x,z,dx,dz,i:3,pos:new Vector3(x,6.45,z),angle:dx?Math.PI/2:0})
const close=(a,b)=>assert(Math.abs(a-b)<1e-7,a+' vs '+b)
function seeded(context){
 let n=124
 context.mock.method(Math,'random',()=>((n=Math.imul(n,1664525)+1013904223>>>0)/2**32))
}
const idle={key:()=>0,dx:0,dy:0,yaw:0,pitch:0,roll:0,lift:0}
function practice(mode=2,groundPace=100){
 const s=new Flight(mode,1,0,{...defaults,sink:0,groundPace})
 s.aaTime=s.roadTime=s.next=Infinity
 return s
}

test('first vehicle waits five game seconds in mixed practice and stays available for range calibration',context=>{
 seeded(context)
 for(const speed of [25,100,180]){
  const s=practice(2,speed),t=s.targets[0],origin=t.pos.clone()
  for(let i=0;i<40;i++)s.step(.125,idle)
  assert(t.pos.equals(origin))
  s.step(.125,idle)
  assert(t.pos.z>origin.z)
  s.opt.startRange=300;s.reset()
  for(let i=0;i<80;i++)s.step(.125,idle)
  assert(t.pos.equals(origin))
  assert(!t.patrol)
 }
 const s=practice(0),t=s.targets[0],origin=t.pos.clone()
 for(let i=0;i<80;i++)s.step(.125,idle)
 assert(t.pos.equals(origin))
 t.respawn=.125
 s.step(.125,idle)
 assert(t.patrol.min>-66&&t.patrol.max<134)
 assert(Math.abs(t.pos.x)>30)
})

test('the actual fleet starts in stages, stops, resumes and has disjoint routes while both AA stay parked',context=>{
 seeded(context)
 const s=practice(),parked=s.aa.map(t=>t.pos.clone())
 const cars=s.targets.filter(t=>!t.stationary&&['light','armor'].includes(t.category))
 const motion=cars.map(t=>({t,previous:t.pos.clone(),first:null,stopped:false,resumed:false}))
 assert.equal(cars.length,15)
 for(let i=0;i<120*30;i++){
  s.step(1/30,idle)
  s.aa.forEach((t,j)=>assert(t.pos.equals(parked[j])))
  for(const m of motion){
   if(m.previous.equals(m.t.pos)){
    if(m.first!==null)m.stopped=true
   }else{
    m.first??=s.time
    if(m.stopped)m.resumed=true
   }
   m.previous.copy(m.t.pos)
  }
 }
 assert(motion.every(m=>m.resumed))
 assert(new Set(motion.slice(1).map(m=>m.first)).size>=3)
 for(const t of cars){
  const {axis}=t.patrol
  if(axis==='x')assert(roadZ.includes(t.z))
  else assert(roadX.includes(t.x)||Math.abs(t.x-runway.x)<30)
 }
 // Check every pair over entire route rectangles, not only sampled positions.
 const bounds=s.targets.filter(t=>!t.airframe).map(t=>['x','z'].map(axis=>
  t.patrol?.axis===axis?[t.patrol.min,t.patrol.max]:[t.pos[axis],t.pos[axis]]))
 for(const [i,a] of bounds.entries())for(const b of bounds.slice(i+1)){
  const gap=a.map(([lo,hi],k)=>Math.max(0,lo-b[k][1],b[k][0]-hi))
  assert(Math.hypot(...gap)>=12,JSON.stringify({a,b}))
 }
})

test('training owns only road actors and leaves custom distance calibration fixed',()=>{
 const s=game()
 for(const kind of ['aa','air','dummy','laser']){
  const t=car(kind,0,55,100)
  assert.equal(movePatrol(s,t,2),false)
  assert.deepEqual(t,car(kind,0,55,100))
 }
 for(const mode of [1,3]){
  const t=car('standard',0,55,100)
  assert.equal(movePatrol({...s,mode},t,2),false)
  assert.deepEqual(t,car('standard',0,55,100))
 }
 assert(movePatrol({...s,mode:0},car('runner',0,55,100),.2))
 const fixed={...car('standard',0,55,100),i:0}
 s.time=120;s.opt.startRange=300
 assert.equal(movePatrol(s,fixed,120),true)
 assert.deepEqual(fixed,{...car('standard',0,55,100),i:0})
})

test('road vehicles stop, turn smoothly and resume on the same bounded route',context=>{
 seeded(context)
 const s=game(2,180),dt=1/30
 const routes=[
  ['standard',106,-300,40,0],['runner',280,-112,0,166],['tank',325,-300,153,0],
  ['lightTank',-392,193,0,100],['hauler',533,-425,0,227],['runner',858,-435,0,266]
 ]
 for(const [kind,x,z,dx,dz] of routes){
  const t=car(kind,x,z,dx,dz),pos=t.pos
  let forward=false,backward=false,stopped=0
  const pauses=[]
  for(let i=0;i<3600;i++){
   const before=pos.clone(),angle=t.angle
   assert.equal(movePatrol(s,t,dt),true)
   assert.equal(t.pos,pos)
   assert(Math.abs(pos.x-x)<=dx+1e-6&&Math.abs(pos.z-z)<=dz+1e-6)
   assert.equal(pos.y,6.45)
   assert(floorAt(pos.x,pos.z)>3.5)
   assert(before.distanceTo(pos)<2.25)
   assert(Math.abs(t.angle-angle)<=6.5*dt)
   const change=dx?pos.x-before.x:pos.z-before.z
   if(!change){stopped++;continue}
   if(stopped>5)pauses.push(stopped)
   stopped=0
   if(change>0)forward=true
   if(change<0)backward=true
   assert(change*(dx?Math.sin(t.angle):Math.cos(t.angle))>0)
  }
  assert(forward&&backward,kind)
  assert(new Set(pauses).size>=3,kind+' should vary stop lengths')
  assert.deepEqual([t.x,t.z,t.dx,t.dz],[x,z,dx,dz])
 }
})

test('groundPace zero and a pending respawn freeze both motion and the stop clock',context=>{
 seeded(context)
 const s=game(),t=car('runner',280,-112,0,166)
 movePatrol(s,t,1)
 const pos=t.pos.clone(),angle=t.angle
 s.opt.groundPace=0
 movePatrol(s,t,90)
 s.opt.groundPace=180
 t.respawn=2
 movePatrol(s,t,1)
 assert.deepEqual(t.pos,pos)
 assert.equal(t.angle,angle)
 t.respawn=0
 movePatrol(s,t,1/120)
 assert(t.pos.distanceTo(pos)>0&&t.pos.distanceTo(pos)<.5)
 for(let i=0;i<100&&t.patrol.elapsed>=t.patrol.pause;i++)movePatrol(s,t,.1)
 assert(t.patrol.elapsed<t.patrol.pause)
 const parked=structuredClone(t)
 s.opt.groundPace=0
 movePatrol(s,t,9)
 assert.deepEqual(structuredClone(t),parked)
})

test('difficulty scales runs and equal simulated time gives the same motion across frame sizes',context=>{
 context.mock.method(Math,'random',()=>.5)
 function sample(level,pace,steps,dt){
  const s=game(level,pace),t=car('standard',0,55,122)
  for(let i=0;i<steps;i++)movePatrol(s,t,dt)
  return t
 }
 const easy=sample(0,100,60,1/60),normal=sample(1,100,60,1/60),hard=sample(2,100,60,1/60)
 assert(easy.pos.x<normal.pos.x&&normal.pos.x<hard.pos.x)
 const a=sample(1,50,2400,1/30),b=sample(1,100,1,40)
 close(a.pos.x,b.pos.x)
 close(a.angle,b.angle)
})

test('missing routes follow the nearest road without changing the original anchors',context=>{
 seeded(context)
 const s=game(),east=car('tank',120,380),north=car('lightTank',280,84)
 movePatrol(s,east,3)
 movePatrol(s,north,3)
 assert(east.pos.x>east.x&&east.pos.z===east.z)
 assert(north.pos.z>north.z&&north.pos.x===north.x)
 assert.equal(east.dx,0)
 assert.equal(north.dz,0)
})

test('a bridge permits a level crossing while the same path off the road stops on the bank',context=>{
 seeded(context)
 const s=game(2),bridge=car('runner',river(55)-60,55,120),bank=car('runner',river(0)+100,0,200)
 bank.angle=-Math.PI/2
 let overWater=false,crossed=false
 for(let i=0;i<3000;i++){
  movePatrol(s,bridge,1/60)
  movePatrol(s,bank,1/60)
  const p=bridge.pos
  if(ground(p.x,p.z)<0){
   overWater=true
   assert.equal(floorAt(p.x,p.z),4.6)
   assert.equal(p.y,6.45)
  }
  if(p.x>river(p.z)+50)crossed=true
  assert(bank.pos.x>river(0)&&ground(bank.pos.x,0)>3.5)
 }
 assert(overWater&&crossed)
})
