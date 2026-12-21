import {layoutFor,padLayouts,padValues,readPad} from './flight-pad.js'

const labels=[['lift','升降 / 速度'],['yaw','偏航'],['pitch','俯仰'],['roll','横滚']]
const sticks=['左摇杆 · 横向','左摇杆 · 纵向','右摇杆 · 横向','右摇杆 · 纵向']
const stick=(id,label)=>'<div><div class="padStick"><i data-stick="'+id+'"></i></div><small>'+label+'</small></div>'
export function padPanel(fields,opt){
 return '<div class="tuneBody padPanel"><div class="fields">'+
 '<div class="padTag"><b>飞行手柄</b><small>试用</small></div>'+fields+
 '<p>连接标准手柄，按一下手柄按键唤醒，再松开按键与摇杆。试飞时键盘可随时接管同一轴。</p>'+
 '<div id="response">'+padLegend(opt)+'</div></div>'+
 '<aside class="padDisplay"><b data-pad-status role="status">手柄已关闭</b>'+
 '<div class="padSticks">'+stick(0,'左摇杆')+stick(1,'右摇杆')+'</div>'+
 labels.map(([id,name])=>'<div class="padMeter"><span>'+name+'</span><i><em data-pad-meter="'+id+'"></em></i><output data-pad-value="'+id+'">0%</output></div>').join('')+
 '<p>圆点显示摇杆位置，横条显示消除死区后的输入。俯仰正值为抬头。</p></aside></div>'
}
export function padLegend(opt){
 const f=opt.airframe,jet=f==='jet',transport=f==='transport'
 const name=jet?'固定翼':transport?'运直':f==='scout'?'小鸟':'武直'
 const config=opt.padLayout==='off'?{...opt,padLayout:'standard'}:opt
 const layout=padLayouts[config.padLayout],map=layoutFor(config,f)
 const values={lift:map[1],yaw:map[0],roll:map[2],pitch:map[3]}
 const row=(k,v)=>'<div class="padRow"><span>'+k+'</span><b>'+v+'</b></div>'
 const cap=n=>n===10?'左摇杆按下':'右摇杆按下'
 return '<div class="tuneTitle">'+name+' · '+(config===opt?'当前映射':'默认映射预览')+'</div>'+
 labels.map(([id,name])=>row(name,sticks[values[id]]??'RT 加 / LT 减')).join('')+
 row('切换座舱',cap(layout.seat))+row(jet?'按住加力':'按住调平',cap(layout.assist))+
 (jet||transport?row('切换飞行模式','右侧面键 · B / ○'):'')+
 '<p>用于自定义训练和狗斗中的飞行。菜单、教学和其他操作保留键鼠控制。</p>'
}
export function monitorPad(root,opt){
 const box=root.querySelector('.padDisplay')
 if(!box)return
 const status=box.querySelector('[data-pad-status]')
 const dots=Array.from(box.querySelectorAll('[data-stick]'))
 const meters=labels.map(([id])=>[id,box.querySelector('[data-pad-meter='+id+']'),box.querySelector('[data-pad-value='+id+']')])
 function paint(){
  if(!box.isConnected||!box.closest('dialog')?.open)return
  const off=opt.padLayout==='off'
  const device=off?null:readPad()
  const current=padValues(device,opt,opt.airframe)
  const text=off?'手柄已关闭':device?'已连接 · 输入检测':'等待标准手柄'
  if(status.textContent!==text)status.textContent=text
  box.classList.toggle('connected',!!device)
  for(let i=0;i<dots.length;i++){
   const x=device?.axes[2*i]||0,y=device?.axes[2*i+1]||0
   const unit=31/Math.max(1,Math.hypot(x,y))
   dots[i].style.transform='translate('+x*unit+'px,'+y*unit+'px)'
  }
  for(const [axis,bar,label] of meters){
   const v=Math.round(current[axis]*(axis==='pitch'?-100:100))
   bar.style.transform='scaleX('+(v/100)+')'
   label.value=(v>0?'+':'')+v+'%'
  }
  requestAnimationFrame(paint)
 }
 requestAnimationFrame(paint)
}
