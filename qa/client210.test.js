import test from 'node:test'
import assert from 'node:assert/strict'
import {Box3,Vector3} from 'three'
import {Flight,aim,vec} from '../src/flight.js'
import {pilotOptions,selectFrame} from '../src/settings.js'
import {setFeel,feelFields} from '../src/feel.js'
import {shotProfile,incomingFor,showsAlert} from '../src/tuning.js'
import {makeMagazine,takeRound,advanceMagazine,retimeMagazine} from '../src/magazine.js'
import {weapons,curves,dropAt,flightTime,distanceAt,turnRate} from '../src/client210.js'
import {instanceFor} from '../src/local-model.js'
import {cabinActive} from '../src/f35n.js'
import {queueWave,advanceWave,touchesHull} from '../src/arcade.js'
import {available} from '../src/magazine.js'
import {groundCard,advanceStage} from '../src/stage.js'
import {alertList} from '../src/alert-state.js'
import {exercise} from '../src/exercise.js'
const tick=1/120
const idle={key:k=>+(k==='Space'),dx:0,dy:0,pitch:0,roll:0,lift:0,yaw:0}
const near=(x,y,tol=1e-6)=>assert(Math.abs(x-y)<tol,x+' vs '+y)
const plane=(airframe='scout',options={},mode=0)=>new Flight(mode,1,0,{...pilotOptions({airframe,duration:0,...options}),exercise:options.exercise})
const run=(s,t)=>{for(let i=0;i<Math.round(t/tick);i++)s.step(tick,idle)}
const shot=(airframe,id)=>shotProfile(0,pilotOptions({airframe}),[id])
const flat=()=>1

