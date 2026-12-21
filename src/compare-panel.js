import {pitchTrace,jetRollTrace} from './jet-reference.js'
import {tracks,rollTrace,replayKeys,driftTrace,jetTurn,heavyRollTrace} from './flight-comparison.js'
import {followTrack} from './follow.js'
import {keyName} from './bindings.js'
import {craft} from './tuning.js'

const items={
 scout:[['seat','座舱 · 机头朝向'],['bank','座舱 · 机身倾角'],['roll','横滚一圈'],['check','第三人称 · 转向'],['drift0','水平位移']],
 heavy:[['taps','座舱 · 短按偏航'],['heavy0','座舱 · 横滚换向'],['heavy1','机尾 · 连续左右滚'],['heavy2','机尾 · 短滚复核 A'],['heavy3','机尾 · 短滚复核 B'],['drift1','水平位移 A'],['drift2','水平位移 B']],
 jet:[['jet','巡航 · 持续转向'],['jetRoll','巡航 · 短按横滚'],['reversal','巡航 · 俯仰反打'],['push','巡航 · 压头转向'],['pull-release','巡航 · 拉起松键']]
}
const teal='#64efd0',white='#edf4f9',amber='#e8bc69'
const wrap=v=>Math.atan2(Math.sin(v*Math.PI/180),Math.cos(v*Math.PI/180))*180/Math.PI
const mean=list=>list.reduce((s,v)=>s+v,0)/list.length
const range=v=>[Math.min(...v),Math.max(...v)]
const project=(from,to,span)=>v=>span[0]+(v-from)/(to-from)*(span[1]-span[0])

function seriesFor(id,opt){
 if(id==='jetRoll')return jetRollTrace(opt)
 if(['reversal','push','pull-release'].includes(id))return pitchTrace(id,opt)
 if(id.startsWith('drift')){
  const input=tracks.drift[Number(id.slice(-1))]
  const trace=driftTrace(input,opt)
  let x=0,z=0,sx=0,sz=0
  const path=trace.trajectory.map(([t,,,vx,vz,ux,uz,yaw])=>{
   const point=[t,x,z,sx,sz,yaw]
   x+=vx/input.hz;z+=vz/input.hz;sx+=ux/input.hz;sz+=uz/input.hz
   return point
  })
  return {path,rows:path.map(([t,x,z,a,b])=>[t,Math.hypot(x,z),Math.hypot(a,b)]),
   note:'北朝上，箭头表示机头朝向。按录像中的俯仰、倾角和朝向，给定初速后推算水平位置。鼠标的实际移动距离未知。',
   origin:input.fromSec,unit:' m',error:mean(path.map(([,x,z,a,b])=>Math.hypot(x-a,z-b)))}
 }
 let rows,origin,note,events
 if(id==='roll'){
  rows=rollTrace(opt).trajectory;origin=tracks.roll.fromSec
  events={E:[[0,tracks.roll.frames]],W:[[0,132]]}
  note='按住右横滚约 1.68 秒再松开。曲线会继续记录松键后的转动，累计角度可以超过一圈。'
 }else if(id.startsWith('heavy')){
  const trace=tracks.heavyRoll[Number(id.slice(-1))]
  rows=heavyRollTrace(trace,opt).trajectory;origin=trace.fromSec;events=trace.keys
  note=trace.seat?'按录像的先右滚、再左滚重放。倾角相对片段起点计算，松键后还会继续滚动。':
    '对比尾翼在画面中的相对倾角，已扣除镜头跟转。'+(id==='heavy1'?'原片 8.85 秒处快速反向，注意松键后三帧就按下反向键时，机身仍在继续转动。':'这段短滚单独用于复核，初始姿态按水平估计。')
 }else if(id==='jet'){
  rows=jetTurn(opt).trajectory;origin=tracks.jet.fromSec;events={D:[[0,841]]}
  note='右转键在片段开始前已按住 0.75 秒。以起始机头方向为零，累计转角。对照时关闭自动返场。'
 }else{
  const input=id==='check'?tracks.check:id==='taps'?tracks.heavyTaps:tracks.seat
  const run=replayKeys(input,opt)
  rows=run.trajectory.map(([t,h,v,b,c])=>id==='bank'?[t,b,c]:[t,h,v])
  origin=input.fromSec;events=input.keys
  note=input.seat?'给定画面中的俯仰角，重放'+(id==='taps'?'两组偏航短按':'偏航和横滚键')+'。用当前设置计算机头朝向与倾角。没有记录鼠标原始输入。':
   '这段转向单独用于复核。画面未显示初始倾角，按水平姿态起步，只重放键盘动作。'
 }
 const angles=id==='roll'||id==='jet'
 return {rows,events,origin,note,unit:'°',error:mean(rows.map(p=>Math.abs(angles?p[1]-p[2]:wrap(p[1]-p[2]))))}
}

