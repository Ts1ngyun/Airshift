import test from 'node:test'
import assert from 'node:assert/strict'
import {PerspectiveCamera} from 'three'
import data from '../assets/motion/jet-cruise16.json' with {type:'json'}
import {cruise16,sample16,cruisePointer,lift16} from '../src/jet-cruise.js'
import {Flight,aim} from '../src/flight.js'
import {jetRollTrace,jetSamples} from '../src/jet-reference.js'
import {jetTurn} from '../src/flight-comparison.js'
import {boostShake} from '../src/jet-motion.js'
import {pilotOptions,quickPanel,selectFrame} from '../src/settings.js'
import {pitchSweep} from '../src/cruise-preview.js'

const near=(x,y,tol=1e-7)=>assert(Math.abs(x-y)<tol,x+' vs '+y)
const opt=extra=>pilotOptions({airframe:'jet',duration:0,...extra})
function make(extra){
 const s=new Flight(0,1,0,opt(extra))
 s.targets=[]
 return s
}
const input=(keys=[],dx=0,dy=0)=>({key:k=>+keys.includes(k),pitch:0,roll:0,yaw:0,lift:0,dx,dy})
function fly(s,frames,c,hz=120){for(let i=0;i<frames;i++)s.step(1/hz,c)}
const degree=180/Math.PI

test('Flight 16 uses only reviewed unweighted cruise tables, including the supplied one-sided tangents',()=>{
 assert.equal(data.runtimeVerified,false)
 assert.equal(data.vehicle,1301007)
 assert.equal(Object.keys(data.curves).length,49)
 assert.equal(Object.values(data.curves).flat().length,128)
 assert.equal(Object.keys(data.camera).length,29)
 assert.equal(Object.values(data.camera).flat().length,96)
 for(const [name,curve] of Object.entries({...data.curves,...data.camera})){
  assert(!name.includes('Susp'))
  near(sample16(curve,-Infinity),curve[0][1])
  near(sample16(curve,Infinity),curve.at(-1)[1])
  for(const [x,y] of curve)near(sample16(curve,x),y)
 }
 near(sample16(data.curves.FPPMouseInputPitchRatioPC,.025),.2816,.0001)
 near(sample16(data.curves.TPPMouseInputRollRatioPC,.025),.2493,.0001)
 near(sample16(data.curves.OverShoulderCamMouseInputYawRatioPC,.025),.5)
 near(lift16(250),1);near(lift16(200),100/980)
})

test('recording profile, existing preferences, pause selector and per-airframe restore agree',()=>{
 const o=opt(),profiles={}
 assert(cruise16(make()))
 assert(!cruise16(make({motionCurve:'classic',aimControl:'world'})))
 assert.match(quickPanel(o,false),/id="cruise16"/)
 o.cruise16=false;selectFrame(o,profiles,'transport')
 assert.doesNotMatch(quickPanel(o,false),/id="cruise16"/)
 selectFrame(o,profiles,'jet');assert.equal(o.cruise16,false)
 assert.equal(pilotOptions(JSON.parse(JSON.stringify(o))).cruise16,false)
})

test('the five 01-39-07 runs track the recorded inputs more closely than the 2.0.13 profile',()=>{
 const old=opt({cruise16:false}),now=opt()
 for(const hz of [60,120,240]){
  const prev=jetSamples(old,hz),cur=jetSamples(now,hz)
  for(const [i,run] of cur.entries())assert(run.mae<prev[i].mae&&run.mae<3.1,run.name)
  const roll=jetRollTrace(now,hz)
  assert.equal(roll.rows.length,13)
  assert(roll.error<.75&&roll.error<jetRollTrace(old,hz).error*.2)
  near(roll.rows.at(-1)[2],-31.5,1)
 }
 const error=({trajectory:t})=>t.reduce((v,[,a,b])=>v+Math.abs(a-b),0)/t.length
 assert(error(jetTurn(now))<error(jetTurn(old))*.8)
 near(jetTurn(now).actual,21.7,.1)
})

test('D release coasts about six more degrees, and reversing arrests the previous turn before changing sign',()=>{
 for(const hz of [30,60,120,240]){
  const a=make(),b=make()
  for(const s of [a,b])fly(s,2*hz,input(['KeyD']),hz)
  const y=a.yaw
  fly(a,Math.round(.8*hz),input(),hz)
  near((a.yaw-y)*degree,6,.5)
  fly(b,1,input(['KeyA']),hz);assert(b.turn>0)
  fly(b,Math.round(.35*hz),input(['KeyA']),hz)
  assert(b.turn<0)
 }
})

