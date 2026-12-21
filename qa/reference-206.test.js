import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,presets,aim,cameraView,axisRate,vec} from '../src/flight.js'
import {pilotOptions,selectFrame,Settings} from '../src/settings.js'
import {authorBindings,makeBindings,upgradeKeys,flightAction} from '../src/bindings.js'
import {loadoutFor} from '../src/tuning.js'
import {tracks,replayKeys,rollTrace,driftTrace,jetTurn,heavyRollTrace} from '../src/flight-comparison.js'
import {metrics} from './capture-reference.mjs'

const D=Math.PI/180,dt=1/120
const input=(pressed=[],dx=0,dy=0)=>({key:k=>+pressed.includes(k),dx,dy,pitch:0,yaw:0,lift:0,roll:0})
const make=(id='scout',fields={})=>new Flight(0,1,0,pilotOptions({airframe:id,...fields}))
const near=(a,b,eps=.0001)=>assert.ok(Math.abs(a-b)<eps,a+' vs '+b)
const raw=(s,ticks,k)=>{for(let i=0;i<ticks;i++){s.time+=dt;s.steer(dt,k)}}

test('new pilots get the capture profile, a fresh rack and the coastal map',()=>{
 const o=pilotOptions()
 assert.equal(o.terrain,'coast');assert.equal(o.mapNorth,true);assert.equal(o.mapSpan,300)
 assert.equal(o.alertLayout,'wide');assert.equal(o.quality,'low')
 for(const [key,value] of Object.entries(presets.kiana))assert.equal(o[key],value)
 const profiles={}
 for(const [frame,ids] of Object.entries({scout:['cannon20','infantry'],jet:['cannon30','rocket70'],heavy:['vehicle','wire'],transport:[]})){
  selectFrame(o,profiles,frame)
  assert.deepEqual(loadoutFor(o),ids)
  const controls=new Settings(null,o,makeBindings(),()=>true)
  assert.equal(controls.html(true).includes('data-tune="comparison"'),frame!=='transport')
 }
})
test('an unchanged 2.0.5 profile migrates once, independently per airframe',()=>{
 const {aimControl,motionCurve,zoomMode,terrain,...v205}=defaults
 assert.equal(pilotOptions(v205).motionCurve,'recorded')
 for(const edit of [{inertia:17},{yawSens:134},{autoCorrect:true}]){
  const next=pilotOptions({...v205,...edit})
  assert.equal(next.motionCurve,'classic')
  for(const [id,val] of Object.entries(edit))assert.equal(next[id],val)
 }
 const kept=pilotOptions({...v205,...presets.classic,terrain:'valley',loadouts:{scout:['mg762','ground']}})
 assert.equal(kept.terrain,'valley');assert.equal(kept.motionCurve,'classic')
 assert.deepEqual(loadoutFor(kept),['mg762','ground'])
 const profiles={}
 selectFrame(kept,profiles,'jet')
 assert.equal(kept.motionCurve,'recorded')
 kept.firstSens=80
 selectFrame(kept,profiles,'scout')
 assert.equal(kept.motionCurve,'classic');assert.equal(kept.firstSens,100)
 selectFrame(kept,profiles,'jet');assert.equal(kept.firstSens,80)
})
test('side buttons, two views, map, and custom ownership survive an upgrade',()=>{
 const keys=authorBindings()
 assert.deepEqual(keys.ArrowUp,['ArrowUp','Mouse3'])
 assert.deepEqual(keys.ArrowDown,['ArrowDown','Mouse4'])
 assert.equal(flightAction(keys,'KeyC','heavy'),'KeyV')
 assert.equal(flightAction(keys,'Mouse3','scout'),'ArrowUp')
 assert.equal(flightAction(keys,'Mouse4','scout'),'ArrowDown')
 assert.equal(flightAction(keys,'KeyV','scout'),'Rear')
 assert.equal(flightAction(keys,'CapsLock','heavy'),'')
 assert.equal(flightAction(keys,'CapsLock','jet'),'Rear')
 assert.equal(flightAction(keys,'KeyM','heavy'),'Map')
 const upgraded=upgradeKeys({Fire:['Mouse0','Mouse4'],ArrowDown:['ArrowDown',''],ArrowUp:['ArrowUp','']},false)
 assert.equal(upgraded.ArrowDown[1],'')
 assert.equal(upgraded.ArrowUp[1],'Mouse3')
 assert.equal(upgraded.Fire[1],'Mouse4')
 assert.equal(upgradeKeys({ArrowUp:['ArrowUp','']},true).ArrowUp[1],'')
})
test('recorded E hold and release follows the four unwrapped checkpoints',()=>{
 for(const hz of [60,120,144,240]){
  const trace=rollTrace('kiana',hz)
  assert.equal(trace.crossings.length,4)
  for(const [i,observed] of tracks.roll.observedSec.entries())near(trace.crossings[i],observed,.072)
  assert.ok(trace.mae<3.6)
  near(trace.angle,tracks.roll.rows.at(-1),4)
 }
 const s=make()
 s.setPilot(true);raw(s,12,input(['KeyQ']));raw(s,125,input())
 near(-s.bank/D,11.75,1)
 near(axisRate(s.opt,'roll')/D,224.4,1)
})
test('key-only playback follows the banked seat turn and a separate chase segment',()=>{
 const old=metrics('classic'),now=metrics('kiana')
 assert.ok(now.seat.yaw<2.8&&now.seat.bank<1.85&&now.seat.peak<7)
 assert.ok(now.seat.yaw<old.seat.yaw*.1&&now.seat.bank<old.seat.bank*.23)
 assert.ok(now.check.yaw<2.5&&now.check.yaw<old.check.yaw*.14)
 for(const pitch of [-25,-15,0])for(const bank of [-20,0,20]){
  const holdout=replayKeys(tracks.check,'kiana',120,pitch,bank)
  assert.ok(holdout.yaw<5.2)
 }
 for(const hz of [60,120,144,240])assert.ok(replayKeys(tracks.seat,'kiana',hz).yaw<3)
})
test('given attitude and initial velocity, all three horizontal traces retain drift',()=>{
 for(const [i,track] of tracks.drift.entries()){
  const result=driftTrace(track,'kiana')
  assert.equal(result.trajectory.length,track.rows.length)
  assert.ok(result.mae<[1.5,1.6,1.2][i])
  assert.ok(result.mae<driftTrace(track,'classic').mae*.4)
  for(const row of result.trajectory)assert(row.every(Number.isFinite))
 }
})
test('attack helicopter reversals keep the measured seat lag, two chase checks and the untrimmed long run',()=>{
 const [seat,full,checkA,checkB]=tracks.heavyRoll
 const classic=metrics('classic')
 for(const hz of [60,120,144,240]){
  const [first,long,a,b]=[seat,full,checkA,checkB].map(t=>heavyRollTrace(t,'kiana',hz))
  near(first.peak,Math.max(...seat.rows),1.8)
  assert.ok(first.mae<1.2&&a.mae<1.8&&b.mae<2.1)
  assert.equal(long.trajectory.length,166)
  const early=long.trajectory.filter(([time])=>time<3.45)
  assert.ok(early.reduce((v,[,ref,sim])=>v+Math.abs(ref-sim),0)/early.length<2)
  const last=long.trajectory.at(-1)
  assert.ok(long.mae<1.5&&long.mae<classic.heavy[1].mae*.15)
  near(last[1],last[2],.5)
  for(const [,ref,sim] of long.trajectory)near(ref,sim,5)
  const yaw=replayKeys(tracks.heavyTaps,'kiana',hz)
  assert.ok(yaw.yaw<1.5&&yaw.yaw<classic.taps.yaw)
 }
})
test('rapid heavy reversals slow the existing roll and retain control in both directions',()=>{
 for(const pilot of [false,true])for(const scale of [60,100,140]){
  const left=make('heavy',{...presets.kiana,rollSens:scale}),right=make('heavy',{...presets.kiana,rollSens:scale})
  left.setPilot(pilot);right.setPilot(pilot)
  const full=axisRate(left.opt,'roll',0,pilot)
  raw(left,120,input(['KeyQ']));raw(right,120,input(['KeyE']))
  near(left.rollRate,-full,.02);near(right.rollRate,full,.02)
  let crossed=0
  for(let i=1;i<=175;i++){
   raw(left,1,input(['KeyE']));raw(right,1,input(['KeyQ']))
   near(left.rollRate,-right.rollRate)
   near(left.bank,-right.bank)
   if(!crossed&&left.rollRate>0)crossed=i*dt
  }
  assert(crossed>.36&&crossed<.54)
  near(left.rollRate,full,.01)
  raw(left,120,input(['Balance']))
  near(left.bank,0,.002)
 }
})
test('heavy short yaw taps retain control and balance can arrest a reversing roll',()=>{
 const s=make('heavy')
 s.setPilot(true)
 raw(s,6,input(['KeyD']));raw(s,168,input())
 assert.ok(s.yaw/D>.2&&s.yaw/D<1.7)
 raw(s,24,input(['KeyE']));raw(s,26,input(['KeyQ']))
 assert(s.bank>0)
 raw(s,170,input(['Balance']))
 near(s.bank/D,0,.1)
 near(s.drives[1].keys,0,.001)
 const prev=s.bank
 raw(s,120,input())
 near(s.bank,prev,.0001)
})
test('measured side-key pitch rates and the long jet heading segment',()=>{
 near(axisRate(make().opt,'pitch')/D,112)
 near(axisRate(make('heavy').opt,'pitch')/D,65.5)
 near(axisRate(make('jet').opt,'roll',0)/D,50)
 const run=jetTurn('kiana')
 near(run.actual,run.rate,.4)
 near(run.rate,21.7,.3)
 assert.equal(run.trajectory.length,tracks.jet.rows.length)
 near(run.trajectory.at(-1)[2],run.trajectory.at(-1)[1],5)
 for(const axis of ['yaw','roll','pitch'])near(axisRate(make('transport').opt,axis),axisRate(make('transport',presets.classic).opt,axis))
})
test('switching into a banked cockpit never moves the airframe or the sight axis',()=>{
 for(const frame of ['scout','heavy','jet','transport']){
  const s=make(frame)
  s.bank=1.45;s.viewBank=.1;s.pitch=-.37;s.yaw=1.27
  const state=[s.yaw,s.pitch,s.bank,...s.pos.toArray(),...s.vel.toArray()]
  if(frame==='jet')s.setPilot(true)
  else s.tapZoom()
  assert.equal(s.pilot,true);assert.equal(s.zoomLatch,false)
  assert.deepEqual([s.yaw,s.pitch,s.bank,...s.pos.toArray(),...s.vel.toArray()],state)
  const a=aim(s),first=cameraView(s)
  near(first.rot.angleTo(a.rot),0);near(first.up.distanceTo(a.up),0)
  s.time+=.0575
  near(cameraView(s).rot.angleTo(first.rot),0)
  raw(s,8,input())
  near(cameraView(s).rot.angleTo(aim(s).rot),0)
  s.tapZoom()
  for(let n=0;n<60;n++)s.step(dt,input())
  assert.ok(s.zoom>.95&&s.zoomLatch)
  s.setPilot(false)
  assert(!s.zoomLatch&&!s.zoom)
 }
})
test('the mouse can sustain a slow pitch through the vertical with no queued tail',()=>{
 const s=make()
 s.setPilot(true)
 let total=0
 for(let i=0;i<520;i++){
  s.time+=dt;s.steer(dt,input([],0,400))
  assert.ok(s.appliedPitch<=s.opt.mousePitchRate*D+1e-6)
  total+=s.appliedPitch*dt
 }
 assert.ok(total>130*D)
 assert.ok(s.pendingY<=.036*s.opt.mousePitchRate*D+1e-6)
 raw(s,25,input())
 assert.ok(Math.abs(s.pitchRate)<.012&&s.pendingY===0)
 const r=make();r.setPilot(true)
 raw(r,250,input([],80))
 assert.ok(r.yaw>1&&Math.abs(r.rollRate)<1e-6)
 raw(r,8,input([],-80));assert.ok(r.turn<0)
})
test('opposing pointer motion trims a held pitch key without swallowing it',()=>{
 const s=make();s.setPilot(true)
 raw(s,136,input(['ArrowDown'],0,-54))
 const roll=make();roll.setPilot(true);roll.bank=Math.PI*.5
 const prior=aim(roll)
 raw(roll,16,input([],45,0))
 const delta=aim(roll).dir.clone().sub(prior.dir)
 assert.ok(Math.abs(delta.y)>Math.abs(delta.x)*8)
 assert(s.pitchRate>100*D&&s.pitchRate<=112*D)
 assert(roll.pos.equals(vec(0,roll.pos.y,355)))
})
test('a map press keeps flight running, records six seconds and clears on reset',()=>{
 const s=make()
 for(let n=0;n<800;n++)s.step(dt,input(['Map','KeyW']))
 assert.ok(s.mapOpen&&s.mapTrail.length===76)
 assert.ok(s.pos.y>s.floor(s.pos.x,s.pos.z)+400)
 s.step(dt,input())
 assert(!s.mapOpen)
 s.reset()
 assert.equal(s.mapTrail.length,0)
})
