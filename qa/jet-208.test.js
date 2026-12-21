import test from 'node:test'
import assert from 'node:assert/strict'
import {Raycaster,Vector3,Scene,PerspectiveCamera} from 'three'
import {Flight,aim,cameraView,axisRate} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {makeBindings,authorBindings,rebind,keyScheme,flightAction,upgradeKeys} from '../src/bindings.js'
import {instanceFor} from '../src/local-model.js'
import {makeAirframe} from '../src/airframes.js'
import {repaint} from '../src/paintwork.js'
import {wingWake} from '../src/jet-effects.js'
import {jetSamples} from './jet-reference.mjs'

const flight=(airframe='jet',opt={})=>new Flight(0,1,0,pilotOptions({airframe,...opt}))
const controls=(...keys)=>({key:k=>+keys.includes(k),dx:0,dy:0,lift:0,yaw:0,pitch:0,roll:0})
const run=(s,n,...keys)=>{const ctl=controls(...keys);for(let i=0;i<n;i++)s.step(1/120,ctl)}
const rad=Math.PI/180

test('the original keyboard and Kiana presets are independent, including after storage',()=>{
 const original=makeBindings(),author=authorBindings()
 assert.equal(keyScheme(original),'default');assert.equal(keyScheme(author),'author')
 for(const [key,action] of [['Mouse3','ArrowUp'],['Mouse4','ArrowDown'],['CapsLock','Rear']]){
  assert.equal(flightAction(original,key,'jet'),'')
  assert.equal(flightAction(author,key,'jet'),action)
 }
 assert.equal(flightAction(author,'CapsLock','scout'),'')
 assert.deepEqual(upgradeKeys(JSON.parse(JSON.stringify(original)),true),original)
 rebind(author,'ArrowDown',1,'KeyJ')
 assert.equal(keyScheme(author),'custom')
 assert.equal(authorBindings().ArrowDown[1],'Mouse4')
 assert.deepEqual(upgradeKeys(author,true),author)
})
test('side-key response follows the three recorded ring trajectories at multiple tick rates',()=>{
 for(const hz of [60,120,240]){
  const sample=jetSamples('kiana',hz)
  for(const {name,mae} of sample)assert(mae<5,name+' '+mae)
 }
})
test('jet pitch spools up, winds down and reverses without a control lockout',()=>{
 const s=flight()
 assert(Math.abs(axisRate(s.opt,'pitch',1)/rad-45.5)<.01)
 run(s,24,'ArrowDown')
 assert(s.appliedPitch/rad>6&&s.appliedPitch/rad<14)
 run(s,96,'ArrowDown')
 assert(s.appliedPitch/rad>43&&s.appliedPitch/rad<=45.51)
 const high=s.pitch
 run(s,18)
 assert(s.pitch>high+.08&&s.appliedPitch/rad>28)
 run(s,60,'ArrowUp')
 assert(s.appliedPitch<-.42)
 run(s,180)
 assert(Math.abs(s.appliedPitch)<.003)
})
test('a nose-up loop passes both verticals without a camera cut',()=>{
 for(const rate of [60,120,240]){
  const s=flight(),ctl=controls('ArrowDown')
  let prev=cameraView(s),half=false,total=0
  for(let j=0;j<rate*10&&total<2*Math.PI;j++){
   s.step(1/rate,ctl);total+=s.appliedPitch/rate
   assert(!s.death&&!s.returnHeading)
   const next=cameraView(s)
   assert(prev.rot.angleTo(next.rot)*rate<1.2)
   assert(next.cam.distanceTo(prev.cam)<152/rate)
   if(!half&&total>=Math.PI){assert(next.up.y<-.99);half=true}
   prev=next
  }
  assert(half&&total>6.28&&prev.up.y>.99)
 }
})
test('the first cockpit frame matches aircraft bank even with a level chase view or shoulder zoom',()=>{
 for(const frame of ['jet','transport','scout','heavy'])for(const tilt of [-2.9,-1.2,.8,2.82]){
  const s=flight(frame)
  s.bank=tilt;s.viewBank=.02;s.pitch=.44;s.yaw=-.7
  if(frame==='jet'){s.zoom=1;s.zoomLatch=true}
  s.setPilot(true)
  const right=()=>new Vector3(1,0,0).applyQuaternion(cameraView(s).rot)
  const expected=new Vector3(1,0,0).applyAxisAngle(new Vector3(0,0,1),-tilt)
   .applyAxisAngle(new Vector3(1,0,0),s.pitch).applyAxisAngle(new Vector3(0,1,0),-s.yaw)
  for(const time of [0,.02,.0575,.115,.18]){
   s.time=time
   assert(right().distanceTo(expected)<1e-8,frame+' '+tilt+' '+time)
  }
 }
})
test('the scout nose-up sequence rolls the horizon back but leaves the aircraft inverted',()=>{
 const s=flight('scout')
 run(s,234,'ArrowDown')
 assert(Math.cos(s.bank)<-.97&&cameraView(s).up.y>.96)
 const before=s.pitch
 s.setPilot(true);run(s,17)
 assert(cameraView(s).up.y<-.84&&s.pitch<before)
})
test('RMB jet shoulder, rear, hold, cockpit, reset and shake-free reference runs',()=>{
 for(const zoomMode of ['tap','hold']){
  const s=flight('jet',{zoomMode}),ref=flight('jet',{shake:false,zoomMode})
  s.tapZoom()
  run(s,54,'Zoom','KeyD');run(ref,54,'KeyD')
  assert(!s.pilot&&s.zoom>.99&&s.pos.equals(ref.pos)&&s.vel.equals(ref.vel))
  const shoulder=cameraView(s)
  assert(shoulder.cam.distanceTo(s.pos)<4)
  assert(shoulder.fov<45)
  assert(shoulder.dir.distanceTo(aim(ref).dir)<1e-7)
  run(s,1,'Rear','Zoom')
  assert(cameraView(s).dir.dot(aim(s).dir)<-.9999)
  run(s,1,'Zoom');s.tapZoom();run(s,22)
  assert(!s.zoom&&!s.pilot)
  s.setPilot(true);s.tapZoom();run(s,70,'Zoom')
  assert(s.pilot&&s.zoom>.995)
  s.setPilot(false);assert(!s.zoom&&!s.zoomLatch)
  s.spawn();assert.equal(s.jetMotion.burn,0)
 }
})
test('the real jet meshes clear the forward sight through the full shoulder move',()=>{
 for(const modelDetail of ['viewer','low','high']){
  const s=flight('jet',{modelDetail})
  const {group}=instanceFor('jet',s.opt)||makeAirframe('jet',modelDetail)
  group.position.copy(s.pos)
  for(const pitch of [.7,-.56,-1.35]){
   s.pitch=group.rotation.x=pitch
   s.jetMotion.pitch=-.79
   group.updateMatrixWorld(true)
   for(let step=0;step<=12;step++){
    s.zoom=step/12
    const {cam,dir}=aim(s)
    const ray=new Raycaster(cam,dir,.21,60)
    assert(!ray.intersectObject(group).length,[modelDetail,pitch,step].join(' '))
   }
  }
 }
})
test('AA paint can switch and restore without tinting the hangar or duplicate instances',()=>{
 const a=instanceFor('aa',pilotOptions()),b=instanceFor('aa',pilotOptions())
 const surface=o=>o.group.children[0].children[0].children[0].material
 const native=surface(a)
 repaint(a.group,'aa','arctic')
 const winter=surface(a)
 assert.notEqual(winter,native);assert.equal(surface(b),native)
 repaint(a.group,'aa','sand');assert.notEqual(winter,surface(a))
 repaint(a.group,'aa','arctic');assert.equal(winter,surface(a))
 repaint(a.group,'aa','original');assert.equal(surface(a),native)
})
test('condensation strips follow the model and clear after a seat change',()=>{
 const scene=new Scene(),paint=wingWake(scene),camera=new PerspectiveCamera()
 const s=flight(),body=instanceFor('jet',s.opt).group
 for(let i=0;i<45;i++){
  run(s,2,'ArrowUp');body.position.copy(s.pos);camera.position.copy(aim(s).cam)
  paint(s,camera,body)
 }
 assert(scene.children.every(o=>o.visible&&o.geometry.drawRange.count>80))
 s.setPilot(true);paint(s,camera,body)
 assert(scene.children.every(o=>!o.visible))
})
test('the heavy secondary stays in the scene to the end of the configured game path',()=>{
 for(const [scale,speed] of [[100,100],[125,75],[75,150]]){
  const s=flight('heavy',{rangeScale:scale,travelScale:speed})
  s.targets=[];s.floor=()=>0;s.setSlot(1);s.fire()
  const p=s.pulses[0],origin=new Vector3().copy(p.pos)
  const range=10*scale
  assert.equal(s.profile.range,range)
  let steps=0
  while(p.travel<range-2*s.profile.speed/120&&steps++<2000){
   s.advanceShots(1/120);assert.equal(s.pulses.length,1)
  }
  s.advanceShots(.15)
  assert.equal(s.pulses.length,0)
  assert(Math.abs(p.travel-range)<1e-5&&Math.abs(origin.distanceTo(p.pos)-range)<1e-4)
 }
})

