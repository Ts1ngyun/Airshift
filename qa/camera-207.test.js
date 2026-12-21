import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene,Texture} from 'three'
import {Flight,cameraView,aim} from '../src/flight.js'
import {pilotOptions,selectFrame,quickPanel,Settings} from '../src/settings.js'
import {World} from '../src/world.js'
import {makeBindings} from '../src/bindings.js'
import {exercise} from '../src/exercise.js'
import {advanceStage} from '../src/stage.js'
import {alertList} from '../src/alert-state.js'

const tick=1/120
const input=(down=[],dx=0,dy=0)=>({key:k=>+down.includes(k),pitch:0,yaw:0,roll:0,lift:0,dx,dy})
const make=(airframe,opt={})=>new Flight(0,1,0,pilotOptions({airframe,...opt}))
const run=(s,n,control=input())=>{for(let i=0;i<n;i++)s.step(tick,control)}
const steer=(s,control,dt=tick)=>{s.time+=dt;s.steer(dt,control)}
const near=(a,b,e=1e-7)=>assert.ok(Math.abs(a-b)<e,a+' vs '+b)

test('the view setting is independent, survives an old aircraft save, and appears in both menus',()=>{
 const legacy={airframe:'heavy',autoCorrect:false,inertia:77,level:8}
 const opt=pilotOptions(legacy),profiles={}
 assert.equal(opt.cameraReturn,true);assert.equal(opt.autoCorrect,false)
 assert.equal(opt.inertia,77)
 assert.equal(pilotOptions({cameraReturn:'false'}).cameraReturn,true)
 opt.cameraReturn=false
 selectFrame(opt,profiles,'scout')
 assert.equal(opt.cameraReturn,true)
 opt.autoCorrect=true
 selectFrame(opt,profiles,'heavy')
 assert.equal(opt.cameraReturn,false);assert.equal(opt.autoCorrect,false)
 assert.equal(pilotOptions(JSON.parse(JSON.stringify(opt))).cameraReturn,false)
 const panel=new Settings(null,opt,makeBindings(),()=>true)
 for(const page of [panel.html(true),quickPanel(opt,true)]){
  assert.match(page,/视角自动回正/);assert.match(page,/机身自动调平/)
 }
})
test('the rotor chase horizon recovers twice during a held pitch loop, without changing flight or sight direction',()=>{
 for(const type of ['scout','heavy','transport'])for(const key of ['ArrowUp','ArrowDown']){
  const s=make(type),old=make(type,{cameraReturn:false}),cmd=input([key])
  let prior=cameraView(s),amount=0,halfTurns=0
  for(let j=0;j<2400&&halfTurns<2;j++){
   steer(s,cmd);steer(old,cmd)
   const view=cameraView(s)
   assert(view.rot.angleTo(prior.rot)<.065,'camera snap '+type+' '+s.time)
   near(view.dir.distanceTo(aim(old).dir),0)
   near(s.pitch,old.pitch);near(s.bank,old.bank);near(s.yaw,old.yaw)
   amount+=Math.abs(s.appliedPitch)*tick
   if(amount>=Math.PI*(halfTurns+1)){
    assert(view.up.y>.97,type+' '+view.up.y)
    if(!halfTurns)assert(aim(old).up.y<-.97&&Math.cos(s.bank)<-.97)
    halfTurns++
   }
   prior=view
  }
  assert.equal(halfTurns,2)
 }
})
test('an off-axis near-vertical turn is continuous across sampling rates',()=>{
 for(const rate of [60,120,240])for(const tilt of [-.16,-.04,.02,.11]){
  const s=make('heavy'),ctl=input(['ArrowUp'])
  s.bank=tilt;s.viewBank=.11*Math.sin(tilt)
  let prior=aim(s)
  for(let j=0;j<rate*4;j++){
   steer(s,ctl,1/rate)
   const view=aim(s)
   assert(view.rot.angleTo(prior.rot)*rate<9.5,'angular jump '+tilt+' '+s.time)
   prior=view
  }
  assert(prior.up.y>0)
 }
})
test('hands-off chase framing settles without adjusting the airframe or a banked cockpit',()=>{
 const s=make('scout'),off=make('scout',{cameraReturn:false})
 for(const a of [s,off]){
  a.pitch=-.17;a.bank=1.02;a.viewBank=.14;a.armLag=.78
  run(a,175)
 }
 near(s.bank,1.02);near(s.pitch,-.17)
 near(s.viewBank,0,.001);near(cameraView(s).offsetX,0)
 assert(Math.abs(cameraView(off).offsetX)>.075)
 assert.deepEqual(s.pos,off.pos);assert.deepEqual(s.vel,off.vel)
 for(const a of [s,off]){a.setPilot(true);run(a,18)}
 assert.deepEqual(cameraView(s),cameraView(off))
 assert(cameraView(s).up.y<.6)
})
test('cruise remains banked and the pilot can interrupt a smooth glance return or leave the seat',()=>{
 for(const type of ['jet','transport']){
  const s=make(type),ref=make(type)
  if(type==='transport')for(const a of [s,ref]){a.vertical=false;a.vtolBlend=0}
  for(const a of [s,ref]){a.bank=.85;steer(a,input());a.setPilot(true)}
  near(s.viewBank,.85)
  run(s,30,input(['Rear'],12,-6));run(ref,30)
  const initial=s.lookYaw
  assert(initial>.2)
  run(s,1);run(ref,1)
  assert(!s.freeLook&&s.headReturn&&s.lookYaw>.98*initial)
  run(s,13);run(ref,13)
  near(s.lookYaw/initial,.52,.02)
  const look=cameraView(s)
  s.observe(true);assert(!s.headReturn&&s.freeLook)
  near(cameraView(s).dir.distanceTo(look.dir),0)
  run(s,29);run(ref,29)
  assert(!s.headReturn&&!s.freeLook)
  near(s.lookYaw,0);near(s.lookPitch,0)
  assert.deepEqual(s.vel,ref.vel);assert.deepEqual(cameraView(s),cameraView(ref))
  run(s,5,input(['Rear'],-15,4));run(s,2)
  assert(s.headReturn)
  s.setPilot(false);assert(!s.headReturn);near(s.lookYaw,0)
  s.setPilot(true);run(s,4,input(['Rear'],30,-8));s.observe(false,true)
  assert(!s.freeLook&&!s.headReturn);near(s.lookPitch,0)
 }
})
test('only the linked source has a glint, including when another marker is removed or the pool shrinks',()=>{
 const s=new Flight(2,1,0,{...pilotOptions(),exercise:exercise(['laser'])})
 const view={glints:[],scene:new Scene(),star:new Texture()}
 const [a,b]=s.lasers
 assert(a&&b)
 for(const m of s.lasers)m.pos.set(1500,10,1000)
 s.pos.set(0,200,0);s.floor=()=>0
 a.pos.set(-40,1,-100);b.pos.set(40,1,-100)
 let blockB=true
 s.blocked=pos=>blockB&&pos.x>0
 const draw=()=>{
  World.prototype.drawGlints.call(view,s,s.pos)
  const lit=view.glints.flatMap((g,i)=>g.visible?[s.lasers[i]]:[])
  for(const [i,g] of view.glints.entries())if(g.visible)assert(g.position.equals(s.lasers[i].pos))
  return lit
 }
 const step=()=>{
  advanceStage(s,tick)
  const lit=draw()
  assert.deepEqual(lit,alertList(s).filter(x=>x.stage==='laser').map(x=>x.object))
  return lit
 }
 assert.deepEqual(draw(),[]);assert.deepEqual(step(),[])
 s.time=6;assert.deepEqual(step(),[a])
 blockB=false;assert.deepEqual(step(),[a,b])
 a.pos.z=-650;assert.deepEqual(step(),[b])
 b.respawn=Infinity;assert.deepEqual(draw(),[])
 a.pos.z=-130;assert.deepEqual(step(),[a])
 assert(s.special());assert.deepEqual(draw(),[]);assert.deepEqual(step(),[])
 s.phase=0;assert.deepEqual(step(),[a])
 s.lasers=[];assert.deepEqual(draw(),[])
})