function paint(canvas,series,baseline,index,classic){
 const {rows,path,unit}=series
 const ctx=canvas.getContext('2d')
 const W=canvas.width,H=canvas.height,pad=23
 ctx.clearRect(0,0,W,H);ctx.font='21px "Bahnschrift",Arial,sans-serif';ctx.lineJoin='round';ctx.lineCap='round'
 let X,Y
 if(path){
  const all=classic?[...path,...baseline.path]:path
  const [x0,x1]=range(all.flatMap(p=>[p[1],p[3]])),[z0,z1]=range(all.flatMap(p=>[p[2],p[4]]))
  const scale=Math.min((W-140)/Math.max(1,x1-x0),(H-98)/Math.max(1,z1-z0))
  X=v=>(v-(x0+x1)/2)*scale+W/2
  Y=v=>(v-(z0+z1)/2)*scale+H/2
  ctx.strokeStyle='#7eaaa93a';ctx.lineWidth=1.25
  ctx.beginPath()
  const gap=10*Math.ceil(56/scale/10)
  for(let x=X(0)% (gap*scale);x<W;x+=gap*scale){ctx.moveTo(x,0);ctx.lineTo(x,H)}
  for(let z=Y(0)% (gap*scale);z<H;z+=gap*scale){ctx.moveTo(0,z);ctx.lineTo(W,z)}
  ctx.stroke()
  ctx.fillStyle=white;ctx.fillText('↑ N',W-69,40)
  ctx.fillText('每格 '+gap+' m',pad,H-pad)
 }else{
  const values=rows.flatMap(p=>p.slice(1)).concat(classic?baseline.rows.map(p=>p[2]):[])
  const [lo,hi]=range(values)
  const margin=Math.max(2,(hi-lo)*.13)
  X=project(0,rows.at(-1)[0],[90,W-46])
  Y=project(lo-margin,hi+margin,[H-45,19])
  ctx.strokeStyle='#7eaaa93a';ctx.lineWidth=1.45;ctx.fillStyle='#bbced7'
  ctx.beginPath()
  for(let n=0;n<=4;n++){
   const t=n*rows.at(-1)[0]/4,x=X(t),v=lo+(hi-lo)*n/4,y=Y(v)
   ctx.moveTo(x,13);ctx.lineTo(x,H-46)
   ctx.moveTo(90,y);ctx.lineTo(W-44,y)
   ctx.textAlign='right';ctx.fillText(Math.round(v)+unit,77,y+6)
   ctx.textAlign='center';ctx.fillText((Math.round(t*10)/10)+'s',x,H-13)
  }
  ctx.stroke()
  const cursor=X(rows[index][0])
  ctx.beginPath();ctx.moveTo(cursor,14);ctx.lineTo(cursor,H-45);ctx.strokeStyle='#dbf8ff78';ctx.lineWidth=2;ctx.stroke()
 }
 const line=(trace,ref,color,dotted)=>{
  const points=path?trace.path:trace.rows
  const i=ref?1:path?3:2
  const coords=p=>path?[X(p[i]),Y(p[i+1])]:[X(p[0]),Y(p[i])]
  ctx.save();ctx.strokeStyle=ctx.fillStyle=color;ctx.lineWidth=ref?4:4.5
  if(dotted)ctx.setLineDash([10,9])
  ctx.beginPath()
  for(const row of points)ctx.lineTo(...coords(row))
  ctx.stroke();ctx.setLineDash([])
  const [x,y]=coords(points[index])
  ctx.beginPath()
  if(path){
   ctx.translate(x,y);ctx.rotate(points[index][5]*Math.PI/180)
   ctx.moveTo(0,-17);ctx.lineTo(11,13);ctx.lineTo(0,6);ctx.lineTo(-11,13);ctx.closePath()
  }else ctx.arc(x,y,7.5,0,Math.PI*2)
  ctx.strokeStyle='#0a1f2b';ctx.lineWidth=3;ctx.stroke();ctx.fill()
  ctx.restore()
 }
 if(classic)line(baseline,false,amber,true)
 line(series,true,white,true)
 line(series,false,teal,false)
}

