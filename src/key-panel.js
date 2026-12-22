import {isWindows} from './flight04.js'
import {actions,keyName,keyScheme} from './bindings.js'

// Windows has different secondary keys on the jet and rotorcraft.
// Show the selected aircraft there so an edit always targets a visible key.
export function keyPanel(opt,bindings,personal=false){
 const scheme=keyScheme(bindings),windows=isWindows(scheme),jet=opt.airframe==='jet'
 const choose=(id,name,note)=>'<button data-keyset="'+id+'" aria-pressed="'+(scheme===id)+'"><b>'+name+'</b><small>'+note+'</small></button>'
 const presets='<div class="keysets">'+choose('pc213','默认键位 · PC','左 Shift 抬头 / 左 Ctrl 压头 · 空格加力')+
  choose('default','旧版方向键','原键位图 · ↑ / ↓ 俯仰 · 不占用鼠标侧键')+
  choose('author','作者预设 · Kiana','侧键 4 压头 / 5 抬头 · 固定翼 Caps 观察')+
  choose('windows','Windows · 04 A','沿用 02 主映射 · 直升机左 Ctrl 下降')+
  choose('windowsB','Windows · 04 B','直升机左 Shift 左滚 · 左 Ctrl 右滚')+
  (personal||scheme==='custom'?choose('custom','我的键位','最近一次手动设置'):'')+'</div>'
 const cell=(id,slot,label)=>{
  const code=bindings[id][slot],key=keyName(code)
  return '<button data-bind="'+id+'" data-slot="'+slot+'" aria-label="'+label+(slot?'副键':'主键')+'">'+(code?'<kbd>'+key+'</kbd>':'—')+'</button>'
 }
 const row=(label,id,axis='',other='')=>'<div class="vehicleRow"><span>'+label+'</span>'+
  (axis?'<button data-tab="flight" class="axisCell" title="在飞行手感中设置鼠标方向"><i>'+axis+'</i> 鼠标</button>':'')+
  cell(id,axis&&id.startsWith('Arrow')&&bindings[id][0]===id?1:0,label)+(other?cell(other,0,label):axis?'':cell(id,1,label))+'<em>／</em></div>'
 const group=(label,content)=>'<section><h3>'+label+'</h3>'+content+'</section>'
 const basic=row(windows&&!jet?'升力 / 加速':'加速','KeyW')+row(windows&&!jet?'降高 / 减速':'减速','KeyS')+
  row('上仰','ArrowDown',opt.reverse?'↓':'↑')+row('下俯','ArrowUp',opt.reverse?'↑':'↓')+
  row('左翻滚','KeyQ',opt.axis==='yaw'?'':'←')+row('右翻滚','KeyE',opt.axis==='yaw'?'':'→')+
  row('左偏航','KeyA',opt.axis==='roll'?'':'←')+row('右偏航','KeyD',opt.axis==='roll'?'':'→')+
  row('观察后方','Rear')
 const others=name=>actions.filter(o=>o.group===name).map(o=>row(o.label,o.id)).join('')
 return '<div class="vehicleKeys"><div class="vehicleScroll">'+
  (windows&&jet?'':group('空中载具（直升机）',basic+row('飞行平衡辅助','Balance')+row('辅助悬停','Space')+(windows&&opt.airframe==='transport'?row('飞行模式切换','KeyZ'):'')))+
  (windows&&!jet?'':group('空中载具（战斗机）',row('加力','Space','','ShiftLeft')+basic+row('飞行模式切换','KeyZ')))+
  group('通用载具',others('功能'))+group('系统',others('系统'))+
  '<details><summary>更多备用键</summary>'+['ArrowDown','ArrowUp','KeyA','KeyD','ShiftLeft'].map(id=>row(actions.find(a=>a.id===id).label,id)).join('')+'</details></div>'+
  '<aside><h3>键位预设</h3>'+presets+'<h3>当前正在配置</h3><div class="globalIdentity"><svg viewBox="0 0 80 100"><path fill="#a5afae" d="M27 63V51Q21 48 20 39Q13 31 18 26Q15 4 40 4Q65 4 62 26Q67 31 60 39Q59 48 53 51V63L71 68Q78 72 80 90H0Q2 72 9 68Z"/></svg><div>'+(windows?'<b>'+(jet?'固定翼':'直升机')+'</b><p>按机型切换。两组均为配置快照，未确认出厂预设。</p>':'<b>全局</b><p>应用于所有机型。相同操作共享键位。</p>')+'</div></div>'+
  '<div class="bindTip" role="status">点击键位再按键，重复键位会互换。Delete 清除副键，Esc 取消。鼠标方向由飞行手感控制。</div>'+
  (windows?'<p>'+(jet?'A、B 两组的固定翼沿用同一主映射。鼠标左右横滚，空格辅助悬停。':'空格或 W 增加升力，F 辅助悬停。'+(scheme==='windowsB'?'Q / E 仍可横滚，S 下降，右 Shift 加力。俯仰侧键沿用主映射。':''))+'手动改键保存为全局「我的键位」。</p>':'<p>在「更多备用键」里可同时调整方向键与侧键。切换预设保留灵敏度。重置本页恢复默认键位。</p>')+'</aside></div>'
}
