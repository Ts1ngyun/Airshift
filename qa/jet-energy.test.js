import test from 'node:test'
import assert from 'node:assert/strict'
import {PerspectiveCamera,Vector3} from 'three'
import data from '../assets/motion/jet-cruise16.json' with {type:'json'}
import {Flight,aim,cameraView} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {liftRatio16} from '../src/jet-energy.js'
import {boostShake} from '../src/jet-motion.js'
import {fullCruise16} from '../src/jet-cruise.js'
const near=(a,b,e=1e-6)=>assert(Math.abs(a-b)<e,a+' vs '+b)
function jet(extra={}){
 const s=new Flight(0,1,0,pilotOptions({airframe:'jet',duration:0,...extra}))
 s.targets=[]
 return s
}
const hand=(keys=[],dx=0,dy=0)=>({key:k=>+keys.includes(k),dx,dy,lift:0,pitch:0,roll:0,yaw:0})
const run=(s,t,keys=[],hz=120)=>{
 const c=hand(keys)
 for(let n=0;n<Math.round(t*hz);n++)s.step(1/hz,c)
}
const kmh=s=>s.vel.length()*3.6/s.speedFactor

test('all 49 cruise and 29 populated camera tables are sampled by flight, including reverse and shoulder inputs',()=>{
 // Intercept the first point read, not module initialisation or table lookup.
 const tables={...data.curves,...data.camera},seen=new Set(),undo=[]
 try{
  for(const [name,rows] of Object.entries(tables)){
   const first=rows[0]
   Object.defineProperty(rows,0,{configurable:true,get(){seen.add(name);return first}})
   undo.push(()=>Object.defineProperty(rows,0,{value:first,writable:true,configurable:true}))
  }
  const s=jet({motionCurve:'recorded',axis:'mixed',zoomMode:'hold'}),camera=new PerspectiveCamera()
  assert(fullCruise16(s))
  for(let i=0;i<300;i++){
   if(i===160)s.setPilot(true)
   const controls=i<65?['KeyQ','KeyA','ArrowDown','ShiftLeft']:i<135?['KeyE','KeyD','ArrowUp','Zoom']:[]
   s.step(1/120,hand(controls,i%60-30,i%18-9))
   const view=cameraView(s)
   camera.quaternion.copy(view.rot)
   boostShake(s,camera)
   assert(Number.isFinite(view.offset+view.offsetX+view.cam.length()+camera.position.length()))
  }
  assert.deepEqual(Object.keys(tables).filter(n=>!seen.has(n)),[])
  assert.equal(seen.size,78)
 }finally{for(const fn of undo)fn()}
})

test('RPM spools independently from boost, preserves level trim, handles braking and resets on spawn',()=>{
 const s=jet()
 run(s,1)
 near(s.jetEngine.rpm,5000);near(kmh(s),320.4)
 run(s,.25,['ShiftLeft'])
 near(s.jetEngine.rpm,6500);near(s.jetEngine.power,.3);assert(s.boost)
 run(s,1,['ShiftLeft']);near(s.jetEngine.rpm,10000)
 run(s,.1);assert(!s.boost);near(s.jetEngine.rpm,9400)
 run(s,2,['KeyS']);near(s.jetEngine.rpm,2000,.5)
 s.spawn();near(s.jetEngine.rpm,5000);near(s.jetEngine.power,0)
 assert(!s.jetMotion.rig)
})

test('boost reaches the governed cap at every speed scale and control tick rate before overheat',()=>{
 for(const hz of [30,60,120,240])for(const flightSpeed of [50,100,150]){
  const s=jet({flightSpeed})
  run(s,2.8,['ShiftLeft'],hz);assert(kmh(s)>420&&kmh(s)<450)
  run(s,.4,['ShiftLeft'],hz);near(kmh(s),450)
  run(s,1.8,['ShiftLeft'],hz);assert(s.boostHot&&!s.boost)
  run(s,4,[],hz);assert(!s.boostHot&&kmh(s)<350)
 }
})

