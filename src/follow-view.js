import {MotionKeys,stepFlight} from './motion-keys.js'
import {aim,cameraView} from './flight.js'
import {FollowRun,poseAt,followOffset} from './follow.js'
import {keyName,flightAction} from './bindings.js'

// Project the measured nose direction into the player's camera. The ring
// belongs to the exercise alone. Neither it nor the future dots apply any
// forces to the player's aircraft.
function pathCue(run,scene){
 const {s,track}=run
 if(s.rear||s.freeLook)return
 const {ctx,w,h}=scene.hud
 const look=cameraView(s)
 const offset=sample=>followOffset(scene.camera,look,aim({...s,...sample}),w,h)
 ctx.save();ctx.shadowColor='#011821';ctx.shadowBlur=3
 ctx.lineWidth=2
 for(const t of [.6,.45,.3,.15]){
  if(s.time+t>run.duration)continue
  const p=offset(poseAt(track,s.time+t))
  if(p.clipped)continue
  ctx.beginPath();ctx.arc(p.x,p.y,2.3,0,Math.PI*2)
  ctx.fillStyle='rgba(111,255,209,'+(1-t)+')';ctx.fill()
 }
 const {x,y,angle,clipped}=offset(run.ref)
 ctx.translate(x,y)
 ctx.rotate(angle)
 ctx.strokeStyle=clipped?'#ffce82':'#6affc6'
 ctx.beginPath();ctx.arc(0,0,19,0,Math.PI*2);ctx.stroke()
 ctx.beginPath()
 for(const d of [-1,1]){
  ctx.moveTo(d*20,0);ctx.lineTo(d*40,0);ctx.lineTo(d*40,5)
 }
 ctx.moveTo(0,-18);ctx.lineTo(0,-27);ctx.stroke()
 ctx.restore()
}

