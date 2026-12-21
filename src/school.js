import {craft} from './tuning.js'
import {rotorLiftLimit} from './flight.js'
import {courses,requirement,motionCue} from './syllabus.js'
import {keyName} from './bindings.js'
import {drawBrief} from './brief-chart.js'

const fleet={
 jet:['固定翼','平盘、loop 与双机航迹','先看速度怎样改变转弯半径，再看两机交汇后各自的航迹。'],
 scout:['小鸟','悬停、偏航与止摆','比较机头指向和实际移动方向，练习俯仰与升力的配合。'],
 heavy:['武直','惯性、横滚与制动','看机身转正后还有多少侧移，对照座舱和机尾的反馈。'],
 transport:['运直','倾转、余速与视野','感受重机的动作延迟，比较垂直和平飞两种模式。']
}
const lessons={
 jet:[
  ['基础操控','speed','pitch','roll','heading','mouse','pace','seat','transition','float'],
  ['空间机动','loop','reverse','barrel','spiral','circle','eight'],
  ['双机实操','rate','single','double','cut','highYo','lowYo']
 ],
 scout:[['悬停与升降','hover','nose','precision'],['机身与惯性','scoutBank','scoutDrift']],
 heavy:[['武直操控','heavy','heavyTrim','heavyBank']],
 transport:[['运直操控','transport','transportSeat','transportMode','transportStop']]
}
// The language describes the controls and readouts of this game.
const notes={
 speed:['推力表显示当前输入，速度表反映飞机已经跑到多快。两者之间有惯性，松加力后速度还要一段时间才回落。','看热量条开始下降的时刻，再看速度表什么时候回到平飞区间。'],
 pitch:['俯仰绕机身横轴转动。抬头时地平线下移，压头时地平线上移。平衡键会把姿态拉回水平。','看机翼与地平线。机头归零时，垂直速度可能还没归零。'],
 roll:['横滚改变机翼倾角。机尾镜头会跟着转，换到座舱，用地平线判断转过了多少。','松键后机身还有余转。试着早一点松手，再用平衡键收住。'],
 heading:['偏航改变机头指向。转到北向时读数会跨过 0°，航迹仍然连续。','对照左右反打时的响应，注意转向速度经过零的瞬间。'],
 mouse:['鼠标每秒能带来的俯仰变化有限。持续滑动就持续转，快速甩一下只留下很短的余量。','按当前反转设置看鼠标提示。停手后等转速降到 2°/s 内，再往反方向滑。'],
 pace:['默认平飞上限 350 km/h，加力上限 450 km/h。松开后推力先退，速度逐渐回落，热量也开始消退。','高度和坡度保持稳定才方便比速度。目标读数会随本机的飞行速度倍率变化。'],
 seat:['座舱里可以转头看侧窗。观察键改变视线，松开后回到机头方向。机尾视角下同一个键改为后视。','比较舷窗、航向和机翼。只转头时航向应该保持稳定。'],
 transition:['切换模式要经过喷口倾转和速度交接。垂起时悬停键负责制动，平飞时同一按键可以加力。','切一次就等过渡条走完。比较两种模式下速度表的变化。'],
 float:['切垂起后有一段前冲。水平滑行逐渐衰减，离地高度也可能跟着掉。主动悬停能更快收住余速。','前两秒只调平。对比悬停前后速度曲线的斜率，留意停止下沉的时间。'],
 loop:['从侧面看，机头绕机身横轴持续上仰。飞机先爬升，过顶时倒飞，再沿下半圈回到水平。','看侧视航迹。过顶时机头角度会折返，步骤条记录累计俯仰，越过竖直后继续增加。'],
 reverse:['反向 loop 从压头开始。前半段先掉高再倒飞，后半段才把高度拉回来。','在侧视里找最低点，对比同一架飞机正向 loop 的速度变化。'],
 barrel:['绕机身纵轴滚满一周。机翼两次经过竖直，中间是倒飞，最后机腹重新朝下。','盯住地平线。复盘看横滚速度，接近一圈时给松键后的惯性留一点余量。'],
 spiral:['横滚同时给俯仰，机头就会围绕原来的航线转动。从正面看，轨迹从一个点展开成弧。','对照键显里的两枚键。只剩一个输入时，航迹形状和步骤进度都会改变。'],
 circle:['盘一圈转过 360°。例如 20 秒走完一圈，平均角速度就是 18°/s。半径还取决于同一段时间走了多远。','俯视看圆有多宽，读数看每秒转了多少。等入弯惯性过去再比较。'],
 eight:['八字由两段相反的圆弧连成。换向时角速度先减到零，再朝另一侧增长。','从俯视图检查交点。换向太晚会把两圈接成一段长直线。'],
 single:['两机从相对方向入场。交汇后从俯视看，一条轨迹顺时针，另一条逆时针，两段弧线围住同一片区域。','先看红蓝两条线的转向，再看它们在哪里交汇。可以切换俯视与机尾重复看。'],
 double:['两机对头交汇，在俯视图里都按同一时针方向盘旋。因为入场方向相反，两个圆心通常分居交点两边。','先看交汇点，再看红蓝圆心。复盘比较相同时间内两机走过的弧度。'],
 cut:['红机保持宽弧，蓝机改变速度和曲率。蓝线在圆内侧接出一段弦，再接回弯道，这一段就是本课的切圈。','在俯视图里看蓝线在哪一段离开外弧。用复盘比较收圈前后转速和速度的变化。'],
 highYo:['红机保持平盘，蓝机拉起离开原来的高度，把速度换成高度。过顶再压回原平面，俯视时弧线与红机拉开。','先看斜视的高差，再切到俯视。机头先越过水平，航迹随后到顶，留意两者的时间差。'],
 lowYo:['红机保持平盘，蓝机先下压进入低位，再抬头回到原平面。下降段增速，拉起段速度回落。','切换侧视和俯视。比较谷底前后的表速，再和高悠悠的弧顶做对照。'],
 rate:['表速、角速度和半径是三个读数。在这架固定翼上，速度上来时角速度也会变快，但走过的距离增加更多，圆弧会变宽。','红机一直匀速盘，蓝机先加力再减速。俯视看半径，复盘把曲线切到转向速度。'],
 hover:['悬停会同时压低水平和垂直速度。升降键改变推力，松手后机身还会沿原方向走一段。','右侧读离地高度。速度低于 1 m/s 才开始累计悬停时间。'],
 nose:['旋翼机正立时，从低头 '+rotorLiftLimit+'° 到抬头 '+rotorLiftLimit+'° 都有升力。先轻压机头爬升，悬停后再轻抬机头试一次。','俯仰角看机身，升降率看右侧。原本在下降时，升力会先减慢下沉。'],
 precision:['偏航只负责转机头，滑行惯性仍会带着机身移动。把升降和转向分开练，更容易看出误差。','每次转向后做一次悬停，比较前后的离地高度。'],
 scoutBank:['小鸟起滚快，机身归平时仍可能侧滑。调平只收姿态，悬停还会减掉速度。','在相反方向各做一次，比较松键后机身多转了多少。'],
 scoutDrift:['压头时升力的一部分带着机身前移。调平后水平速度需要时间衰减，提前收杆可以减小前冲。','看侧视图平移了多远，再看悬停后航迹在何处收住。'],
 heavy:['武直的滚转响应比小鸟慢。保持输入后转速逐渐爬升，反向时还要消掉之前的惯性。','比较第一次调平和最后一次悬停。看哪一步更快抑制机身横移。'],
 heavyTrim:['武直下压后先变姿态，再积累前移速度。调平以后剩下的前冲会让航迹继续拉长。','从机尾看机身，再从座舱看俯仰梯。悬停前后对比速度表。'],
 heavyBank:['偏航改变机头，横滚带来侧倾。把两个动作分开，能看清镜头跟随、机身朝向和侧移的先后。','先偏航，再横滚，注意航向读数和地平线分别在哪一步变化。'],
 transport:['运直惯性大，转向从起转到停住都需要更长时间。反向输入先抵消当前转速。','在回正前先观察转向速度降到零的时刻。比较两次悬停耗时。'],
 transportSeat:['运直座舱边框更宽，转头行程也比固定翼小。同一观察键在座舱控制视线，在机尾提供后视。','对照左右舷窗的边界。复盘中的观察角记录的是视线相对机头的变化。'],
 transportMode:['运直由两侧短舱倾转完成模式交接。垂直模式可悬停，平飞模式保留前进惯性，没有加力。','看两侧旋翼和速度表。切回垂直后先消掉余速，再检查高度。'],
 transportStop:['重机前移需要时间，停下也一样。先把姿态调平，再看速度剩多少，最后用悬停收住。','对比小鸟的前移与收杆课。注意相同的停手动作留下多长的滑行段。']
}
export const number=n=>String(n+1).padStart(2,'0')
export const listFor=frame=>lessons[frame].flatMap(([, ...ids])=>ids.map(id=>courses.findIndex(c=>c.id===id)))
export const courseNo=i=>number(listFor(courses[i].frame).indexOf(i))
export const principles=c=>notes[c.id]
const code=id=>craft[id].model||craft[id].name
const art=id=>'<i class="frameArt art-'+id+'"></i>'
export function school(host,{passed,bindings,preview,enter,close,practice}){
 let frame=null,selected=-1,st=0,projection,guide
 const q=s=>host.querySelector(s)
 const completion=id=>listFor(id).filter(i=>passed.has(courses[i].id)).length
 function header(){
  return '<div class="schoolNav"><button data-school-back>‹　'+(frame?'重新选机':'返回')+'</button><strong>飞行教学</strong><span>01　选择机型　/　<b>'+(frame?fleet[frame][0]:'')+'</b>　　02　选择课程</span><button data-school-close>关闭　×</button></div>'
 }
 function choose(){
  frame=null;selected=-1
  host.innerHTML=header()+'<div class="schoolIntro"><small>AIRSHIFT　 /　 FLIGHT SCHOOL</small><h1>今天飞哪一架？</h1><p>先选机型，再进课堂。每一课都能看原理、拆动作，也可以直接接管。</p></div><div class="fleetCards">'+Object.entries(fleet).map(([id,[name,tag]],n)=>{
   const total=listFor(id).length,count=completion(id)
   return '<button data-frame="'+id+'"><small>'+number(n)+'　/　'+code(id)+'</small>'+art(id)+'<strong>'+name+'</strong><span>'+tag+'</span><i class="progressLine" style="--passed:'+100*count/total+'%"></i><b>'+count+' / '+total+' 课 <em>选课　→</em></b></button>'
  }).join('')+'</div>'
 }
 function menu(id,i=-1){
  frame=id;selected=-1
  const chapters=lessons[id].map(([t],n)=>'<button data-chapter="'+n+'">'+t+'</button>')
  const jump=chapters.length>1?'<div class="chapterJump">'+chapters.join('')+'</div>':''
  host.innerHTML=header()+'<div class="syllabus"><aside><h2>'+fleet[id][0]+' <small>'+code(id)+'</small></h2>'+jump+'<div class="schoolRows">'+lessons[id].map(([title,...ids])=>'<p>'+title+'</p>'+ids.map(n=>{
   const k=courses.findIndex(c=>c.id===n),c=courses[k]
   return '<button data-lesson="'+k+'"><small>'+courseNo(k)+'</small>'+c.name+'<i>'+(passed.has(c.id)?'✓':c.steps.length+' 步')+'</i></button>'
  }).join('')).join('')+'</div></aside><div class="brief"></div></div>'
  if(i>=0){show(i);q('[data-lesson="'+i+'"]').scrollIntoView({block:'nearest'})}
  else q('.brief').innerHTML='<div class="welcomeBrief">'+art(frame)+'<small>'+listFor(frame).length+' 课　 /　 已通过 '+completion(frame)+' 课</small><h2>'+fleet[id][1]+'</h2><p>'+fleet[id][2]+'</p><b>选择左侧课程，查看动作分解</b></div>'
 }
 function show(i){
  selected=i
  const c=courses[i],texts=notes[c.id]
  guide=preview(c);st=0;projection=c.scene
  for(const el of host.querySelectorAll('[data-lesson]'))el.setAttribute('aria-pressed',String(+el.dataset.lesson===i))
  q('.brief').innerHTML='<div class="briefBody"><div class="briefTitle"><small>第 '+courseNo(i)+' 课</small><h2>'+c.name+'</h2><span>'+c.steps.length+' 步　/　示范 '+guide.s.time.toFixed(1)+' 秒</span></div>'+
   (guide.fallback?'<p class="focusNote">本机自定义参数下示范未能完整飞完。本课临时使用基础飞行参数，保留当前键位与鼠标方向。</p>':'')+'<p>'+texts[0]+'</p><div class="briefDiagram"><canvas width="1060" height="306" aria-label="示范航迹"></canvas><button data-projection></button><small>蓝　示范'+(c.pair?'　　<i>红　陪飞</i>':'')+'</small></div>'+
   '<div class="briefSteps">'+c.steps.map((s,n)=>'<button data-phase="'+n+'" aria-label="第 '+(n+1)+' 步 '+s.title+'" title="'+s.title+'">'+number(n)+'</button>').join('')+'</div>'+
   '<div class="briefStep"></div><p class="focusNote"><b>观察重点</b> '+texts[1]+'</p></div>'+
   '<div class="briefLaunch">'+(frame==='transport'?'':'<button data-duel-brief>模拟对练</button>')+'<button data-start-lesson="demo">▷　观看示范</button><button data-start-lesson="practice">开始实操　→</button></div>'
  q('.brief').scrollTop=0
  step()
 }
 function step(){
  const current=courses[selected].steps[st]
  for(const el of host.querySelectorAll('[data-phase]'))el.setAttribute('aria-pressed',String(+el.dataset.phase===st))
  const keys=[...requirement(current).map(k=>(guide.s.bindings||bindings)[k].filter(Boolean).map(keyName).join(' / ')),motionCue(current,guide.s.opt)].filter(Boolean)
  q('.briefStep').innerHTML='<strong>'+current.title+'</strong><kbd>'+keys.join(' + ')+'</kbd><span>'+current.tip+'</span>'
  q('[data-projection]').textContent=({top:'俯视',side:'侧视',front:'正视',oblique:'斜视'})[projection]+'　↻'
  drawBrief(q('canvas'),guide,st,projection)
 }
 function back(){if(frame)choose();else close()}
 host.onclick=e=>{
  const el=e.target.closest('button')
  if(!el)return
  const d=el.dataset
  if(d.frame)menu(d.frame)
  if(d.chapter!=null){
   const row=host.querySelectorAll('.schoolRows p')[+d.chapter]
   const list=q('.schoolRows')
   list.scrollTop+=row.getBoundingClientRect().top-list.getBoundingClientRect().top-6
  }
  if(d.lesson!=null)show(+d.lesson)
  if(d.phase!=null){st=+d.phase;step()}
  if(d.projection!=null){projection=({top:'side',side:'front',front:'oblique',oblique:'top'})[projection];step()}
  if(d.schoolBack!=null)back()
  if(d.schoolClose!=null)close()
  if(d.duelBrief!=null)practice(frame)
  if(d.startLesson)enter(selected,d.startLesson==='practice',guide)
 }
 return {back,open(i){host.hidden=false;if(i==null)choose();else menu(courses[i].frame,i)}}
}
