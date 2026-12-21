import test from 'node:test'
import assert from 'node:assert/strict'
import {actions,makeBindings,lookup,isBindable,keyName,rebind} from '../src/bindings.js'
import {Settings} from '../src/settings.js'

function verify(bindings){
 const codes=new Set()
 for(const {id} of actions){
  const pair=bindings[id]
  assert.equal(pair.length,2)
  assert(isBindable(pair[0]))
  for(const code of pair){
   if(code==='')continue
   assert(isBindable(code))
   assert(!codes.has(code),'Duplicate physical code '+code)
   codes.add(code)
   assert.equal(lookup(bindings,code),id)
  }
 }
 assert.equal(lookup(bindings,''),'')
}
test('all default actions have distinct physical codes and their own copies',()=>{
 const b=makeBindings()
 assert.equal(actions.length,26)
 assert.equal(lookup(b,'KeyM'),'Map')
 assert.equal(lookup(b,'Mouse3'),'')
 assert.equal(lookup(b,'Mouse4'),'')
 verify(b)
 assert.deepEqual(b.KeyV,['KeyC',''])
 assert.deepEqual(b.Balance,['AltLeft','AltRight'])
 assert.deepEqual(b.Rear,['KeyV',''])
 assert.deepEqual(b.KeyQ,['KeyQ',''])
 assert.deepEqual(b.KeyE,['KeyE',''])
 assert.equal(lookup(b,'Mouse0'),'Fire')
 assert.equal(lookup(b,'Mouse1'),'Spot')
 assert.equal(lookup(b,'KeyT'),'Spot')
 assert.equal(lookup(b,'KeyL'),'Zoom')
 assert.equal(lookup(b,'Mouse2'),'Zoom')
 assert.equal(lookup(b,'ShiftRight'),'ShiftLeft')
 assert.equal(lookup(b,'Backspace'),'KeyR')
 assert.equal(lookup(b,'KeyX'),'Flare')
 assert.equal(lookup(b,'KeyG'),'Repair')
 assert.equal(lookup(b,'KeyR'),'')
 assert.equal(lookup(b,'KeyF'),'')
 b.KeyW[0]='KeyI'
 assert.equal(makeBindings().KeyW[0],'KeyW')
})
test('V becomes observation without stealing a user binding',()=>{
 const old={...makeBindings(),KeyV:['KeyC','KeyV'],Rear:['KeyB','']}
 assert.deepEqual(makeBindings(old),makeBindings())
 const custom={...old,KeyV:['KeyC',''],Spot:['Mouse1','KeyV']}
 assert.deepEqual(makeBindings(custom),custom)
})
test('upgrading preserves custom middle clicks, T and custom zoom slots',()=>{
 for(const slot of [0,1])for(const busy of [false,true]){
  const old=makeBindings()
  delete old.Spot
  old.Zoom[1]=''
  old.KeyV[slot]='Mouse1'
  if(busy)old.Fire[1]='KeyT'
  const b=makeBindings(old)
  verify(b)
  for(const [id,pair] of Object.entries(old))assert.deepEqual(b[id],pair)
  if(!busy)assert.equal(b.Spot[0],'KeyT')
  assert.deepEqual(makeBindings(b),b)
 }
})
test('ordinary keyboard and mouse codes are safe to display, reserved keys are rejected',()=>{
 for(const code of ['KeyB','AltLeft','AltRight','Digit7','ControlLeft','ShiftRight','Comma','ArrowUp','Backspace',
  'Numpad1','Mouse0','Mouse1','Mouse2','Mouse3','Mouse4']){
  assert(isBindable(code))
  assert.notEqual(keyName(code),'—')
 }
 for(const code of ['Escape','MetaLeft','Tab','F1','F5','F12','Enter',
  'Delete','BrowserBack','Mouse5','Ctrl+W','__proto__','toString','<svg>',null,{},['KeyA']]){
  assert(!isBindable(code))
  assert.equal(keyName(code),'—')
 }
})
test('primary, alternate and same-action swaps are reversible',()=>{
 const b=makeBindings({KeyQ:['KeyQ','ArrowLeft']})
 for(const [id,index,code] of [['KeyW',0,'KeyS'],['KeyQ',1,'KeyA'],['Fire',0,'Mouse2'],
   ['KeyV',0,'KeyV'],['KeyH',1,'Mouse4'],['Zoom',1,'Mouse4']]){
  assert(rebind(b,id,index,code).ok)
  verify(b)
  assert.equal(lookup(b,code),id)
 }
 assert.equal(b.KeyS[0],'KeyW')
 assert.equal(b.KeyA[0],'ArrowLeft')
 assert.deepEqual(b.KeyV,['KeyV',''])
 assert.deepEqual(b.Zoom,['Mouse0','Mouse4'])
 assert.deepEqual(b.KeyH,['KeyH','KeyL'])
 assert.deepEqual(makeBindings(JSON.parse(JSON.stringify(b))),b)
})
test('failed changes preserve every slot, clearing an alternate survives reload',()=>{
 const b=makeBindings()
 for(const args of [['KeyW',0,''],['KeyD',1,'KeyW'],['KeyW',1,'KeyW'],['KeyA',0,'MetaRight'],
   ['KeyQ',2,'KeyM'],['__proto__',0,'KeyM']]){
  const {ok,message}=rebind(b,...args)
  assert(!ok&&message)
  assert.deepEqual(b,makeBindings())
 }
 assert(rebind(b,'KeyQ',1,'ArrowLeft').ok)
 assert(rebind(b,'KeyQ',1,'').ok)
 assert.equal(lookup(b,'ArrowLeft'),'')
 assert.deepEqual(makeBindings(b),b)
})
test('partial or corrupted saved data cannot duplicate or remove primary bindings',()=>{
 for(const saved of [null,42,[],{KeyW:['KeyS','KeyD'],KeyQ:['KeyS','KeyD']},
  {Fire:['Escape','<script>'],KeyQ:[],KeyE:{0:'KeyI'},KeyR:null},
  {KeyA:['ArrowLeft','KeyV'],KeyQ:['KeyW','KeyC'],KeyP:'KeyZ'}]){
  const b=makeBindings(saved)
  verify(b)
  assert.deepEqual(makeBindings(b),b)
 }
})

