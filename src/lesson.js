import {Vector3,Quaternion,Matrix4,BufferGeometry,MeshBasicMaterial,Mesh,Float32BufferAttribute,DoubleSide} from 'three'
import {clamp,cameraView,defaults,rotorLiftLimit} from './flight.js'
import {profileOf,pilotOptions} from './settings.js'
import {school,courseNo,listFor,principles} from './school.js'
import {project} from './brief-chart.js'
import {craft} from './tuning.js'
import {makeBindings,keyName,lookup,flightAction,frameBindings} from './bindings.js'
import {MotionKeys} from './motion-keys.js'
import {installInputDisplay,bindingList} from './key-display.js'
import {showChart} from './lesson-chart.js'
import {listen} from './listening.js'
import {liftPose,motionCue,advance,makeSession,current,controlsFor,metricText,requirement,rehearse,courses,stepTime} from './syllabus.js'

const fmt=i=>String(i+1).padStart(2,'0')
function viewAt(s,view,spin,range){
 if(!s.overview)return cameraView(s)
 const subject=s.pos.clone()
 if(s.trainingPeer){
  const peer=s.trainingPeer.pos
  const gap=subject.distanceTo(peer)
  // Frame both pilots in the diagram without changing either flight path.
  subject.lerp(peer,.5)
  const fit=.94*gap/Math.tan(s.opt.fov*Math.PI/360)
  range=Math.max(range,fit)
 }
 const cam=subject.clone().add(new Vector3().setFromSphericalCoords(range,view==='top'?.018:1.17,spin))
 const rot=new Quaternion().setFromRotationMatrix(new Matrix4().lookAt(cam,subject,new Vector3(0,1,0)))
 return {cam,rot,dir:new Vector3(0,0,-1).applyQuaternion(rot),up:new Vector3(0,1,0).applyQuaternion(rot),offset:s.trainingPeer ? .075 : 0,offsetX:0}
}
function diagram(canvas,course,run,reference,manual){
 const c=canvas.getContext('2d'),w=canvas.width,h=canvas.height
 c.clearRect(0,0,w,h)
 const flat=v=>project(v,course.scene)
 const points=reference.trace.map(flat)
 const track=run.trace.map(flat)
 track.push(flat(run.s.pos))
 const other=reference.peerTrace?.map(flat)||[]
 const live=run.peerTrace?.map(flat)||[]
 const all=points.concat(other,live,track)
 const xs=all.map(p=>p[0]),ys=all.map(p=>p[1])
 const low=Math.min(...xs),right=Math.max(...xs),high=Math.min(...ys),bottom=Math.max(...ys)
 const scale=Math.min((w-68)/Math.max(right-low,45),(h-42)/Math.max(bottom-high,45))
 c.save();c.translate(w/2,h/2)
 c.lineWidth=1;c.strokeStyle='#eaffff1c'
 for(let i=-6;i<=6;i++){
  c.beginPath();c.moveTo(-w/2,38*i);c.lineTo(w/2,38*i)
  c.moveTo(38*i,-h/2);c.lineTo(38*i,h/2);c.stroke()
 }
 const draw=(line,color,width,dash=false)=>{
  if(!line.length)return
  c.lineWidth=width;c.strokeStyle=color;c.setLineDash(dash?[7,6]:[]);c.beginPath()
  let x,y
  for(const pt of line){
   x=(pt[0]-(right+low)/2)*scale;y=(pt[1]-(bottom+high)/2)*scale
   c.lineTo(x,y)
  }
  c.stroke()
  if(!dash){c.fillStyle=color;c.beginPath();c.arc(x,y,7,0,Math.PI*2);c.fill()}
 }
 draw(points,'#ceebff95',2,true)
 if(other.length){
  draw(other,'#ff929690',2,true)
  draw(live,'#ff7064',4)
 }
 draw(track,manual?'#50ffd1':'#66caff',4)
 c.restore()
}

