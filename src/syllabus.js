import {pitchGain} from './flight04.js'
import {Flight,defaults,clamp,rotorLiftLimit,pointerScale} from './flight.js'
import {logMotion} from './lesson-chart.js'

export const stepTime=1/120
const rad=Math.PI/180
const stage=(title,id,goal,amount,tip)=>({title,id,goal,amount,tip})
const steady=(d=.8)=>stage('回正机身','Balance','level',d,'保持水平，等两侧刻度稳定后松开。')
const hover=()=>stage('稳定悬停','Space','hover',1,'等水平速度和升降率一起接近零。')
const yaw=(dir,v)=>stage(dir<0?'向左转向':'向右转向',dir<0?'KeyA':'KeyD','yaw',dir*v,'看航向变化，穿过北向时角度会从 359° 回到 0°。')
const roll=(dir,v)=>stage(dir<0?'向左横滚':'向右横滚',dir<0?'KeyQ':'KeyE','roll',dir*v,'看机翼与地平线，临近目标时松手，留意惯性。')
const pitch=(dir,v,title,tip)=>stage(title,dir>0?'ArrowDown':'ArrowUp','pitch',dir*v,tip)
const up=(v)=>stage('提高高度','KeyW','height',v,'看右侧离地高度。保持机身正立，留意松手后的上浮。')
const down=v=>stage('降低高度','KeyS','height',-v,'保持水平，观察下降率，接近目标时减小输入。')
const boost=()=>stage('短时加力','ShiftLeft','boost',1.2,'观察速度变化和加力热量。')
const turn=(dir,kind='circle')=>{
 const side=dir<0?'左':'右'
 const notes={
  circle:['观察航向从北向东变化，注意角速度开始增长。','对比直线速度与角速度，航迹靠近半圆。','保持平飞，比较两段弧线的宽度。','接近起始航向后松手，观察剩余的转动。'],
  first:['从交点向左画弧。看俯视图中的第一段线。','检查半圈时的朝向，保持高度。','继续左转，观察第一圈如何靠近交点。','回到交点附近时准备换向，留意惯性。'],
  second:['从左转换成右转，看看角速度怎样经过零。','注意第二段弧线位于交点另一侧。','对比左右两个环的宽度。','回到起始方向，观察八字是否闭合。'],
  single:['看红蓝两架飞机相反的初始朝向。','切换俯视，观察两条弧线是否围绕同一片区域。','观察两架飞机的位置变化，保持当前转向。','看红蓝航迹能否拼成一个环。'],
  double:['观察红蓝轨迹向左右两侧分开。','俯视时比较两个圆心的位置。','两段弧线逐渐靠近原来的交点。','观察交点两侧的两个环，回到起始方向。']
 }
 return notes[kind].map((tip,i)=>({...yaw(dir,90),title:side+'转 · '+['入弯','半圈','四分之三圈','闭合圆弧'][i],tip}))
}
const loop=dir=>[
 pitch(dir,85,'进入圆弧','保持双翼水平，观察地平线向屏幕外移动。'),
 pitch(dir,90,'越过半圈','留意机身翻转。这里累计的是绕机身横轴转过的角度。'),
 pitch(dir,90,'继续回转','机头沿圆弧转动，观察航迹图的高低变化。'),
 pitch(dir,86,'回到起点方向','接近一圈时松手，再调平机身。'),steady()]