export function mountComparison(root,opt,onDone,bindings,onFollow=null){
 const view=document.createElement('section')
 view.className='compareFlight'
 const list=items[opt.airframe]
 view.innerHTML=`<div class="compareTop"><b>录屏对照</b><span>${craft[opt.airframe].name}</span><select aria-label="对照片段">${list.map(([id,label])=>'<option value="'+id+'">'+label+'</option>').join('')}</select></div>
  <div class="compareLegend"><span>录像 <b></b></span><span><i data-series>当前设置</i> <b></b></span><label><input type="checkbox"><i data-baseline>经典预设</i> <b></b></label><span>平均偏差 <b></b></span></div>
  <canvas width="1416" height="448" aria-label="录像、当前设置与对照档曲线"></canvas>
  <div class="compareScrub"><button type="button" data-playback>播放</button><input type="range" min="0" step="1" value="0" aria-label="回放进度"><output></output></div>
  <div class="compareTime"><span></span><div></div></div>
  <p></p><div class="compareReview" hidden><label><input type="checkbox">查看本次跟飞</label><select aria-label="跟飞复盘"><option value="yaw">机头朝向</option><option value="pitch">俯仰</option><option value="roll">横滚</option></select><small></small></div>
  <div class="tuneBar"><small>仅在本机回放数字记录</small><button type="button" data-follow hidden>座舱跟飞</button><button type="button" class="primary" data-done>返回手感设置</button></div>`
 root.replaceChildren(view)
 const pick=q=>view.querySelector(q)
 const canvas=pick('canvas'),picker=pick('select'),play=pick('[data-playback]'),bar=pick('[type=range]'),toggle=pick('[type=checkbox]')
 const fields=view.querySelectorAll('.compareLegend b')
 const review=pick('.compareReview'),reviewAxis=pick('.compareReview select'),useTrial=pick('.compareReview input')
 const start=pick('[data-follow]'),results=new Map()
 let series,baseline,frame=0,running=false,anim=0,labels
 function show(i){
  const {rows,events,unit,origin}=series
  frame=Math.min(rows.length-1,Math.max(0,Math.round(i)))
  bar.value=frame
  const [t,reference,now]=rows[frame]
  const values=[reference,now,baseline.rows[frame][2],series.error]
  fields.forEach((el,k)=>el.textContent=k===2&&!toggle.checked?'':values[k].toFixed(k===3?2:1)+unit)
  pick('output').textContent=t.toFixed(2)+' / '+rows.at(-1)[0].toFixed(2)+' s'
  pick('.compareTime span').textContent='原片 '+(origin+t).toFixed(2)+' s'
  for(const [name,el] of labels)el.classList.toggle('on',events[name].some(([a,b])=>t*60>=a&&t*60<b))
  paint(canvas,series,baseline,frame,toggle.checked)
 }
 function stop(){
  cancelAnimationFrame(anim);running=false;play.textContent='播放'
 }
 function select(){
  stop()
  series=seriesFor(picker.value,opt)
  const taps=picker.value==='taps'&&opt.motionCurve==='recorded'
  const jet=opt.airframe==='jet'&&opt.motionCurve==='recorded'
  const otherCruise=opt.cruise16===true?'v214':true
  const rotor=opt.motionCurve==='recorded'&&!jet&&!taps&&!series.path
  let other='classic',label='经典预设'
  if(jet){other={...opt,cruise16:otherCruise};label=otherCruise===true?'2.0.15':'2.0.14'}
  if(taps){other={...opt,keyMouse:!opt.keyMouse};label=opt.keyMouse?'协同关':'协同开'}
  if(rotor){other={...opt,rotor64:!opt.rotor64};label=opt.rotor64?'2.0.15':'第 64 包'}
  baseline=seriesFor(picker.value,other)
  pick('[data-baseline]').textContent=label
  if(jet||rotor)series.note+=' 另一档的平均偏差为 '+baseline.error.toFixed(2)+series.unit+'。'
  if(taps)series.note+=' 切换协同对照只改变偏航短按的响应。对照档平均偏差 '+baseline.error.toFixed(2)+'°。'
  const track=followTrack(picker.value),result=results.get(track)
  start.hidden=!onFollow||!track
  review.hidden=!result
  const showTrial=result&&useTrial.checked
  reviewAxis.hidden=!showTrial
  toggle.parentElement.hidden=!!showTrial
  toggle.disabled=!!showTrial
  pick('[data-series]').textContent=showTrial?'本次跟飞':'当前设置'
  if(showTrial){
   toggle.checked=false
   const name=reviewAxis.value,col={yaw:0,pitch:1,roll:2}[name]
   series.rows=result.samples.map((sample,i)=>[sample.time,track.rows[i][col],sample[name]])
   series.error=mean(series.rows.map(p=>Math.abs(wrap(p[1]-p[2]))))
   series.note='白色虚线是原片读数，绿色实线是你的操作。按键提示来自原片，已换成你的绑定。取消勾选可回到自动对照。'
   pick('.compareReview small').textContent='平均指向偏差 '+result.pointing.toFixed(2)+'°'
  }else pick('.compareReview small').textContent=''
  bar.max=series.rows.length-1;pick('p').textContent=series.note
  const box=pick('.compareTime div')
  box.innerHTML=Object.keys(series.events||{}).map(k=>{
   const [main,alt]=bindings[k]||bindings['Key'+k]
   const code=k.startsWith('Arrow')&&alt?alt:main||alt
   return '<kbd data-move="'+k+'">'+keyName(code)+'</kbd>'
  }).join('')
  labels=[...box.querySelectorAll('kbd')].map(el=>[el.dataset.move,el])
  if(series.path)box.textContent='水平距离从片段起点算起'
  show(0)
 }
 picker.onchange=()=>{useTrial.checked=false;select()}
 start.onclick=()=>{
  const track=followTrack(picker.value)
  if(!track||!onFollow)return
  stop()
  onFollow(track,result=>{
   if(result){
    results.set(track,result)
    useTrial.checked=true
    reviewAxis.value=picker.value==='bank'?'roll':'yaw'
    select()
   }
   start.focus({preventScroll:true})
  })
 }
 useTrial.onchange=reviewAxis.onchange=select
 toggle.onchange=()=>show(frame)
 bar.oninput=()=>{stop();show(+bar.value)}
 canvas.onpointerdown=e=>{
  if(series.path)return
  stop()
  const time=(e.offsetX/canvas.clientWidth*canvas.width-90)/(canvas.width-136)*series.rows.at(-1)[0]
  show(series.rows.reduce((best,r,j)=>Math.abs(r[0]-time)<Math.abs(series.rows[best][0]-time)?j:best,0))
 }
 play.onclick=()=>{
  if(running){stop();return}
  if(frame>=series.rows.length-1)show(0)
  const start=performance.now()-1000*series.rows[frame][0]
  running=true;play.textContent='暂停'
  const tick=now=>{
   const t=(now-start)/1000
   let n=frame
   while(n<series.rows.length-1&&series.rows[n+1][0]<=t)n++
   if(frame!==n)show(n)
   if(frame>=series.rows.length-1)stop()
   else anim=requestAnimationFrame(tick)
  }
  anim=requestAnimationFrame(tick)
 }
 const cleanup=()=>{stop();view.remove()}
 pick('[data-done]').onclick=()=>{cleanup();onDone(false)}
 select()
 return cleanup
}