export function openLesson({onExit,opt,profiles={},bindings=makeBindings(),scene,view,audio,onDuel,duel={}}){
 const root=document.createElement('section')
 root.className='as-lesson'
 root.innerHTML=`
 <div class="lessonHeader">
  <button data-catalog>☰　课程</button><div class="courseTitle"><small></small><strong></strong></div>
  <div class="angleTabs"><button data-camera="tail">机尾</button><button data-camera="pilot">座舱</button><button data-camera="top">俯视</button><button data-camera="orbit">环视</button></div>
  <button data-audioquiz>听音练习</button><button data-principle>原理</button><button data-match>模拟对练</button><button data-exit>退出　Esc</button>
 </div>
 <aside class="lessonRadar"><div>航迹记录 <small></small></div><canvas width="420" height="226"></canvas><span></span></aside>
 <div class="lessonControls"><div class="keyHead"><span>键鼠操作</span><button data-list>全部键位</button></div><div class="inputDisplay"></div><small></small></div>
 <section class="flightTutor">
  <div class="tutorLabel"><span></span><button data-steps>分步练习 ›</button><button data-by-step aria-pressed="false" title="每个示范动作结束后停下，点继续再看下一步">逐步暂停</button><button data-results hidden>本课复盘 ›</button><small></small></div>
  <div class="tutorMarks"></div>
  <div class="instruction"><b></b><div></div></div><p></p>
  <div class="coachLine"></div>
  <div class="timeScrub"><span></span><input type="range" min="0" max="1000" value="0" aria-label="示范进度"><small></small></div>
  <div class="tutorButtons"><button data-play></button><button data-back>重来</button><button data-rate>0.75×</button><button data-manual></button><button data-next>下一课 ›</button></div>
 </section>
 <div class="lessonSheet" hidden><article><button data-hide>关闭　×</button><h2></h2><section></section></article></div>`
 const $=q=>root.querySelector(q)
 const box=$('.lessonSheet'),sheet=$('.lessonSheet section'),progress=$('.timeScrub input')
 const lobbyKeys=bindings
 let paintKeys=installInputDisplay($('.inputDisplay'),bindings)
 const key=id=>keyName(bindings[id][0])
 const pressed=new Set()
 const held=id=>bindings[id].some(code=>pressed.has(code))
 const motion=new MotionKeys(held)
 const events=new AbortController()
 const paths=[0x65dfff,0xff5948].map(color=>{
  const geo=new BufferGeometry()
  const index=[]
  for(let i=2;i<4400;i+=2)index.push(i-2,i-1,i,i,i-1,i+1)
  geo.setIndex(index)
  geo.setAttribute('position',new Float32BufferAttribute(new Float32Array(4400*3),3))
  const line=new Mesh(geo,new MeshBasicMaterial({color,transparent:true,opacity:.93,side:DoubleSide,forceSinglePass:true,depthWrite:false}))
  line.frustumCulled=false
  scene.scene.add(line)
  return line
 })
 const along=new Vector3(),eye=new Vector3(),width=new Vector3()
 function trace(line,points,cam){
  line.visible=!!points&&run.s.overview
  if(!line.visible)return
  const pos=line.geometry.attributes.position
  const end=Math.min(pos.count/2,points.length)
  for(let i=0;i<end;i++){
   const p=points[i]
   along.subVectors(points[Math.min(i+1,end-1)],points[Math.max(0,i-1)])
   eye.subVectors(cam,p)
   width.crossVectors(along,eye).normalize().multiplyScalar(clamp(eye.length()*.0037,.32,2.8))
   pos.setXYZ(2*i,p.x-width.x,p.y-width.y,p.z-width.z)
   pos.setXYZ(2*i+1,p.x+width.x,p.y+width.y,p.z+width.z)
  }
  pos.needsUpdate=true
  line.geometry.setDrawRange(0,Math.max(0,end-1)*6)
 }
 const on=(obj,name,fn)=>obj.addEventListener(name,fn,{capture:true,signal:events.signal})
 let quiz=null,briefFrame=null,byStep=false,waiting=false,passed=new Set()
 try{passed=new Set(JSON.parse(localStorage.getItem('airshift.practice203')||'[]'))}catch{}
 let course,run,reference,simOpt,lessonIndex=0,manual=false,playing=false,speed=.75,angle='tail',spin=0,range=92
 let single=-1,stepLabel='',stamp=performance.now(),budget=0,anim,drag=null,dx=0,dy=0,mx=0,my=0,closed=false,wasPlaying=false,owned=false
 const cam=mode=>{
  if(mode==='top'){range=course?.pair?350:265;spin=0}
  if(mode==='orbit'){range=course?.pair?198:125;if(course?.pair&&!spin)spin=.83}
  if(mode!==angle&&run.s.airframe==='jet'){run.s.zoom=0;run.s.zoomLatch=false}
  if(mode!==angle&&run.s.opt.keyMouse){
   motion.pointer.length=0
   dx=dy=0
  }
  angle=mode
  run.s.setPilot(mode==='pilot');run.s.overview=['top','orbit'].includes(mode)
  run.s.observe(held('Rear'))
  root.querySelectorAll('[data-camera]').forEach(b=>b.classList.toggle('selected',b.dataset.camera===mode))
 }
 function clear(){
  pressed.clear();motion.clear();drag=null;dx=dy=mx=my=0
  run?.s.clearPointer();run?.s.observe(false,true)
  owned=false
  if(document.pointerLockElement===view)document.exitPointerLock()
 }
 function play(v){
  playing=v;stamp=performance.now()
  if(v)waiting=false
  if(!v){clear();audio?.stop()}else{audio?.init();audio?.volume(opt)}
  $('[data-play]').textContent=v?'暂停':'继续'
 }
 function lock(){
  if(manual&&playing&&!document.pointerLockElement&&view.requestPointerLock){
   try{view.requestPointerLock()?.catch(()=>{})}catch{}
  }
 }
 function reset(practice,autostart=true,unit=-1){
  single=unit
  clear();waiting=false;manual=practice;stepLabel='';budget=0
  run=makeSession(course,simOpt,bindings)
  for(const line of paths)line.geometry.setDrawRange(0,0)
  run.s.lessonView=s=>viewAt(s,angle,spin,range)
  cam(angle)
  scene.attach(run.s)
  root.dataset.practice=String(manual)
  $('[data-manual]').textContent=manual?'返回示范':'开始实操'
  $('[data-rate]').hidden=manual
  $('[data-by-step]').hidden=manual
  progress.disabled=manual
  $('.tutorMarks').innerHTML=course.steps.map((st,i)=>'<i title="'+fmt(i)+' '+st.title+'"></i>').join('')
  if(single>=0){
   while(run.index<single&&!run.finished&&!run.s.death&&run.s.time<65)tick(controlsFor(run))
   run.startTime=run.s.time
   run.s.clearPointer()
  }
  play(autostart)
  if(manual&&autostart)lock()
 }
 function load(i,practice,guide){
  lessonIndex=i
  course=courses[i]
  const id=course.frame
  bindings=frameBindings(lobbyKeys,id)
  paintKeys=installInputDisplay($('.inputDisplay'),bindings)
  reference=guide
  simOpt={...reference.s.opt}
  $('.courseTitle small').textContent='锁定机型　'+craft[id].name+'　/　'+(craft[id].model||craft[id].alias)
  $('.courseTitle strong').textContent=courseNo(i)+'　'+course.name+(guide.fallback?' · 基础参数':'')
  $('[data-match]').hidden=id==='transport'
  $('.lessonRadar small').textContent=course.pair?'红色陪飞':({top:'俯视',side:'侧视',front:'正视',oblique:'斜视'})[course.scene]
  $('.lessonRadar span').textContent=course.pair?'红色陪飞　虚线为示范':'虚线为示范航迹'
  reset(practice)
 }
 function disposeSheet(){
  if(quiz){quiz=null;audio?.stop()}
  box.hidden=true
 }
 function quit(other){
  if(closed)return
  closed=true;disposeSheet();events.abort();cancelAnimationFrame(anim);clear()
  for(const line of paths){line.removeFromParent();line.geometry.dispose();line.material.dispose()}
  root.remove();document.body.classList.remove('inLesson')
  onExit()
  if(other)onDuel(other)
 }
 function show(title,html){
  wasPlaying=playing;play(false);box.hidden=false
  $('.lessonSheet h2').textContent=title;sheet.innerHTML=html
  box.querySelector('article').scrollTop=0
 }
 function closeSheet(){
  disposeSheet()
  if(briefFrame){
   briefFrame=null;schoolHost.hidden=false
   root.classList.remove('practiceSetup');root.classList.add('inSchool')
   return
  }
  play(wasPlaying&&!run.finished&&!run.s.death);stepLabel=''
  lock()
 }
 function preview(c){
  const id=c.frame
  const local=id===opt.airframe?opt:profiles[id]||profileOf(pilotOptions({airframe:id}))
  const config={...opt,...local,axis:local.axis||'yaw'}
  const lessonKeys=frameBindings(lobbyKeys,id)
  const ref=rehearse(c,config,lessonKeys)
  if(ref.finished)return ref
  const standard=rehearse(c,{...defaults,quality:opt.quality,modelDetail:opt.modelDetail,fov:opt.fov,reverse:config.reverse},lessonKeys)
  standard.fallback=true
  return standard
 }
 function catalog(i){
  if(!root.classList.contains('inSchool'))wasPlaying=playing
  play(false)
  root.classList.add('inSchool')
  schoolUI.open(i)
 }
 function closeSchool(){
  if(!run){quit();return}
  schoolHost.hidden=true;root.classList.remove('inSchool')
  play(wasPlaying&&!run.finished&&!run.s.death);stepLabel=''
  lock()
 }
 const schoolHost=document.createElement('section')
 schoolHost.className='academy';root.append(schoolHost)
 const schoolUI=school(schoolHost,{passed,bindings,preview,close:closeSchool,enter(i,practice,guide){
  schoolHost.hidden=true;root.classList.remove('inSchool')
  angle=practice?'tail':courses[i].pair?(courses[i].scene==='top'?'top':'orbit'):'tail';spin=angle==='orbit'?.83:0
  load(i,practice,guide)
 },practice(frame){
  briefFrame=frame
  root.classList.remove('inSchool');schoolHost.hidden=true
  root.classList.add('practiceSetup')
  match()
 }})
 function review(){
  const rows=run.completed.map((item,i)=>{
   if(single>=0&&i!==single)return ''
   const ref=reference.completed[i]
   const delta=(a,b,scale=1)=>{const n=Math.round((a-b)*scale);return (n>0?'+':'')+n}
   return '<button data-unit="'+i+'"><b>'+fmt(i)+'　'+course.steps[i].title+'</b><span>'+item.seconds.toFixed(2)+' / '+ref.seconds.toFixed(2)+' s</span>'+
    '<span>'+Math.round(item.height)+' m <small>('+delta(item.height,ref.height)+')</small></span>'+
    '<span>'+Math.round(item.speed*3.6)+' km/h <small>('+delta(item.speed,ref.speed,3.6)+')</small></span><strong>重练 ›</strong></button>'
  })
  show('复盘　·　'+course.name,'<div class="motionChart"></div><p>曲线按步骤对齐，移动鼠标可查看读数。每行记录完成该步时的读数，括号里是与示范的差值。点击任意一步可从示范起始姿态重练。</p>'+
   '<div class="reviewGrid"><div><b>动作</b><span>本次 / 示范</span><span>离地高度</span><span>速度</span></div>'+rows.join('')+'</div><button data-full class="selected">整课重练</button>')
  showChart($('.motionChart'),run,reference,single)
 }
 function steps(){
  show(course.name+' · 分步练习','<div class="segmentPicker">'+course.steps.map((st,i)=>{
   const ids=[...requirement(st).map(id=>key(id)),motionCue(st,run.s.opt)].filter(Boolean).join(' + ')
   const last=run.completed[i]
   const time=last&&manual&&(single===-1||single===i)?'本次 '+last.seconds.toFixed(2)+' s':'示范 '+(reference.completed[i]?.seconds??0).toFixed(2)+' s'
   return '<button data-unit="'+i+'"><small>'+fmt(i)+'</small><span><b>'+st.title+'　'+ids+'</b><br>'+st.tip+'</span><small>'+time+'</small></button>'
  }).join('')+'</div><p>单步从示范到达该步时的姿态开始。整课实操通过后才会记录勾选。</p><button data-full class="selected">整课实操</button>')
 }
 function match(){
  const id=briefFrame||course.frame
  const paused=wasPlaying
  show('模拟对练','<div class="matchSetup"><label>对手机型<select id="peerModel"><option value="cycle">轮换机型</option><option value="jet">F-45A</option><option value="heavy">突击直升机</option><option value="scout">侦察直升机</option></select></label><label>飞行风格<select id="peerStyle"><option value="cruise">巡航</option><option value="active">机动</option><option value="expert">进阶</option></select></label><label>允许对手开火<input type="checkbox" id="peerFire"></label><p>本机　'+craft[id==='transport'?'jet':id].name+'　·　对练从地图两端开始。关闭开火可以专心跟飞。进阶固定翼会在空间足够时做 loop。</p><button class="selected" data-fly>进入狗斗</button></div>')
  if(briefFrame)wasPlaying=paused
  $('#peerModel').value=briefFrame==='jet'?'jet':duel.opponent||'jet';$('#peerStyle').value=briefFrame==='jet'?'expert':duel.style||'active'
  $('#peerFire').checked=false
 }
 function toggle(){
  if(run.finished||run.s.death)reset(manual,true,single)
  else{play(!playing);lock()}
 }
 function tick(control){
  const st=current(run)
  if(control.demo&&['seat','tail','look','rear'].includes(st.goal)){
   const target=['seat','look'].includes(st.goal)?'pilot':'tail'
   if(angle!==target)cam(target)
  }
  advance(run,control)
  if(single>=0&&run.completed.length>single){run.finished=true;run.index=single;run.progress=1}
 }
 function scrub(){
  waiting=false;stepLabel=''
  const target=progress.valueAsNumber/1000*reference.s.time
  if(target<run.s.time)reset(false,false)
  play(false)
  while(run.s.time+stepTime*.5<target&&!run.finished&&!run.s.death)tick(controlsFor(run))
 }
 function press(code,down,time){
  const action=flightAction(bindings,code,run?.s.airframe)
  if(!down){
   if(pressed.delete(code)&&manual)motion.changed(action,time)
   return
  }
  if(pressed.has(code)||code==='CapsLock'&&!action)return
  pressed.add(code)
  if(manual)motion.changed(action,time)
  if(action==='KeyV')cam(angle==='pilot'?'tail':'pilot')
  if(action==='Zoom'&&manual&&run.s.opt.zoomMode==='tap'&&!run.s.rear&&!run.s.freeLook){
   if(angle!=='pilot'&&run.s.airframe!=='jet')cam('pilot')
   else{
    if(angle!=='pilot'&&angle!=='tail')cam('tail')
    run.s.tapZoom()
   }
  }
  if(action==='KeyR')reset(manual,true,single)
  if(action==='KeyP')toggle()
  if(action==='KeyH')showKeys()
  if(action==='KeyZ'&&manual&&playing&&!['vertical','cruise'].includes(current(run).goal))run.s.toggleMode()
 }
 function showKeys(){show('当前按键','<div class="keyReference">'+bindingList(bindings)+'</div><p>鼠标上下可持续俯仰，左右按当前手感布局微调。实操使用右侧提示的飞行动作。其他功能键在训练大厅和狗斗中生效。</p>')}
 on(window,'keydown',e=>{
  if(e.metaKey)return
  if(!schoolHost.hidden){
   if(e.code==='Escape'){e.preventDefault();e.stopImmediatePropagation();schoolUI.back()}
   return
  }
  if(e.code==='Escape'){
   e.preventDefault();e.stopImmediatePropagation()
   if(!box.hidden)closeSheet()
   else if(manual&&playing)play(false)
   else quit()
   return
  }
  if(!box.hidden)return
  if(lookup(bindings,e.code)||e.code==='Tab')e.preventDefault()
  if(!e.repeat)press(e.code,true,e.timeStamp)
 })
 on(window,'keyup',e=>press(e.code,false,e.timeStamp))
 // Mouse events include the second side button while another button is held.
 on(window,'mousedown',e=>{
  if(!box.hidden||!schoolHost.hidden||e.target!==view)return
  if(e.button>2)e.preventDefault()
  press('Mouse'+e.button,true,e.timeStamp)
  if(manual&&playing)lock()
  drag=[e.clientX,e.clientY]
 })
 on(window,'mouseup',e=>{
  if(e.button>2&&playing)e.preventDefault()
  if(!e.buttons)drag=null
  press('Mouse'+e.button,false,e.timeStamp)
 })
 for(const type of ['pointerdown','pointerup','pointercancel'])on(view,type,e=>{
  if(e.pointerType==='mouse'||!box.hidden||!schoolHost.hidden)return
  const down=type==='pointerdown'
  if(down)view.setPointerCapture(e.pointerId)
  press('Mouse0',down,e.timeStamp)
  drag=down?[e.clientX,e.clientY]:null
 })
 on(window,'mousemove',e=>{
  if(!box.hidden||!playing)return
  if(e.target!==view&&!owned&&!drag)return
  const x=e.movementX,y=e.movementY
  mx=x;my=y
  if(angle==='orbit'&&drag){spin-=x*.012;return}
  if((manual&&(owned||drag))||held('Rear')){
   if(manual&&run.s.opt.keyMouse)motion.move(x,y,e.timeStamp)
   else{dx+=x;dy+=y}
  }
 })
 on(view,'wheel',e=>{if(schoolHost.hidden&&run?.s.overview){e.preventDefault();range=clamp(range+e.deltaY*.16,45,580)}})
 on(document,'pointerlockchange',()=>{
  if(document.pointerLockElement===view)owned=true
  else if(owned){owned=false;play(false)}
 })
 on(window,'blur',e=>{if(e.target!==window)return;if(box.hidden)play(false);clear()})
 on(window,'resize',()=>{if(run)scene.resize(run.s)})
 root.onclick=e=>{
  const el=e.target.closest('button')
  if(!el||el.closest('.academy')||(!box.hidden&&!el.closest('.lessonSheet')))return
  const data=el.dataset
  if(quiz&&el.closest('.listening')){quiz=quiz(el)||quiz;return}
  if(el.matches('[data-audioquiz]')){show('听音练习','');quiz=listen(sheet,audio,opt)}
  if(el.matches('[data-results]'))review()
  if(el.matches('[data-by-step]')){
   byStep=!byStep
   el.setAttribute('aria-pressed',String(byStep))
   if(byStep&&run.finished)reset(false)
   else if(!byStep&&waiting)play(true)
  }
  if(data.camera)cam(data.camera)
  if(el.matches('[data-principle]')){
   const [why,focus]=principles(course)
   show(course.name+' · 原理','<div class="reason"><p>'+why+'</p><b>观察重点</b><p>'+focus+'</p><button data-hide class="selected">回到本课</button></div>')
  }
  if(el.matches('[data-exit]'))quit()
  if(el.matches('[data-play]'))toggle()
  if(el.matches('[data-back]'))reset(manual,true,single)
  if(el.matches('[data-steps]'))steps()
  if(el.matches('[data-full]')){box.hidden=true;reset(true)}
  if(data.unit!=null){box.hidden=true;reset(true,true,+data.unit)}
  if(el.matches('[data-manual]'))reset(!manual)
  if(el.matches('[data-rate]')){speed=speed===.75?1:speed===1?.5:.75;el.textContent=speed+'×'}
  if(el.matches('[data-next]')){
   if(single>=0&&single<course.steps.length-1)reset(true,true,single+1)
   else if(single>=0)reset(true)
   else{
    const order=listFor(course.frame)
    catalog(order[(order.indexOf(lessonIndex)+1)%order.length])
   }
  }
  if(el.matches('[data-catalog]'))catalog(lessonIndex)
  if(el.matches('[data-list]'))showKeys()
  if(el.matches('[data-hide]'))closeSheet()
  if(el.matches('[data-match]'))match()
  if(el.matches('[data-fly]'))quit({frame:briefFrame||course.frame,opponent:$('#peerModel').value,style:$('#peerStyle').value,fire:$('#peerFire').checked})
 }
 progress.oninput=scrub
 function coaching(st,end){
  const {s}=run
  if(end)return manual&&run.completed.length?'点击「本课复盘」对照本次用时、高度和速度。':''
  if(waiting)return '上一动作已完成，点「继续」或按 '+key('KeyP')+' 看这一步。'
  if(!playing)return ''
  const {goal,amount}=st,sign=Math.sign(amount)
  if(st.liftSide){
   const tilt='俯仰 '+(s.pitch*180/Math.PI).toFixed(1)+'°　'
   if(!liftPose(s,st)){
    if(Math.cos(s.bank)<=0)return '先按 '+key('Balance')+' 把机身调正。'
    return tilt+'调到'+(st.liftSide>0?'抬头':'低头')+' 1°–'+rotorLiftLimit+'° 再爬升。'
   }
   return tilt+'升降率 '+s.vel.y.toFixed(1)+' m/s　按住 '+key(st.id)+' 爬升'
  }
  if(manual&&run.elapsed>.45){
   if(goal==='pointer'&&!owned&&!drag)return '点一下飞行画面捕获鼠标，或按住画面拖动。'
   if(st.also&&held(st.id)!==held(st.also))return '两个输入需要同时保持。看上方提示和键显，缺少的动作还没有亮起。'
   const mismatch={yaw:s.headingRate,roll:s.rollRate,pitch:s.pitchRate,pointer:s.pitchRate,height:s.vel.y}
   if(goal==='pointer'&&(held('ArrowDown')||held('ArrowUp')))return '这一步只记录鼠标。松开俯仰键，再'+motionCue(st,s.opt)+'。'
   if((mismatch[goal]??0)*sign<-.13)return '方向相反，松手后按上方提示重新输入。'
   if(goal==='look'&&!s.pilot)return '请先按 '+key('KeyV')+' 回到座舱。'
   if(goal==='rear'&&(s.pilot||s.overview))return '请先切换至机尾视角。'
   if(goal==='coast'&&(held('Space')||held('ShiftLeft')||held('KeyW')||held('KeyS')))return '松开加力、加速和减速键，保持一秒。'
   if(goal==='pace'&&(Math.abs(s.pitch)>=.055||Math.abs(s.bank)>=.12))return '先按 '+key('Balance')+' 调平机身，再看平飞速度。'
   if(goal==='pace'&&s.boostHot)return '加力已过热，先松手等热量降至零。'
   if(goal==='hover'&&!s.vertical)return '先按 '+key('KeyZ')+' 切回垂直模式，再悬停。'
   if(goal==='hover'&&s.assisted)return '剩余速度 '+s.vel.length().toFixed(1)+' m/s　低于 1 m/s 后开始计时'
   if(goal==='spiral'&&held('KeyQ')!==held('ArrowDown'))return '两项输入要同时保持。两枚键帽都亮起后观察进度。'
   if(goal==='level'&&s.assisted)return '先松开悬停，再按住平衡键。'
  }
  if(course.scene==='oblique')return '速度 '+Math.round(s.vel.length()*3.6)+' km/h　升降率 '+s.vel.y.toFixed(1)+' m/s'
  if(['pointer','pitch','still'].includes(goal))return '俯仰速度 '+Math.abs(s.pitchRate*180/Math.PI).toFixed(1)+'°/s　机头 '+Math.round(s.pitch*180/Math.PI)+'°'
  if(['speed','pace','boost','coast','recover'].includes(goal))return '速度 '+Math.round(s.vel.length()*3.6)+' km/h　加力热量 '+Math.round(s.boostHeat*100)+'%'
  if(goal==='look')return '观察角 '+Math.round(s.lookYaw*180/Math.PI)+'°　航向 '+((Math.round(s.yaw*180/Math.PI)%360+360)%360)+'°'
  if(goal==='height')return '升降率 '+s.vel.y.toFixed(1)+' m/s　'+(s.pitch>0?'机头高于水平线':'机头水平或向下')
  if(manual&&run.elapsed>2&&run.progress<.02&&st.id&&!['seat','tail','vertical','cruise'].includes(goal))return '对照键显，按住绿框标出的键，黄色表示已按下。'
  const next=course.steps[run.index+1]
  return next&&single<0?'下一步　'+next.title:''
 }
 function display(){
  const st=current(run),end=run.finished||!!run.s.death
  const ids=requirement(st),tags=new Set(ids.flatMap(id=>bindings[id].filter(Boolean)))
  const example=new Set(manual||end||!playing?[]:ids.map(id=>id.startsWith('Arrow')&&bindings[id][0]===id&&bindings[id][1]?bindings[id][1]:bindings[id][0]))
  const cue=motionCue(st,run.s.opt),demoMotion=!manual&&!end&&playing?controlsFor(run):null
  paintKeys(pressed,tags,example,demoMotion?.dx*5||mx,demoMotion?.dy*2||my)
  $('.coachLine').textContent=coaching(st,end)
  $('[data-results]').hidden=!(manual&&end&&run.completed.length)
  $('.mousePad').classList.toggle('inUse',!!cue&&cue!=='松开'&&!end)
  const label=[run.index,manual,end,playing].join('-')
  if(stepLabel!==label){
   stepLabel=label
   if(end)$('[data-play]').textContent=manual?'再练':'重播'
   $('[data-next]').textContent=single===-1?'下一课 ›':single<course.steps.length-1?'下一步 ›':'整课实操'
   $('.tutorLabel span').textContent=(single>=0?'单步':manual?'实操':'示范')+'　'+fmt(run.index)+' / '+fmt(course.steps.length-1)
   $('.instruction b').textContent=single>=0&&run.finished?'单步通过':end?(run.finished?(manual?'实操通过':'示范完成'):'飞行中断'):st.title
   const hints=ids.map(id=>'<kbd data-id="'+id+'">'+bindings[id].filter(Boolean).map(keyName).join(' / ')+'</kbd>')
   if(cue)hints.push('<kbd class="motionKey">'+cue+'</kbd>')
   $('.instruction div').innerHTML=end?'':hints.join(' + ')
   $('.flightTutor p').textContent=single>=0&&run.finished?'单步用时 '+run.completed[single].seconds.toFixed(2)+' 秒。可以重练或进入下一步。':end?(run.finished?(manual?'本课用时 '+run.s.time.toFixed(1)+' 秒，已记录。可以重来或进入下一课。':'点「开始实操」接管飞机，按当前步骤完成动作。'):'点「重来」重新开始本课。'):!playing?'已暂停，继续后可按 '+key('KeyV')+' 切换座舱。':st.tip
   if(waiting)$('.flightTutor p').textContent=st.tip
   $('.lessonControls small').textContent='黄色 · 实际输入　'+(manual?'绿框 · 目标键':'绿色 · 示范')+'　'+key('KeyV')+' 座舱　'+key('Rear')+' 观察'+(manual?'　Esc 暂停':'')
  }
  for(const el of root.querySelectorAll('[data-id]'))el.classList.toggle('lit',held(el.dataset.id))
  const rate=run.s.headingRate*180/Math.PI,pace=Math.hypot(run.s.vel.x,run.s.vel.z)
  const radius=Math.abs(run.s.headingRate)>.05?Math.round(pace/Math.abs(run.s.headingRate))+' m':'—'
  if(course.pair&&course.scene==='oblique')$('.lessonRadar span').textContent='蓝机相对高度 '+Math.round(run.s.pos.y-run.s.trainingPeer.pos.y)+' m'
  if(course.scene==='top')$('.lessonRadar span').textContent='转向 '+Math.abs(rate).toFixed(0)+'°/s　半径 '+radius
  $('.tutorLabel small').textContent=single>=0&&run.finished?'完成':metricText(run)
  root.querySelectorAll('.tutorMarks i').forEach((el,i)=>el.style.setProperty('--done',(i<run.index?100:i===run.index?100*run.progress:0)+'%'))
  $('.timeScrub span').textContent=(run.s.time-(run.startTime||0)).toFixed(1)+' s'
  $('.timeScrub small').textContent=manual?'实际用时':reference.s.time.toFixed(1)+' s'
  progress.value=1000*(manual?(run.index+run.progress)/course.steps.length:run.s.time/reference.s.time)
  diagram($('.lessonRadar canvas'),course,run,reference,manual)
 }
 function draw(now){
  if(!schoolHost.hidden||briefFrame){stamp=now;anim=requestAnimationFrame(draw);return}
  const dt=Math.min(.075,Math.max(0,(now-stamp)/1000));stamp=now
  if(playing){
   budget+=dt*(manual?1:speed)
   const frames=Math.floor(budget/stepTime)
   for(let j=0;j<frames&&!run.finished&&!run.s.death;j++){
    const previous=run.index,demo=controlsFor(run)
    const looking=held('Rear')&&!['look','release','rear','pointer','still'].includes(current(run).goal)
    // Lessons advance in fixed 120 Hz ticks. Use each tick's midpoint.
    if(manual)motion.sample(now-(budget-stepTime*.5)*1000)
    const key=manual?motion.key:id=>id==='Rear'&&looking?+held(id):demo.key(id)
    const control={...demo,demo:!manual,key,dx:manual||looking?dx/frames:demo.dx,dy:manual||looking?dy/frames:demo.dy}
    if(manual&&run.s.opt.keyMouse)motion.takePointer(now-(budget-stepTime)*1000,control)
    tick(control)
    budget-=stepTime
    if(byStep&&!manual&&previous!==run.index){
     budget=0;waiting=true;play(false)
     break
    }
   }
   if(frames)dx=dy=0
   if(run.finished||run.s.death){
    play(false)
    if(run.finished&&manual&&single<0){
     passed.add(course.id)
     try{localStorage.setItem('airshift.practice203',JSON.stringify([...passed]))}catch{}
    }
   }
  }
  mx*=.78;my*=.78
  if(playing)audio?.play(run.s)
  display()
  const cam=run.s.overview?run.s.lessonView(run.s).cam:null
  trace(paths[0],run.trace,cam);trace(paths[1],run.peerTrace,cam)
  scene.draw(run.s,dt)
  anim=requestAnimationFrame(draw)
 }
 document.body.classList.add('inLesson')
 document.body.append(root)
 catalog();draw(stamp)
 return ()=>quit()
}
