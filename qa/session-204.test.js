import test from 'node:test'
import assert from 'node:assert/strict'
import {courses,rehearse,advance,emptyInput,makeSession,motionCue,current} from '../src/syllabus.js'
import {optionsFrom,profileOf,selectFrame,quickPanel} from '../src/settings.js'
import {Flight,defaults} from '../src/flight.js'
import {advanceStage} from '../src/stage.js'
const find=id=>courses.find(c=>c.id===id)
const input=(keys=[],dx=0,dy=0)=>({...emptyInput(),key:id=>+keys.includes(id),dx,dy})

test('the mouse exercise uses physical movement and follows the current inversion',()=>{
 for(const reverse of [true,false]){
  const run=makeSession(find('mouse'),{reverse})
  assert.equal(motionCue(current(run),run.s.opt),reverse?'鼠标下滑':'鼠标上滑')
  for(let i=0;i<45;i++)advance(run,input(['ArrowDown']))
  assert.equal(run.value,0)
  for(let i=0;i<60;i++)advance(run,emptyInput())
  const dir=reverse?1:-1
  for(let i=0;i<120;i++)advance(run,input([],0,-6*dir))
  assert.equal(run.index,0)
  for(let i=0;i<120*7&&!run.finished;i++){
   const {goal,amount}=current(run)
   const y=goal==='pointer'?Math.sign(amount)*dir*6:0
   advance(run,input(goal==='level'?['Balance']:[],0,y))
  }
  assert(run.finished)
  assert.equal(run.completed.length,6)
 }
})
test('a continuous mouse limit belongs to one airframe and is bounded on reload',()=>{
 const opt=optionsFrom({mousePitchRate:20,airframe:'jet'}),profiles={jet:profileOf(opt)}
 assert.match(quickPanel(opt,false),/平飞 350 km\/h　加力 450 km\/h/)
 selectFrame(opt,profiles,'heavy');assert.equal(opt.mousePitchRate,32)
 selectFrame(opt,profiles,'jet');assert.equal(opt.mousePitchRate,20)
 assert.equal(optionsFrom({mousePitchRate:0}).mousePitchRate,32)
 assert.equal(optionsFrom({mousePitchRate:400}).mousePitchRate,32)
})
test('playback and chart data are complete at low, standard and high speed scales',()=>{
 assert.equal(new Set(courses.map(c=>c.id)).size,33)
 assert.equal(courses.reduce((n,c)=>n+c.steps.length,0),199)
 for(const opt of [{},{flightSpeed:50,mousePitchRate:10,reverse:false},{flightSpeed:150,inertia:100}])for(const c of courses){
  const r=rehearse(c,opt)
  assert(r.finished,c.id)
  assert.equal(r.motion[0].t,0)
  assert.equal(r.motion.at(-1).t,r.s.time)
  for(const [i,sample] of r.motion.entries()){
   assert(Object.values(sample).every(Number.isFinite))
   if(i)assert(sample.t>r.motion[i-1].t)
  }
  for(const step of r.completed)assert(r.motion.some(m=>m.t===step.time))
  if(c.id==='pace'&&!opt.flightSpeed)assert.deepEqual(r.completed.slice(0,2).map(v=>Math.round(v.speed*3.6)),[350,450])
 }
})
test('the cockpit practice checks actual view, head turn, release and rear view',()=>{
 const run=makeSession(find('seat'))
 const frame=(n,keys=[],dx=0)=>{for(let i=0;i<n;i++)advance(run,input(keys,dx))}
 frame(120,['Rear'],60)
 assert.equal(run.index,0)
 run.s.pilot=true;frame(100);assert.equal(run.index,1)
 frame(120,[],0);assert.equal(run.index,1)
 frame(70,['Rear'],-5);assert.equal(run.index,2)
 frame(160,['Rear'],5);assert.equal(run.index,3)
 frame(118);assert.equal(run.index,4)
 run.s.pilot=false;frame(115);assert.equal(run.index,5)
 frame(140,['Rear']);frame(125);assert(run.finished)
})
test('a sustained stage sequence keeps independent display beats and clears between sessions',()=>{
 const s=new Flight(2,1,0,{...defaults,aaAccuracy:0})
 s.aaTime=0;s.roadTime=Infinity;s.aa[1].respawn=25
 const a=s.aa[0];s.pos.copy(a.pos);s.pos.x+=400
 const stamps=[]
 for(let i=0;i<120*8;i++){
  advanceStage(s,1/120)
  if(s.effects.some(o=>o.age===1/120&&o.source===a)){
   stamps.push(i)
   assert(a.aaFlash>0)
   assert.equal(a.flash,0)
  }
 }
 assert(stamps[26]-stamps[0]>120*4.4)
 assert(stamps[27]-stamps[26]>=120*3.19)
 assert(stamps.slice(1,27).every((v,i)=>v-stamps[i]<=21))
 s.reset()
 assert(!a.aaFlash)
})
