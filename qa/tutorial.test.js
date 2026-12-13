import test from 'node:test'
import assert from 'node:assert/strict'
import {PerspectiveCamera,Vector3} from 'three'
import {compareScout} from './scout-reference.mjs'
import {Flight,aim,cameraView,defaults,presets} from '../src/flight.js'
import {makeAirframe} from '../src/airframes.js'
import {optionsFrom,selectFrame} from '../src/settings.js'

const dt=1/120
const fresh=(airframe,options={})=>new Flight(0,1,0,{...defaults,startHeight:260,airframe,...options})
const input=(...keys)=>({dx:0,dy:0,lift:0,roll:0,yaw:0,pitch:0,key:id=>Number(keys.includes(id))})
function run(s,frames,...keys){
 const held=input(...keys)
 for(let i=0;i<frames;i++)s.step(dt,held)
}
const near=(value,expected,tol)=>assert(Math.abs(value-expected)<=tol,value+' differs from '+expected+' by more than '+tol)

test('rear view reverses the chase camera only, even while banking',()=>{
 for(const id of ['scout','heavy','transport','jet']){
  const a=fresh(id),b=fresh(id)
  const move=input('KeyW','KeyQ','KeyD'),rear=input('KeyW','KeyQ','KeyD','Rear')
  for(let i=0;i<48;i++){
   a.step(dt,move);b.step(dt,rear)
   const forward=aim(b),back=cameraView(b)
   near(back.dir.dot(forward.dir),-1,1e-8)
   assert(back.cam.clone().sub(b.pos).dot(forward.dir)>0)
   assert.deepEqual(b.pos,a.pos)
   assert.deepEqual(b.vel,a.vel)
   assert.deepEqual(forward,aim(a))
  }
  b.step(dt,move)
  assert(!b.rear)
  assert.deepEqual(cameraView(b),aim(b))
 }
})

test('releasing rear view restores the selected cockpit and zoom, reset clears held state',()=>{
 const s=fresh('heavy')
 s.pilot=true
 run(s,90,'Zoom','Rear','Balance')
 assert(s.pilot&&s.zoom>.99&&s.rear&&s.balancing)
 assert(cameraView(s).dir.dot(aim(s).dir)<-.999)
 run(s,1,'Zoom')
 assert(s.pilot&&s.zoom>.99&&!s.rear&&!s.balancing)
 assert.deepEqual(cameraView(s),aim(s))
 run(s,1,'Rear','Balance')
 s.reset()
 assert(!s.rear&&!s.balancing)
})

test('manual balance levels attitude while keeping lift and coasting, brake wins if both are held',()=>{
 function sample(...keys){
  const s=fresh('scout',{level:0})
  s.pitch=-.3;s.bank=.4;s.vel.z=-25
  run(s,150,...keys)
  return s
 }
 const up=sample('Balance','KeyW'),down=sample('Balance','KeyS'),stop=sample('Balance','Space','KeyW')
 for(const s of [up,down,stop])assert(Math.abs(s.bank)<.01&&Math.abs(s.pitch)<.01)
 for(const s of [up,down])assert(s.balancing&&!s.assisted&&s.vel.z< -10)
 assert(up.vel.y>1&&down.vel.y< -1)
 assert(stop.assisted&&!stop.balancing&&stop.vel.length()<.1)
 assert(sample().bank>.3)
})

test('transport approaches 319 km/h in level cruise and ignores both boost keys',()=>{
 for(const key of ['Space','ShiftLeft']){
  const a=fresh('transport'),b=fresh('transport')
  a.toggleMode();b.toggleMode()
  run(a,12*120,'KeyW');run(b,12*120,'KeyW',key)
  assert(!b.boost&&!b.assisted&&!b.vertical&&b.vtolBlend===0)
  assert.equal(b.returnHeading,null)
  near(Math.hypot(b.vel.x,b.vel.z)*3.6,319,.5)
  assert.deepEqual(b.vel,a.vel)
  assert.deepEqual(b.pos,a.pos)
  const jet=fresh('jet')
  run(jet,120,'KeyW',key)
  assert(jet.boost&&-jet.vel.z>jet.frame.top)
 }
})