test('adding rear view leaves both primary and alternate B bindings from v5.0 intact',()=>{
 for(const slot of [0,1]){
  const old=makeBindings()
  delete old.Balance
  delete old.Rear
  old.KeyR[slot]='KeyB'
  const next=makeBindings(old)
  verify(next)
  for(const [action,pair] of Object.entries(old))assert.deepEqual(next[action],pair)
  assert.deepEqual(makeBindings(next),next)
 }
})

function legacyBindings(){
 const saved=makeBindings()
 // Version 5.1 did not reserve the mouse side buttons for pitch.
 saved.ArrowUp[1]=saved.ArrowDown[1]=''
 delete saved.Flare
 delete saved.Repair
 saved.KeyR=['KeyR','']
 saved.KeyF=['KeyF','']
 return saved
}
test('v5.1 defaults upgrade once and a new explicit R survives reload',()=>{
 const old=legacyBindings(),next=makeBindings(old)
 assert.deepEqual(old,legacyBindings())
 assert.deepEqual(next,{...makeBindings(),ArrowUp:['ArrowUp',''],ArrowDown:['ArrowDown','']})
 assert(rebind(next,'KeyR',0,'KeyR').ok)
 assert(rebind(next,'Flare',0,'KeyF').ok)
 assert.deepEqual(makeBindings(next),next)
})
test('v5.1 custom reset and assistance bindings and both slots on X and G survive',()=>{
 for(const [x,g] of [[0,1],[1,0],[0,0],[1,1]]){
  const old=legacyBindings()
  old.KeyW[x]='KeyX'
  old.KeyP[g]='KeyG'
  old.KeyR=['Mouse3','KeyU']
  old.KeyF[1]='Mouse4'
  const next=makeBindings(old)
  verify(next)
  for(const [action,pair] of Object.entries(old)){
   if(action!=='KeyF')assert.deepEqual(next[action],pair)
  }
  assert.equal(next.Flare[1],'Mouse4')
  assert.equal(lookup(next,'KeyR'),'')
  assert.deepEqual(makeBindings(next),next)
 }
 const old=legacyBindings()
 old.KeyF=['KeyG','KeyX']
 old.KeyR[1]='KeyZ'
 old.KeyZ[0]='KeyT'
 const next=makeBindings(old)
 verify(next)
 assert.deepEqual(next.Flare,old.KeyF)
 assert.deepEqual(next.KeyR,['Backspace','KeyZ'])
 assert.deepEqual(makeBindings(next),next)
})
test('the capture UI binds Backspace and only Delete clears an alternate',()=>{
 const b=makeBindings()
 const settings=new Settings({querySelector:()=>({})},{},b,()=>true)
 settings.refresh=()=>{}
 settings.pending={id:'Repair',index:0}
 settings.capture('Backspace')
 assert.equal(lookup(b,'Backspace'),'Repair')
 assert.equal(lookup(b,'KeyG'),'KeyR')
 settings.pending={id:'KeyQ',index:1}
 settings.capture('Delete')
 assert.equal(b.KeyQ[1],'')
 assert.deepEqual(makeBindings(b),b)
})
