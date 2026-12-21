import {World} from '../../src/world.js'
import {keyName,lookup} from '../../src/bindings.js'
import {floorAt} from '../../src/flight.js'
import {aircraft,bindings,firstDifference,pose,sample,simulate,step,trials} from './run.js'
const $=id=>document.getElementById(id)
const view=$('view')
const frames=[...document.querySelectorAll('[data-id]')]
const variants=[...document.querySelectorAll('[data-variant]')]
const names={scout:'小鸟',heavy:'武直',jet:'固定翼',transport:'运直'}
const descriptions={
 A:'2.0.5 默认操控。按空格暂停，用 1 到 4 切换同一时刻的画面。',
 B:'只改座舱鼠标左右的方向，让它跟着机身转。A / D 和自动转弯保持原样。',
 C:'只取消鼠标连续横移的 10° 总量上限，横移速度上限保持原样。',
 D:'只在键盘与鼠标俯仰相反时，把反向鼠标修正减至四分之一。'
}
let world,flight,phase='setup',airframe='scout',selected='A',clip,traces,times,elapsed=0,index=0,playing=false
let last,dx=0,dy=0,pilot=true,vertical,owned=false,raf,livePoses,differences
const pressed=new Set()
const keysAllowed=new Set(['KeyW','KeyS','KeyA','KeyD','ArrowUp','ArrowDown','KeyQ','KeyE','ShiftLeft','Space','KeyZ','Balance','Rear','KeyV','Zoom'])
const label=row=>{
 if(!row)return '准备'
 const keys=row.keys.map(keyName)
 if(row.dx)keys.push(row.dx>0?'鼠标 →':'鼠标 ←')
 if(row.dy)keys.push(row.dy>0?'鼠标 ↓':'鼠标 ↑')
 return keys.join('  ')||'松手'
}
function settings(){
 return {airframe,pilot:!!+$('seat').value,reverse:!!+$('reverse').value,fov:+$('fov').value,
  sensitivity:+$('sensitivity').value,zoomSens:+$('zoomSens').value}
}
function phaseTo(next){
 phase=next
 for(const id of ['setup','live','review'])$(id).hidden=id!==phase
 cancelAnimationFrame(raf)
}
function error(msg){$('error').textContent=msg;$('error').hidden=false}
function refresh(){
 const opt=settings()
 $('summary').textContent=(opt.pilot?'座舱':'第三人称')+'起飞　·　默认键位　·　视野 '+opt.fov+'°　·　'+$('startMode').value
 $('fovOut').textContent=opt.fov+'°'
 $('sensOut').textContent=opt.sensitivity+'%'
 $('zoomOut').textContent=opt.zoomSens+'%'
 for(const b of frames)b.setAttribute('aria-pressed',b.dataset.id===airframe)
 if(!world)return
 flight=aircraft(opt,'A',world.map)
 flight.pitch=-.28;flight.bank=.24;flight.viewBank=.08
 world.attach(flight);world.draw(flight,0)
}
function setup(){
 playing=false;phaseTo('setup')
 $('backToReview').hidden=!clip
 refresh()
}
function lock(){
 if(!view.requestPointerLock||document.pointerLockElement)return
 try{view.requestPointerLock()?.catch(()=>{})}catch{}
}
function start(opt,trial){
 if(!world)return
 $('error').hidden=true
 pressed.clear();dx=dy=0;owned=false
 clip={sample:false,recorded:trial,settings:opt,rows:[]}
 traces=null;selected=trial
 flight=aircraft(opt,trial,world.map)
 pilot=flight.pilot;vertical=flight.vertical
 phaseTo('live')
 lock()
 world.attach(flight);world.draw(flight,0)
 livePoses=[pose(flight)]
 $('status').textContent=names[opt.airframe]+'　/　'+trial
 $('clock').textContent='0.0 / 20 s';$('liveKeys').textContent='准备'
 last=performance.now();raf=requestAnimationFrame(live)
}
function live(now){
 if(phase!=='live')return
 const dt=Math.min(.1,20-flight.time,(now-last)*.001)
 last=now
 if(dt>0){
  const row={dt,dx,dy,keys:Array.from(pressed),pilot,vertical}
  clip.rows.push(row);dx=dy=0
  step(flight,row)
  livePoses.push(pose(flight))
  world.draw(flight,dt)
  $('clock').textContent=flight.time.toFixed(1)+' / 20 s'
  $('liveKeys').textContent=label(row)+(document.pointerLockElement?'':'　·　点击画面捕获鼠标')
 }
 if(flight.death||flight.time>=20-1e-8)return finish()
 raf=requestAnimationFrame(live)
}
function finish(){
 if(phase!=='live')return
 phaseTo('review');owned=false;pressed.clear()
 if(document.pointerLockElement)document.exitPointerLock()
 if(!clip.rows.length){clip=null;setup();return}
 review(clip,livePoses)
 livePoses=null
}
function review(run,recording){
 phaseTo('review');clip=run
 traces=Object.fromEntries(trials.map(id=>[id,(id===run.recorded&&recording)||simulate(run,id,world.map)]))
 differences=trials.slice(1).map(id=>({id,frame:firstDifference(traces.A,traces[id])}))
  .filter(d=>d.frame>=0).sort((a,b)=>a.frame-b.frame)
 times=[0]
 for(const row of run.rows)times.push(times.at(-1)+row.dt)
 elapsed=0;index=0;playing=false
 $('line').max=times.at(-1)
 $('save').hidden=run.sample
 $('stamp').textContent=names[run.settings.airframe]+(run.sample?' · 操作示例':' · 实飞 '+run.recorded)
 select(run.recorded)
 play(true)
}
function select(id){
 selected=id
 for(const b of variants)b.setAttribute('aria-pressed',b.dataset.variant===id)
 $('explain').textContent=descriptions[id]
 const change=differences.find(d=>id==='A'||d.id===id)
 const jump=$('jump')
 jump.disabled=!change
 jump.textContent=change?'跳到 '+change.id+' 与 A 的机头方向首次相差 0.5° 的位置　'+times[change.frame].toFixed(2)+' s　›':
   (id==='A'?'本段各方案的机头方向差都小于 0.5°':'本段与 A 的机头方向差小于 0.5°')
 jump.onclick=change?()=>{play(false);seek(times[change.frame]);if(id==='A')select(change.id)}:null
 $('again').textContent='用 '+id+' 试飞'
 flight=aircraft(clip.settings,id,world.map)
 world.attach(flight)
 display()
}
function display(){
 const p=traces[selected][index]
 Object.assign(flight,p)
 world.draw(flight,0)
 $('line').value=elapsed
 $('time').textContent=elapsed.toFixed(2)+' / '+times.at(-1).toFixed(2)+' s'
 $('keys').textContent=label(clip.rows[index-1])
 $('att').textContent=p.stopped?'已触地 · 画面停止':('横滚 '+Math.round(p.bank*180/Math.PI)+'°　俯仰 '+Math.round(p.pitch*180/Math.PI)+'°　离地 '+Math.round(p.pos.y-floorAt(p.pos.x,p.pos.z))+' m')
}
function seek(t){
 elapsed=Math.max(0,Math.min(t,times.at(-1)))
 while(index<times.length-1&&times[index+1]<=elapsed+1e-8)index++
 while(index>0&&times[index]>elapsed+1e-8)index--
 display()
}
function play(start){
 cancelAnimationFrame(raf);playing=start
 $('play').textContent=start?'暂停':'播放'
 if(!start)return
 if(elapsed>=times.at(-1)-1e-6)seek(0)
 last=performance.now();raf=requestAnimationFrame(replay)
}
function replay(now){
 if(!playing||phase!=='review')return
 const delta=Math.min(.1,Math.max(0,(now-last)*.001))
 last=now
 seek(elapsed+delta*Number($('speed').value))
 if(elapsed>=times.at(-1))play(false)
 else raf=requestAnimationFrame(replay)
}
function save(){
 const data={format:'airshift-input-2.0.5-1',...clip,viewed:selected,at:elapsed,
  poseFields:['seconds','bankRad','pitchRad','yawRad','x','y','z','zoom','vx','vy','vz'],
  poses:traces[clip.recorded].map(p=>[p.time,p.bank,p.pitch,p.yaw,...p.pos.toArray(),p.zoom,...p.vel.toArray()])}
 const a=document.createElement('a')
 a.download='Airshift-'+clip.settings.airframe+'-'+clip.recorded+'.json'
 a.href=URL.createObjectURL(new Blob([JSON.stringify(data)],{type:'application/json'}))
 document.body.append(a);a.click();a.remove()
 setTimeout(()=>URL.revokeObjectURL(a.href),60000)
}
for(const b of frames)b.onclick=()=>{airframe=b.dataset.id;refresh()}
for(const b of variants)b.onclick=()=>select(b.dataset.variant)
$('settings').oninput=refresh
$('go').onclick=()=>start(settings(),$('startMode').value)
$('demo').onclick=()=>{if(world)review(sample(settings()))}
$('save').onclick=save
$('play').onclick=()=>play(!playing)
$('line').oninput=e=>{play(false);seek(+e.target.value)}
$('again').onclick=()=>start(clip.settings,selected)
$('back').onclick=setup
$('backToReview').onclick=()=>{phaseTo('review');select(selected);play(false)}
view.oncontextmenu=e=>e.preventDefault()
view.onmousedown=e=>{
 if(phase!=='live')return
 e.preventDefault();lock()
 if(e.button===2)pressed.add('Mouse2')
}
document.addEventListener('mouseup',e=>{if(e.button===2)pressed.delete('Mouse2')})
document.addEventListener('mousemove',e=>{
 if(phase==='live'&&(document.pointerLockElement===view||e.target===view)){dx+=e.movementX;dy+=e.movementY}
})
document.addEventListener('pointerlockchange',()=>{
 if(phase!=='live')return
 if(document.pointerLockElement===view)owned=true
 else if(owned)finish()
})
document.addEventListener('keydown',e=>{
 if(phase==='setup'||e.metaKey)return
 const code=e.code
 if(phase==='review'){
  if(e.target.tagName==='SELECT'&&code!=='Escape'&&code!=='Space'&&!/^Digit[1-4]$/.test(code))return
  if(code==='Space'||code==='Escape'||/^Digit[1-4]$/.test(code)){
   e.preventDefault();if(e.repeat)return
   if(code==='Space')play(!playing)
   else if(code==='Escape')setup()
   else select(trials[+code.at(-1)-1])
  }
  return
 }
 if(code==='KeyP'||code==='Escape'){e.preventDefault();finish();return}
 const id=lookup(bindings,code)
 if(!keysAllowed.has(id))return
 e.preventDefault()
 if(e.repeat||pressed.has(code))return
 pressed.add(code)
 if(id==='KeyV')pilot=!pilot
 if(id==='KeyZ'&&flight.frame.vtol)vertical=!vertical
})
document.addEventListener('keyup',e=>pressed.delete(e.code))
window.addEventListener('blur',()=>{if(phase==='live')finish();else if(phase==='review')play(false)})
window.addEventListener('resize',()=>{if(world&&flight){world.resize(flight);world.draw(flight,0)}})
try{
 world=new World(view,$('hud'),'low')
 setup()
}catch(e){
 console.error(e)
 error('无法打开 3D 场景。请用支持 WebGL 2 的桌面浏览器打开并启用图形加速。')
}
