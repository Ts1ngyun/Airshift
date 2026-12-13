import {units} from './units.js'
import {makeMagazine} from './magazine.js'
import {cards} from './stage.js'
import {mountCalibration} from './calibrate.js'
import {mountFit} from './fit.js'
import {defaults,presets,Flight,axisRate,keyRollGain,jetBoost} from './flight.js'
import {actions,keyName,rebind,makeBindings} from './bindings.js'
import {shotProfile,craft,loadoutsFrom,loadoutFor,equipment,slotNames,incoming,radarCue,defaultHeight} from './tuning.js'
import {feelFrom,feelFields,hasDrop,setFeel} from './feel.js'
import {localModel,localStatus,importLocalModel,clearLocalModel,orientLocalModel,
 restoreLocalModels,modelRemembered,rememberLocalModel,storageUnavailable} from './local-model.js'

const tabs={flight:'飞行手感',sensitivity:'灵敏度',keys:'键位',ballistics:'弹道',missiles:'导弹',practice:'练习',display:'视听'}
const fields={
 flight:['axis','reverse','scoutKeyRoll','liftPower','descentPower','flightSpeed','sink','inertia','level','follow','drift'],
 sensitivity:['sensitivity','mouseResponse','firstSens','zoomSens','pitchSens','rollSens','yawSens',
  'pitchCockpitSens','rollCockpitSens','yawCockpitSens'],
 ballistics:['startRange','rangeScale','dropScale','travelScale','showArc'],
 missiles:['showTypes'],
 practice:['scoring','startHeight','markDelay','groundPace','aaAccuracy','wavePace','waveScale','defense','telemetry'],
 display:['duration','quality','modelDetail','fov','volume','shake','cockpit']
}
const range=(id,label,min,max,unit='%')=>({id,label,min,max,unit})
const waveFields=incoming.flatMap((spec,type)=>spec?[{
 ...range('waveSpeed-'+type,spec.name+'来袭速度',50,200),type:String(type),spec
}]:[])
function waveSpeedsFrom(saved){
 const values={}
 if(!saved||Array.isArray(saved)||typeof saved!=='object')return values
 for(const {type,min,max} of waveFields){
  if(!Object.hasOwn(saved,type))continue
  const value=saved[type]
  if(Number.isInteger(value)&&value>=min&&value<=max&&value!==100)values[type]=value
 }
 return values
}
const lobbyOnly=id=>id==='markDelay'||id==='duration'||id==='scoring'
const controls=[
 range('drift','水平滑行惯性',55,160),
 range('mouseResponse','鼠标响应速度',0,100),
 {id:'startHeight',label:'起始离地高度',items:[[0,'按机型'],...[20,30,45,70,120,180,260,320,350,400,500,600,800,1000,1100].map(x=>[x,x+' m'])]},
 {id:'markDelay',label:'高威胁触发',items:[[0,'关闭'],...[15,30,45,60,90].map(n=>[n,'存活 '+n+' 秒'])]},
 range('aaAccuracy','AA 准度',0,100),
 range('groundPace','移动靶速度',0,180),
 range('wavePace','来袭频率',50,180),
 {id:'scoring',label:'耐久规则',items:[['viewer','Viewer 对照'],['classic','经典 5.2']]},
 {id:'defense',label:'规避辅助',items:[[true,'启用热诱'],[false,'仅靠机动']]},
 {id:'telemetry',label:'飞行数据',items:[[true,'显示'],[false,'隐藏']]},
 {id:'cockpit',label:'第一人称座舱',items:[[true,'显示'],[false,'隐藏']]},
 {id:'scoutKeyRoll',label:'小鸟键盘横滚',items:[[100,'经典 · 100%'],[145,'教学估算 · 145%']]},
 {id:'axis',label:'鼠标左右',items:[['yaw','偏航鸟 · 偏航'],['roll','翻滚鸟 · 横滚'],['mixed','偏滚鸟 · 联动']]},
 {id:'reverse',label:'鼠标俯仰',items:[[true,'前推压头'],[false,'后拉压头']]},
 range('sink','松键下坠',0,200),range('inertia','操纵惯性',0,100),range('liftPower','升力',45,170),
 range('descentPower','主动下降率',45,170),range('flightSpeed','飞行速度',50,175),
 range('level','自动平衡力度',0,100),range('follow','镜头跟随幅度',0,150),
 range('sensitivity','鼠标总灵敏度',5,250),range('pitchSens','基础俯仰',5,250),range('rollSens','基础横滚',5,250),
 range('yawSens','基础偏航',5,250),range('firstSens','第一人称倍率',5,200),range('zoomSens','放大倍率',5,160),
 range('pitchCockpitSens','座舱俯仰',5,250),range('rollCockpitSens','座舱横滚',5,250),range('yawCockpitSens','座舱偏航',5,250),
 {id:'startRange',label:'起点水平靶距',items:[[0,'按机型'],...[200,300,350,500,700,850].map(x=>[x,x+' m'])]},
 range('rangeScale','射程倍率',50,150),range('dropScale','弹道下坠',0,200),
 range('travelScale','弹体飞行速度',50,150),range('waveScale','来袭速度',50,150),
 {id:'showTypes',label:'局内来袭名称',items:[[false,'隐藏'],[true,'显示']]},
 {id:'showArc',label:'落点辅助',items:[[true,'开启'],[false,'关闭']]},
 {id:'duration',label:'每轮时长',items:[[120,'2 分钟'],[300,'5 分钟'],[0,'不限时']]},
 {id:'modelDetail',label:'载具模型',items:[['follow','跟随画质'],['low','自建低面'],['high','自建高面'],['viewer','三角洲 · 载具模型'],['local','本地 GLB 优先']]},
 {id:'quality',label:'画质',items:[['low','低 · 流畅'],['auto','中 · 标准'],['high','高 · 精细']]},
 range('fov','视野角度',52,95,'°'),range('volume','音效音量',0,100),
 {id:'shake',label:'镜头震动',items:[[true,'开启'],[false,'关闭']]}
]
export function optionsFrom(saved){
 const id=saved?.airframe
 const result={...defaults,loadouts:loadoutsFrom(saved?.loadouts),feel:feelFrom(saved?.feel),waveSpeeds:waveSpeedsFrom(saved?.waveSpeeds),
  airframe:typeof id==='string'&&Object.hasOwn(craft,id)?id:'scout'}
 for(const {id,items,min,max} of controls){
  const val=saved?.[id]
  if(items?items.some(([v])=>v===val):Number.isFinite(val)&&val>=min&&val<=max)result[id]=val
 }
 result.startHeight=Math.min(result.startHeight,craft[result.airframe].ceiling)
 // In 5.9 this was one shared dropdown for the two air-to-air loadouts.
 if([200,250,300,350,400,450,500,550,600,700].includes(saved?.lockLimit)){
  for(const frame of ['jet','heavy']){
   if(result.feel[frame]?.airMissile?.lockDistance!=null)continue
   const legacy={airframe:frame,feel:result.feel}
   setFeel(legacy,'airMissile','lockDistance',saved.lockLimit)
   result.feel=legacy.feel
  }
 }
 return result
}
// Flight controls and starting height follow the selected frame.
export const profileKeys=[...fields.flight,...fields.sensitivity,'startHeight']
export const profileOf=opt=>Object.fromEntries(profileKeys.map(id=>[id,opt[id]]))
export function selectFrame(opt,profiles,id){
 profiles[opt.airframe]=profileOf(opt)
 Object.assign(opt,profileOf(optionsFrom({...profiles[id],airframe:id})),{airframe:id})
}
const presetId=opt=>Object.keys(presets).find(id=>Object.entries(presets[id]).every(([k,v])=>opt[k]===v))||'custom'
const select=(id,label,items,value)=>'<div class="tune"><label for="'+id+'">'+label+'</label><select id="'+id+'">'+items.map(([v,txt])=>'<option value="'+v+'" '+(v===value?'selected':'')+(v==='custom'?' disabled':'')+'>'+txt+'</option>').join('')+'</select></div>'
function slider({id,label,min,max,unit,item},value){
 const name=(item?equipment[item].name+' ':'')+label
 return '<div class="tune"><label for="'+id+'">'+label+'</label><input type="range" id="'+id+'" aria-label="'+name+'" min="'+min+'" max="'+max+'" value="'+value+'"><span class="numeric"><input type="number" min="'+min+'" max="'+max+'" aria-label="'+name+'数值" data-value="'+id+'" value="'+value+'">'+unit+'</span></div>'
}
function field(opt,id){
 const info=controls.find(f=>f.id===id)
 const {label,items}=info
 if(items)return select(id,label,id==='startHeight'?items.filter(([v])=>v<=craft[opt.airframe].ceiling).map(item=>item[0]?item:[0,'按机型 · '+defaultHeight(opt.airframe)+' m']):items,opt[id])
 return slider(info,opt[id])
}
const quickAxes=['liftPower','descentPower','flightSpeed','sink']
const decimal=n=>Number(n.toFixed(3))
function weaponValues(opt,i,includeRange=false){
 const p=shotProfile(i,opt),mag=makeMagazine(p.id,opt)
 return '<b>'+decimal(p.speed)+' m/s</b>　'+decimal(p.interval)+' s / 发'+
  (mag.mode==='heat'?'　散热 '+decimal(mag.coolTime):'　装填 '+decimal(mag.reloadTime))+' s'+
  (hasDrop(p.id)?'<br>下坠 '+decimal(p.drop)+' m/s²':'')+(includeRange?'　射程 '+p.range+' m':'')+
  (p.lock?'<br>锁定距离 '+p.lock+' m　半角 ±'+p.lockAngle+'°':'')
}
function quickStats(opt,id){
 const f=craft[opt.airframe]
 if(id==='flight')return (f.vtol?'巡航 <b>'+decimal(f.cruise*opt.flightSpeed*.036)+' km/h</b>':'水平速度系数 <b>'+opt.flightSpeed+'%</b>')+
  '<br>离地限高 '+f.ceiling+' m'
 return weaponValues(opt,loadoutFor(opt).indexOf(id),true)
}
export function quickPanel(opt,armed){
 const ids=armed?loadoutFor(opt):[]
 function card(id,title,fields){
  return '<section class="quickGroup"><div class="feelHeading"><b>'+title+'</b><button data-quick-reset="'+id+'">还原</button></div>'+
   fields+'<div class="quickStats" data-stats="'+id+'">'+quickStats(opt,id)+'</div></section>'
 }
 return '<div class="quickGrid tuneBallistics">'+
  card('flight','飞机参数',quickAxes.map(id=>field(opt,id)).join(''))+
  ids.map((id,i)=>card(id,slotNames[i]+' · '+equipment[id].name,feelFields(opt,id).map(a=>slider(a,a.value)).join(''))).join('')+'</div>'+
  '<div class="quickNote"><span>按机型保存，继续训练后生效。'+(ids.length?'数值已计入全局倍率。':'本模式仅调整飞机。')+'</span><small id="saveState" role="status"></small></div>'
}

