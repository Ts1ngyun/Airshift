import assert from 'node:assert/strict'
import test from 'node:test'
import {actions,initialKeys,authorBindings,makeBindings,flightAction,presetKeys,windowsBindings,frameBindings,applyKeys,rebind,keyScheme} from '../src/bindings.js'
import {Settings,selectFrame,pilotOptions} from '../src/settings.js'
import {keyPanel} from '../src/key-panel.js'

test('new pilots start with PC pitch controls and legacy profiles keep their layout and never acquire author buttons on reload',()=>{
 for(const saved of [undefined,{},makeBindings()]){
  const b=initialKeys(saved)
  assert.equal(keyScheme(b),saved?'default':'pc213')
  for(const button of ['Mouse3','Mouse4','CapsLock'])assert.equal(flightAction(b,button,'jet'),'')
  assert.equal(flightAction(b,'ArrowUp','scout'),'ArrowUp')
  assert.equal(flightAction(b,'ArrowDown','jet'),'ArrowDown')
 }
 const legacy=authorBindings()
 assert.deepEqual(initialKeys(JSON.parse(JSON.stringify(legacy))),legacy)
 legacy.ArrowUp[1]='';legacy.Rear[1]=''
 assert.deepEqual(initialKeys(legacy),legacy)
})
test('Windows snapshot is opt-in even if an old custom layout matches it',()=>{
 for(const frame of ['jet','heavy','transport','scout']){
  const keys=windowsBindings(frame)
  const raw=JSON.parse(JSON.stringify(keys))
  assert.equal(keyScheme(initialKeys(raw)),'custom')
  const saved=initialKeys(raw,'windows')
  assert.equal(keyScheme(saved),'windows')
  assert.deepEqual(saved,keys)
  assert.equal(flightAction(saved,'Space',frame),frame==='jet'?'Space':'KeyW')
  assert.equal(flightAction(saved,'KeyF',frame),frame==='jet'?'':'Space')
  assert.equal(flightAction(saved,'ControlLeft',frame),frame==='jet'?'':'KeyS')
  assert.equal(flightAction(saved,'CapsLock',frame),'')
  assert.equal(flightAction(saved,'Mouse3',frame),'ArrowUp')
  assert.equal(flightAction(saved,'Mouse4',frame),'ArrowDown')
  const all=actions.flatMap(({id})=>saved[id]).filter(Boolean)
  assert.equal(all.length,new Set(all).size)
  const panel=keyPanel(pilotOptions({airframe:frame}),saved)
  assert(panel.includes('data-keyset="windows" aria-pressed="true"'))
  assert(!panel.includes('undefined'))
 }
})
test('switching frames and presets preserves keyboard edits and individual sensitivity and axes',()=>{
 const o=pilotOptions({airframe:'jet',firstSens:91,axis:'mixed'})
 const b=makeBindings()
 rebind(b,'KeyW',0,'KeyJ')
 const original=makeBindings(b)
 const store=new Settings(null,o,b,()=>true)
 store.profiles={}
 store.refresh=store.save=()=>{}
 store.personal=()=>original
 const plane=id=>{
  selectFrame(o,store.profiles,id)
  applyKeys(b,frameBindings(b,id))
 }
 plane('heavy');o.axis='roll';o.sensitivity=88
 store.chooseKeys('windows')
 assert.equal(o.axis,'yaw')
 assert.equal(flightAction(b,'Space','heavy'),'KeyW')
 plane('jet')
 assert.equal(o.axis,'roll')
 assert.equal(flightAction(b,'Space','jet'),'Space')
 assert.equal(o.firstSens,91)
 store.chooseKeys('windows')
 store.chooseKeys('author')
 assert.equal(o.axis,'mixed');assert.equal(o.firstSens,91)
 assert.equal(flightAction(b,'CapsLock','jet'),'Rear')
 plane('heavy');assert.equal(o.axis,'roll');assert.equal(o.sensitivity,88)
 assert.equal(flightAction(b,'Space','heavy'),'Space')
 store.chooseKeys('custom');assert.deepEqual(b,original)
 store.chooseKeys('default')
 assert.equal(keyScheme(b),'default');assert.equal(o.axis,'roll')
 assert.equal(presetKeys('bad','jet'),null)
})
test('lessons in a different aircraft get its mapping without changing the lobby',()=>{
 const jet=windowsBindings('jet')
 const scout=frameBindings(jet,'scout')
 assert.equal(scout.Space[0],'KeyF')
 assert.equal(jet.Space[0],'Space')
 assert.equal(frameBindings(scout,'jet').Space[0],'Space')
 assert.equal(frameBindings(authorBindings(),'jet').Rear[1],'CapsLock')
})
