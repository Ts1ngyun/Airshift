import test from 'node:test'
import assert from 'node:assert/strict'
import data from '../assets/motion/flight04.json' with {type:'json'}
import {actions,authorBindings,flightAction,frameBindings,initialKeys,keyScheme,makeBindings,windowsBindings} from '../src/bindings.js'
import {pitchGain,seatGain,seatRatio,verticalRatio} from '../src/flight04.js'
import {Flight,axisRate,pointerScale} from '../src/flight.js'
import {Settings,pilotOptions,selectFrame} from '../src/settings.js'
import {courses,rehearse} from '../src/syllabus.js'
const near=(a,b,eps=1e-8)=>assert(Math.abs(a-b)<eps,a+' vs '+b)
const input=(keys=[],dx=0,dy=0)=>({key:id=>+keys.includes(id),dx,dy,yaw:0,roll:0,pitch:0,lift:0})
const step=(s,c)=>{s.time+=1/120;s.steer(1/120,c)}
const make=(id,opt={})=>new Flight(0,1,0,pilotOptions({airframe:id,...opt}))

test('both Flight-04 sources survive reconciliation, preserving zero and absent fields',()=>{
 assert.equal(new Set(data.sourceHashes).size,2)
 assert.equal(data.counts.inputRows,41)
 assert.equal(data.counts.repeatedInputs,25)
 assert.equal(data.counts.observedDifferences,24)
 assert.equal(data.counts.repeatedOverrides,17)
 assert.equal(data.counts.repeatedSensitivity,36)
 assert.equal(Object.keys(data.settings).length,120)
 assert.equal(data.selected,null)
 assert.equal(data.settings['JetSensitivity.SensitivityFPP'],0)
 assert.equal(data.groups.B.HeliPitchUp.Key_Second,undefined)
 assert.deepEqual(data.main.VehicleSwitchXPP,['C'])
 assert.deepEqual(data.main.ToggleJetAim,['RightMouseButton'])
 assert.deepEqual(data.axes.AirRoll,['MouseX',1])
 assert.deepEqual(data.axes.HeliPitch,['MouseY',-1])
 assert.deepEqual(data.axes.AirPitch,['MouseY',-1])
 assert.deepEqual(data.axes.HeliYaw,['MouseX',1])
 assert.equal(data.counts['model-index'],0)
 assert.equal(data.counts['material-index'],0)
 assert.equal(data.counts.boundMovement,0)
})
test('B has one owner per physical button and persists even across identical jet mappings',()=>{
 const jet=windowsBindings('jet','windowsB')
 assert.deepEqual(jet,windowsBindings('jet'))
 assert.equal(keyScheme(jet),'windowsB')
 const restored=initialKeys(JSON.parse(JSON.stringify(jet)),'windowsB')
 for(const frame of ['scout','heavy','transport']){
  const b=frameBindings(restored,frame)
  assert.equal(keyScheme(b),'windowsB')
  assert.deepEqual(initialKeys(JSON.parse(JSON.stringify(b)),'windowsB'),b)
  const all=actions.flatMap(({id})=>b[id]).filter(Boolean)
  assert.equal(new Set(all).size,all.length)
  for(const [code,action] of Object.entries({KeyQ:'KeyQ',KeyE:'KeyE',ShiftLeft:'KeyQ',ControlLeft:'KeyE',
    KeyS:'KeyS',ShiftRight:'ShiftLeft',KeyF:'Space',Space:'KeyW',Mouse3:'ArrowUp',Mouse4:'ArrowDown'})){
   assert.equal(flightAction(b,code,frame),action)
  }
  for(const code of ['ShiftLeft','ControlLeft']){
   const s=make(frame),c=input([flightAction(b,code,frame)])
   for(let i=0;i<36;i++){step(s,c);s.fly(1/120,c)}
   near(s.throttle,0);assert.equal(s.boost,false)
   assert(Math.sign(s.rollRate)===(code==='ShiftLeft'?-1:1))
  }
 }
})
test('A and B share a reversible axis override, leaving personal settings, author and defaults intact',()=>{
 const opt=pilotOptions({airframe:'heavy',axis:'mixed',firstSens:74})
 const b=makeBindings(),ui=new Settings(null,opt,b,()=>true)
 ui.profiles={};ui.refresh=ui.save=()=>{}
 for(const name of ['windows','windowsB','windows','windowsB']){
  ui.chooseKeys(name)
  assert.equal(keyScheme(b),name)
  assert.equal(opt.axis,'yaw')
  assert.equal(ui.savedAxes.heavy,'mixed')
 }
 ui.chooseKeys('author')
 assert.deepEqual(b,authorBindings())
 assert.equal(opt.axis,'mixed');assert.equal(opt.firstSens,74)
 ui.chooseKeys('default');assert.deepEqual(b,makeBindings())
})
test('mouse comparisons default off, reject bad saves and stay with each airframe',()=>{
 const o=pilotOptions({airframe:'jet',firstSens:87}),profiles={}
 assert(!o.aspect04&&!o.seat04);near(seatGain(o),.87)
 o.aspect04=o.seat04=true
 selectFrame(o,profiles,'heavy')
 assert(!o.aspect04&&!o.seat04)
 assert(!pilotOptions({airframe:'heavy',seat04:true}).seat04)
 assert(!pilotOptions({airframe:'jet',seat04:'true'}).seat04)
 selectFrame(o,profiles,'jet');near(seatGain(o),.5)
 assert(o.aspect04);near(pitchGain(o),1.125)
 const same=pilotOptions(JSON.parse(JSON.stringify(o)))
 assert.equal(same.firstSens,87);near(seatGain(same),.5)
 same.seat04=false;near(seatGain(same),.87)
})
test('for small strokes 04 adjusts vertical mouse input only, seat comparison replaces manual gain without stacking',()=>{
 near(verticalRatio,1.125);near(seatRatio,.5)
 for(const frame of ['scout','heavy','transport','jet'])for(const pilot of [false,true])for(const wing of [0,1]){
  if(wing&&!['jet','transport'].includes(frame))continue
  const plain=make(frame,{firstSens:80}),trial=make(frame,{firstSens:80,aspect04:true,seat04:true})
  for(const s of [plain,trial]){
   s.setPilot(pilot);s.vertical=!wing;s.vtolBlend=1-wing;s.zoom=.4
   for(let i=0;i<36;i++)step(s,input([],1,1))
  }
  const ratio=frame==='jet'&&pilot?.5/.8:1
  near(pointerScale(trial)/pointerScale(plain),ratio)
  near(trial.pitchRate/plain.pitchRate,ratio*verticalRatio)
  near(trial.turn/plain.turn,ratio)
  for(const axis of ['yaw','roll','pitch'])near(axisRate(trial.opt,axis,wing,pilot),axisRate(plain.opt,axis,wing,pilot))
 }
})
test('seat and aspect trials do not scale digital keys, free look, or the pitch rate cap',()=>{
 const a=make('jet'),b=make('jet',{aspect04:true,seat04:true})
 for(const s of [a,b]){
  s.setPilot(true)
  for(let i=0;i<80;i++)step(s,input(['KeyQ','KeyA','ArrowUp']))
  s.observe(true);step(s,input([],17,-10))
 }
 for(const k of ['lookYaw','lookPitch','yaw','pitch','bank','rollRate','turn','pitchRate'])near(a[k],b[k])
 const capped=make('jet',{mousePitchRate:17,aspect04:true,seat04:true})
 capped.setPilot(true)
 for(let i=0;i<180;i++){
  step(capped,input([],0,150))
  assert(capped.pitchRate<=17*Math.PI/180+1e-8)
 }
})
test('04 trials preserve the full flight lesson sequence including tilt practice',()=>{
 for(const c of courses){
  const o=pilotOptions({airframe:c.frame,aspect04:true,seat04:true})
  const result=rehearse(c,o,windowsBindings(c.frame,'windowsB'))
  assert(result.finished,c.id)
 }
})
