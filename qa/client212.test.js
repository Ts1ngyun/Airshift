import art from '../assets/seats213.json' with {type:'json'}
import test from 'node:test'
import assert from 'node:assert/strict'
import {PerspectiveCamera,Mesh,MeshBasicMaterial,DoubleSide,Raycaster,Vector2} from 'three'
import {Flight,aim,shotLine,vec} from '../src/flight.js'
import {pilotOptions,selectFrame} from '../src/settings.js'
import {enhanced,hitData,hitParts,lensFov,lensGain,warning,glintVisible,station,threat,checkScore} from '../src/client212.js'
import {skillsFor} from '../src/client210.js'
import {hitMotion} from '../src/camera212.js'
import {updateSupply} from '../src/supply.js'
import {waveCost,groundCost,scoreFor} from '../src/scoring.js'
import {shotProfile,pointsFor,racks} from '../src/tuning.js'
import {alertList} from '../src/alert-state.js'
import {drawWarningRing} from '../src/warning-ring.js'
import {positionEye,rotorCabinActive} from '../src/rotor-cabin.js'
import {geometry} from '../src/viewer-fleet.js'
import data from '../assets/motion/client212.json' with {type:'json'}
import cabins from '../assets/cabins.json' with {type:'json'}

const make=(airframe='scout',options={})=>new Flight(2,1,0,pilotOptions({airframe,duration:0,...options}))
const near=(a,b)=>assert(Math.abs(a-b)<1e-6,a+' vs '+b)
const input={key:k=>+(k==='KeyQ'||k==='KeyD'||k==='ArrowUp'),dx:0,dy:0,pitch:0,yaw:0,roll:0,lift:0}