test('2.1 is the player default and the former airframe/weapon tables remain selectable',()=>{
 const opt=pilotOptions({yawSens:153,airframe:'jet',modelDetail:'low'})
 assert(opt.data210)
 const prev=pilotOptions({...opt,data210:false})
 assert(!prev.data210)
 assert.equal(shotProfile(0,prev,['cannon30']).speed,590)
 assert.equal(shotProfile(0,opt,['cannon30']).speed,750)
 assert.equal(opt.yawSens,153)
 const saved={}
 setFeel(opt,'airMissile','lockDistance',350)
 const again=pilotOptions(JSON.parse(JSON.stringify(opt)))
 assert.equal(shotProfile(1,again,['cannon25','airMissile']).lock,350)
 setFeel(again,'airMissile')
 assert.equal(feelFields(again,'airMissile').at(-1).value,450)
 selectFrame(again,saved,'heavy')
 assert.equal(feelFields(again,'airMissile').at(-1).value,350)
 assert(again.data210)
 selectFrame(again,saved,'jet')
 assert.equal(again.yawSens,153)
})
test('MP record to bullet mapping has 23 distinct entries and every selected player loadout has data',()=>{
 assert.equal(Object.keys(weapons).length,23)
 assert.equal(new Set(Object.values(weapons).map(x=>x.rec)).size,23)
 for(const [frame,id,bullet,speed,range,interval,capacity,seconds] of [
  ['scout','mg762',1846,1000,1000,.05,84,3],['scout','cannon20',1852,500,500,.17,25,3],
  ['scout','infantry',1848,300,400,.325,10,2.7],['scout','ground',1849,200,1000,1,2,15],
  ['heavy','vehicle',1832,500,700,.475,10,2.2],['heavy','wire',1867,100,1000,2,2,20],
  ['heavy','airMissile',1842,200,1000,1,2,10],['jet','airMissile',1868,250,1000,1,2,12],
  ['jet','cannon25',1861,1000,1000,.05,65,3],['jet','cannon30',1862,750,900,.1,32,3],
  ['jet','jetRadar',1859,180,1000,3,2,12],['jet','rocket70',1860,500,700,.225,16,1.8]
 ]){
  const p=shot(frame,id),m=makeMagazine(id,pilotOptions({airframe:frame}))
  assert.deepEqual([p.row.bullet,p.speed,p.range,p.interval,m.capacity??m.burst,m.reloadTime??m.coolTime],
   [bullet,speed,range,interval,capacity,seconds],id)
 }
 assert.equal(shot('scout','ground').lock,315)
 assert.equal(shot('heavy','wire').lock,0)
 assert.equal(shot('jet','jetRadar').lock,0)
 assert.equal(plane('transport').magazines.length,0)
})
test('wire remains reacquirable and travels 1000 m of curved path in 10 seconds at default speed',()=>{
 const s=plane('heavy')
 s.targets=[];s.floor=flat;s.setSlot(1);s.fire()
 const o=s.pulses[0],from=o.pos.clone()
 for(let i=0;i<1200;i++){
  if(i===180)s.setSlot(0)
  if(i===360)s.setSlot(1)
  s.yaw=i*.00047
  s.advanceShots(tick)
  if(i===1198)assert.equal(s.pulses.length,1)
 }
 assert.equal(s.pulses.length,0)
 assert.equal(o.course.reason,'到达射程');near(o.travel,1000);near(o.time,10)
 assert(from.distanceTo(o.pos)<998)
})
test('launch ramp, flat section and drop calculation agree across simulation rates',()=>{
 for(const id of ['ground','airMissile','jetRadar']){
  const p=shot(id==='ground'?'scout':'jet',id)
  for(const metres of [1,10,50,100,300,800,1000])near(distanceAt(p,flightTime(p,metres)),metres)
 }
 const p=shot('jet','cannon30')
 near(dropAt(p,250),0);near(dropAt(p,625),1.25)
 for(const hz of [30,60,120,240]){
  const s=plane('jet');s.floor=flat;s.targets=[];s.fire()
  const o=s.pulses[0],start=o.pos.clone()
  for(let i=0;i<hz;i++)s.advanceShots(1/hz)
  near(o.travel,750)
  near(start.addScaledVector(o.dir,750).y-o.pos.y,dropAt(p,750))
  s.pulses=[];s.fired=0;s.loadout[1]='jetRadar';s.setSlot(1);s.fire()
  const radar=s.pulses[0]
  for(let i=0;i<hz;i++)s.advanceShots(1/hz)
  near(radar.travel,124.3)
 }
})
test('partial reload survives live adjustment and overheat has a distinct cooldown',()=>{
 const opt=pilotOptions({airframe:'heavy'}),m=makeMagazine('wire',opt)
 takeRound(m);advanceMagazine(m,5);takeRound(m)
 setFeel(opt,'wire','reload',200);retimeMagazine(m,opt)
 near(m.reload,7.5);advanceMagazine(m,7.5);assert.equal(m.rounds,1)
 advanceMagazine(m,10);assert.equal(m.rounds,2)
 const cannon=makeMagazine('cannon20',pilotOptions())
 for(let i=0;i<10;i++)takeRound(cannon)
 advanceMagazine(cannon,.9);near(cannon.heat,.2)
 for(let i=0;i<20;i++)takeRound(cannon)
 assert(cannon.hot);advanceMagazine(cannon,2.99);assert(!takeRound(cannon))
 advanceMagazine(cannon,.01);assert(takeRound(cannon))
})
test('pilot skill windows apply from activation, with the old windows on the comparison profile',()=>{
 for(const frame of ['scout','heavy','jet','transport']){
  const s=plane(frame);s.energy=20;s.time=5
  assert(s.special()&&s.repair())
  assert.deepEqual([s.phase,s.cool,s.repairLeft,s.repairCool],[7,25,5,20])
 }
 const s=plane();s.energy=20;s.time=5;s.special();s.repair()
 run(s,1);near(s.energy,27)
 run(s,4);near(s.energy,55);near(s.phase,2)
 run(s,2);assert(!s.lockProtected);near(s.cool,18)
 run(s,18);assert(s.special())
 const old=plane('heavy',{data210:false});old.energy=50;old.special();old.repair()
 assert.deepEqual([old.phase,old.cool,old.repairLeft,old.repairCool],[5,30,2,20])
})
test('source-specific wave limits, target overrides and real vehicle ammo clocks',()=>{
 const s=plane(),card=(id,frame)=>incomingFor(s.opt,id,frame)
 assert.deepEqual([1,2,3,4,5,6,7,8,9].map(id=>card(id).speed),[120,180,200,50,150,130,40,180,200])
 assert.equal(card(9,'jet').lock,450);assert.equal(card(9,'heavy').lock,350)
 near(turnRate(card(9,'jet').row,'transport'),2*Math.PI/3)
 const aa={},radar=card(5)
 for(let i=0;i<4;i++){s.time=i*1.5;assert(available(s,aa,radar,true))}
 s.time=14.99;assert(!available(s,aa,radar))
 s.time=15;assert(available(s,aa,radar,true))
 assert(available(s,{},radar))
 assert.equal(card(3).gap,1)
 assert.equal(card(1).row.detect,800);assert.equal(card(1).range,1000)
})
test('actual patrol uses the jet launcher beyond the heavy lock range',()=>{
 const s=plane('jet',{exercise:exercise([9])},2)
 s.time=8;s.pos.set(0,450,0);s.floor=flat
 for(const a of s.airPatrol){a.pos.set(0,450,400);a.pitch=a.bank=a.yaw=0}
 assert(queueWave(s,9,0))
 const o=s.threats[0];assert.equal(o.source.airframe,'jet')
 assert.equal(o.spec.row.rec,18120000054)
 advanceWave(s,.1);near(o.traveled,10)
 advanceWave(s,.4);near(o.traveled,66)
 assert(s.special());assert(o.diverted);assert.deepEqual(alertList(s),[])
 advanceWave(s,.1);const straight=o.dir.clone()
 advanceWave(s,.2);near(o.dir.distanceTo(straight),0)
 assert(!queueWave(s,9,1))
})
test('AA pair spends both rounds independently, with a full second between releases',()=>{
 const s=plane('heavy',{exercise:exercise([3])},2)
 s.floor=flat;s.time=6;s.pos.set(0,150,0)
 const a=s.aa[0];a.pos.set(0,5,-250);s.aa[1].respawn=20
 assert(queueWave(s,3,0))
 const [left,right]=s.threats
 for(let i=0;i<121;i++){s.time+=tick;advanceWave(s,tick)}
 assert(left.started&&right.started)
 near(left.age-right.age,1,1/119)
 assert.equal(a.missileRacks[18120000007].mag.rounds,0)
 assert(!queueWave(s,3,1))
})
test('radar is silent and straight outside 100m, heat immediately removes the close warning',()=>{
 const s=plane('scout',{exercise:exercise([5])},2)
 s.floor=flat;s.time=6;s.pos.set(0,100,0);s.aa[0].pos.set(0,5,-200);s.aa[1].respawn=20
 assert(queueWave(s,5,0))
 const o=s.threats[0]
 advanceWave(s,.6);assert(!showsAlert(o));assert(!o.radarCue)
 for(let i=0;i<240&&!o.radarCue;i++)advanceWave(s,tick)
 assert(o.radarCue&&showsAlert(o));assert(o.pos.distanceTo(s.pos)<=100.01)
 s.special();assert(!showsAlert(o)&&o.diverted)
})
test('AA 30mm, road actor intervals and cooldowns are independent of the secondary launcher',()=>{
 const s=plane('scout',{exercise:exercise(['aa'])},2)
 s.floor=flat;s.time=6;s.pos.set(0,150,0);s.aaTime=0
 const a=s.aa[0];a.pos.set(0,5,-880);s.aa[1].pos.set(0,0,1600)
 assert.deepEqual(['aa','tank','hauler','lightTank','runner'].map(id=>groundCard(id,s.opt).beat),[.17,3.1,.4,3.2,.17])
 s.damagePlayer=()=>{}
 for(let i=0;i<580;i++)advanceStage(s,tick)
 assert(a.sceneTurn.mag.hot);near(a.sceneTurn.mag.coolTime,4)
 assert.equal(a.sceneTurn.mag.burst,29)
 assert.equal(a.missileRacks,undefined)
})
test('rotor supplement is scoped to recorded MH6/AH64 and chase framing, never the seat or transport',()=>{
 assert.equal(Object.keys(curves).length,13)
 assert.equal(Object.values(curves).flat().length,46)
 for(const frame of ['scout','heavy','transport','jet']){
  const a=plane(frame),b=plane(frame,{data210:false})
  a.pitch=b.pitch=.48
  const rotor=['scout','heavy'].includes(frame)
  assert.equal(aim(a).cam.distanceTo(aim(b).cam)>1,rotor)
  a.setPilot(true);b.setPilot(true)
  near(aim(a).cam.distanceTo(aim(b).cam),0)
 }
})
test('converted exterior has independent nozzle and control surfaces, a fitted hitbox, and optional cockpit',()=>{
 const s=plane('jet'),a=instanceFor('jet',s.opt),b=instanceFor('jet',s.opt)
 assert.equal(a.group.userData.asset,'F35N')
 const dim=new Box3().setFromObject(a.group).getSize(new Vector3())
 assert(dim.x>10.7&&dim.x<10.9&&dim.z>15.6&&dim.z<16)
 a.animate({appliedPitch:.62,appliedRoll:1,time:2,vtolBlend:1})
 assert.notEqual(a.group.getObjectByName('control9').rotation.x,b.group.getObjectByName('control9').rotation.x)
 near(a.group.getObjectByName('exhaust').rotation.x,Math.PI/2)
 s.setPilot(true);assert(cabinActive(s));s.opt.cockpit=false;assert(!cabinActive(s))
 for(const [x,hit] of [[5.1,true],[6,false]]){
  assert.equal(touchesHull(s,s.pos.clone().add(vec(x,1,2.8)),s.pos.clone().add(vec(x,-1,2.8))),hit)
 }
})

