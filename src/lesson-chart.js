// Align the reference by step, so a late start on one action doesn't shift
// every subsequent action. Vertical gridlines are the actual step boundaries.
const series={
 pace:['速度','km/h',s=>s.vel.length()*3.6],
 pitch:['俯仰速度','°/s',s=>s.appliedPitch*180/Math.PI],
 roll:['横滚速度','°/s',s=>s.appliedRoll*180/Math.PI],
 turn:['转向速度','°/s',s=>s.headingRate*180/Math.PI],
 climb:['升降率','m/s',s=>s.vel.y],
 gaze:['观察角','°',s=>s.lookYaw*180/Math.PI]
}
export function logMotion(run){
 const {s}=run
 const row={t:s.time,x:s.pos.x,y:s.pos.y,z:s.pos.z,bank:s.bank,yaw:s.yaw,nose:s.pitch}
 for(const [name,[,,read]] of Object.entries(series))row[name]=read(s)
 run.motion.push(row)
 if(run.motion.length>3600){
  run.motion=run.motion.filter((_,i)=>i%2===0)
  run.interval*=2
 }
}
function channel(course){
 if(course.id==='nose')return 'climb'
 if(course.steps.some(st=>st.goal==='look'))return 'gaze'
 if(course.scene==='top')return 'turn'
 if(course.scene==='front')return 'roll'
 if(course.steps.some(st=>['pitch','pointer'].includes(st.goal)))return 'pitch'
 return course.frame==='jet'?'pace':'climb'
}
export function showChart(host,run,ref,single){
 const start=single<0?0:single,end=single<0?run.completed.length:single+1
 const begin=(r,i)=>r.completed[i-1]?.time??0
 const first=begin(run,start),last=begin(run,end)
 const data=run.motion.filter(p=>p.t>=first&&p.t<=last)
 const standard=ref.motion.filter(p=>p.t>=begin(ref,start)&&p.t<=begin(ref,end)).map(p=>{
  let i=start
  while(i<end-1&&p.t>ref.completed[i].time)i++
  const ratio=(p.t-begin(ref,i))/ref.completed[i].seconds
  return {...p,t:begin(run,i)+ratio*run.completed[i].seconds}
 })
 if(!data.length||!standard.length||last<=first)return
 const preferred=channel(run.course)
 const all=[...new Set([preferred,'pace','climb','pitch','roll','turn'])]
 host.innerHTML='<div><select aria-label="复盘曲线">'+all.map(key=>'<option value="'+key+'">'+series[key][0]+'</option>').join('')+'</select><span>实操</span><span>示范</span><b></b></div><canvas width="1360" height="182" aria-label="逐步对齐的实操与示范曲线"></canvas>'
 const canvas=host.querySelector('canvas'),c=canvas.getContext('2d'),picker=host.querySelector('select')
 const left=87,right=canvas.width-12,w=right-left,h=canvas.height-36
 const x=t=>left+w*(t-first)/(last-first)
 function draw(t=last){
  const key=picker.value,unit=series[key][1]
  const values=data.concat(standard).map(p=>p[key])
  const lo=Math.min(0,Math.floor(Math.min(...values))),hi=Math.max(1,Math.ceil(Math.max(...values)))
  const y=v=>14+h*(1-(v-lo)/(hi-lo))
  c.clearRect(0,0,canvas.width,canvas.height)
  c.fillStyle='#a2bfc9';c.font='19px monospace';c.textAlign='right'
  c.fillText(hi,left-16,24);c.fillText(lo,left-16,h+19)
  c.fillStyle='#c7edff26'
  for(const v of new Set([lo,0,hi]))c.fillRect(left,y(v),w,1.7)
  for(let i=start;i<=end;i++)c.fillRect(x(begin(run,i)),11,2,h+7)
  for(const [rows,color,dash] of [[standard,'#b3c6d9',[12,7]],[data,'#63f7c9',[]]]){
   c.strokeStyle=color;c.setLineDash(dash);c.lineWidth=3;c.beginPath()
   for(const p of rows)c.lineTo(x(p.t),y(p[key]))
   c.stroke()
   const pt=rows.reduce((a,b)=>Math.abs(a.t-t)<Math.abs(b.t-t)?a:b)
   c.beginPath();c.fillStyle=color;c.arc(x(pt.t),y(pt[key]),6,0,Math.PI*2);c.fill()
   host.querySelector(dash.length?'span+span':'span').textContent=(dash.length?'示范 ':'实操 ')+pt[key].toFixed(1)+' '+unit
  }
  c.fillStyle='#e3ffff96';c.fillRect(x(t),6,2,h+20)
  host.querySelector('b').textContent=(t-first).toFixed(1)+' s'
 }
 picker.onchange=()=>draw()
 canvas.onpointermove=e=>{
  const u=(e.offsetX*canvas.width/canvas.clientWidth-left)/w
  draw(first+Math.max(0,Math.min(1,u))*(last-first))
 }
 canvas.onpointerleave=()=>draw()
 draw()
}
