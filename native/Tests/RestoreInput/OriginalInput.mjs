// From the project root, use compare.py. No access to the user's profile.
import {readFileSync,writeFileSync,createWriteStream,mkdirSync,copyFileSync} from 'node:fs'
import {join} from 'node:path'
import {pathToFileURL} from 'node:url'
import {deepStrictEqual,strictEqual} from 'node:assert'
import {once} from 'node:events'
const [out,base,asue,flight]=process.argv.slice(2)
const load=name=>import(pathToFileURL(join(base,'src',name+'.js')))
const B=await load('bindings'),{FlightPad,combinePad}=await load('flight-pad')
const {MotionKeys,stepFlight}=await load('motion-keys')
const {pilotOptions}=await load('settings'),{presets,Flight}=await load('flight')
const {racks,equipment}=await load('tuning')
const {rowFor}=await load('client210')
const {magazineMode}=await load('magazine')
const {hasDrop}=await load('feel')
const practice=JSON.parse(readFileSync(join(asue,'Ready/Flight/Practice.json'),'utf8'))
const write=(name,value)=>writeFileSync(join(out,name),value)
deepStrictEqual(pilotOptions({}),practice.profile)
deepStrictEqual(presets,practice.presets)
const cases=createWriteStream(join(out,'cases.txt')),answers=createWriteStream(join(out,'expected.txt'))
let counter=0
const values=a=>a.map(x=>typeof x==='boolean'?+x:x).join(' ')
const emit=(type,params,want)=>{
 const tag=type+' '+(++counter)+' '
 cases.write(tag+values(params)+'\n')
 answers.write(tag+values(want)+'\n')
}
const frames=['jet','scout','heavy','transport'],layouts=['off','standard','left','traditional']
const profile=(mode,index,sel,opt,frame)=>{
 const loadout=i=>racks[frames[i]].map((list,n)=>list.indexOf(opt.loadouts[frames[i]][n]))
 const v=opt
 emit(mode,[index,sel],[frames.indexOf(v.airframe),...loadout(0),...loadout(1),...loadout(2),
  layouts.indexOf(v.padLayout),v.padDeadzone,v.padPitch==='pull',v.mapRule,v.telemetry,v.showTypes,
  v.mapNorth,v.volume,['low','auto','high'].indexOf(v.quality),v.aaAccuracy,v.markDelay,v.startHeight,v.scoring==='classic',v.showArc,
  v.defense,v.startRange,v.rangeScale,v.dropScale,v.travelScale,v.duration,v.mapSpan,
  index,v.motionCurve==='recorded',v.zoomMode==='tap',v.aimControl==='body',v.scoutKeyRoll,
  ['yaw','roll','mixed'].indexOf(v.axis),v.reverse,v.inertia,v.autoCorrect,v.level,v.sink,v.data210,v.data212,
  v.opticalZoom,v.zoomTable,v.cruise16==='v214'?2:+v.cruise16,v.rotor64,v.aspect04,v.seat04&&frame==='jet',
  v.keyMouse,v.cameraReturn,v.mousePitchRate,v.mouseResponse,v.drift,v.sensitivity,v.pitchSens,v.rollSens,
  v.yawSens,v.firstSens,v.zoomSens,v.pitchCockpitSens,v.rollCockpitSens,v.yawCockpitSens,v.descentPower,
  v.flightSpeed,v.liftPower,v.follow,v.fov,v.shake])
}
for(const [i,frame] of frames.entries()){
 profile('O',i,0,pilotOptions({}),frame)
 for(const [id,preset] of Object.values(presets).entries())
  profile('A',i,id,{...pilotOptions({airframe:frame}),...preset},frame)
}
const variants=[
 {airframe:'jet',loadouts:{jet:['cannon25','jetRadar'],scout:['mg762','ground'],heavy:['vehicle','airMissile']},
  padLayout:'traditional',padPitch:'pull',padDeadzone:26,mapRule:601,telemetry:true,showTypes:true,mapNorth:false,
  volume:17,quality:'high',aaAccuracy:88,markDelay:90,startHeight:180,scoring:'classic',showArc:false,
  defense:false,startRange:850,rangeScale:133,dropScale:47,travelScale:77,duration:300,mapSpan:450,
  motionCurve:'classic',zoomMode:'hold',aimControl:'world',scoutKeyRoll:145,axis:'mixed',reverse:false,inertia:17,
  autoCorrect:true,level:29,sink:61,data210:false,data212:false,opticalZoom:5,zoomTable:3,cruise16:'v214',
  rotor64:false,aspect04:true,seat04:true,keyMouse:false,cameraReturn:false,mousePitchRate:17,mouseResponse:15,
  drift:61,sensitivity:174,pitchSens:51,rollSens:99,yawSens:123,firstSens:109,zoomSens:117,
  pitchCockpitSens:31,rollCockpitSens:97,yawCockpitSens:219,descentPower:101,flightSpeed:142,liftPower:53,
  follow:36,fov:110,shake:false},
 {airframe:'heavy',axis:'roll',padLayout:'left',zoomTable:4,opticalZoom:0,cruise16:false,scoutKeyRoll:100,
  dropScale:0,travelScale:150,rangeScale:50,duration:0,mapSpan:0},
 {airframe:'transport',padLayout:'standard',startHeight:400,aaAccuracy:0,markDelay:-1}
]
for(const [v,changes] of variants.entries()){
 const sample=pilotOptions({...practice.profile,...changes})
 const dir=join(out,'v'+v);mkdirSync(dir)
 copyFileSync(join(flight,'keys.dat'),join(dir,'keys.dat'))
 const lines=['PROFILE1']
 for(const [k,n] of Object.entries(sample)){
  if(typeof n!=='object')lines.push(k+' '+(typeof n==='boolean'?+n:n))
 }
 for(const [k,list] of Object.entries(sample.loadouts))lines.push('loadout.'+k+' '+list.join(' '))
 // The configuration now includes the same mount constraints as feel.js.
 // Derive the fixture from the JS source, independently of the native table.
 const order=['','mg762','cannon20','cannon25','cannon30','rocket70','wire','airMissile',
  'jetRadar','infantry','ground','vehicle']
 for(const [airframe,slots] of Object.entries(racks))for(const name of slots.flat()){
  const id=airframe==='jet'&&name==='airMissile'?19:order.indexOf(name)
  const base=equipment[name],row=rowFor({airframe,data210:true},name)
  const info={heat:+(magazineMode(name)==='heat'),gravity:+hasDrop(name),
   angle:base.lockAngle??0,lock:base.lock??0,lock210:base.lock?row.lock:0,
   limit:Math.min(800,base.range),limit210:Math.min(800,row.range)}
  for(const [k,n] of Object.entries(info))lines.push('mount.'+id+'.'+k+' '+n)
 }
 writeFileSync(join(dir,'profile.dat'),lines.join('\n')+'\n')
 for(const [i,frame] of frames.entries())profile('V',i,v,sample,frame)
}
const vk={'':0,Space:32,AltLeft:164,AltRight:165,ShiftLeft:160,ShiftRight:161,ControlLeft:162,ControlRight:163,
 Backspace:8,ArrowUp:38,ArrowDown:40,ArrowLeft:37,ArrowRight:39,Mouse0:1,Mouse1:4,Mouse2:2,Mouse3:5,Mouse4:6,
 CapsLock:20,Backquote:192,Minus:189,Equal:187,BracketLeft:219,BracketRight:221,Backslash:220,Semicolon:186,Quote:222,
 Comma:188,Period:190,Slash:191,NumpadAdd:107,NumpadSubtract:109,NumpadMultiply:106,NumpadDivide:111,NumpadDecimal:110}
