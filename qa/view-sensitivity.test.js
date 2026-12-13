import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults} from '../src/flight.js'
import {optionsFrom,Settings,selectFrame} from '../src/settings.js'
import {makeBindings} from '../src/bindings.js'

const axes=[
 ['pitch','pitch','ArrowUp',{dy:-2}],
 ['roll','bank','KeyE',{dx:2}],
 ['yaw','yaw','KeyD',{dx:2}]
]
const near=(a,b)=>assert(Math.abs(a-b)<1e-8,a+' ≠ '+b)
function measure(axis,angle,gesture,opt={},pilot=true,zoom=false){
 const s=new Flight(0,1,0,{...defaults,axis:axis==='yaw'?'yaw':'roll',level:0,...opt})
 s.pilot=pilot
 s.zoom=Number(zoom)
 const input={dx:0,dy:0,lift:0,pitch:0,roll:0,yaw:0,...gesture,
  key:k=>Number(k===gesture.code||(zoom&&k==='Zoom'))}
 for(let i=0;i<30;i++)s.step(1/120,input)
 return Math.abs(s[angle])
}
for(const [axis,angle,code,mouse] of axes){
 test(axis+' cockpit adjustment isolates one axis and view on mouse, keys and stick',()=>{
  const field=axis+'CockpitSens'
  const other=Object.fromEntries(axes.filter(([id])=>id!==axis).map(([id])=>[id+'CockpitSens',37]))
  for(const gesture of [mouse,{code},{[axis]:.5}]){
   const read=(opt,pilot=true)=>measure(axis,angle,gesture,opt,pilot)
   const base=read({})
   assert(base>0)
   near(read(other),base)
   near(read({[field]:57}),base*.57)
   near(read({[field]:150}),base*1.5)
   near(read({[field]:57},false),base)
   near(read({[field]:undefined}),base)
  }
 })
}

test('cockpit adjustments compose with the existing mouse-only multipliers',()=>{
 const rates={pitchCockpitSens:57,pitchSens:90,firstSens:70,zoomSens:40}
 for(const gesture of [{dy:-2},{code:'ArrowUp'},{pitch:.5}]){
  const base=measure('pitch','pitch',gesture)
  const result=measure('pitch','pitch',gesture,rates,true,true)
  near(result,base*.9*.57*(gesture.dy ? .7*.4 : 1))
 }
})

test('old profiles default to 100 percent and cockpit adjustments follow the selected aircraft',()=>{
 const opt=optionsFrom({rollSens:130,pitchCockpitSens:-1,yawCockpitSens:'90',rollCockpitSens:251})
 const profiles={}
 const read=()=>axes.map(([id])=>opt[id+'CockpitSens'])
 assert.deepEqual(read(),[100,100,100])
 opt.pitchCockpitSens=57;opt.yawCockpitSens=57
 selectFrame(opt,profiles,'heavy')
 assert.deepEqual(read(),[100,100,100])
 opt.rollCockpitSens=150
 selectFrame(opt,profiles,'scout')
 assert.deepEqual(read(),[57,100,57])
 assert.equal(opt.rollSens,130)
 selectFrame(opt,JSON.parse(JSON.stringify(profiles)),'heavy')
 assert.deepEqual(read(),[100,150,100])
})

test('settings apply each cockpit adjustment before capping the displayed rates',()=>{
 const opt=optionsFrom({rollSens:250,rollCockpitSens:50})
 const view=new Settings(null,opt,makeBindings(),()=>true)
 view.tab='sensitivity'
 const html=view.html(true)
 for(const [axis] of axes)assert(html.includes('id="'+axis+'CockpitSens"'))
 assert.match(html,/184°\/s<\/span>　153°\/s/)
})