test('attitude reduces vertical support, and the signed normal-slip curve differs from lateral damping',()=>{
 near(liftRatio16(320,1,0),1)
 near(liftRatio16(320,0,0),.9);near(liftRatio16(320,-1,0),.7)
 near(liftRatio16(320,0,1),0);near(liftRatio16(320,0,-1),0)
 near(liftRatio16(100,1,0),0)
 const a=jet(),b=jet(),c=jet()
 a.vel.x=3;b.vel.y=3;c.vel.y=-3
 for(const s of [a,b,c])s.fly(.1,hand())
 assert(a.vel.x<3&&a.vel.x>b.vel.y&&b.vel.y>0)
 assert(c.vel.y<0&&Math.abs(c.vel.y)>b.vel.y)
 for(const s of [a,b,c]){run(s,2);near(s.vel.x,0,.001);near(s.vel.y,0,.001)}
})

test('a climb sheds speed, a dive adds it and neither changes the normalised level-flight governor',()=>{
 const speed=p=>{
  const s=jet()
  s.pitch=p;s.vel.set(0,89*Math.sin(p),-89*Math.cos(p))
  run(s,1)
  const v=kmh(s)
  s.pitch=0
  run(s,4,['KeyW']);near(kmh(s),350)
  return v
 }
 assert(speed(.45)<speed(0)&&speed(0)<speed(-.45))
})

test('four unboosted loops cross the poles continuously without a stall, altitude reset or frame-rate drift',()=>{
 const floor=[]
 for(const hz of [30,60,120,240]){
  const s=jet(),c=hand(['ArrowDown'])
  let min=Infinity,sweep=0,prev=cameraView(s)
  for(let i=0;i<34*hz&&sweep<8*Math.PI;i++){
   s.step(1/hz,c)
   const next=cameraView(s)
   assert(!s.death&&!s.lowSpeed&&!s.returnHeading)
   assert(prev.rot.angleTo(next.rot)<1.2/hz&&prev.cam.distanceTo(next.cam)<155/hz)
   sweep+=s.appliedPitch/hz;min=Math.min(min,kmh(s));prev=next
  }
  assert(sweep>=8*Math.PI&&min>250&&min<275)
  floor.push(min)
 }
 assert(Math.max(...floor)-Math.min(...floor)<.5)
})

test('banked seat and shoulder keep the same sight ray, the HUD projects onto it and drawing is idempotent',()=>{
 const s=jet({zoomMode:'hold'}),cam=new PerspectiveCamera(65,16/9,.1,2000)
 run(s,.55,['KeyE','KeyD','ArrowDown'])
 const before=s.vel.clone()
 for(const pilot of [false,true]){
  s.setPilot(pilot)
  for(const zoom of [0,.5,1]){
   s.zoom=zoom
   const look=aim(s),view=cameraView(s)
   assert.deepEqual(view,cameraView(s))
   cam.position.copy(view.cam);cam.quaternion.copy(view.rot)
   cam.fov=view.fov??65
   cam.setViewOffset(cam.aspect,1,-view.offsetX,view.offset,cam.aspect,1)
   cam.updateMatrixWorld()
   const ray=new Vector3(0,0,-1).applyQuaternion(view.rot)
   near(ray.distanceTo(look.dir),0)
   const screen=look.cam.clone().addScaledVector(look.dir,300).project(cam)
   near(screen.x,2*look.offsetX/cam.aspect);near(screen.y,2*look.offset)
  }
 }
 assert(before.equals(s.vel))
})

test('the two legacy responses retain their own dynamics, and toggling hover clears RPM without clearing heat',()=>{
 for(const cruise16 of [false,'v214',true]){
  const s=jet({cruise16})
  assert.equal(s.opt.cruise16,cruise16)
  assert.equal(fullCruise16(s),cruise16===true)
  run(s,1,['ShiftLeft'])
  if(cruise16==='v214')near(kmh(s),419,.6)
  assert.equal(!!s.jetEngine,cruise16===true)
  s.toggleMode();run(s,.1)
  assert(!s.jetEngine&&!s.boost&&s.boostHeat>0)
  run(s,1.6);assert(!s.jetMotion.rig)
  s.toggleMode();run(s,1.8)
  assert.equal(!!s.jetEngine,cruise16===true)
 }
})