test('pitch changes across the lift knee and afterburner, and sustained roll stays bounded',()=>{
 const [slow,cruise,fast]=[220,320,420].map(v=>pitchSweep(opt(),v)[20])
 assert(0<slow&&slow<.7*cruise&&cruise<fast&&fast<=50.01)
 const s=make()
 fly(s,240,input(['KeyE']));near(s.appliedRoll*degree,153,.2)
 fly(s,420,input());assert(Math.abs(s.appliedRoll)<.001)
 const hot=make()
 fly(hot,460,input(['ArrowDown','ShiftLeft']))
 assert(Math.abs(hot.appliedPitch)*degree<=50.01)
 fly(hot,210,input());assert(Math.abs(hot.appliedPitch)<.006)
})

test('keyboard and mouse gains are independent in all three cruise views',()=>{
 const s=make()
 const gain=axis=>cruisePointer(s,{swipe:500},axis,500/120,1/120)
 const tpp=['pitch','yaw','roll'].map(gain)
 s.zoom=1
 const shoulder=['pitch','yaw','roll'].map(gain)
 s.setPilot(true)
 const seat=['pitch','yaw','roll'].map(gain)
 assert(tpp[0]>shoulder[0]&&shoulder[0]>seat[0])
 near(tpp[1],shoulder[1]);assert(seat[1]>tpp[1])
 assert(shoulder[2]>tpp[2]&&tpp[2]>seat[2])
 const a=make(),b=make()
 b.setPilot(true)
 for(const f of [a,b])fly(f,42,input(['ArrowDown','KeyQ']))
 near(a.rollRate,b.rollRate);near(a.pitchRate,b.pitchRate)
 b.observe(true);b.steer(1/120,input([],40,-20))
 near(b.pendingX,0);near(b.pendingY,0)
})

test('boost lens and short translation leave the sight independent of visual shake and reset on spawn',()=>{
 const a=make(),b=make({shake:false})
 const before=aim(a).fov
 for(const s of [a,b])fly(s,25,input(['ShiftLeft']))
 assert(a.boost&&a.drivePower===1&&a.throttle===0)
 const cam=new PerspectiveCamera()
 boostShake(b,cam);near(cam.position.length(),0)
 boostShake(a,cam);assert(cam.position.length()>.01&&cam.position.length()<.08)
 assert(a.pos.equals(b.pos)&&aim(a).dir.equals(aim(b).dir))
 fly(a,100,input(['ShiftLeft']));near(aim(a).fov-before,10,.01)
 const wide=aim(a).fov
 a.toggleMode();fly(a,1,input());assert(Math.abs(aim(a).fov-wide)<1)
 a.spawn();near(aim(a).fov,before);near(a.jetMotion.pulse,0)
})

test('normal and afterburner speed, overheat and cooldown survive the new cruise path',()=>{
 for(const [key,expected] of [['KeyW',350],['ShiftLeft',450]]){
  const s=make()
  fly(s,580,input([key]));near(s.vel.length()*3.6,expected,.5)
  if(key==='ShiftLeft'){
   fly(s,20,input([key]));assert(s.boostHot&&!s.boost)
   fly(s,480,input());assert(!s.boostHot&&!s.boostHeat)
  }
 }
})

test('hover and every non-jet aircraft give identical mixed-control traces when the new switch is toggled',()=>{
 for(const airframe of ['jet','scout','heavy','transport']){
  const pair=[false,true].map(cruise16=>make({airframe,cruise16}))
  for(const s of pair){
   s.vtolBlend=1;s.vertical=true;s.vel.set(0,0,0)
   for(let j=0;j<240;j++){
    if(j===90)s.setPilot(true)
    s.step(1/120,input(j<120?['KeyD','KeyQ','KeyW']:['KeyA','ArrowUp'],iSign(j),.75))
   }
  }
  const [a,b]=pair
  assert.deepEqual([a.pos,a.vel,a.bank,a.pitch,a.yaw,a.drives,aim(a)],[b.pos,b.vel,b.bank,b.pitch,b.yaw,b.drives,aim(b)])
 }
 function iSign(t){return t%12<6?1:-1}
})