function equipmentFields(opt){
 return loadoutFor(opt).map((id,i)=>{
  const name=equipment[id].name
  return '<section class="feelItem"><div class="feelHeading"><small>'+slotNames[i]+'</small><b>'+name+'</b>'+
   '<button type="button" data-reset-feel="'+id+'" aria-label="还原'+name+'的单独设置">还原单件</button></div>'+
   feelFields(opt,id).map(info=>slider(info,info.value)).join('')+'</section>'
 }).join('')+'<div class="feelHeading"><b>全局设置</b><small>所有机型通用</small></div>'
}
function trailGuide(){
 return '<details id="trailGuide"><summary>外观图鉴<small>来袭 · 地面载具 · 机载配装</small></summary>'+
  '<button type="button" data-tune="trailOpen" aria-haspopup="dialog">'+
  '<img src="previews/trail-guide.jpg" loading="lazy" width="2160" height="1346" alt="九种来袭模型、五种地面载具和十一种机载配装的外观对照">'+
  '<span>放大查看</span></button>'+
  '<dialog id="trailViewer" aria-label="外观图鉴">'+
  '<div><b>外观图鉴</b><small>滚动或滑动查看</small>'+
  '<button type="button" data-tune="trailFit">查看全图</button><button type="button" data-tune="trailClose">关闭</button></div>'+
  '<div class="trailScroll" tabindex="0" role="region" aria-label="外观图鉴，可用方向键滚动"><img alt="外观图鉴大图"></div>'+
  '</dialog></details>'
}
function wavePanel(opt,summary){
 const distance=n=>n>0?n+' m':'—'
 const rows=waveFields.map(info=>{
  const {type,spec}=info
  return '<section class="waveRow" data-wave-row="'+type+'">'+
   '<div class="waveName"><small>'+spec.code+'</small><b>'+spec.name+(spec.estimate?'<em>训练暂定</em>':'')+'</b></div>'+
   '<span class="waveOrigin"><small>来源</small>'+spec.originLabel+(spec.laser?' + 镭射':'')+'</span>'+
   '<span class="waveLock"><small>锁定</small>'+distance(spec.terminal||spec.lock)+'</span>'+
   '<span class="waveRange"><small>射程</small>'+distance(spec.range)+'</span>'+
   slider(info,opt.waveSpeeds[type]??100)+
   '<button type="button" data-reset-wave="'+type+'" aria-label="还原'+spec.name+'来袭速度">还原</button></section>'
 }).join('')
 return '<div class="wavePanel"><div class="waveIntro"><div id="response">'+summary+'</div>'+field(opt,'showTypes')+'</div>'+
  '<p>这里只使用训练场游戏值。单项速度与「练习」里的全局来袭速度相乘，下一波生效，不改变玩家弹道。圆环指示方向，默认隐藏具体弹种。内圈黄弧表示持续镭射挂锁，范围 500 m。导弹预锁为黄色，锁定与来袭为红色。普通 AT4 始终静默。两种雷达的 '+radarCue+' m 指末段警报距离，发射前没有锁定读条。</p>'+
  trailGuide()+'<div class="waveRow waveHeader" aria-hidden="true"><span>代号 / 名称</span><span>来源</span><span>锁定</span><span>射程</span><span>来袭动画速度　50–200%</span></div>'+rows+'</div>'
}
function modelFields(id){
 const model=localModel(id),status=localStatus(id)
 const saved=modelRemembered(id),unavailable=storageUnavailable()
 const file=model?.name.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;')
 return '<p>导入后自动切到「本地 GLB 优先」。同款载具共用静态外观，碰撞不变。默认刷新后清除，导入后可单独保存。</p>'+
  '<label for="localModelFile">自包含 .glb · 20 MB 内 · 最多 20 万个三角形</label>'+
  '<p>请使用未压缩网格，贴图以 PNG 或 JPEG 嵌入二进制块。</p>'+
  '<input type="file" id="localModelFile" accept=".glb,model/gltf-binary" aria-describedby="localModelStatus">'+
  '<div class="modelAdjust"><label for="localModelHeading">模型正面</label><select id="localModelHeading">'+
  ['-Z','+Z','+X','-X'].map(v=>'<option value="'+v+'"'+(v===model?.heading?' selected':'')+'>'+v+'</option>').join('')+
  '</select><button type="button" data-tune="clearModel" '+(!model&&!status?'disabled':'')+'>恢复内置</button></div>'+
  '<label style="display:block;margin:10px 0"><input type="checkbox" id="rememberModel" '+(saved?'checked ':'')+
  (!model||unavailable?'disabled':'')+'> 在此浏览器记住此模型</label>'+
  '<p>'+(unavailable?'当前浏览器无法保存本地文件，可在本页临时使用。':'仅保存在本机。取消勾选、更换文件或恢复内置会删除已保存的副本。')+'</p>'+
  '<div id="localModelStatus" role="status">'+(status?status+' ':saved?'已在本机保存。 ':'')+(model?'当前使用 '+file:'当前使用内置模型')+'</div>'
}
function modelPanel(id){
 return '<details id="localModelPanel"><summary>导入本地载具模型</summary>'+
  select('modelSlot','替换载具',Object.entries(units),id)+
  '<div class="modelFields">'+modelFields(id)+'</div></details>'
}
function curve(opt,key){
 // Use the same integrator as the actual flight. No curve coefficients from an image.
 const sim=new Flight(1,1,0,opt)
 // Keep the entire sample clear of the ground, even at the highest descent setting.
 const base=340
 sim.pos.y=base;sim.vtolBlend=1;sim.vertical=true;sim.throttle=0;sim.vel.set(0,0,0)
 const data=[0]
 const input={lift:0,roll:0,yaw:0,pitch:0,dx:0,dy:0,key:code=>Number(code===key)}
 for(let i=0;i<840;i++){
  if(i===240)input.key=()=>0
  sim.fly(1/120,input)
  if(i%10===9)data.push(sim.pos.y-base)
 }
 return data
}
function frameLabel(opt){
 const frame=craft[opt.airframe]
 return frame.name+(frame.vtol?' · 垂直模式':'')
}
function graph(opt,bindings){
 const up=curve(opt,'KeyW'),down=curve(opt,'KeyS'),free=curve(opt,'')
 const peak=Math.max(...up),drop=-free[36]
 const extent=Math.max(45,peak,Math.abs(free.at(-1)),Math.abs(down.at(-1)))
 const x=i=>12+i*232/84,y=v=>78-v*63/extent
 const points=s=>s.map((n,i)=>x(i).toFixed(1)+','+y(n).toFixed(1)).join(' ')
 return '<div class="tuneTitle">高度变化 <small>'+frameLabel(opt)+'</small></div>'+
 '<svg class="trace" viewBox="0 0 256 162" role="img" aria-label="分别按升力、下降两秒后松开以及全程不操作的高度变化">'+
 '<rect x="12" y="8" width="66.3" height="134" fill="#c1ff3c0b"/>'+
 [8,43,78,113,142].map(a=>'<path d="M12 '+a+'H244" stroke="#e4f4ff22"/>').join('')+
 '<path d="M78.3 8V142" stroke="#c1ff3c80" stroke-dasharray="3 3"/>'+
 '<g fill="#9fb1bd" font-size="11"><text x="9" y="157">0</text><text x="61" y="157">2s 松开</text><text x="229" y="157">7s</text></g>'+
 '<polyline points="'+points(free)+'" stroke="#8cb9cf" stroke-width="2" fill="none"/>'+
 '<polyline points="'+points(down)+'" stroke="#ffc17d" stroke-width="2" fill="none"/>'+
 '<polyline points="'+points(up)+'" stroke="#c1ff3c" stroke-width="2.4" fill="none"/>'+
 '<circle cx="'+x(up.indexOf(peak))+'" cy="'+y(peak)+'" r="3.5" fill="#c1ff3c"/></svg>'+
 '<div class="measure"><span>按 '+keyName(bindings.KeyW[0])+' 两秒后峰值</span><b>+'+peak.toFixed(1)+' m</b></div>'+
 '<div class="measure" style="color:#ffc17d"><span>按 '+keyName(bindings.KeyS[0])+' 两秒下降</span><b>−'+Math.abs(down[24]).toFixed(1)+' m</b></div>'+
 '<div class="measure neutral"><span>无操作三秒</span><b>'+(drop>.05?'−':'')+drop.toFixed(1)+' m</b></div>'+
 (opt.airframe==='jet'?'<p>升力和下降率适用于垂直模式。平飞时按住 '+keyName(bindings.ShiftLeft[0])+' 或 '+keyName(bindings.Space[0])+' 加力。连续 '+jetBoost.duration+' 秒后过热，完全冷却需要 '+jetBoost.coolTime+' 秒。</p>':'')+
 '<p>自动平衡设为 0 可关闭松手回正。按住 '+keyName(bindings.Balance[0])+' 可单独调平，保留升降输入。Mac 键盘上 Alt 对应 Option。</p>'+
  (keyRollGain(opt)>1?'<p>教学横滚按公开视频估算，只加快小鸟的横滚按键。鼠标和触屏维持原灵敏度。</p>':'')
}
function response(opt,bindings){
 const rates=[['俯仰','pitch','ArrowUp'],['横滚','roll','KeyE'],['偏航','yaw','KeyD']]
 return '<div class="tuneTitle">三轴响应 <small>'+frameLabel(opt)+'</small></div><p>按键角速度上限，固定翼按平飞计算</p>'+
  '<div class="viewLegend"><span class="neutral">第三人称</span><span>第一人称</span></div>'+
 rates.map(([label,axis,code])=>{
  const degrees=pilot=>Math.round(axisRate(opt,axis,Number(opt.airframe==='jet'),pilot)*180/Math.PI)
  const outside=degrees(false),inside=degrees(true)
  return '<div class="rate"><span>'+label+'　'+keyName(bindings[code][0])+'</span>'+
   '<strong><span class="neutral">'+outside+'°/s</span>　'+inside+'°/s</strong>'+
   '<i class="outside" style="--value:'+outside/3.1+'%"></i><i style="--value:'+inside/3.1+'%"></i></div>'
 }).join('')+'<p>基础三轴作用于两种视角。座舱三轴只在第一人称下叠加，适用于键盘、鼠标和触控。</p>'+
  '<p>鼠标单次滑动只作微调，灵敏度决定达到上限所需的距离。大幅转向和俯仰请用键盘。</p>'
}
function ballistics(opt){
 const ids=loadoutFor(opt)
 if(!ids.length)return '<div class="tuneTitle">运输直升机</div><p>运直无武器，可以练习自由飞行和规避。起始高度可在「练习」中调整。</p>'
 const shots=ids.map((_,i)=>shotProfile(i,opt,ids))
 const far=Math.max(...shots.map((_,i)=>shotProfile(i,{...opt,rangeScale:150}).range))
 const metres=n=>Math.round(n)+' m'
 const ranges=shots.map(({id,name,range,speed,drop},i)=>{
  const percent=n=>Number((n*100).toFixed(2))+'%'
  const base=equipment[id]
  return '<div class="rate"><span>'+name+'</span><strong>'+metres(range)+'</strong>'+
   '<i style="--value:'+(100*range/far).toFixed(2)+'%"></i>'+
   '<div class="feelResult">速度 '+percent(speed/base.speed)+(hasDrop(id)?'　下坠 '+percent(drop/base.drop):'')+'</div>'+
   '<div class="feelResult">'+weaponValues(opt,i)+'</div></div>'
 }).join('')
 const samples=shots.map(({id,range,speed,drop,lock},i)=>{
  const time=300/speed
  const value=range<300?'超出射程':lock>0&&lock<300?'超出锁定距离':time.toFixed(2)+' s'+(hasDrop(id)?'　↓ '+(.5*drop*time*time).toFixed(1)+' m':'')
  return '<div class="measure'+(i?' neutral':'')+'"><span>'+slotNames[i]+'</span><b>'+value+'</b></div>'
 }).join('')
 return '<div class="tuneTitle">当前配装 <small>'+craft[opt.airframe].name+'</small></div>'+ranges+
  '<div class="tuneTitle">训练场 300 m <small>耗时 / 下落量</small></div>'+samples+
  '<p>上方显示单件倍率与全局倍率相乘后的效果。单件设置按机型保存，换回时自动恢复。</p>'+
  '<p>起点靶距在下次复位时生效。'+(shots.some(p=>p.lock)?'锁定半角从准星中心向外量，角度越大，选中目标越容易。锁定距离按直线计算，实际值以当前射程为上限。':shots.some(p=>p.terminal)?'雷达无需预锁，末段距离保持 '+radarCue+' m。':'')+'</p>'
}
export class Settings{
 constructor(root,opt,bindings,onSave){
  Object.assign(this,{root,opt,bindings,onSave})
  this.tab='flight';this.pending=null
  if(typeof window!=='undefined')restoreLocalModels().then(()=>this.refreshModel(this.modelSlot))
 }
 html(lobby){
  this.lobby=lobby
  const readonly=this.tab==='ballistics'&&!loadoutFor(this.opt).length
  return '<div class="tuneTabs">'+Object.entries(tabs).map(([id,txt])=>'<button data-tab="'+id+'" aria-pressed="'+(this.tab===id)+'">'+txt+'</button>').join('')+'</div>'+
  '<div id="tuning">'+this.body()+'</div><div class="tuneBar"><button data-tune="reset" '+(readonly?'hidden':'')+'>重置本页</button><small id="saveState" role="status">'+(readonly?'无可调整项目':'更改自动保存')+'</small><button data-action="close" class="primary">完成</button></div>'
 }
 body(){
  const {opt,tab,bindings}=this
  if(tab==='missiles')return wavePanel(opt,this.preview())
  if(tab==='keys'){
   const group=name=>'<div class="keyGroup"><div class="bindRow bindHead"><strong>'+name+'</strong><span>主键</span><span>副键</span></div>'+
    actions.filter(item=>item.group===name).map(({id,label})=>'<div class="bindRow"><span>'+label+'</span>'+bindings[id].map((code,i)=>'<button data-bind="'+id+'" data-slot="'+i+'" aria-label="'+label+(i?'副键':'主键')+'">'+keyName(code)+'</button>').join('')+'</div>').join('')+'</div>'
   return '<div class="bindTip" role="status">点击后按键，重复键位会互换。退格可绑定，Delete 清除副键，Esc 取消。Mac 上用 Fn + delete 清除副键。</div><div class="keyCols">'+group('飞行')+'<div>'+group('功能')+group('系统')+'</div></div>'
  }
  if(tab==='ballistics'&&!loadoutFor(opt).length)return '<div id="response">'+ballistics(opt)+'</div>'
  const intro=tab==='flight'?select('preset','操控预设',[['classic','经典操纵杆'],['tutorial','教学 · 鼠标偏航'],['stable','辅助回正'],['manual','手动横滚'],['custom','自定义']],presetId(opt)):tab==='ballistics'?equipmentFields(opt):''
  const tool=tab==='flight'?'飞行校准':tab==='sensitivity'?'鼠标校准':''
  const strap=tool?'<div class="profileHead"><b>'+craft[opt.airframe].name+'</b><span>此机型单独保存</span><button data-tune="calibrate">'+tool+'　›</button></div>':''
  const values=fields[tab].filter(k=>(k!=='scoutKeyRoll'||opt.airframe==='scout')&&(!lobbyOnly(k)||this.lobby))
  const extra=tab==='display'?modelPanel(opt.airframe)+'<div id="alertClips"></div>':''
  return strap+'<div class="tuneBody'+(tab==='ballistics'?' tuneBallistics':'')+'"><div class="fields">'+intro+values.map(k=>field(opt,k)).join('')+extra+'</div><div id="response">'+this.preview()+'</div></div>'
 }
 preview(){
  if(this.tab==='missiles'){
   const count=Object.keys(this.opt.waveSpeeds).length
   return '<span>全局来袭速度 <b>'+this.opt.waveScale+'%</b></span><span>单独调整 <b>'+count+' / '+waveFields.length+'</b></span>'
  }
  if(this.tab==='flight')return graph(this.opt,this.bindings)
  if(this.tab==='sensitivity')return response(this.opt,this.bindings)
  if(this.tab==='practice'){
   const opt=this.opt
   return '<div class="tuneTitle">耐久规则 <small>'+(opt.scoring==='classic'?'经典 5.2':'Viewer 对照')+'</small></div>'+
    '<p>规则决定机体和靶标的耐久扣减。快修在 2 秒内逐渐恢复最多 35 点耐久。'+(this.lobby?'':'返回大厅后可切换规则。')+'</p>'+
    '<div class="tuneTitle">练习节奏 <small>限高 '+craft[opt.airframe].ceiling+' m</small></div>'+
    '<div class="measure"><span>移动靶</span><b>'+(opt.groundPace?opt.groundPace+'% 速度':'静止')+'</b></div>'+
    '<div class="measure neutral"><span>每波间隔</span><b>'+ (610/opt.wavePace).toFixed(1)+' s</b></div>'+
    '<div class="measure"><span>'+cards.aa.label+'</span><b>'+cards.aa.reach+' m</b></div>'+
    (opt.markDelay?'<p>有来袭的模式中，每连续存活 '+opt.markDelay+' 秒会被标记为高威胁目标。随后 30 秒来袭更密集，结束后重新计时。</p>':'<p>本局关闭高威胁标记。</p>')+
    '<p>AA 弹速 '+cards.aa.speed+' m/s，连续 '+cards.aa.burst+' 发过热，散热 '+cards.aa.coolTime+' 秒。</p>'+
    '<p>每局前 5 秒免受新锁定。综合训练中，两辆 AA 固定停靠，都有机炮，越近越准。混合练习中，每辆 AA 入场时抽取副炮，双发占 75%，雷达占 25%。移动靶速度调为 0 可暂停移动。起始高度按机型保存，更改后按 '+keyName(this.bindings.KeyR[0])+' 复位。</p>'+
    '<p>「仅靠机动」会禁用热诱，仍可快修。改变来袭频率或速度从下一波起生效。飞行数据会显示俯仰、横滚、离地高度和升降趋势。</p>'
  }
  if(this.tab==='ballistics')return ballistics(this.opt)
  const quality={
   low:'低画质简化远景地形，关闭动态阴影，优先保持流畅。',
   auto:'中画质增加远景地形细节，开启动态阴影。',
   high:'高画质保留精细远景地形，开启动态阴影，支持更高渲染分辨率。'
  }
  return '<div class="tuneTitle">画质与视角</div><p>'+quality[this.opt.quality]+'</p><p>载具模型默认使用三角洲外观，四种飞机、六种地面车与贴图均已内置。需要更流畅时可选「自建低面」。选择本地 GLB 时，未导入的车型仍跟随画质。</p><p>'+(this.lobby?'不限时训练可在暂停时选择「结束并结算」。':'本轮训练时长已固定。返回大厅后可修改下一轮时长。')+'</p>'
 }
 save(){
  const saved=this.onSave()
  this.root.querySelector('#saveState').textContent=saved?'已保存到本机':'仅本次有效'
 }
 refresh(){
  this.root.querySelector('#tuning').innerHTML=this.body()
 }
 get modelSlot(){return this.root.querySelector('#modelSlot')?.value||this.opt.airframe}
 refreshModel(frame){
  if(this.tab!=='display'||frame!==this.modelSlot)return
  const fields=this.root.querySelector('#localModelPanel .modelFields')
  if(fields)fields.innerHTML=modelFields(frame)
 }
 async updateModel(frame,action){
  this.refreshModel(frame)
  await action
  this.refreshModel(frame)
 }
 async importModel(file){
  if(!file)return
  const frame=this.modelSlot
  const heading=this.root.querySelector('#localModelHeading').value
  const pending=importLocalModel(frame,file,heading)
  this.refreshModel(frame)
  try{
   if(await pending){
    this.opt.modelDetail='local'
    const control=this.root.querySelector('#modelDetail')
    if(control)control.value='local'
   }
  }catch{/* The local panel shows a validation message. */}
  this.refreshModel(frame)
 }
 cancel(){
  if(this.cleanup){
   this.cleanup();this.cleanup=null;this.root.innerHTML=this.html(this.lobby);return true
  }
  if(!this.pending)return false
  this.pending=null;this.refresh();return true
 }
 click(target){
  const b=target.closest('button')
  if(!b)return
  if(this.cleanup)return
  if(['trailOpen','trailFit','trailClose'].includes(b.dataset.tune)){
   const viewer=this.root.querySelector('#trailViewer')
   if(b.dataset.tune==='trailClose')return viewer.close()
   if(b.dataset.tune==='trailOpen'){
    viewer.querySelector('img').src=b.querySelector('img').src
    viewer.classList.remove('fit')
    viewer.showModal()
   }else viewer.classList.toggle('fit')
   viewer.querySelector('[data-tune=trailFit]').textContent=viewer.classList.contains('fit')?'放大查看':'查看全图'
   const scroll=viewer.querySelector('.trailScroll')
   scroll.scrollTo(0,0)
   scroll.focus({preventScroll:true})
   return
  }
  if(b.dataset.tune==='calibrate'){
   const mount=this.tab==='flight'?mountFit:mountCalibration
   this.root.replaceChildren()
   this.cleanup=mount(this.root,this.opt,ok=>{
    this.cleanup=null
    this.root.innerHTML=this.html(this.lobby)
    if(ok)this.save()
   },this.bindings)
   return
  }
  if(b.dataset.tab){
   this.pending=null;this.tab=b.dataset.tab;this.root.innerHTML=this.html(this.lobby)
  }else if(b.dataset.tune==='clearModel'){
   return this.updateModel(this.modelSlot,clearLocalModel(this.modelSlot))
  }else if(b.dataset.resetWave){
   const type=b.dataset.resetWave
   if(this.tab!=='missiles'||!waveFields.some(f=>f.type===type))return
   this.opt.waveSpeeds=waveSpeedsFrom({...this.opt.waveSpeeds,[type]:100})
   this.refresh();this.save()
  }else if(b.dataset.resetFeel){
   const id=b.dataset.resetFeel
   if(this.tab!=='ballistics'||!loadoutFor(this.opt).includes(id))return
   setFeel(this.opt,id)
   this.refresh();this.save()
  }else if(b.dataset.bind){
   this.cancel()
   this.pending={id:b.dataset.bind,index:+b.dataset.slot}
   const selected=this.root.querySelector('[data-bind="'+this.pending.id+'"][data-slot="'+this.pending.index+'"]')
   selected.classList.add('listening');selected.textContent='请按键'
   this.root.querySelector('.bindTip').textContent='正在录入「'+selected.getAttribute('aria-label')+'」。按 Esc 取消。'
  }else if(b.dataset.tune==='reset'){
   this.pending=null
   if(this.tab==='ballistics'&&!loadoutFor(this.opt).length)return
   if(this.tab==='keys')Object.assign(this.bindings,makeBindings())
   else{
    for(const name of fields[this.tab])if(this.lobby||!lobbyOnly(name))this.opt[name]=defaults[name]
    if(this.tab==='ballistics')for(const id of loadoutFor(this.opt))setFeel(this.opt,id)
    if(this.tab==='missiles')this.opt.waveSpeeds={}
   }
   this.refresh();this.save()
  }
 }
 capture(code){
  if(!this.pending)return
  if(code==='Escape'){this.cancel();return}
  const {id,index}=this.pending
  const result=rebind(this.bindings,id,index,code==='Delete'?'':code)
  if(result.ok){this.pending=null;this.refresh();this.save()}
  this.root.querySelector('.bindTip').textContent=result.message
 }
 resetQuick(id,armed){
  if(id==='flight')for(const key of quickAxes)this.opt[key]=defaults[key]
  else if(armed&&loadoutFor(this.opt).includes(id))setFeel(this.opt,id)
  else return
  this.root.querySelector('#quickControls').innerHTML=quickPanel(this.opt,armed)
  this.save()
 }
 change(a,final=false,quick=false){
  if(this.cleanup)return
  const id=a.dataset.value||a.id
  if(id==='modelSlot')return this.refreshModel(a.value)
  if(id==='localModelFile')return this.importModel(a.files?.[0])
  if(id==='localModelHeading'){
   const pending=orientLocalModel(this.modelSlot,a.value)
   if(pending)return this.updateModel(this.modelSlot,pending)
   return
  }
  if(id==='rememberModel'){
   if(a.checked)this.onSave()
   return this.updateModel(this.modelSlot,rememberLocalModel(this.modelSlot,a.checked))
  }
  if(id==='preset'){
   Object.assign(this.opt,presets[a.value])
   this.refresh();this.save();return
  }
  if(lobbyOnly(id)&&!this.lobby)return
  let info=controls.find(c=>c.id===id)
  if((quick||this.tab==='ballistics')&&id.startsWith('feel-'))info=loadoutFor(this.opt).flatMap(item=>feelFields(this.opt,item)).find(f=>f.id===id)
  if(this.tab==='missiles'&&id.startsWith('waveSpeed-'))info=waveFields.find(f=>f.id===id)
  if(!info)return
  if(info.items){
   const selected=info.items.find(([v])=>String(v)===a.value)
   if(!selected)return
   this.opt[id]=selected[0]
  }
  else{
   const n=a.valueAsNumber
   if(!final&&(!Number.isFinite(n)||n<info.min||n>info.max))return
   const current=info.type?(this.opt.waveSpeeds[info.type]??100):info.item?info.value:this.opt[id]
   const value=Number.isFinite(n)?Math.min(info.max,Math.max(info.min,Math.round(n))):current
   if(info.type)this.opt.waveSpeeds=waveSpeedsFrom({...this.opt.waveSpeeds,[info.type]:value})
   else if(info.item)setFeel(this.opt,info.item,info.axis,value)
   else this.opt[id]=value
   for(const el of a.closest('.tune').querySelectorAll('input'))if(el!==a||final)el.value=value
  }
  if(quick){
   for(const el of this.root.querySelectorAll('[data-stats]'))el.innerHTML=quickStats(this.opt,el.dataset.stats)
   this.save()
   return
  }
  const preset=this.root.querySelector('#preset')
  if(preset)preset.value=presetId(this.opt)
  this.root.querySelector('#response').innerHTML=this.preview()
  this.save()
 }
}
