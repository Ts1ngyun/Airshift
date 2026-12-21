import test from 'node:test'
import assert from 'node:assert/strict'
import {PerspectiveCamera} from 'three'
import {aim,cameraView,vec} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {makeBindings} from '../src/bindings.js'
import {FollowRun,poseAt,poseError,followTrack,trackDuration,followOffset} from '../src/follow.js'

const near=(a,b,e=1e-6)=>assert.ok(Math.abs(a-b)<e,a+' / '+b)
const rad=Math.PI/180
const fresh=(id,demo=false,terrain='coast')=>new FollowRun(followTrack(id),pilotOptions({terrain}),makeBindings(),demo)
const move=(keys=[],dx=0,dy=0)=>({key:k=>+keys.includes(k),dx,dy,yaw:0,lift:0,pitch:0,roll:0})

test('a flight exercise requires measured pitch, heading, and roll',()=>{
 assert.equal(followTrack('seat'),followTrack('bank'))
 for(const id of ['roll','heavy0','jet','drift0','unknown'])assert.equal(followTrack(id),null)
 near(trackDuration(followTrack('seat')),131/15)
 near(trackDuration(followTrack('taps')),84/15)
})
test('heading and roll interpolate through the seam along the short arc',()=>{
 const track={step:1,hz:1,rows:[[359,-20,179],[1,10,-179]]}
 const mid=poseAt(track,.5)
 near(Math.cos(mid.yaw),1)
 near(Math.cos(mid.bank),-1)
 near(mid.pitch,-5*rad)
 const delta=poseError(poseAt(track,0),poseAt(track,1))
 near(delta.bank,-2);near(delta.heading,-2)
 assert(delta.pointing>=30&&delta.pointing<30.1)
 near(poseAt(track,-3).pitch,-20*rad)
 near(poseAt(track,5).pitch,10*rad)
})
test('demonstration uses the observed aircraft pose and keeps normal scoring isolated',()=>{
 for(const id of ['seat','taps'])for(const terrain of ['coast','valley']){
  const run=fresh(id,true,terrain)
  const {s}=run
  assert.equal(s.field.id,terrain)
  assert(s.pilot&&!s.armed&&s.tutor&&s.following)
  assert(!s.targets.length&&!s.magazines.length&&!s.supplySites.length)
  for(let i=0;i<3000&&!run.done;i++){
   run.advance([1/30,1/60,.006,.003,1/90][i%5],move(['KeyD','KeyE','Fire'],35,-153))
   near(run.error.pointing,0,.00001);near(run.error.bank,0)
  }
  assert(run.done&&!s.death)
  assert.equal(s.score,0);assert(!s.shots&&!s.pulses.length)
  assert.equal(run.result,null)
  assert.equal(run.samples.length,run.track.rows.length)
  near(s.time,run.duration)
  assert.equal(s.mapTrail.length,Math.min(76,Math.ceil(run.duration/.08)))
 }
})
test('manual practice never steers to a future reference or invents input after a pause',()=>{
 for(const id of ['seat','taps'])for(const hz of [24,60,120,144]){
  const run=fresh(id),initial=run.track.rows[0]
  const attack=move(['KeyA','KeyE','Fire'],99,-44)
  run.advance(0,attack)
  near(run.s.time,0)
  for(let i=0;i<hz*10&&!run.done;i++)run.advance(1/hz)
  const {result,s}=run
  assert(run.done&&result.pointing>4)
  assert.equal(result.samples.length,run.track.rows.length)
  near(s.yaw/rad,initial[0]);near(s.bank/rad,initial[2]);near(s.pitch/rad,initial[1])
  run.advance(.08,attack)
  near(s.time,run.duration)
  assert.equal(run.samples.length,run.track.rows.length)
 }
 const run=fresh('seat')
 run.advance(.25,move(['KeyA'],-120,50))
 assert(run.s.yaw<run.ref.yaw&&run.s.pitch>run.ref.pitch)
 assert.equal(run.result,null)
 run.s.crash('练习中断')
 run.advance(.01)
 assert.equal(run.result,null)
 assert(run.done)
})
test('a matching reference renders at the exact sight in both cameras, with no false vertical flip',()=>{
 for(const pilot of [false,true])for(const zoom of [0,.6,1]){
  const {s}=fresh('seat')
  const w=1440,h=900
  Object.assign(s,{bank:1.1,viewBank:.2,pilot,zoom})
  const look=cameraView(s)
  const camera=new PerspectiveCamera(65,w/h,.1,1000)
  camera.quaternion.copy(look.rot)
  const p=followOffset(camera,look,aim(s),w,h)
  near(p.x,w/2+h*look.offsetX);near(p.y,h/2-h*look.offset)
  near(p.angle,0);assert(!p.clipped)
  const far=followOffset(camera,look,{dir:vec(0,0,1).applyQuaternion(look.rot),up:look.up},w,h)
  assert(far.clipped&&Number.isFinite(far.x)&&Number.isFinite(far.y))
 }
})
