// Independent integrated physical-input → flight test. No engine or browser.
import {writeFileSync} from 'node:fs'
import {join} from 'node:path'
import {pathToFileURL} from 'node:url'
import {strictEqual} from 'node:assert'
const [out,base,clock]=process.argv.slice(2)
strictEqual(clock==='fixed'||clock==='browser',true)
const load=name=>import(pathToFileURL(join(base,'src',name+'.js')))
const B=await load('bindings')
const {FlightPad}=await load('flight-pad'),{MotionKeys,stepFlight}=await load('motion-keys')
const {pilotOptions}=await load('settings'),{presets,Flight}=await load('flight')
const {snapshotAxis}=await load('flight04')
const {Vector3,Euler}=await import(pathToFileURL(join(base,'node_modules/three/build/three.module.js')))
const vk={KeyW:87,KeyS:83,KeyQ:81,KeyE:69,KeyD:68,KeyA:65,ShiftLeft:160,ShiftRight:161,ControlLeft:162,AltLeft:164,
          ArrowUp:38,ArrowDown:40,KeyV:86,KeyC:67,KeyZ:90,Mouse2:2,Mouse3:5,Mouse4:6,CapsLock:20,Space:32}
const frames=['jet','scout','heavy','transport'],pads=['off','standard','left','traditional']
const plans=[
 {name:'pc'}, {name:'pointer'}, {name:'pad',layout:1}, {name:'left',layout:2}, {name:'traditional',layout:3},
 {name:'author',preset:1}, {name:'windowsB',preset:5}, {name:'classic',feel:1}, {name:'mode'},
 {name:'stable',feel:3}, {name:'manual',feel:4}, {name:'tutorial',feel:2}
]
let sources=[],rows=[],events=[],durations=new Set()
for(const [index,frame] of frames.entries())for(const {name,preset=0,layout=0,feel=0} of plans){
 const cfg=pilotOptions({airframe:frame})
 if(feel)Object.assign(cfg,Object.values(presets)[feel])
 if(preset===5)cfg.axis=snapshotAxis(frame)
 cfg.padLayout=pads[layout]
 const keys=B.presetKeys(preset===5?'windowsB':preset===1?'author':'pc213',frame)
 const s=new Flight(0,1,0,cfg)
 s.floor=()=>0;s.pos.set(0,180,0)
 const down=new Set(),pressed=new Set(),motion=new MotionKeys(key=>pressed.has(key))
 const input={key:motion.key,dx:0,dy:0,pitch:0,roll:0,yaw:0,lift:0},pad=new FlightPad()
 const id=sources.length,draws=48
 sources.push(frame+'/'+name)
 events.push([id,index,preset,layout,feel,draws])
 let tick=0
 const sink={airframe:frame,step:(h,c)=>{
  durations.add(h)
  // Compare the same inputs using both physical-step clocks. The browser
  // calculation sometimes rounds a fractional millisecond differently.
  s.step(clock==='fixed'?1/120:h,c)
  if(s.ended||s.death||s.grounded||s.returnHeading!=null)throw Error(sources[id]+' left isolation')
  const transform=new Euler(s.pitch,-s.yaw,-s.bank,'YXZ')
  const fw=new Vector3(0,0,-1).applyEuler(transform),up=new Vector3(0,1,0).applyEuler(transform)
  const coords=[s.pos,s.vel,fw,up].flatMap(v=>[-v.z,v.x,v.y])
  rows.push([id,++tick,...coords,s.appliedPitch,s.appliedRoll,s.headingRate,+s.vertical,s.vtolBlend,
      s.throttle,+s.boost,s.boostHeat,+s.pilot,s.zoom,s.lookYaw,s.lookPitch,+s.rear])
 }}
 const changeView=(action=()=>{})=>{
  const seat=s.pilot,free=s.freeLook;action();s.observe(pressed.has('Rear'))
  if(cfg.keyMouse&&(seat!==s.pilot||free!==s.freeLook)){input.dx=input.dy=0;motion.pointer.length=0}
 }
 for(let i=0;i<draws;i++){
  const start=10000+i*1000/30,end=start+1000/30,batch=[],held=new Set()
  const hold=(key,a,b=a+1)=>{if(i>=a&&i<b)held.add(key)}
  const move=(portion,dx,dy)=>{
   const t=start+portion*1000/30
   if(cfg.keyMouse)motion.move(dx,dy,t)
   input.dx+=dx;input.dy+=dy
   batch.push([0,dx,dy,t/1000])
  }
  if(name==='pointer'){
   hold('KeyC',4);hold('KeyV',9,16);hold('Mouse2',20);hold('Mouse2',26);hold('KeyC',31)
  }else if(layout){
   hold('KeyA',10,16);hold('KeyD',12,14);hold('ArrowUp',19,24);hold('KeyQ',23,27);hold('KeyS',31,34)
  }else if(name==='author'){
   hold('Mouse3',1,6);hold('Mouse4',8,16);hold('CapsLock',16,20);hold('ShiftLeft',21,29);hold('ControlLeft',31,34)
  }else if(name==='mode'){
   hold('KeyZ',4);hold('KeyZ',13);hold('KeyZ',20);hold('Space',5,14);hold('ShiftRight',17,25)
  }else{
   hold('KeyW',1,11);hold('KeyE',3,9);hold('KeyQ',10,15);hold('ShiftLeft',14,19);hold('ControlLeft',20,22)
   hold('KeyA',20,27);hold('KeyD',28,35);hold('Space',34,39);hold('AltLeft',39,44)
  }
  for(const [code,key] of Object.entries(vk))if(held.has(code)!==down.has(code)){
   const time=start-.05,active=held.has(code)
   batch.push([key,+active,0,time/1000])
   if(active)down.add(code);else down.delete(code)
   const action=B.flightAction(keys,code,frame)
   if(!action)continue
   const was=pressed.has(action)
   if(keys[action].some(c=>down.has(c)))pressed.add(action);else pressed.delete(action)
   if(was===pressed.has(action))continue
   motion.changed(action,time)
   if(action==='Rear')changeView()
   if(!active)continue
   if(action==='Zoom')changeView(()=>s.tapZoom())
   if(action==='KeyV')changeView(()=>s.setPilot(!s.pilot))
   if(action==='KeyZ')s.toggleMode()
  }
  if(name==='pointer'||feel||preset===5){
   move(.125,3,-2);move(.375,-2,4);move(.625,-4,1);move(.875,6,-2)
  }
  let a=[0,0,0,0,0,0],buttons=0,reading=null
  if(layout){
   if(i>=2&&i<10)a=[1,.73,-1,-1,0,layout===3?.5:0]
   if(i>=10&&i<24)a=[-.44,.71,.93,.57,layout===3?.36:0,0]
   if(i>=24&&i<32)a=[-1,-1,1,1,layout===3?.11:0,layout===3?.8:0]
   if(i>=6&&i<12)buttons|=layout===2?128:64
   if(i===17||i===29)buttons|=layout===2?64:128
   if(i===33||i===36)buttons|=8192
   const d={connected:true,index:1,id:'input-ref',mapping:'standard',axes:[a[0],-a[1],a[2],-a[3]],
            buttons:Array.from({length:16},()=>({value:0,pressed:false}))}
   d.buttons[6].value=a[4];d.buttons[7].value=a[5]
   for(const [n,bit] of [[1,8192],[10,64],[11,128]])d.buttons[n].pressed=!!(buttons&bit)
   reading=pad.sample(d,cfg,frame)
   if(reading?.seat)changeView(()=>s.setPilot(!s.pilot))
   if(reading?.mode)s.toggleMode()
  }
  events.push([end/1000,...a,buttons,batch.length],...batch)
  stepFlight(sink,motion,input,end,1/30,reading)
 }
 strictEqual(tick,draws*4)
}
writeFileSync(join(out,'events-'+clock+'.txt'),events.map(r=>r.join(' ')).join('\n')+'\n')
writeFileSync(join(out,'path-'+clock+'.txt'),rows.map(r=>r.join(' ')).join('\n')+'\n')
writeFileSync(join(out,'labels-'+clock+'.json'),JSON.stringify(sources,null,2))
writeFileSync(join(out,'dt-'+clock+'.json'),JSON.stringify([...durations],null,2))