for(let i=0;i<26;i++)vk['Key'+String.fromCharCode(65+i)]=65+i
for(let i=0;i<10;i++){vk['Digit'+i]=48+i;vk['Numpad'+i]=96+i}
for(const key of Object.keys(vk))if(key)strictEqual(B.isBindable(key),true)
Object.assign(vk,{Escape:27,Tab:9,Delete:46,Enter:13,F1:112})
const pairCodes=map=>B.actions.flatMap(({id})=>map[id].map(code=>vk[code]))
const ids=B.actions.map(a=>a.id)
const schemes=['pc213','author',null,'default','windows','windowsB']
for(const [f,frame] of frames.entries()){
 for(const [n,name] of schemes.entries()){
  if(!name)continue
  const original=B.presetKeys(name,frame)
  emit('M',[n,f],pairCodes(original))
  for(const [code,key] of Object.entries(vk)){
   const action=B.flightAction(original,code,frame)
   emit('K',[n,f,key],[action?1<<ids.indexOf(action):0])
   for(const [i,id] of ids.entries())for(const slot of [0,1]){
    const map=structuredClone(original)
    const {ok}=B.rebind(map,id,slot,code)
    emit('R',[n,f,i,slot,key],[ok,...pairCodes(map)])
   }
  }
 }
}
const pad=new FlightPad()
function gamepad(layout,f,dead,invert,device,connected,axes,buttons=0,mask=0){
 const frame=frames[f]
 const p={index:device,id:'pad-'+device,connected,mapping:'standard',
  axes:[axes[0],-axes[1],axes[2],-axes[3]],buttons:Array.from({length:16},()=>({pressed:false,value:0}))}
 p.buttons[6].value=axes[4];p.buttons[7].value=axes[5]
 for(const [id,bit] of [[1,8192],[10,64],[11,128]])p.buttons[id].pressed=!!(buttons&bit)
 const opt={padLayout:layouts[layout],padDeadzone:dead,padPitch:invert?'pull':'push'}
 const c=pad.sample(p,opt,frame)
 const u=combinePad({key:k=>+!!(mask&(1<<ids.indexOf(k))),pitch:0,yaw:0,roll:0,lift:0},c,frame)
 const k=u.key
 emit('P',[layout,f,dead,invert,device,connected,...axes,buttons,mask],
  [k('ArrowDown')-k('ArrowUp')-u.pitch,k('KeyE')-k('KeyQ')+u.roll,k('KeyD')-k('KeyA')+u.yaw,
   k('KeyW')-k('KeyS')+u.lift,k('ShiftLeft'),k('Balance'),!!(k('KeyZ')||c?.mode),!!c?.seat,
   !!u.pitch,!!u.roll,!!u.yaw,k('Space')])
}
const neutral=[0,0,0,0,0,0],moved=[.71,-.55,-.89,.63,.17,.85]
for(let frame=0;frame<4;frame++)for(let layout=0;layout<4;layout++)
 for(const reverse of [false,true])for(const dz of [0,12,40]){
  const sample=(a,b,m,id=0,connected=true)=>gamepad(layout,frame,dz,reverse,id,connected,a,b,m)
  sample(moved);sample(moved);sample(neutral)
  for(const v of [0,.05,.12,.4,.5,.9999,1,1.14]){
   sample([v,v,-v,-v,0,v]);sample([-v,-v,v,v,v,0])
  }
  for(const m of [0,1,2,3,4,8,12,16,32,48,64,128,192,255,256,512,2048,4095])sample(moved,0,m)
  for(const b of [64,64,0,128,128,0,8192,8192,0,64|128|8192,0])sample(moved,b)
  sample(moved,0,0,1);sample(neutral,0,0,1);sample(moved,0,0,1)
  sample(moved,0,0,1,false);sample(moved,0,0,1);sample(neutral,0,0,1);sample(moved,0,0,1)
  sample(moved,0,0,0);sample(neutral)
 }