const two=n=>n.toFixed(2)
export function openFollow({track,opt,bindings,scene,view,audio,exit}){
 const key=id=>keyName(bindings[id][0])
 const lesson=document.createElement('section')
 lesson.className='followFlight'
 const actions=Object.keys(track.keys)
 const row=(name,role)=>'<div class="followKeys '+role+'"><span>'+name+'</span>'+actions.map(a=>'<kbd>'+key('Key'+a)+'</kbd>').join('')+'</div>'
 lesson.innerHTML=`<header><button data-follow-exit>‹ 返回对照</button>
 <div><small>座舱跟飞</small><b></b></div>
 <label>速度 <select aria-label="跟飞速度"><option value="1">1×</option><option value=".5">0.5×</option></select></label>
 <button data-follow-pause hidden>暂停</button></header>
 <div class="followKeysBox">${row('录像','capture')}${row('操作','actual')}</div>
 <div class="followLine"><span>指向偏差 <b></b></span><span>横滚偏差 <b></b></span><span class="followClock"></span><i></i></div>
 <div class="followCount" hidden></div>
 <div class="followCard">
 <strong></strong><p></p>
 <div><button data-follow-demo>观看示范</button><button data-follow-start>开始跟飞</button></div>
 <small></small></div>`
 document.body.classList.add('inLesson')
 document.body.appendChild(lesson)
 const $=q=>lesson.querySelector(q)
 const card=$('.followCard'),pause=$('[data-follow-pause]'),start=$('[data-follow-start]')
 const pace=$('select'),count=$('.followCount')
 const labels=lesson.querySelectorAll('.followLine b')
 const example=lesson.querySelectorAll('.capture kbd'),actual=lesson.querySelectorAll('.actual kbd')
 const handlers=new AbortController(),keys=new Map()
 const on=(target,type,fn)=>target.addEventListener(type,fn,{capture:true,signal:handlers.signal})
 const held=id=>bindings[id]?.some(k=>keys.get(k)===id)
 const motion=new MotionKeys(held)
 const controls={key:motion.key,dx:0,dy:0,yaw:0,roll:0,lift:0,pitch:0}
 let run,playing=false,paused=false,owned=false,closed=false,last=0,delay=0,anim,result=null
 const title=()=>run.s.frame.alias+'　 /　原片 '+two(track.fromSec)+' – '+two(track.fromSec+run.duration)+' s'
 function clear(){
  keys.clear();motion.clear();controls.dx=controls.dy=0
  owned=false
  if(document.pointerLockElement===view)document.exitPointerLock()
  run?.s.clearPointer();run?.s.observe(false,true)
  audio.stop()
 }
 function fresh(demo){
  clear()
  run=new FollowRun(track,opt,bindings,demo)
  scene.attach(run.s)
  $('header b').textContent=title()
 }
 function briefing(heading,copy,info){
  playing=false;clear()
  pause.hidden=true;count.hidden=true;pace.disabled=false
  card.hidden=false
  $('.followCard strong').textContent=heading
  $('.followCard p').textContent=copy
  $('.followCard small').textContent=info
 }
 function beginning(){
  fresh(false)
  briefing('用白色准星跟住绿圈','绿圈表示机头方向，两侧短线表示倾角。小点预告接下来 0.6 秒的变化。用当前键位同时跟住方向和倾角。','绿色是录像的按键，黄色是你的按键。示范按画面中的姿态读数播放。')
 }
 function lock(){
  if(playing&&!run.demo&&!document.pointerLockElement&&view.requestPointerLock){
   try{view.requestPointerLock()?.catch(()=>{})}catch{}
  }
 }
 function begin(demo,again=false){
  if(!again)fresh(demo)
  card.hidden=true;pause.hidden=false;pace.disabled=true
  count.hidden=false
  playing=true;paused=false;delay=again?.8:demo?.55:1.8;last=performance.now()
  $('header b').textContent=(demo?'示范　':'跟飞　')+title()
  audio.init();audio.volume(opt)
  lock()
 }
 function stop(){
  if(!playing)return
  paused=true
  briefing('已暂停','本段进度 '+two(run.s.time)+' / '+two(run.duration)+' 秒。继续后从当前姿态接着飞。','按 '+key('KeyP')+' 继续，Esc 返回对照。')
  start.textContent='继续'
 }
 function complete(){
  if(run.s.death){
   briefing('本次试飞中断','碰到了场景。可以放慢到半速，再从起点试一次。','本次不计算平均偏差。')
  }else if(run.demo){
   briefing('示范完成','接下来由你操作。跟随绿色方向圈，用鼠标小幅修正，观察松键后机身继续转动的距离。','按 '+key('KeyV')+' 切换机尾和座舱。按 '+key('KeyP')+' 暂停。')
  }else{
   result=run.result
   briefing('跟飞完成','平均指向偏差 '+two(result.pointing)+'°　横滚偏差 '+two(result.bank)+'°。点左上角「返回对照」查看这一次的曲线。','指向偏差同时计算俯仰和朝向。此练习不计入飞行成绩。')
  }
  start.textContent=run.demo?'开始跟飞':'再飞一次'
 }
 function close(){
  if(closed)return
  closed=true;handlers.abort();cancelAnimationFrame(anim)
  clear();lesson.remove();document.body.classList.remove('inLesson')
  exit(result)
 }
 function display(dt){
  const s=run.s
  scene.draw(s,dt)
  pathCue(run,scene)
  labels[0].textContent=two(run.error.pointing)+'°'
  labels[1].textContent=two(Math.abs(run.error.bank))+'°'
  $('.followClock').textContent=two(s.time)+' / '+two(run.duration)+' s'
  $('.followLine i').style.width=(s.time/run.duration*100)+'%'
  actions.forEach((a,i)=>{
   const step=s.time*track.hz
   example[i].classList.toggle('lit',track.keys[a].some(([from,to])=>from<=step&&step<to))
   actual[i].classList.toggle('lit',held('Key'+a))
  })
  if(playing){
   count.hidden=delay<=0
   if(delay>0)count.textContent=run.demo?'示范':Math.ceil(delay)
  }
 }
 function draw(now){
  if(closed)return
  const dt=Math.min(.1,Math.max(0,(now-last)*.001))
  last=now
  if(playing){
   const active=Math.max(0,dt-delay)
   delay=Math.max(0,delay-dt)
   if(active>0){
    const rate=Number(pace.value)
    if(run.demo)run.advance(active*rate)
    else if(opt.keyMouse){
     stepFlight({step:(h,input)=>run.advance(h*rate,input),get ended(){return run.done}},motion,controls,now,active)
    }else{
     const {dx,dy}=controls
     motion.frame(now,active,span=>{
      controls.dx=dx*span/active;controls.dy=dy*span/active
      run.advance(span*rate,controls)
      return !run.done
     })
    }
    if(run.done)complete()
    else audio.play(run.s)
   }
   controls.dx=controls.dy=0
   display(dt)
  }
  anim=requestAnimationFrame(draw)
 }
 function toggle(){
  if(playing)stop()
  else if(paused)begin(run.demo,true)
 }
 function handle(code,down,event){
  const id=flightAction(bindings,code,opt.airframe)
  if(!down){
   if(keys.delete(code)&&playing&&!run.demo)motion.changed(id,event.timeStamp)
   return
  }
  if(!id||event.repeat||keys.has(code))return
  if(id==='KeyP'){toggle();return}
  if(!playing)return
  keys.set(code,id)
  if(!run.demo)motion.changed(id,event.timeStamp)
  const seat=run.s.pilot
  if(id==='KeyV')run.s.setPilot(!seat)
  if(id==='Zoom')run.s.tapZoom()
  if(opt.keyMouse&&seat!==run.s.pilot){
   controls.dx=controls.dy=0
   motion.pointer.length=0
  }
 }
 on(window,'keydown',e=>{
  if(e.metaKey)return
  if(e.code==='Escape'){e.stopImmediatePropagation();e.preventDefault();if(playing)stop();else close();return}
  if(playing||flightAction(bindings,e.code,opt.airframe)==='KeyP'){
   if(flightAction(bindings,e.code,opt.airframe)||e.code==='Tab')e.preventDefault()
   handle(e.code,true,e)
  }
 })
 on(window,'keyup',e=>handle(e.code,false,e))
 on(view,'mousedown',e=>{
  if(playing){e.preventDefault();lock();handle('Mouse'+e.button,true,e)}
 })
 on(window,'mouseup',e=>{
  if(e.button>2&&playing)e.preventDefault()
  handle('Mouse'+e.button,false,e)
 })
 on(window,'mousemove',e=>{
  if(!playing||run.demo||!owned&&e.target!==view)return
  if(opt.keyMouse&&!delay)motion.move(e.movementX,e.movementY,e.timeStamp)
  controls.dx+=e.movementX;controls.dy+=e.movementY
 })
 on(document,'pointerlockchange',()=>{
  if(document.pointerLockElement===view){
   if(playing&&!run.demo)owned=true
   else document.exitPointerLock()
  }else if(owned)stop()
 })
 on(document,'visibilitychange',()=>{if(document.hidden)stop()})
 on(window,'blur',e=>{if(e.target===window)stop()})
 on(window,'resize',()=>{scene.resize(run.s);display(0)})
 $('[data-follow-exit]').onclick=close
 $('[data-follow-demo]').onclick=()=>begin(true)
 start.onclick=()=>{if(paused)begin(run.demo,true);else begin(false)}
 pause.onclick=stop
 beginning()
 display(0)
 anim=requestAnimationFrame(draw)
 return close
}