test('all nine exercise cards have a source, sweep visible space and eventually terminate',()=>{
 for(let type=1;type<=9;type++){
  const s=plane('scout',{exercise:exercise([type])},2)
  s.time=7;s.field={ground:flat};s.pos.set(0,135,0);s.vel.set(0,0,0);s.floor=flat
  s.aa[0].pos.set(0,4,220);s.aa[1].respawn=50
  for(const a of s.lasers)a.pos.set(40,2,180)
  for(const a of s.airPatrol){a.pos.set(0,145,300);a.pitch=a.bank=a.yaw=0}
  s.damagePlayer=()=>{}
  assert(queueWave(s,type,.5,flat),String(type))
  const wave=s.threats.slice()
  for(let i=0;i<3200&&s.threats.length;i++){
   s.time+=tick;advanceWave(s,tick,flat)
   for(const o of wave)assert(Number.isFinite(o.traveled+o.pos.length())&&o.traveled<=1000+1e-6)
  }
  assert(!s.threats.length)
  for(const o of wave)assert(o.started&&o.source&&o.traveled>=100,String(type))
 }
})
test('a miss clears its alert then keeps the full path, even if the source is removed',()=>{
 const s=plane('heavy',{exercise:exercise([1])},2)
 s.time=7;s.field={ground:flat};s.floor=flat;s.pos.set(0,170,0)
 assert(queueWave(s,1,0,flat));advanceWave(s,.1,flat)
 const o=s.threats[0];o.source.respawn=12
 near(o.traveled,7)
 o.passed=true;s.pos.x+=2000
 for(let i=0;i<43;i++)advanceWave(s,tick,flat)
 assert(!showsAlert(o));assert(s.threats.includes(o))
 for(let i=0;i<1100&&s.threats.length;i++)advanceWave(s,tick,flat)
 assert(!s.threats.length);near(o.traveled,1000)
})
test('if the near AA is reloading another visible vehicle can still start a pair',()=>{
 const s=plane('scout',{exercise:exercise([3])},2)
 s.time=7;s.floor=flat;s.pos.set(0,150,0)
 const [a,b]=s.aa
 a.pos.set(0,4,245);b.pos.set(0,4,-340)
 assert(available(s,a,incomingFor(s.opt,3),true))
 assert(queueWave(s,3,1,flat))
 assert(s.threats.every(o=>o.source===b))
 s.special();assert.equal(s.threats.length,0)
 assert.equal(b.missileRacks[18120000007].mag.rounds,2)
})