const jet=(id,name,steps,scene='side',pair='')=>({id,name,steps,frame:'jet',scene,pair})
const rotor=(id,name,steps,frame='scout')=>({id,name,steps,frame,scene:'side'})
const mousePitch=(n,title,tip)=>stage(title,'','pointer',n,tip)
const liftAtTilt=side=>[
 mousePitch(9*side,side<0?'轻压机头':'轻抬机头','用鼠标微调约 9°，停手后观察余势。'),
 {...up(6),liftSide:side,title:side<0?'压头爬升':'抬头爬升',
  tip:side<0?'保持小幅低头，边前移边爬升 6 米。':'保持小幅抬头，爬升 6 米。对比两次升降率。'},
 hover()
]
export function liftPose(s,st){
 const tilt=s.pitch*st.liftSide
 return Math.cos(s.bank)>0&&tilt>=rad-1e-9&&tilt<=rotorLiftLimit*rad+1e-9
}
const still=()=>stage('松手停稳','','still',.7,'把鼠标停住，松开俯仰键。看角速度降到 2°/s 以内，保持 0.7 秒。')
const viewDrill=[
 stage('进入座舱','KeyV','seat',.8,'切到座舱，找出前方地平线。已经在座舱时，保持当前视角。'),
 stage('向左看','Rear','look',-22,'按住观察键，鼠标左移。看舷窗边框移动，飞机航向保持不变。'),
 stage('向右看','Rear','look',22,'继续按住观察键，向右移过正中。对比左右的可见范围。'),
 stage('视线回中','','release',.8,'松开观察键，让视线回到正中。观察航向和姿态是否和转头前相同。'),
 stage('切回机尾','KeyV','tail',.8,'切回第三人称，比较机身与地平线之间的夹角。'),
 stage('短按后视','Rear','rear',1,'在机尾视角按住观察键一秒，比较镜头与座舱观察的区别。'),
 stage('朝前观察','','release',.7,'松开观察键，确认镜头回到机尾。')]
const combo=(st,also)=>({...st,also})
const merge=()=>stage('对头入场','Balance','level',1.55,'先稳住，观察红蓝两机从航迹两端接近。交汇前后看清两条线各自向哪边弯。')
const yo=dir=>[
 {...yaw(1,37),title:'跟上平盘',tip:'两机同向入场。红机继续平盘，蓝机接下来会离开这个高度。'},
 combo(pitch(dir,28,dir>0?'拉起出平面':'压头出平面',dir>0?'机头上抬，速度开始换成高度。看左边的速度表。':'机头下压，注意速度和右侧高度如何一起变。'),'KeyD'),
 {...yaw(1,43),title:'保留坡度',tip:'松开俯仰，只保留转向。机头指向已经改变，航迹仍在延续。'},
 combo(pitch(-dir,54,dir>0?'越过弧顶':'拉出谷底','反向给俯仰。姿态先过水平，航迹的最高或最低点会稍晚出现。'),'KeyD'),
 {...yaw(1,44),title:'回到原平面',tip:'观察红机的高度。俯视看圆弧，换环视看两机之间的高差。'},
 combo(pitch(dir,23,'收住俯仰','用反向输入减小俯仰，再调平。复盘对照两段速度变化。'),'KeyD'),steady()]