// BV1zyp4z2EN9, 01:31–01:33. Compare the rendered silhouette in a
// 16:9 viewport, not a hard-coded span or a camera arm constant.
test('level jet projects near 16% width at 62% height with the forward view centred',()=>{
 const s=fresh('jet'),model=makeAirframe('jet')
 const {cam,rot,dir,offset,offsetX}=cameraView(s)
 const camera=new PerspectiveCamera(s.opt.fov,16/9,.35,5200)
 camera.position.copy(cam);camera.quaternion.copy(rot)
 camera.setViewOffset(camera.aspect,1,-offsetX,offset,camera.aspect,1)
 camera.updateMatrixWorld()
 model.group.position.copy(s.pos)
 model.animate(s)
 model.group.updateMatrixWorld(true)
 const v=new Vector3()
 let left=Infinity,right=-Infinity,top=-Infinity,bottom=Infinity
 model.group.traverseVisible(mesh=>{
  const points=mesh.geometry?.attributes.position
  if(!points)return
  for(let i=0;i<points.count;i++){
   v.fromBufferAttribute(points,i).applyMatrix4(mesh.matrixWorld).project(camera)
   left=Math.min(left,v.x);right=Math.max(right,v.x)
   top=Math.max(top,v.y);bottom=Math.min(bottom,v.y)
  }
 })
 near((right-left)/2,.16,.01)
 near(.5-(top+bottom)/4,.62,.015)
 near(.5+(left+right)/4,.5,.015)
 const centre=cam.clone().addScaledVector(dir,100).project(camera)
 near((1+centre.x)/2,.5,.005)
 near((1-centre.y)/2,.5,.005)
})

test('jet chase arm and vertical screen offset change continuously through both mode transitions',()=>{
 const s=fresh('jet')
 const sample=()=>{
  const {cam,dir,offset}=cameraView(s)
  return {distance:s.pos.clone().sub(cam).dot(dir),offset}
 }
 const start=sample()
 let previous=start
 for(const direction of [1,-1]){
  s.toggleMode()
  assert.deepEqual(sample(),previous)
  for(let i=0;i<Math.ceil(s.frame.transition/dt)+1;i++){
   s.step(dt,input())
   const next=sample()
   assert(Math.abs(next.offset-previous.offset)<.002)
   assert(Math.abs(next.distance-previous.distance)<.2)
   assert(direction*(next.offset-previous.offset)>=-1e-9)
   previous=next
  }
  if(direction===1)assert(previous.offset>.08&&previous.distance<start.distance-5)
 }
 near(previous.offset,start.offset,1e-8)
 near(previous.distance,start.distance,1e-8)
})

test('tutorial preset selects yaw, inverts classic pitch and leaves roll manual per aircraft',()=>{
 const opt=optionsFrom({...presets.tutorial,airframe:'scout'}),profiles={}
 assert.equal(opt.axis,'yaw');assert.equal(opt.reverse,false);assert.equal(opt.level,0)
 const tutorial=fresh('scout',opt),classic=fresh('scout')
 for(const s of [tutorial,classic])s.step(dt,{...input(),dx:20,dy:-20})
 assert(tutorial.yaw>0&&Math.abs(tutorial.bank)<1e-8&&tutorial.pitch>0)
 assert(classic.yaw>0&&Math.abs(classic.bank)<1e-8&&classic.pitch<0)
 selectFrame(opt,profiles,'jet')
 assert.equal(opt.axis,defaults.axis)
 selectFrame(opt,profiles,'scout')
 for(const [key,value] of Object.entries(presets.tutorial))assert.equal(opt[key],value)
})

test('scout preset brings the middle of the rendered roll closer to the observed motion',()=>{
 const classic=compareScout(presets.classic),tuned=compareScout()
 const error=rows=>Math.max(...rows.map(row=>Math.abs(row.sim-row.video)))
 assert(error(tuned)<1/8)
 assert(error(tuned)<error(classic))
})
test('scout keyboard gain leaves other aircraft, mouse, stick and saved base sensitivity unchanged',()=>{
 function bank(airframe,gain,gesture){
  const s=fresh(airframe,{axis:'roll',level:0,rollSens:91,scoutKeyRoll:gain})
  for(let i=0;i<25;i++)s.step(dt,gesture)
  return s.bank
 }
 for(const airframe of ['scout','heavy','transport','jet']){
  const keys=input('KeyE')
  for(const gesture of [keys,{...input(),roll:.5},{...input(),dx:3}]){
   const base=bank(airframe,100,gesture)
   assert(base>0)
   const multiplier=airframe==='scout'&&gesture===keys?1.45:1
   near(bank(airframe,145,gesture),base*multiplier,1e-8)
  }
 }
 assert.equal(optionsFrom({scoutKeyRoll:300}).scoutKeyRoll,100)
})
