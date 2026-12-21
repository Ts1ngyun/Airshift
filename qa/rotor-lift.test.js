import {test} from 'node:test'
import assert from 'node:assert/strict'
import {Flight,presets,rotorLiftLimit} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {courses,makeSession,advance,current,controlsFor,emptyInput,liftPose} from '../src/syllabus.js'

const rad=Math.PI/180
const rotors=['scout','heavy','transport']
const controls=(...pressed)=>({...emptyInput(),key:k=>+pressed.includes(k)})
const climb=controls('KeyW')
function start(airframe,angle,opt={}){
 const s=new Flight(0,1,0,pilotOptions({airframe,...opt}))
 s.floor=()=>0;s.pos.set(0,250,0);s.vel.set(0,0,0)
 s.targets=[];s.pitch=angle*rad
 return s
}
test('upright rotorcraft gain altitude throughout the closed −15° to +15° band',()=>{
 assert.equal(rotorLiftLimit,15)
 for(const id of rotors)for(const hz of [30,60,120,240]){
  for(let deg=-15;deg<=15;deg++){
   const s=start(id,deg)
   s.setPilot(hz===60||hz===240)
   for(let i=0;i<2*hz;i++)s.step(1/hz,climb)
   assert(s.vel.y>0&&s.pos.y>250,[id,hz,deg,s.pos.y])
   assert(Math.abs(s.pitch-deg*rad)<1e-8)
   if(deg)assert(s.vel.z*deg>0,'tilt must still translate the aircraft')
  }
 }
})
test('lift and bank still respond to the pilot, and an existing descent takes time to arrest',()=>{
 for(const id of rotors)for(const a of [-15,15]){
  const fly=(opt,c=climb,bank=0)=>{
   const s=start(id,a,opt);s.bank=bank*rad
   for(let i=0;i<240;i++)s.fly(1/120,c)
   return s.pos.y
  }
  const low=fly({liftPower:45}),normal=fly({}),high=fly({liftPower:170})
  assert(250<low&&low<normal&&normal<high)
  assert(fly({...presets.classic},{...emptyInput(),lift:.65})>250)
  const released=fly({},emptyInput())
  assert(fly({},controls('KeyS'))<released&&released<250)
  assert.equal(fly({},controls('KeyW','Space')),250)
  assert(fly({},climb,180)<250)
  assert(fly({},climb,50)<normal)
  const s=start(id,a)
  s.vel.y=-9
  s.fly(1/120,climb)
  assert(s.vel.y<0&&s.vel.y>-9)
  for(let i=0;i<180;i++)s.fly(1/120,climb)
  assert(s.vel.y>0)
 }
})
test('lift fades smoothly outside +15°, without a pitch clamp or a change to steep nose-down climb',()=>{
 for(const id of rotors){
  const acceleration=a=>{
   const s=start(id,a)
   s.throttle=1
   s.fly(1/120,climb)
   return s.vel.y*120
  }
  for(const a of [-15,0,15,18]){
   assert(Math.abs(acceleration(a-.0001)-acceleration(a+.0001))<.001)
  }
  assert(acceleration(15)>acceleration(16))
  assert(acceleration(16)>acceleration(17))
  assert(acceleration(17)>acceleration(18))
  assert(acceleration(18)<0&&acceleration(35)<0&&acceleration(-35)>0)
 }
})
test('shallow climbs on both sides of level count only in the correct attitude and on lift input',()=>{
 const course=courses.find(c=>c.id==='nose')
 for(const side of [-1,1]){
  const run=makeSession(course,presets.kiana)
  run.index=course.steps.findIndex(st=>st.liftSide===side)
  const {s}=run
  s.vel.y=4
  for(const a of [-side*10,0,side*16]){
   s.pitch=a*rad
   advance(run,climb)
   assert.equal(run.value,0)
  }
  s.pitch=side*15*rad
  assert(liftPose(s,current(run)))
  advance(run,emptyInput())
  assert.equal(run.value,0)
  advance(run,climb)
  assert(run.value>0)
 }
})
test('shallow lift demonstration climbs by six metres in each direction, even with customised mouse sensitivity',()=>{
 const course=courses.find(c=>c.id==='nose')
 for(const preset of [presets.classic,presets.kiana,presets.stable])for(const value of [5,100,250]){
  const run=makeSession(course,{...preset,sensitivity:value,pitchSens:value,firstSens:value,inertia:100,mousePitchRate:value===5?10:55})
  run.s.setPilot(value!==100)
  for(let i=0;i<120*25&&!run.finished;i++){
   const st=current(run)
   advance(run,controlsFor(run))
   if(st.liftSide)assert(liftPose(run.s,st))
  }
  assert(run.finished&&!run.s.death)
  for(const index of [1,4]){
   const at=i=>run.motion.find(m=>m.t===run.completed[i].time)
   const delta=at(index).y-at(index-1).y
   assert(delta>=6&&delta<6.2&&at(index).climb>0)
  }
 }
})
