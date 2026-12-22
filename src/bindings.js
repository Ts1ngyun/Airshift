import {applySnapshot,isWindows} from './flight04.js'

// IDs are stable game actions. Only the two physical codes are user settings.
const layout=[
 ['KeyW','升力 / 加速','飞行'],
 ['KeyS','降高 / 减速','飞行','KeyS','ControlLeft'],
 ['KeyA','向左偏航','飞行'],
 ['KeyD','向右偏航','飞行'],
 ['KeyQ','向左横滚','飞行','KeyQ'],
 ['KeyE','向右横滚','飞行','KeyE'],
 ['ArrowUp','压低机头','飞行','ArrowUp'],
 ['ArrowDown','抬起机头','飞行','ArrowDown'],
 ['Space','悬停 / 加力','飞行'],
 ['ShiftLeft','加力','飞行','ShiftLeft','ShiftRight'],
 ['KeyZ','切换飞行模式','飞行'],
 ['Balance','按住平衡','飞行','AltLeft','AltRight'],
 ['Rear','后视 / 座舱自由观察','飞行','KeyV'],
 ['Map','按住查看全图','功能','KeyM'],
 ['Digit1','主炮','功能'],
 ['Digit2','副炮','功能'],
 ['Digit3','切换主副炮','功能'],
 ['Fire','开火','功能','Mouse0'],
 ['Zoom','放大瞄准','功能','Mouse2','KeyL'],
 ['Spot','标记载具 / 取消','功能','Mouse1','KeyT'],
 ['Flare','热诱','功能','KeyX'],
 ['Repair','快速修理','功能','KeyG'],
 ['KeyV','切换座舱','功能','KeyC'],
 ['KeyR','返回起点','系统','Backspace'],
 ['KeyP','暂停训练','系统'],
 ['KeyH','操作指南','系统']
]
export const actions=layout.map(([id,label,group])=>({id,label,group}))

// Only known, display-safe physical codes are accepted from events or storage.
const names={
 Space:'空格',AltLeft:'左 Alt',AltRight:'右 Alt',ShiftLeft:'左 Shift',ShiftRight:'右 Shift',
 ControlLeft:'左 Ctrl',ControlRight:'右 Ctrl',Backspace:'退格',
 ArrowUp:'↑',ArrowDown:'↓',ArrowLeft:'←',ArrowRight:'→',
 Mouse0:'左键',Mouse1:'中键',Mouse2:'右键',Mouse3:'鼠标 4',Mouse4:'鼠标 5',CapsLock:'Caps',
 Backquote:'`',Minus:'-',Equal:'=',BracketLeft:'[',BracketRight:']',
 Backslash:'\\',Semicolon:';',Quote:"'",Comma:',',Period:'.',Slash:'/',
 NumpadAdd:'小键盘 +',NumpadSubtract:'小键盘 -',NumpadMultiply:'小键盘 *',
 NumpadDivide:'小键盘 /',NumpadDecimal:'小键盘 .'
}
for(const letter of 'ABCDEFGHIJKLMNOPQRSTUVWXYZ')names['Key'+letter]=letter
for(let digit=0;digit<10;digit++){
 names['Digit'+digit]=String(digit)
 names['Numpad'+digit]='小键盘 '+digit
}
export const isBindable=code=>typeof code==='string'&&Object.hasOwn(names,code)
export const keyName=code=>isBindable(code)?names[code]:'—'

export function lookup(bindings,code){
 if(!isBindable(code))return ''
 return actions.find(({id})=>bindings[id]?.includes(code))?.id||''
}

export function rebind(bindings,id,index,code){
 const action=actions.find(item=>item.id===id)
 const fail=message=>({ok:false,message})
 if(!action||(index!==0&&index!==1))return fail('请选择有效的键位')
 if(code===''&&index===0)return fail('请为主键选择一个按键')
 if(code!==''&&!isBindable(code))return fail('这个键无法分配，请换一个按键')
 const old=bindings[id][index]
 if(old===code)return {ok:true,message:'键位未变'}
 const owner=lookup(bindings,code)
 if(owner){
  const slot=bindings[owner].indexOf(code)
  const label=actions.find(item=>item.id===owner).label
  if(slot===0&&!old)return fail(keyName(code)+' 是「'+label+'」的主键，请在主键栏交换')
  bindings[owner][slot]=old
  bindings[id][index]=code
  return {ok:true,message:owner===id?'已交换主副键':'已与「'+label+'」交换键位'}
 }
 bindings[id][index]=code
 return {ok:true,message:code?'已将「'+action.label+'」设为 '+keyName(code):'已清除副键'}
}