function timed(f,keyMouse,seat,steps,events){
 const start=10000,ms=1000/120
 const opt={...pilotOptions({airframe:frames[f]}),keyMouse}
 const state=Object.assign(Object.create(Flight.prototype),{airframe:opt.airframe,opt,pilot:seat,drives:[],freeLook:false})
 const map=B.clientBindings(),keys=new Set(),held=new Set(),motion=new MotionKeys(id=>keys.has(id))
 const input={key:motion.key,dx:0,dy:0,pitch:0,yaw:0,roll:0,lift:0}
 function changeView(action=()=>{}){
  const seat=state.pilot,free=state.freeLook
  action();state.observe(keys.has('Rear'))
  if(opt.keyMouse&&(state.pilot!==seat||state.freeLook!==free)){
   input.dx=input.dy=0;motion.pointer.length=0
  }
 }
 const raw=[]
 for(const [when,code,x,y=0] of events){
  const time=start+ms*when
  raw.push(vk[code],x,y,time/1000)
  if(!code){
   if(keyMouse)motion.move(x,y,time)
   input.dx+=x;input.dy+=y
  }else{
   const id=B.flightAction(map,code,opt.airframe)
   if(x)held.add(code);else held.delete(code)
   const was=keys.has(id)
   if(map[id].some(c=>held.has(c)))keys.add(id);else keys.delete(id)
   if(was===keys.has(id))continue
   motion.changed(id,time)
   if(id==='Rear')changeView()
   if(x&&id==='Zoom')changeView(()=>state.tapZoom())
   if(x&&id==='KeyV')changeView(()=>state.setPilot(!state.pilot))
  }
 }
 const expected=[]
 const sink={airframe:opt.airframe,step:(h,u)=>{
  const k=u.key
  expected.push(k('ArrowDown')-k('ArrowUp'),k('KeyE')-k('KeyQ'),k('KeyD')-k('KeyA'),
   k('KeyW')-k('KeyS'),k('ShiftLeft'),k('Balance'),k('Space'),u.dx,u.dy,
   k('Rear'),k('Map'),k('KeyV'),k('Zoom'),k('KeyZ'))
 }}
 stepFlight(sink,motion,input,start+steps*ms,steps/120)
 strictEqual(expected.length,steps*14)
 emit('T',[f,keyMouse,seat,steps,(start+steps*ms)/1000,events.length,...raw],expected)
}
for(let f=0;f<4;f++)for(const km of [true,false]){
 timed(f,km,false,4,[[.1,'',10,-2],[.9,'',3,6],[1.1,'',-11,3],[2.8,'',-2,-7],[3.5,'',0,5]])
 timed(f,km,false,4,[[.1,'',1,4],[1.1,'',-11,3],[.8,'',9,-5],[3.1,'',1,6]])
 timed(f,km,false,4,[[0,'KeyW',1],[1,'KeyW',0],[1,'KeyA',1],[2,'KeyA',0],[2,'KeyD',1],[3,'KeyD',0]])
 timed(f,km,false,4,[[0,'KeyQ',1],[.9,'',4,8],[2,'KeyQ',0],[2,'KeyE',1],[2.1,'',-4,-8]])
 timed(f,km,false,4,[[0,'ShiftLeft',1],[1,'ArrowDown',1],[2,'ShiftLeft',0],[3,'ArrowDown',0]])
 timed(f,km,false,4,[[.1,'',8,0],[.2,'KeyC',1],[.4,'',4,9],[2.4,'',5,7]])
 timed(f,km,true,4,[[.1,'',8,0],[.2,'KeyV',1],[.4,'',4,9],[2.4,'',5,7]])
 timed(f,km,true,4,[[.1,'KeyV',1],[.2,'',8,0],[.4,'KeyV',0],[.5,'',4,9],[2.4,'',5,7]])
 timed(f,km,false,4,[[.1,'',5,2],[.3,'Mouse2',1],[.9,'',1,7],[3.5,'',-1,3]])
 timed(f,km,false,4,[[.3,'',5,2],[2.3,'KeyC',1],[2.6,'',1,7],[3.5,'',-1,3]])
 timed(f,km,false,4,[[.4,'',5,2],[2.3,'KeyZ',1],[2.5,'KeyM',1],[3.5,'KeyM',0]])
 timed(f,km,false,4,[[.4,'',5,2],[2.3,'KeyM',1],[2.5,'KeyV',1],[3.5,'KeyV',0]])
 timed(f,km,false,4,[[-8,'KeyW',1],[-4,'KeyW',0],[-2,'KeyS',1],[1,'KeyS',0]])
 timed(f,km,false,4,[[0,'Space',1],[1,'AltLeft',1],[2,'Space',0],[3,'ShiftRight',1]])
 timed(f,km,false,4,[[0,'ControlLeft',1],[1,'ArrowUp',1],[2,'ControlLeft',0],[3,'ArrowUp',0]])
 timed(f,km,true,4,[[.05,'',-1,-1],[2.25,'KeyV',1],[2.5,'',1,1]])
}
write('js-meta.json',JSON.stringify({counter,frames,schemes,layouts,keys:vk,profile:practice.profile},null,2))
cases.end();answers.end()
await Promise.all([once(cases,'finish'),once(answers,'finish')])
console.log('Expected streams:',counter)