export const courses=[
 jet('speed','速度与加力',[
  stage('平飞加速','KeyW','speed',7,'保持水平，观察左侧速度表。默认速度倍率下，平飞上限为 350 km/h。'),boost(),
  stage('松开加力','KeyS','speed',-18,'短按减速，比较松手前后的速度。'),steady()]),
 jet('pitch','俯仰与调平',[pitch(1,18,'抬起机头','观察地平线下移。'),steady(),pitch(-1,18,'压低机头','观察地平线上移。'),steady()]),
 jet('roll','横滚与回正',[roll(-1,55),steady(),roll(1,55),steady()],'front'),
 jet('heading','偏航与转向',[yaw(-1,45),yaw(1,90),yaw(-1,45),steady()],'top'),
 jet('loop','loop',loop(1)),
 jet('reverse','反向 loop',loop(-1)),
 jet('barrel','连续翻滚',[
  {...roll(-1,88),title:'左翼向下',tip:'先将双翼从水平转到接近竖直。'},
  {...roll(-1,88),title:'倒飞通过',tip:'观察地面转到上方，继续沿同一方向滚转。'},
  {...roll(-1,88),title:'右翼向下',tip:'比较这一侧的姿态与第一段的区别。'},
  {...roll(-1,86),title:'完成一周',tip:'接近水平时松开横滚键，避免转过头。'},steady()],'front'),
 jet('circle','平盘与角速度',[...turn(1),steady()],'top'),
 jet('eight','八字换向',[...turn(-1,'first'),...turn(1,'second'),steady()],'top'),
 jet('single','单环',[merge(),...turn(1,'single'),steady()],'top','single'),
 jet('double','双环',[merge(),...turn(-1,'double'),steady()],'top','double'),
 jet('spiral','螺旋翻滚',[
  stage('抬头左滚','KeyQ','spiral',86,'横滚时同时抬头，比较直线翻滚与螺旋轨迹。'),
  stage('翻过上方','KeyQ','spiral',86,'保持两项输入，观察地面在座舱上方出现。'),
  stage('转入下半圈','KeyQ','spiral',86,'看右侧轨迹和机翼姿态。'),
  stage('完成滚转','KeyQ','spiral',86,'保持滚转，接近一周时准备松手。'),steady()],'front'),
 jet('transition','平飞与垂直切换',[
  stage('进入垂直模式','KeyZ','vertical',1,'按一次切换，等待过渡完成。'),hover(),up(10),
  stage('恢复平飞','KeyZ','cruise',1,'再按一次，观察水平加速。'),steady()]),
 rotor('hover','小鸟 · 悬停升降',[hover(),up(14),hover(),down(12),hover()]),
 rotor('nose','小鸟 · 俯仰与升降',[...liftAtTilt(-1),...liftAtTilt(1)]),
 rotor('heavy','武直 · 控制惯性',[hover(),roll(-1,36),steady(),roll(1,36),hover()],'heavy'),
 rotor('transport','运直 · 低速观察',[hover(),up(8),yaw(-1,50),yaw(1,50),hover()],'transport'),
 jet('mouse','鼠标连续俯仰',[
  mousePitch(16,'匀速抬头','按提示方向持续滑动，先转过 16°。滑动越快，越容易触及转速上限。'),
  still(),mousePitch(-30,'反向压头','反向连续滑过水平线。观察转速表，单次滑动也能超过 8°。'),
  still(),mousePitch(12,'小幅修正','用较慢的短行程抬头，接近水平时停手。'),steady()]),
 jet('pace','平飞限速与回落',[
  stage('保持平飞','KeyW','pace',350,'按住加速键，等速度表接近平飞上限。最后几个数字变化很慢。'),
  stage('接近加力上限','ShiftLeft','pace',450,'保持机翼水平，按住加力。观察速度表和热量条同时上升。'),
  stage('松手滑行','','coast',1,'松开加力和加速。速度逐渐回落，观察热量条缩短。'),
  stage('回到平飞','KeyW','recover',1,'继续平飞加速，让速度在平飞上限附近保持一秒。'),
  stage('重新加力','ShiftLeft','boost',.9,'再次短按加力，比较两次提速前的热量。'),steady()]),
 jet('seat','座舱与机尾观察',viewDrill),
 rotor('precision','小鸟 · 转向定高',[
  hover(),up(12),hover(),{...yaw(1,75),tip:'保持机身正立，向右偏航。观察高度变化，准备再次悬停。'},
  hover(),yaw(-1,75),down(10),hover()],'scout'),
 rotor('heavyTrim','武直 · 俯仰制动',[
  hover(),mousePitch(-18,'下压前移','慢慢压低机头。对比俯仰表与航迹，机头角度会先变化。'),
  up(6),steady(),hover(),mousePitch(12,'抬头观察','缓慢抬头，对比右侧高度和升降率。'),hover()],'heavy'),
 rotor('transportSeat','运直 · 座舱视野',[hover(),...viewDrill,hover()],'transport'),
 rotor('transportMode','运直 · 两种飞行姿态',[
  hover(),up(15),stage('切入平飞','KeyZ','cruise',1,'按一次模式键，观察旋翼倾转与水平速度的变化。'),
  yaw(1,42),steady(),stage('恢复垂直','KeyZ','vertical',1,'再按一次，等旋翼转到上方，注意仍有向前的惯性。'),hover()],'transport'),
 jet('highYo','高悠悠',yo(1),'oblique','flat'),
 jet('lowYo','低悠悠',yo(-1),'oblique','flat'),
 jet('cut','切圈',[
  {...yaw(1,52),title:'看外圈',tip:'先看两条线的间隔。红机保持宽弧，蓝机先跟着同向盘。'},
  combo({...yaw(1,46),title:'收小半径',tip:'同时给减速与右偏航。看速度和半径各自缩小多少。'},'KeyS'),
  {...yaw(1,64),title:'松开减速',tip:'只保留转向。蓝线进入红弧内侧，半径又会随速度回升。'},
  {...steady(.65),title:'穿过弧内',tip:'放平走一段直线。看蓝线怎样从圆弧变成弦。'},
  {...yaw(1,85),title:'接回圆弧',tip:'重新入弯，比较两条轨迹的出口方向。'},steady()],'top','wide'),
 jet('float','垂起 · 消速',[
  stage('平飞切垂起','KeyZ','vertical',1,'按一次切模式。速度表先保留平飞的读数，过渡结束还有前冲。'),
  stage('看余速','Balance','level',2.2,'保持平衡，先不悬停。观察左侧速度表和右侧高度表一起回落。'),
  {...hover(),tip:'开始悬停，比较主动制动和刚才滑行的速度曲线。'},up(9),hover(),
  stage('切回平飞','KeyZ','cruise',1,'留意喷口转向和翼面接手的时刻。'),steady()]),
 rotor('scoutBank','小鸟 · 压坡与止摆',[hover(),roll(1,31),steady(),hover(),roll(-1,31),steady(),hover()]),
 rotor('scoutDrift','小鸟 · 前移与收杆',[hover(),mousePitch(-16,'压头起步','先看机头，再看航迹。前冲比俯仰晚出现。'),up(9),
  {...steady(1),tip:'松开升力，按住平衡。看看回正后还会向前滑多远。'},hover(),yaw(1,90),hover()]),
 rotor('heavyBank','武直 · 偏航与横滚',[hover(),yaw(-1,50),roll(1,25),steady(),hover(),yaw(1,50),hover()],'heavy'),
 rotor('transportStop','运直 · 提前收杆',[hover(),mousePitch(-12,'压头前移','小幅连续下压，观察机身开始前移的时刻。'),up(8),
  {...steady(1.2),tip:'先调平，留意惯性。高度表和速度表不会同时停住。'},hover(),down(7),hover()],'transport'),
 jet('rate','快盘与慢盘',[
  {...yaw(1,67),title:'巡航入弯',tip:'保持偏航。比较表速、每秒转过的角度以及航迹半径。'},
  combo({...yaw(1,94),title:'加力盘',tip:'保持同向输入，加入加力。看红蓝两条线的间隔和角速度。'},'ShiftLeft'),
  {...yaw(1,48),title:'松加力',tip:'松开加力，继续转向。速度不会直接回落到巡航值。'},
  combo({...yaw(1,42),title:'慢盘',tip:'短暂减速。观察每秒转过的角度与半径怎样同时变化。'},'KeyS'),
  yaw(1,100),steady()],'top','flat')
]
export function makeSession(course,opt={},bindings={}){
 const s=new Flight(0,1,0,{...defaults,...opt,airframe:course.frame,startRange:0,startHeight:course.frame==='jet'?590:340,duration:0,shake:false,cockpit:true})
 s.targets=[];s.loadout=[];s.armed=false;s.magazines=[];s.bindings=bindings;s.tutor=true
 if(course.frame==='jet'){
  s.pos.set(0,590,opposed(course)?s.frame.cruise*s.speedFactor*1.55:course.scene==='top'?160:540)
  s.vel.set(0,0,-s.frame.cruise*s.speedFactor)
 }
 const run={s,course,motion:[],interval:.08,index:0,elapsed:0,completed:[],value:0,progress:0,trace:[s.pos.clone()],finished:false}
 if(course.pair){
  // The other pilot is a separate Flight. It keeps its own timeline even
  // when the player slows down, misses a cue or turns the other way.
  const peer=makeSession({...course,pair:''},opt,bindings).s
  peer.pos.copy(s.pos);peer.pos.y+=20
  if(opposed(course)){
   peer.pos.z*=-1;peer.yaw=Math.PI;peer.vel.z*=-1
  }else{
   peer.pos.x-=course.pair==='wide'?6:13
   peer.pos.z-=46*peer.speedFactor
   peer.pos.y-=12
  }
  s.trainingPeer=peer
  run.peerTrace=[peer.pos.clone()]
 }
 logMotion(run)
 return run
}
const opposed=c=>c.pair==='single'||c.pair==='double'
function movePeer(run,dt){
 const peer=run.s.trainingPeer
 if(!peer)return
 const {course}=run
 const turn=course.pair==='single'||course.pair==='double'?'KeyA':'KeyD'
 const straight=opposed(course)&&peer.time<1.55
 const key=k=>+(straight?k==='Balance':k===turn||(course.pair==='wide'&&k==='KeyW'))
 peer.step(dt,{...emptyInput(),key})
}
export const current=run=>run.course.steps[run.index]
export const requirement=st=>st.also?[st.id,st.also]:st.goal==='spiral'?[st.id,'ArrowDown']:st.id?[st.id]:[]
export function motionCue(st,opt){
 if(st.goal==='pointer')return '鼠标'+(st.amount*(opt.reverse?1:-1)>0?'下滑':'上滑')
 if(st.goal==='look')return '鼠标'+(st.amount>0?'右移':'左移')
 if(!st.id)return '松开'
 return ''
}
export const emptyInput=()=>({key:()=>0,dx:0,dy:0,pitch:0,yaw:0,lift:0,roll:0})
export function controlsFor(run){
 const st=current(run),ids=requirement(st)
 const dx=st.goal==='look'?Math.sign(st.amount)*3:0
 let dy=0
 if(st.goal==='pointer'){
  const {s}=run,{opt}=s
  // Scale the demonstration stroke, never the pilot's input. A fixed
  // six-pixel step can overshoot the band or stall at low sensitivity.
  let stroke=6
  if(run.course.id==='nose'){
   const perPixel=pointerScale(s)*pitchGain(opt)*s.frame.pitch*opt.pitchSens*.01*(s.pilot?opt.pitchCockpitSens*.01:1)
   stroke=24*rad*stepTime/perPixel
  }
  dy=Math.sign(st.amount)*(opt.reverse?1:-1)*stroke
 }
 return {...emptyInput(),key:k=>+ids.includes(k),dx,dy,demo:true}
}
const speed=s=>s.vel.length()
const wrap=d=>Math.atan2(Math.sin(d),Math.cos(d))
export function metricText(run){
 const {amount,goal}=current(run)
 if(goal==='pace')return Math.round(speed(run.s)*3.6)+' / '+Math.round(amount*run.s.speedFactor)+' km/h'
 const [factor,unit]=['pointer','look','yaw','pitch','roll','spiral'].includes(goal)?[1,'°']:goal==='height'?[1,' m']:goal==='speed'?[3.6*run.s.speedFactor,' km/h']:goal==='vertical'||goal==='cruise'?[100,'%']:[1,' s']
 const value=n=>Number((Math.abs(n)*factor).toFixed(unit===' s'?1:0))
 return value(run.value*amount<0?0:run.value)+' / '+value(amount)+unit
}
export function advance(run,control,dt=stepTime){
 const {s}=run
 if(run.finished||s.death)return
 const stage=current(run),{id,amount,goal}=stage
 const oldYaw=s.yaw,oldY=s.pos.y,oldSpeed=speed(s)
 const pressed=!!id&&control.key(id)>0
 if(control.demo&&(goal==='seat'||goal==='tail'))s.pilot=goal==='seat'
 if((goal==='vertical'||goal==='cruise')&&pressed&&s.vertical!==(goal==='vertical'))s.toggleMode()
 s.step(dt,control)
 movePeer(run,dt)
 run.elapsed+=dt
 if(s.death)return
 const sign=Math.sign(amount)
 // Grade the flown motion. Mouse, alternate keys and primary keys all
 // produce the same measured rates through Flight.steer().
 switch(goal){
  case 'pointer':
   if(!control.key('ArrowUp')&&!control.key('ArrowDown')&&Math.abs(s.drives[0].keys)<.01&&Math.abs(s.drives[0].pointer)>1e-4)
    run.value+=s.pitchRate*dt/rad
   break
  case 'still':run.value=!control.dy&&Math.abs(s.pitchRate)<2*rad?run.value+dt:0;break
  case 'seat':case 'tail':run.value=!s.overview&&s.pilot===(goal==='seat')?run.value+dt:0;break
  case 'rear':run.value=s.rear&&!s.overview?run.value+dt:0;break
  case 'look':run.value=s.freeLook?s.lookYaw/rad:0;break
  case 'release':run.value=!control.key('Rear')?run.value+dt:0;break
  case 'pace':{
   const valid=(amount>350?s.boost:pressed&&!s.boost)&&Math.abs(s.pitch)<.055&&Math.abs(s.bank)<.12
   const now=speed(s)*3.6/s.speedFactor
   run.value=valid?(Math.abs(now-amount)<=(amount>350&&s.opt.inertia>80?1.4:.5)?amount:Math.min(amount-1,now)):0
   break
  }
  case 'coast':run.value=!s.boost&&!control.key('KeyW')&&!control.key('KeyS')&&!control.key('ShiftLeft')&&!control.key('Space')?run.value+dt:0;break
  case 'recover':run.value=pressed&&!s.boost&&Math.abs(speed(s)/s.speedFactor-s.frame.top)<.8?run.value+dt:0;break
  case 'height':
   if(pressed&&(!stage.liftSide||liftPose(s,stage)))run.value+=s.pos.y-oldY
   break
  case 'speed':if(pressed)run.value+=(speed(s)-oldSpeed)/s.speedFactor;break
  case 'yaw':if(!stage.also||(pressed&&control.key(stage.also)))run.value+=wrap(s.yaw-oldYaw)/rad;break
  case 'pitch':if(!stage.also||(pressed&&control.key(stage.also)))run.value+=s.appliedPitch*dt/rad;break
  case 'roll':run.value+=s.appliedRoll*dt/rad;break
  case 'spiral':if(s.appliedPitch>.08&&s.appliedRoll<0)run.value-=s.appliedRoll*dt/rad;break
  case 'boost':if(s.boost)run.value+=dt;break
  case 'hover':run.value=s.assisted&&speed(s)<1?run.value+dt:0;break
  case 'level':run.value=s.balancing&&Math.abs(s.bank)<.1&&Math.abs(s.pitch)<.1?run.value+dt:0;break
  case 'vertical':run.value=s.vtolBlend;break
  case 'cruise':run.value=1-s.vtolBlend;break
 }
 // During a pitched climb, recover any initial sink before counting
 // net altitude gained. Negative progress is never rendered as ascent.
 if(!stage.liftSide)run.value=sign*Math.max(0,run.value*sign)
 run.progress=clamp(run.value/amount,0,1)
 if(s.time>=(run.sample??.08)||run.progress>=1-1e-8){
  logMotion(run)
  run.trace.push(s.pos.clone());run.sample=s.time+run.interval
  if(run.peerTrace)run.peerTrace.push(s.trainingPeer.pos.clone())
  if(run.trace.length>2200){run.trace.splice(0,300);run.peerTrace?.splice(0,300)}
 }
 if(run.progress>=1-1e-8){
  run.completed.push({time:s.time,seconds:run.elapsed,height:s.pos.y-s.floor(s.pos.x,s.pos.z),speed:speed(s)})
  if(run.index===run.course.steps.length-1){run.finished=true;return}
  run.index++;run.value=0;run.progress=0;run.elapsed=0
 }
}
export function rehearse(course,opt,bindings){
 const run=makeSession(course,opt,bindings)
 for(let i=0;i<120*65&&!run.finished&&!run.s.death;i++)advance(run,controlsFor(run))
 return run
}
