import {test} from 'node:test'
import assert from 'node:assert/strict'
import {Scene,Vector3} from 'three'
import {Flight,defaults} from '../src/flight.js'
import {optionsFrom,quickPanel} from '../src/settings.js'
import {setFeel} from '../src/feel.js'
import {advanceStage,cards} from '../src/stage.js'
import {makeMagazine,takeRound,advanceMagazine} from '../src/magazine.js'
import {incomingModels,playerStyles,projectilePool} from '../src/trail-styles.js'
import {flightEffect} from '../src/flight-fx.js'

const idle={key:()=>0,yaw:0,pitch:0,roll:0,dx:0,dy:0,lift:0}
const near=(a,b)=>assert(Math.abs(a-b)<1e-7,a+' differs from '+b)
test('the two stationary AA units have independent heat, distance timing, interrupted cooling and reset',()=>{
 const s=new Flight(2,1,0,{...defaults,aaAccuracy:0})
 s.aaTime=0;s.roadTime=Infinity
 const [a,b]=s.aa
 s.pos.copy(a.pos);s.pos.x+=400
 b.respawn=3
 const move=n=>{for(let i=0;i<n;i++)advanceStage(s,.01)}
 move(1)
 near(s.effects[0].duration,.5)
 assert.equal(cards.aa.speed,800)
 near(a.sceneTurn.mag.heat,1/cards.aa.burst)
 s.blocked=()=>true
 move(65);assert(a.sceneTurn.mag.heat<1/cards.aa.burst)
 move(240)
 s.blocked=()=>false
 move(120)
 assert(!a.sceneTurn.mag.hot&&a.sceneTurn.mag.heat>4/cards.aa.burst)
 for(let i=0;i<450&&!a.sceneTurn.mag.hot;i++)move(1)
 assert(a.sceneTurn.mag.hot)
 assert.notEqual(a.sceneTurn.mag,b.sceneTurn?.mag)
 const clock=a.sceneTurn.mag.heat*cards.aa.coolTime
 move(150)
 assert(!s.effects.some(o=>o.source===a))
 near(a.sceneTurn.mag.heat*cards.aa.coolTime,clock-1.5)
 move(Math.round((clock-1.5)*100))
 assert(!a.sceneTurn.mag.hot)
 near(a.sceneTurn.mag.heat,1/cards.aa.burst)
 s.reset()
 assert.equal(a.sceneTurn,null)
})
test('changing one item in a running round preserves elapsed reload and prior shot settings',()=>{
 const opt=optionsFrom({airframe:'heavy'})
 const s=new Flight(0,1,0,opt)
 assert.deepEqual([s.profile.range,s.profile.speed],[725,500])
 s.fire()
 const old=s.pulses[0]
 const [mag]=s.magazines
 advanceMagazine(mag,.25)
 for(const [axis,value] of [['speed',120],['drop',0],['rate',150],['reload',200]])setFeel(opt,'vehicle',axis,value)
 s.applyTuning()
 near(s.profile.interval,.22)
 assert.deepEqual([s.profile.speed,s.profile.drop],[600,0])
 assert.equal(old.p.speed,500)
 near(mag.reload,.375)
 assert.equal(mag.rounds,9)
 advanceMagazine(mag,.375)
 assert.equal(mag.rounds,10)
 assert.equal(s.magazines[1].reloadTime,30)
})
test('the fastest allowed rate works across the old 90 ms input gate and cooling has its own control',()=>{
 const opt=optionsFrom({})
 setFeel(opt,'mg762','rate',200)
 setFeel(opt,'mg762','cooling',200)
 const s=new Flight(0,1,0,opt)
 const hold={...idle,key:k=>Number(k==='Fire')}
 for(let i=0;i<120;i++)s.step(1/120,hold)
 assert(s.shots>=17)
 const m=makeMagazine('mg762',opt)
 for(let i=0;i<34;i++)takeRound(m)
 assert(m.hot)
 advanceMagazine(m,1.3)
 assert(!m.hot)
 assert.equal(m.heat,0)
})
test('horizontal control affects all four frames and never changes the global craft templates',()=>{
 for(const airframe of ['scout','heavy','jet','transport']){
  function speed(flightSpeed){
   const s=new Flight(0,1,0,optionsFrom({airframe,flightSpeed,level:0}))
   if(airframe==='transport')s.toggleMode()
   if(!s.frame.vtol)s.pitch=-.3
   for(let i=0;i<360;i++)s.step(1/120,idle)
   return Math.hypot(s.vel.z,s.vel.x)
  }
  assert(speed(130)>speed(100)&&speed(100)>speed(75),airframe)
  assert.doesNotMatch(quickPanel(optionsFrom({airframe}),false),/feel-/)
 }
})
test('stored tuning bounds reject mismatched magazine modes, invalid numbers and stale values',()=>{
 const opt=optionsFrom({flightSpeed:0,feel:{scout:{mg762:{reload:200,rate:0,cooling:500},ground:{rate:120,reload:175,cooling:150}}}})
 assert.equal(opt.flightSpeed,100)
 assert.deepEqual(opt.feel.scout,{ground:{speed:100,drop:100,rate:120,reload:175}})
})
test('gold, white vapour and flame are mutually exclusive and pooled effects retire between waves',()=>{
 const scene=new Scene(),pool=projectilePool(scene)
 const pos=new Vector3(),dir=new Vector3(1,0,0),cam=new Vector3(0,0,130)
 const view=()=>scene.children.filter(o=>o.visible)
 const sample=style=>{
  const object={}
  for(let i=0;i<5;i++){
   pos.x=i
   pool.paint(style,pos,dir,130,60,cam,object,i*.025)
   pool.finish()
  }
 }
 for(const style of [incomingModels.drift,incomingModels.rush,incomingModels.pair,incomingModels.loft,incomingModels.drop,incomingModels.chase,playerStyles.airMissile,playerStyles.ground]){
  assert.equal(flightEffect(style),'point')
  sample(style)
  assert.equal(view().filter(o=>o.isSprite).length,1)
 }
 for(const style of [incomingModels.low,incomingModels.banked,playerStyles.jetRadar]){
  sample(style)
  assert.equal(flightEffect(style),'smoke')
  assert(!view().some(o=>o.isSprite))
  const ribbon=view().find(o=>o.material.transparent)
  assert(ribbon.geometry.attributes.color.getW(2)>.8)
 }
 for(const style of [incomingModels.float,playerStyles.wire]){
  sample(style)
  assert.equal(flightEffect(style),'fire')
  assert(!view().some(o=>o.isSprite))
  assert.equal(view().length,2)
  const tail=view().find(o=>o.name.includes('flame'))
  assert(tail.position.x<pos.x)
 }
 pool.finish()
 assert(!view().length)
})