// PC KeyMappingDefaultSettings. Air and Heli share the pitch keys.
// The legacy ShiftLeft action remains a second boost key on right Shift.
export function clientBindings(){
 const keys=makeBindings()
 keys.KeyS=['KeyS','']
 keys.ArrowDown=['ShiftLeft','ArrowDown']
 keys.ArrowUp=['ControlLeft','ArrowUp']
 keys.ShiftLeft=['ShiftRight','']
 return keys
}
export function authorBindings(){
 const keys=makeBindings()
 keys.ArrowDown[1]='Mouse4'
 keys.ArrowUp[1]='Mouse3'
 keys.Rear[1]='CapsLock'
 return keys
}
// Explicit preset membership is separate from the keys themselves. Never
// opt a pre-existing custom layout into frame switching by coincidence.
const pcMaps=new WeakMap()
export function applyKeys(target,map){
 if(pcMaps.has(map))pcMaps.set(target,pcMaps.get(map))
 else pcMaps.delete(target)
 return Object.assign(target,map)
}
// 'windows' keeps the previous 02 mapping and its saved preset ID.
export function windowsBindings(frame,scheme='windows'){
 const keys=applySnapshot(makeBindings(),frame,scheme)
 pcMaps.set(keys,scheme)
 return keys
}
export function keyScheme(bindings){
 const matches=map=>actions.every(({id})=>map[id].every((v,i)=>v===bindings[id]?.[i]))
 if(matches(clientBindings()))return 'pc213'
 if(matches(makeBindings()))return 'default'
 if(matches(authorBindings()))return 'author'
 const scheme=pcMaps.get(bindings)
 if(isWindows(scheme)&&(matches(windowsBindings('jet',scheme))||matches(windowsBindings('scout',scheme))))return scheme
 return 'custom'
}
export function frameBindings(keys,frame){
 const scheme=keyScheme(keys)
 return isWindows(scheme)?windowsBindings(frame,scheme):keys
}
export function presetKeys(id,frame,personal){
 if(id==='pc213')return clientBindings()
 if(id==='default')return makeBindings()
 if(id==='author')return authorBindings()
 if(isWindows(id))return windowsBindings(frame,id)
 if(id==='custom'&&personal)return makeBindings(personal)
 return null
}
// Older saves could have unassigned second slots. Never silently add
// author bindings to a default keyboard or a fresh install.
export function initialKeys(saved,scheme){
 if(!saved)return clientBindings()
 const keys=makeBindings(saved)
 if(isWindows(scheme))pcMaps.set(keys,scheme)
 return keys
}
export function upgradeKeys(saved,updated){
 if(!updated){
  for(const [id,primary,code] of [['ArrowDown','ArrowDown','Mouse4'],['ArrowUp','ArrowUp','Mouse3'],['Rear','KeyV','CapsLock']]){
   if(saved[id]?.[0]===primary&&!saved[id][1]&&!Object.values(saved).some(p=>Array.isArray(p)&&p.includes(code)))saved[id]=[primary,code]
  }
 }
 return makeBindings(saved)
}
export function flightAction(bindings,code,frame){
 const action=lookup(bindings,code)
 return action==='Rear'&&code==='CapsLock'&&bindings.Rear[0]==='KeyV'&&frame!=='jet'?'':action
}
export function makeBindings(saved){
 const bindings=Object.fromEntries(layout.map(([id,,,primary=id,alt=''])=>[id,[primary,alt]]))
 if(!saved||typeof saved!=='object')return bindings
 // The old C/V pair and B rear key were shipped together. Do not
 // reclaim V from a user who has already put it on another action.
 if(saved.KeyV?.[0]==='KeyC'&&saved.KeyV[1]==='KeyV'&&
    saved.Rear?.[0]==='KeyB'&&!saved.Rear[1]){
  saved={...saved,KeyV:['KeyC',''],Rear:['KeyV','']}
 }
 // Migrate only legacy defaults. Once the new actions exist, R and F are
 // ordinary user choices and must survive later saves.
 if(!Array.isArray(saved.Flare)&&!Array.isArray(saved.Repair)){
  saved={...saved}
  if(Array.isArray(saved.KeyR)&&saved.KeyR[0]==='KeyR')saved.KeyR=['Backspace',saved.KeyR[1]]
  if(Array.isArray(saved.KeyF)){
   const [primary,alt]=saved.KeyF
   saved.Flare=[primary==='KeyF'?'':primary,alt]
  }
 }
 // New actions must not displace older primary or secondary assignments.
 const reserved=new Set(actions.flatMap(({id})=>Array.isArray(saved[id])?saved[id].slice(0,2):[]))
 for(const id of ['Rear','Flare','Repair','Spot','Map']){
  if(isBindable(saved[id]?.[0])||!reserved.has(bindings[id][0]))continue
  const secondary=bindings[id][1]
  const fallback=(secondary&&!reserved.has(secondary)?secondary:null)
   ??Object.keys(names).find(code=>/^Key[A-Z]$/.test(code)&&code!=='KeyR'&&!reserved.has(code)&&!lookup(bindings,code))
   ??Object.keys(names).find(code=>code!=='KeyR'&&!reserved.has(code)&&!lookup(bindings,code))
  if(fallback)bindings[id][0]=fallback
 }
 // Resolve all primary swaps first. A stale alternate can never displace a primary.
 const seen=new Set()
 for(const {id} of actions){
  if(!Array.isArray(saved[id]))continue
  const code=saved[id][0]
  if(!isBindable(code)||seen.has(code))continue
  rebind(bindings,id,0,code)
  seen.add(code)
 }
 const used=new Set(actions.map(({id})=>bindings[id][0]))
 for(const [id,,,,alt=''] of layout){
  const candidate=Array.isArray(saved[id])?saved[id][1]:reserved.has(alt)?'':undefined
  const code=candidate===''||isBindable(candidate)?candidate:alt
  bindings[id][1]=used.has(code)?'':code
  if(code)used.add(code)
 }
 return bindings
}