test('2.1.2 keeps the original switch, binds optical tuning per seat and validates imported IDs',()=>{
 const opt=pilotOptions({airframe:'scout',zoomTable:2,opticalZoom:4,mapRule:601})
 assert(enhanced(opt));assert(!enhanced({...opt,data210:false}))
 const profiles={}
 selectFrame(opt,profiles,'heavy')
 assert.equal(opt.opticalZoom,2);assert.equal(opt.zoomTable,1)
 assert.equal(opt.mapRule,601)
 selectFrame(opt,profiles,'scout')
 assert.equal(opt.opticalZoom,4);assert.equal(opt.zoomTable,2)
 assert.equal(pilotOptions({mapRule:-2}).mapRule,0)
 assert.equal(pilotOptions({zoomTable:9}).zoomTable,1)
 const s=make('jet',{opticalZoom:5})
 s.zoom=1
 near(lensFov(s),s.opt.fov*.51)
 s.setPilot(true);s.zoom=1
 near(Math.tan(lensFov(s)*Math.PI/360),Math.tan(s.opt.fov*Math.PI/360)/5)
 assert(lensGain(s)<.6)
 s.opt.zoomTable=2
 assert(lensGain(s)>1)
 s.rear=true
 near(lensFov(s),s.opt.fov)
})
test('19 skill overrides are explicit, independent of terrain and disabled on the baseline',()=>{
 assert.equal(Object.keys(data.maps).length,19)
 for(const [id,rule] of Object.entries(data.maps)){
  const s=make('heavy',{mapRule:+id})
  const base=skillsFor({...s.opt,data212:false})
  assert.deepEqual(base,{flare:{seconds:7,cooldown:25},repair:{seconds:5,cooldown:20}})
  assert.deepEqual(skillsFor(s.opt),{...base,...rule})
  assert(s.special())
  assert.equal(s.phase,rule.flare?10:7);assert.equal(s.cool,rule.flare?40:25)
  s.energy=50;s.repair()
  assert.equal(s.repairLeft,rule.repair?12:5)
 }
})
test('air station is a 40 m half-extent box and 0.5 s dwell with one shared 30 s clock',()=>{
 const s=make(),a=s.supplySites[0],b=s.supplySites[1]
 assert.equal(station.hint,50)
 s.pos.copy(a).add(vec(40.01,0,0));updateSupply(s,1)
 assert.equal(s.supplySite,null)
 s.pos.copy(a).add(vec(40,40,40));updateSupply(s,.49)
 assert(!s.supplyReady);updateSupply(s,.01)
 assert(s.supplyReady);near(s.supplyCool,30)
 s.pos.copy(b);updateSupply(s,.6)
 assert(!s.supplyReady);near(s.supplyCool,29.4)
 s.opt.data212=false;s.pos.copy(a).add(vec(104,0,0));updateSupply(s,.01)
 assert.equal(s.supplySite,a)
})
test('threat points, check interval, 30 s wave and death cooldown have separate clocks',()=>{
 const s=make('heavy',{markDelay:-1})
 assert.equal(Object.keys(threat.coverage).length,63)
 s.time=45;s.score=7999
 assert(!checkScore(s));assert.equal(s.nextMarkAt,90)
 s.score=8000;s.time=89
 s.updateThreats(.01);assert.equal(s.markedLeft,0)
 s.time=90;s.updateThreats(.01);assert.equal(s.markedLeft,30)
 s.crash();s.returnToBattle()
 assert.equal(s.nextMarkAt,150)
 assert(!checkScore(s))
})
test('23 linked damage records retain zeroes and independently calibrated air totals',()=>{
 const opt=pilotOptions()
 assert.equal(Object.keys(data.damage).length,23)
 assert.equal(Object.values(data.damage).filter(d=>!d.residual.air).length,7)
 assert.equal(Object.values(data.damage).filter(d=>d.prediction===1004).length,7)
 assert.deepEqual(hitParts(hitData(opt,'wire'),'air'),{direct:100,residual:20,total:120})
 assert.deepEqual(hitParts(hitData(opt,'stinger'),'air'),{direct:55,residual:10,total:65})
 for(const [airframe,slots] of Object.entries(racks)){
  const s=make(airframe),old={...s,opt:{...s.opt,data212:false}}
  for(let type=1;type<=9;type++)near(waveCost(s,{type}),waveCost(old,{type}))
  for(const kind of ['aa','hauler','lightTank','tank','runner'])near(groundCost(s,{kind}),groundCost(old,{kind}))
  for(const id of slots.flat()){
   const shot=shotProfile(0,s.opt,[id])
   assert(shot.hit)
   for(const t of s.targets)near(pointsFor(shot,t),scoreFor(id,t))
  }
 }
})
test('a linked laser glints within the reflected cone, flares remove text and cues',()=>{
 const s=make()
 s.time=7
 const unit=s.lasers[0]
 unit.linked=true;unit.respawn=0;unit.pos.copy(s.pos).add(vec(0,0,20))
 assert(glintVisible(s,unit,s.pos))
 assert(!glintVisible(s,unit,s.pos.clone().add(vec(20,0,0))))
 assert(s.special())
 assert(!glintVisible(s,unit,s.pos))
 assert.deepEqual(alertList(s),[])
})
test('B10 draws the urgent status, actual red and amber, with a scaled bottom anchor',()=>{
 const s=make(),noop=()=>{}
 const ctx=new Proxy({},{get:(o,p)=>o[p]??noop})
 assert.deepEqual(warning.colors,['#f4cf67','#dd302f','#dd302f'])
 for(const [stage,label] of [['pending','导弹锁定中'],['incoming','导弹来袭']]){
  const labels=[],colors=[]
  drawWarningRing(s,{ctx,w:1280,h:720,alerts:[{stage,label,object:{type:1},progress:.2,pos:vec(1,2,3)}],
   text:(t,x,y)=>labels.push([t,y]),rect:noop,circle:(x,y,r,c)=>colors.push(c)})
  assert.deepEqual(labels,[[label,504]])
  assert(colors.includes(warning.colors[stage==='pending'?0:2]))
 }
})
test('new hit shake decays on the simulation clock, never edits flight or aim',()=>{
 const s=make(),cam=new PerspectiveCamera()
 s.invulnerable=0;s.time=2;s.damagePlayer(10)
 const pose=aim(s);s.time+=.1
 hitMotion(s,cam)
 assert(cam.quaternion.w<1)
 assert.deepEqual(aim(s),pose)
 s.time+=.25;s.setPilot(true)
 const fresh=new PerspectiveCamera()
 hitMotion(s,fresh);assert.equal(fresh.quaternion.w,1)
 s.setPilot(false);hitMotion(s,fresh);assert(fresh.quaternion.w<1)
 s.time+=.16;const before=fresh.quaternion.clone()
 hitMotion(s,fresh);assert(fresh.quaternion.equals(before))
})
test('non-jet seat curves are tick-driven and preserve the cockpit firing ray under bank',()=>{
 for(const frame of ['scout','heavy','transport']){
  const s=make(frame),old=make(frame,{data212:false})
  for(const a of [s,old]){
   a.setPilot(true)
   for(let i=0;i<130;i++){a.time+=1/120;a.steer(1/120,input)}
  }
  assert(s.seatMotion&&Math.abs(s.seatMotion.dx)>0)
  assert(!old.seatMotion)
  assert.deepEqual(shotLine(s),shotLine(old))
  assert.deepEqual(aim(s).up,aim(old).up)
  const state=structuredClone(s.seatMotion)
  aim(s);aim(s);assert.deepEqual(s.seatMotion,state)
  for(const v of Object.values(s.seatMotion.rates))assert(Number.isFinite(v))
  assert.equal(rotorCabinActive(s),true)
  s.spawn();assert(!s.seatMotion)
 }
})
test('new cockpit meshes leave the centre sight clear across focus and pilot inertia',()=>{
 assert.equal(Object.keys(cabins.screens).length,11)
 const eye=new PerspectiveCamera(),ray=new Raycaster()
 for(const id of ['scout','transport','heavy']){
  const meshes=(id==='heavy'?art.heavy:cabins[id]).filter(p=>p.slot<=(id==='scout'?1:0)).map(p=>
   new Mesh(geometry(p),new MeshBasicMaterial({side:DoubleSide})))
  const s=make(id)
  s.setPilot(true);s.opt.follow=150
  for(const sign of [-1,0,1])for(const y of [-1,0,1])for(const zoom of [0,1]){
   s.zoom=zoom;s.seatMotion={dx:sign*.03,dy:y*.04,dz:.05*sign}
   positionEye(eye,s,{aspect:16/9,fov:lensFov(s)})
   eye.updateMatrixWorld()
   for(const x of [-.012,0,.012]){
    ray.setFromCamera(new Vector2(x,0),eye)
    assert.equal(ray.intersectObjects(meshes).length,0,id+' '+[sign,y,zoom,x])
   }
  }
 }
})
