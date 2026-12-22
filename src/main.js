import {enhanced,station} from './client212.js'
import {skillsFor} from './client210.js'
import {isWindows} from './flight04.js'
import {FlightPad,readPad} from './flight-pad.js'
import {monitorPad} from './pad-panel.js'
import {MotionKeys,stepFlight} from './motion-keys.js'
import {openFollow} from './follow-view.js'
import {showroom} from './showroom.js'
import {courses} from './syllabus.js'
import {installInputDisplay} from './key-display.js'
import {openLesson} from './lesson.js'
import {presets as arrivalPresets,choices,opponents,selection,exercise,menu} from './exercise.js'
import {supplyHeight,supplyRadius,supplyDelay,supplyHeal,supplyHitPause} from './supply.js'
import {initHangar} from './hangar.js'
import {hangarSummary,loadoutPanel,comparison} from './loadout.js'
import {capturePanel} from './capture.js'
import {craft,shotProfile,loadoutFor,slotsFor,equipment,lockSeconds,radarCue} from './tuning.js'
import {Flight,levels,modeName,variants,clamp,aim} from './flight.js'
import {spotDuration,hitDuration} from './vehicle-tags.js'
import {Settings,pilotOptions,profileOf,selectFrame,quickPanel} from './settings.js'
import {initialKeys,applyKeys,frameBindings,keyScheme,makeBindings,flightAction,keyName,lookup} from './bindings.js'
import {World} from './world.js'
import {Sounds} from './audio.js'
import {mountAlertClips} from './alert-clips.js'
import {reportHTML} from './debrief.js'
import {clock} from './hud.js'
const $=s=>document.querySelector(s), all=s=>[...document.querySelectorAll(s)]
const panel=$('#panel'),content=$('#content'),arena=$('#arena'),lobby=$('#lobby'),view=$('#view')
const touch=matchMedia('(pointer:coarse)').matches
const read=(key,fallback)=>{try{return JSON.parse(localStorage.getItem('airshift.'+key))??fallback}catch{return fallback}}
const save=(key,value)=>{try{localStorage.setItem('airshift.'+key,JSON.stringify(value));return true}catch{return false}}
const config=read('controls.v5',read('controls.v4',{}))
// Preserve any custom layout. Migrate only the implicit 6.2 preset.
if(!config?.flightLayout){
 for(const item of [config?.options,...Object.values(config?.profiles||{})]){
  if(item?.axis==='roll'&&item.inertia===52&&item.level===8&&item.reverse===true)item.axis='yaw'
 }
}
const profiles=Object.fromEntries(Object.keys(craft).filter(id=>config?.profiles?.[id]).map(id=>[id,profileOf(pilotOptions({...config.profiles[id],airframe:id}))]))
const savedKeys={...config?.keys}
if(!config?.layout203){
 const prior={KeyQ:'ArrowLeft',KeyE:'ArrowRight',Rear:'KeyB'}
 for(const [id,alt] of Object.entries(prior))if(savedKeys[id]?.[1]===alt&&savedKeys[id][0]===(id==='Rear'?'KeyV':id))savedKeys[id]=[savedKeys[id][0],'']
 if(savedKeys.KeyS?.[0]==='KeyS'&&!savedKeys.KeyS[1]&&!Object.values(savedKeys).some(pair=>Array.isArray(pair)&&pair.includes('ControlLeft')))savedKeys.KeyS=['KeyS','ControlLeft']
}
const opt=pilotOptions(config?.options),bindings=initialKeys(config?.keys?savedKeys:null,config?.keyset),records=read('history.v5',[])
// Upgrade the old implicit default only. Keep explicit low, high or
// imported skins, and respect a later switch back to follow-quality.
if(config?.options?.modelDetail==='follow'&&!config?.fleetVersion)opt.modelDetail='viewer'
const key=id=>keyName(bindings[id][0])
const audio=new Sounds()
audio.enabled=read('enabled',true)
let picked=selection(read('arrivals',null))
const terrainPicker=$('#terrain')
terrainPicker.value=opt.terrain
terrainPicker.onchange=()=>{
 opt.terrain=terrainPicker.value
 if(!storeControls())toast('本次场景选择仅在当前窗口生效')
 update()
}
const opponent=$('#opponent')
for(const [id,name] of Object.entries(opponents))opponent.add(new Option(name,id))
const styleChoice=$('#rivalStyle'),enemyFire=$('#enemyFire')
styleChoice.value=['cruise','active','expert'].includes(read('duelStyle','active'))?read('duelStyle','active'):'active'
enemyFire.checked=read('duelFire',true)!==false
styleChoice.onchange=()=>save('duelStyle',styleChoice.value)
enemyFire.onchange=()=>save('duelFire',enemyFire.checked)
const savedRival=read('opponent','cycle')
opponent.value=Object.hasOwn(opponents,savedRival)?savedRival:'cycle'
opponent.onchange=()=>save('opponent',opponent.value)
let scene,s,mode=2,difficulty=1,variant=0,status='lobby',current='',last=0,frameId=0,toastId=0,stored=false
const updatePreview=showroom($('.showroom'),lobby,opt)
const viewerToggle=$('#viewerToggle')
let previousModel='follow'
function syncViewer(){
 updatePreview()
 viewerToggle.setAttribute('aria-checked',opt.modelDetail==='viewer')
}
syncViewer()
viewerToggle.onclick=()=>{
 if(opt.modelDetail==='viewer')opt.modelDetail=previousModel
 else{previousModel=opt.modelDetail;opt.modelDetail='viewer'}
 if(!storeControls())toast('设置仅在本次打开期间有效')
}
// Keep the most recent custom set available across preset switches.
let personalKeys=keyScheme(bindings)==='custom'?makeBindings(bindings):config?.personalKeys?makeBindings(config.personalKeys):null
function storeControls(){
 if(keyScheme(bindings)==='custom')personalKeys=makeBindings(bindings)
 syncViewer()
 profiles[opt.airframe]=profileOf(opt)
 return save('controls.v5',{options:opt,profiles,keys:bindings,keyset:keyScheme(bindings),personalKeys,savedAxes:preferences.savedAxes,fleetVersion:1,flightLayout:2,layout203:true,layout206:true})
}
initHangar(opt.airframe,id=>{
 selectFrame(opt,profiles,id)
 applyKeys(bindings,frameBindings(bindings,id))
 storeControls();update()
})
const preferences=new Settings(content,opt,bindings,()=>{
 audio.volume(opt);return storeControls()
},touch?null:(track,review)=>{
 if(status!=='lobby'||current!=='settings')return
 const restore=result=>{
  status='lobby';arena.hidden=true;lobby.hidden=false
  update()
  if(!panel.open)panel.showModal()
  review(result)
 }
 try{
  panel.close();lobby.hidden=true;arena.hidden=false;status='lesson'
  if(!scene)scene=new World(view,$('#hud'),opt.quality,opt.terrain)
  openFollow({track,opt,bindings,scene,view,audio,exit:restore})
 }catch(error){
  console.error(error)
  document.body.classList.remove('inLesson')
  $('.followFlight')?.remove()
  restore(null);toast('无法打开座舱，请检查浏览器图形加速')
 }
})
preferences.personal=()=>personalKeys
preferences.profiles=profiles
preferences.savedAxes=isWindows(keyScheme(bindings))?config?.savedAxes:undefined
const physical=new Map(),keys=new Set(),liveKeys=$('#liveKeys'),livePressed=new Set(),none=new Set()
let paintLive=null
function enableLive(){
 liveKeys.hidden=touch||!opt.keyOverlay
 liveKeys.classList.toggle('beside',opt.alertLayout==='wide')
 paintLive=liveKeys.hidden?null:installInputDisplay(liveKeys,bindings)
}
const pilotPad=new FlightPad()
const motion=new MotionKeys(id=>keys.has(id))
const input={key:motion.key,dx:0,dy:0,yaw:0,pitch:0,lift:0,roll:0}
const soundSetup=()=>{audio.init();audio.volume(opt)}
function toast(msg){
 $('#toast').textContent=msg;$('#toast').hidden=false;clearTimeout(toastId)
 toastId=setTimeout(()=>$('#toast').hidden=true,2400)
}
function update(){
 hangarSummary(opt)
 updatePreview()
 const frame=craft[opt.airframe]
 $('#airCode').textContent=frame.model||frame.name
 $('#rangeWeather').textContent=opt.terrain==='coast'?'多云':'晴朗'
 lobby.dataset.field=opt.terrain
 $('#airTitle').textContent=frame.model?frame.name:'固定翼战斗机'
 $('#airIndex').textContent='0'+(all('[data-airframe]').findIndex(b=>b.dataset.airframe===opt.airframe)+1)+'  /  04'
 $('#learnSummary').hidden=mode!==4
 if(mode===4){
  let passed=[]
  try{passed=JSON.parse(localStorage.getItem('airshift.practice203')||'[]')}catch{}
  const count=courses.filter(c=>Array.isArray(passed)&&passed.includes(c.id)).length
  $('#learnSummary b').textContent=count+' / '+courses.length+' 课'
  $('#learnSummary meter').value=count/courses.length
 }
 const transport=opt.airframe==='transport'
 $('#compareMotion').textContent=transport?'飞行校准':'录屏对照'
 if(transport&&mode===3)mode=2
 const duel=$('[data-mode="3"]')
 duel.disabled=transport
 duel.querySelector('small').textContent=transport?'运直无武器，无法参加狗斗':'从地图两端相向入场'
 $('[data-mode="2"] small').textContent=transport?'运直自由飞行，按需选择来袭':'自由打靶，按需选择来袭'
 for(const b of all('[data-mode]'))b.setAttribute('aria-pressed',Number(b.dataset.mode)===mode)
 $('#difficultyLabel').innerHTML='<i class="bars">'+levels.map((l,i)=>'<b class="'+(i<=difficulty?'on':'')+'"></b>').join('')+'</i>'+levels[difficulty]
 $('.options').hidden=mode===4
 $('#typeRow').hidden=mode!==2
 $('#duelOptions').hidden=mode!==3
 $('#opponentRow').hidden=mode!==3
 $('#typeCount').textContent=picked.length?'已选 '+picked.length+' / '+choices.length:'无来袭'
 $('#launch span').textContent=mode===4?'选择教学机型':mode===3?'开始狗斗':'开始训练'
 $('#audio use').setAttribute('href',audio.enabled?'#sound':'#silent')
 $('#audio').title=audio.enabled?'关闭音效':'打开音效'
 $('#audio').setAttribute('aria-pressed',audio.enabled)
}
function select(b){
 if(b.dataset.mode)mode=Number(b.dataset.mode)
 if(b.dataset.change)difficulty=(difficulty+Number(b.dataset.change)+3)%3
 update()
}
function triggerFire(){
 if(status==='play'&&s.armed&&s.fired<=0)s.fire()
}
for(const b of all('#selection button:not(#launch)'))b.onclick=()=>select(b)
$('#audio').onclick=()=>{
 audio.enabled=!audio.enabled;save('enabled',audio.enabled);update()
 if(audio.enabled){soundSetup();audio.tone(500,780);setTimeout(()=>{if(status==='lobby'&&!audio.preview)audio.stop()},220)}
 else audio.stop()
}
$('#fullscreen').onclick=async()=>{
 try{
  if(document.fullscreenElement)await document.exitFullscreen()
  else await document.documentElement.requestFullscreen()
 }catch{toast('当前浏览器无法切换全屏')}
}
document.onfullscreenchange=()=>$('#fullscreen use').setAttribute('href',document.fullscreenElement?'#collapse':'#expand')
$('#home').onclick=()=>{mode=2;update()}
function button(action,txt,primary=false){return '<button data-action="'+action+'" class="action '+(primary?'primary':'')+'">'+txt+'</button>'}
const line=(a,b)=>'<div class="line"><span>'+a+'</span><strong>'+b+'</strong></div>'
const keyLine=(text,...keys)=>line(text,keys.map(k=>'<kbd>'+k+'</kbd>').join(' '))
function settings(){return preferences.html(status==='lobby')}
function guide(){
 const hint=opt.reverse?'前推压头':'后拉压头'
 const horizontal=opt.axis==='roll'?'横滚':opt.axis==='mixed'?'偏航和横滚':'偏航'
 const fine=opt.aimControl==='body'?'按住俯仰键时，反向鼠标修正只保留四分之一力度。':''
 const warnings=opt.alertLayout==='wide'?(enhanced(opt)?'屏幕中央外圈的短弧和图标显示方位。黄色「导弹锁定中」完成后变为红色「导弹锁定」。':'屏幕中央外圈的短弧和图标显示方位。黄色「即将锁定」完成后变为红色「锁定警告」。'):'准星周围内圈的短弧显示方位。黄色「导弹锁定中」完成后变为红色「导弹锁定」。'
 const air=craft[opt.airframe],wing=air.vtol
 const intro=wing?'按 '+key('KeyZ')+' 在平飞与垂直模式之间切换。平飞时用 '+key('KeyW')+' / '+key('KeyS')+' 加减速。'+(opt.airframe==='transport'?'运直巡航没有加力。':'按住 '+key('Space')+' 或 '+key('ShiftLeft')+' 加力，达到热限后需等待冷却。')+'切换时保留原来的速度。':'前推或后拉鼠标微调俯仰，压低机头会向前加速。'
 const {flare:heat,repair:fix}=skillsFor(opt)
 const ids=loadoutFor(opt),sub=shotProfile(1,opt,ids)
 const active=ids.length&&mode!==1
 const help=sub?.lock?sub.name+'锁定'+(sub.lockTargets.includes('air')?'空中目标':'地面载具')+'需要 '+(sub.lockTime||lockSeconds)+' 秒。准星外的四段弧线标出锁定范围，可在暂停面板调节半角与距离。'+
  (sub.keepLock?'同一目标保持锁定时，按住开火可每 '+sub.interval+' 秒发射一发。':''):
  sub?.terminal?'雷达导弹可直接发射，距有效空中目标 '+sub.terminal+' 米内才开始跟随，未找到目标时直飞。':sub?.wire?'线控选中时持续跟随准星，切走后沿切换时的方向直飞。只要还在飞行，切回后就能继续控制。':'蓝圈显示预计落点。'
 return '<p><strong>'+air.name+' · 限高 '+air.ceiling+' m</strong>　'+intro+' 垂直飞行松开升力键会逐渐下沉，按住 '+key('Space')+' 可刹停并回正。</p>'+
 (touch?'<p>横屏操作。左摇杆控制升降和转向，右摇杆控制俯仰和横滚。</p>':'')+
 keyLine(wing?'升降 / 平飞变速':'升力增加 / 减小',...bindings.KeyW.filter(Boolean).map(keyName),...bindings.KeyS.filter(Boolean).map(keyName))+keyLine('左偏航 / 右偏航',key('KeyA'),key('KeyD'))+
 keyLine('俯仰 · '+hint,'鼠标上下',key('ArrowUp'),key('ArrowDown'))+
 keyLine(opt.axis==='roll'?'翻滚鸟 · 横滚':opt.axis==='mixed'?'偏滚鸟 · 偏航与横滚':'偏航鸟 · 偏航','鼠标左右')+keyLine('左横滚 / 右横滚',key('KeyQ'),key('KeyE'))+
 (opt.airframe==='transport'?keyLine('辅助悬停',key('Space')):keyLine('加力 / 辅助悬停',key('ShiftLeft'),key('Space')))+
 keyLine('按住平衡 / 按住观察',key('Balance'),key('Rear'))+
 '<p>鼠标上下连续微调俯仰，左右微调'+horizontal+'。'+fine+'快速压头用 '+bindings.ArrowUp.filter(Boolean).map(keyName).join(' 或 ')+'，抬头用 '+bindings.ArrowDown.filter(Boolean).map(keyName).join(' 或 ')+'，转向用 '+key('KeyA')+' / '+key('KeyD')+'。按 '+key('KeyV')+' 切换座舱。按住 '+key('Rear')+' 看后方，固定翼和运直座舱内则可用鼠标转头观察，松开回正。垂直飞行时，机尾视角翻过竖直方向会自动回正。可在暂停面板切换，机身调平单独设置。</p>'+
 '<p>平衡辅助只调平机身，仍可升降。Mac 键盘上的 Option 对应 Alt。「Kiana · 座舱微调」预设保留松键惯性，左右连续偏航，前推压头。'+(opt.airframe==='scout'?'小鸟横滚可选录屏校准、教学估算和经典三档。':'')+'</p>'+
 (active?keyLine('开火 / 放大',key('Fire'),key('Zoom'))+
 ids.map((id,i)=>keyLine((i?'副炮 · ':'主炮 · ')+equipment[id].name,key('Digit'+(i+1)))).join('')+
 keyLine('切换主副炮',key('Digit3')):keyLine('放大',key('Zoom')))+
 keyLine('标记载具 / 取消',...bindings.Spot.filter(Boolean).map(keyName))+
 keyLine('按住查看全图',key('Map'))+
 '<p>对准载具按标记键，显示血条 '+spotDuration+' 秒。再标同一辆可取消，标记其他载具会切换。命中后自动显示 '+hitDuration+' 秒，连续命中会刷新。'+(opt.airframe==='jet'?'机尾视角'+(opt.zoomMode==='tap'?'点按':'按住')+key('Zoom')+' 切换越肩，按 '+key('KeyV')+' 进入座舱后可放大。':opt.zoomMode==='tap'?'按 '+key('Zoom')+' 进入座舱，再按切换放大。':bindings.Zoom[1]?'也可以按住 '+keyName(bindings.Zoom[1])+' 放大。':'')+'</p>'+
 keyLine('热诱 / 快速修理',key('Flare'),key('Repair'))+
 keyLine('切换视角 / 返回起点',key('KeyV'),key('KeyR'))+keyLine('暂停和调参',key('KeyP'),'Esc')+
 (bindings.KeyR.includes('Backspace')?'<p>Mac 键盘上的 delete 对应退格键（Backspace）。</p>':'')+
 (active?'<p>小地图上青绿色为空中靶，黄色为步兵靶。配装页列出每类靶命中后扣除的耐久。'+help+' 清除一个靶标得 500 分。</p>':'<p>'+(ids.length?'规避模式停用开火。':'运直无武器，可自由飞行或练习规避。')+'</p>')+
 '<p>狗斗模式为一对一空战，击落后 3 秒换机。武直和固定翼可以选择空空副炮，固定翼还可选择雷达副炮。飞机只能向机头前方发射。发出后保留原目标，换锁不会改变在途效果。运直仅开放自由飞行和规避。</p>'+
 (active?'<p>机枪和机炮弹药无限，过热后需等热量降至零。火箭弹和导弹有弹仓，备弹无限，打出第一发就开始逐发装填。连续发射不重置装填进度。切换栏位后，散热和装填照常进行。</p>':'')+
 '<p>自定义训练可多选或关闭所有来袭，包括'+variants.slice(1).join('、')+'。只有镭射时持续显示黄色「镭射锁定」。'+warnings+'飞来后显示红色「导弹来袭」。状态框优先显示最紧急的一项，多个方向可同时亮起，后视时方向同步翻转。小地图上，方框表示告警来源，彩色圆点表示来袭，尖角表示空中单位。可在「操控设置 → 导弹」查看外观图鉴和代号、开启名称并单独调整速度。雷达来袭在 '+radarCue+' 米内锁定时才会报警。非引导来袭没有警报。标枪持续跟随，超过它的速度、超出射程或热诱脱锁才有机会甩开。热诱立即清除锁定和警报，保护持续 '+heat.seconds+' 秒。已飞过的来袭约 0.35 秒后解除警报，仍可能发生碰撞。高威胁标记持续 30 秒，期间来袭更密集，触发时间可在「练习」调整。每次成功规避得 250 分，坠毁最多扣 200 分。</p>'+
 '<p>运直以外的机型在离地 30 米及以下显示「近地隐匿」，暂停新增锁定，已有读条和在途来袭继续。地面车仍可造成伤害。</p>'+
 '<p>自定义训练中，道路车辆随机走停，普通车只在 400 米内参与对空计分。两辆 LAV-AA 原地停靠，都配备 30 mm 机炮。机炮独立开火，不触发锁定警报。同时勾选两种 AA 导弹时每次入场独立抽取副炮，双发占 75%，雷达占 25%。可在「练习」中调整 AA 准度和移动靶速度。镭射仅在锁定时出现反光，解除锁定后立即熄灭。每处反光独立显示。</p>'+
 '<p>地图四边各有一处空中补给站。按住 '+key('Map')+' 查全图。机头用三角标记，黄线显示实际移动方向，绿线保留最近 6 秒航迹。靠近补给站可看距离。补给站中心离地 '+supplyHeight+' 米。进入'+(enhanced(opt)?'以站点为中心、各轴 ±'+station.half+' 米的区域':supplyRadius+' 米范围')+'停留 '+supplyDelay+' 秒，补满弹仓并每秒回复 '+supplyHeal+' 点耐久。受击后暂停回血 '+supplyHitPause+' 秒。所有补给点共享 30 秒冷却。首次补给后的持续回血会保留到离开。</p>'+
 '<p>每局前 5 秒无法被锁定。热诱打断读条，让已锁定的来袭略微偏转后直飞，'+heat.seconds+' 秒内无法新增锁定，冷却 '+heat.cooldown+' 秒。碰到机体仍会受伤。'+(opt.defense?'选择「仅靠机动」可关闭热诱。':'当前已关闭热诱，可在「练习」中开启。')+'快修在 '+fix.seconds+' 秒内持续恢复最多 35 点，冷却 '+fix.cooldown+' 秒。满耐久时不消耗快修。</p>'+
 '<p>「飞行手感」可分别调整升力、主动下降率和松键下坠。手感和灵敏度按机型保存。可在「飞行校准」输入实测升降、横滚数据，或在「鼠标校准」拖动测量。</p>'+
 button('settings','调整键位和灵敏度')+button('close','知道了',true)
}
const previousVariants=['混合','地空追踪','空空追踪','雷达双发','线控挑战']
function history(){
 if(!records.length)return '<p>暂无飞行记录。完成训练或在暂停时选择「结束并结算」，即可在这里查看成绩。</p>'+button('close','返回大厅',true)
 const peak=Math.max(...records.map(r=>r.score))
 return '<div class="label">最近 '+records.length+' 轮最高分　'+peak+'</div>'+records.map(r=>{
  const names=r.variantSet===3?variants:r.variantSet===2?['混合','毒刺','镭射 AT4','防空导弹','标枪','雷达制导导弹','AT4','步兵线控']:previousVariants
  const info=r.airframe==='transport'&&r.mode===0?'最高离地 '+Number(r.peak)+' m':(r.mode===1?'':(r.mode===3?'击落 ':'清靶 ')+r.kills+' · 命中 '+r.accuracy+'%')+(r.mode>=2?' · ':'')+(r.mode===0?'':'规避 '+r.dodges+' · 无辅助 '+(r.dodges-r.shields)+' · 受击 '+r.damage)
  return '<div class="record"><div>'+(craft[r.airframe]?.name||'')+' · '+modeName(r.airframe,r.mode)+'　'+levels[r.difficulty]+(r.mode===0||r.mode===3?'':Array.isArray(r.arrivals)?' · '+r.arrivals.length+' 项来袭':' · '+names[r.variant])+'<small>'+new Date(r.date).toLocaleString('zh-CN',{month:'numeric',day:'numeric',hour:'2-digit',minute:'2-digit'})+'　'+clock(r.elapsed)+'　'+(r.scoring==='viewer'?'Viewer 对照':'经典 5.2')+'</small><small>'+info+'</small></div><strong class="label">'+Number(r.score)+' 分</strong></div>'
 }).join('')
}
const pausePanel=()=>'<div class="quickTitle"><div><b>'+s.frame.name+'　'+(s.frame.model||s.frame.alias)+'</b><small>'+s.field.name+'　/　'+s.modeName+'　/　'+levels[difficulty]+'　/　已飞行 '+clock(s.time)+'</small></div>'+
 button('resume','继续训练',true)+'</div><div id="quickControls">'+quickPanel(opt,s.armed)+'</div>'+
 '<div class="quickActions">'+button('settings','操控设置')+button('guide','操作指南')+button('start','重新开始')+button('finish','结束并结算')+button('lobby','放弃本轮并返回大厅')+'</div>'
function debrief(){
 return reportHTML(s.death)+'<div class="lossActions">'+button('finish','结束并结算')+
  button('rejoin',s.ended?'确认并查看结算':'确认返回战斗',true)+'</div>'
}
function results(){
 return '<div class="label">'+s.frame.name+'　/　'+s.modeName+'　/　'+levels[difficulty]+'　 ·　'+clock(s.time)+'</div>'+
 '<div class="score">'+s.score+'<small>训练得分</small></div><div class="stats">'+
 (s.armed?line(s.duel?'击落对手':'清除靶标',s.kills)+line('命中率',s.accuracy+'%　('+s.hits+' / '+s.shots+')'):'')+
 (mode!==0?line('成功规避',s.dodges)+line('其中未用热诱',s.dodges-s.shields)+line('受击次数',s.damage):'')+line('最高离地高度',Math.round(s.peak)+' m')+line('坠毁次数',s.crashes)+'</div>'+
 s.reports.map(r=>'<details class="pastLoss"><summary>第 '+r.index+' 次死亡记录　·　存活 '+clock(r.life)+'</summary>'+reportHTML(r)+'</details>').join('')+
 button('start','再来一轮',true)+button('lobby','返回大厅')
}
const pages={arrivals:['来袭设置',()=>menu(picked)],death:['死亡记录',debrief],capture:['实测录屏清单',()=>capturePanel(opt)],loadout:['飞行配装',()=>loadoutPanel(opt,key,mode===3)],history:['飞行记录',history],settings:['操控设置',settings],guide:['操作指南',guide],paused:['训练暂停',pausePanel],results:['训练结算',results]}
function mountSettingsPreviews(){
 monitorPad(content,opt)
 const container=content.querySelector('#alertClips')
 if(container){
  audio.volume(opt)
  mountAlertClips(container,audio)
 }
}
function show(id){
 audio.stopPreview()
 current=id;preferences.pending=null
 panel.classList.toggle('tuning',id==='settings')
 panel.dataset.page=id
 const [title,html]=pages[id]
 $('#panel h2').textContent=title;content.innerHTML=html()
 if(id==='settings')mountSettingsPreviews()
 if(id==='arrivals')reflectSelection()
 if(!panel.open)panel.showModal()
 if(id==='death')content.querySelector('[data-action=rejoin]').focus({preventScroll:true})
 panel.scrollTop=0
}
content.oninput=e=>{if(current==='settings'||current==='paused')preferences.change(e.target,false,current==='paused')}
function reflectSelection(){
 const boxes=content.querySelectorAll('.pickGrid input')
 choices.forEach((k,i)=>boxes[i].checked=picked.includes(k))
 for(const el of content.querySelectorAll('[data-preset]')){
  const keys=arrivalPresets[el.dataset.preset][1]
  el.setAttribute('aria-pressed',picked.length===keys.length&&keys.every(k=>picked.includes(k)))
 }
}
function setPicked(next){
 picked=selection(next)
 reflectSelection()
 save('arrivals',picked)
 $('#picked').textContent='已选 '+picked.length+' / '+choices.length
 update()
}
content.onchange=e=>{
 if(current==='arrivals'){
  const off=e.target.value==='laser'&&!e.target.checked
  setPicked(choices.filter((k,i)=>!(off&&(k===2||k===4))&&content.querySelectorAll('.pickGrid input')[i].checked))
  return
 }
 if((current==='settings'||current==='paused')&&e.target.type==='number')preferences.change(e.target,true,current==='paused')}
function closePanel(){
 if(current==='death')return
 audio.stopPreview()
 if(preferences.cancel())return
 if(current==='paused'){resume();return}
 if(status==='paused'){show('paused');return}
 if(status==='results'){back();return}
 panel.close();current=''
}
$('#dismiss').onclick=closePanel
panel.oncancel=e=>{e.preventDefault();closePanel()}
for(const b of all('[data-show]'))b.onclick=()=>show(b.dataset.show)
$('#compareMotion').onclick=()=>{
 preferences.tab='flight'
 show('settings')
 content.querySelector(opt.airframe==='transport'?'[data-tune=calibrate]':'[data-tune=comparison]').click()
}
content.onclick=e=>{
 if(current==='arrivals'){
  const preset=e.target.closest('[data-preset]')
  if(preset)return setPicked(arrivalPresets[preset.dataset.preset][1])
  if(e.target.id==='donePicking')closePanel()
  if(e.target.dataset.all){
   const allOn=e.target.dataset.all==='yes'
   for(const el of content.querySelectorAll('input'))el.checked=allOn
   setPicked(allOn?choices:[])
  }
  return
 }
 if(current==='paused'&&e.target.dataset.quickReset)return preferences.resetQuick(e.target.dataset.quickReset,s.armed)
 const choice=e.target.closest('[data-pick]')
 if(current==='loadout'&&choice){
  const i=Number(choice.dataset.index),id=choice.dataset.pick
  if(!slotsFor(opt.airframe)[i]?.includes(id)||choice.getAttribute('aria-pressed')==='true')return
  const ids=loadoutFor(opt)
  ids[i]=id
  opt.loadouts[opt.airframe]=ids
  for(const option of choice.parentElement.children)option.setAttribute('aria-pressed',option===choice)
  hangarSummary(opt)
  $('#comparison').innerHTML=comparison(opt,mode===3)
  $('#loadoutState').textContent=storeControls()?'已保存到本机':'仅本次有效'
  return
 }
 if(current==='settings'){
  const redraw=e.target.closest('[data-tab],[data-tune="reset"]')
  if(redraw)audio.stopPreview()
  preferences.click(e.target)
  if(redraw)mountSettingsPreviews()
 }
 const a=e.target.closest('[data-action]')?.dataset.action
 if(!a)return
 if(current==='death'){
  if(a==='finish')finish()
  if(a==='rejoin'){
   if(s.ended){finish();return}
   if(s.returnToBattle()){scene.attach(s);resume()}
  }
  return
 }
 if(a==='close')closePanel()
 else if(a==='start')start()
 else if(a==='lobby')back()
 else if(a==='resume')resume()
 else if(a==='finish')finish()
 else if(a==='feel'){preferences.tab='ballistics';show('settings')}
 else show(a)
}
const touches=new Map()
function clearInput(){
 pilotPad.reset()
 for(const [id,el] of touches)if(el.hasPointerCapture(id))el.releasePointerCapture(id)
 touches.clear()
 livePressed.clear();physical.clear();keys.clear();motion.clear();Object.assign(input,{dx:0,dy:0,yaw:0,lift:0,pitch:0,roll:0})
 for(const el of all('.stick i'))el.style.transform=''
}
// Pointer lock changes arrive asynchronously. A pause can be followed by
// resume before the browser reports the old, intentional unlock.
let pointerOwned=false
function release(){
 pointerOwned=false;liveKeys.hidden=true;paintLive=null
 clearInput();cancelAnimationFrame(frameId)
 if(s){s.clearPointer();s.observe(false,true);s.balancing=false;s.mapOpen=false}
 if(document.pointerLockElement)document.exitPointerLock()
 audio.stop()
}
function back(){
 status='lobby';current='';release();panel.close()
 arena.hidden=true;lobby.hidden=false;update()
 $('#launch').blur()
}
function finish(){
 status='results';release()
 if(!stored){
  const {score,kills,accuracy,damage,dodges,shields}=s
  records.unshift({airframe:s.airframe,scoring:opt.scoring,peak:Math.round(s.peak),shields,score,kills,accuracy,damage,dodges,mode,difficulty,variant,arrivals:mode===2?picked:null,variantSet:3,elapsed:Math.floor(s.time),date:Date.now()})
  records.length=Math.min(30,records.length);save('history.v5',records);stored=true
 }
 show('results')
}
function pause(id='paused'){
 if(status!=='play')return
 status='paused';release();show(id)
}
function lock(){
 if(!touch&&view.requestPointerLock&&!document.pointerLockElement){
  try{view.requestPointerLock()?.catch(()=>{})}catch{}
 }
}
function resume(){
 panel.close();current='';status='play'
 clearInput();enableLive();s.applyTuning();scene.resize(s);soundSetup();lock()
 last=performance.now();cancelAnimationFrame(frameId)
 frameId=requestAnimationFrame(loop)
}
function start(){
 try{
  panel.close();lobby.hidden=true
  if(mode===4){
   status='lesson'
   arena.hidden=false
   if(!scene)scene=new World(view,$('#hud'),opt.quality,opt.terrain)
   return openLesson({opt,profiles,bindings,scene,view,audio,onExit:back,onDuel:({frame,fire,style,opponent:other})=>{
    if(frame==='transport')frame='jet'
    document.querySelector('[data-airframe="'+frame+'"]').click()
    mode=3;opponent.value=other;enemyFire.checked=fire;styleChoice.value=style
    update();start()
   },duel:{opponent:opponent.value,fire:enemyFire.checked,style:styleChoice.value}})
  }
  opt.exercise=mode===2?exercise(picked):null
  opt.opponent=opponent.value;opt.enemyFire=enemyFire.checked;opt.rivalStyle=styleChoice.value
  arena.hidden=false
  if(!scene)scene=new World(view,$('#hud'),opt.quality,opt.terrain)
  s=new Flight(mode,difficulty,variant,opt,(name,p)=>{scene.event(name,p,s);audio.event(name,p,s)})
  s.bindings=bindings
  stored=false;scene.attach(s)
  $('#touch [data-key=KeyZ]').hidden=!s.frame.vtol
  $('#touch [data-key=Cycle]').hidden=!s.armed
  $('#touch [data-key=Fire]').hidden=!s.armed
  if(touch)updateTouch()
  scene.draw(s,0);resume()
 }catch(err){
  console.error(err);back();toast('场景加载失败，请检查显卡驱动和图形加速是否可用')
 }
}
const flare=$('#touch [data-key=Flare]'),repair=$('#touch [data-key=Repair]')
function cooldown(button,remaining,active=0){
 const label=button.querySelector('small')
 const seconds=active>0?active:remaining
 const text=seconds>0?(Math.ceil(seconds*10)/10).toFixed(1)+'s':''
 if(label.textContent!==text)label.textContent=text
 button.classList.toggle('protecting',active>0)
 button.classList.toggle('cooling',remaining>0&&active<=0)
}
function updateTouch(){
 flare.hidden=!opt.defense
 cooldown(flare,s.cool,s.phase)
 cooldown(repair,s.repairCool,s.repairLeft)
 $('#touch [data-key=Space]').hidden=s.airframe==='transport'&&!s.vertical
 $('#touch [data-key=Space]').textContent=s.vertical?'悬停':'加力'
 $('#touch [data-key=Cycle]').textContent=s.slot?'切主炮':'切副炮'
}
function changeView(action=()=>{}){
 const seat=s.pilot,free=s.freeLook
 action()
 s.observe(keys.has('Rear'))
 if(opt.keyMouse&&(s.pilot!==seat||s.freeLook!==free)){
  input.dx=input.dy=0
  motion.pointer.length=0
 }
}
function loop(now){
 if(status!=='play')return
 const dt=clamp((now-last)*.001,0,.1);last=now
 if(!dt){frameId=requestAnimationFrame(loop);return}
 const pad=opt.padLayout==='off'?null:pilotPad.sample(readPad(),opt,s.airframe)
 if(pad?.seat)changeView(()=>s.setPilot(!s.pilot))
 if(pad?.mode)s.toggleMode()
 const {dx,dy}=input
 stepFlight(s,motion,input,now,dt,pad)
 if(s.death){
  status='death'
  release()
  show('death')
  return
 }
 if(s.ended){s.time=s.duration;finish();return}
 if(paintLive){
  if(liveKeys.hidden!==s.mapOpen)liveKeys.hidden=s.mapOpen
  if(!s.mapOpen)paintLive(livePressed,none,none,dx,dy)
 }
 audio.play(s);scene.draw(s,dt)
 if(touch)updateTouch()
 frameId=requestAnimationFrame(loop)
}
$('#launch').onclick=start
$('#hold').onclick=()=>pause()
window.addEventListener('resize',()=>{if(scene&&s&&status!=='lobby'&&status!=='lesson'){scene.resize(s);scene.draw(s,0)}})
window.addEventListener('airshift:model',()=>{if(status==='play')scene.resize(s)})
window.addEventListener('blur',()=>pause())
document.addEventListener('visibilitychange',()=>{if(document.hidden)pause()})
document.addEventListener('pointerlockerror',()=>{
 if(status==='play'&&!document.pointerLockElement)toast('点击飞行画面可重新捕获鼠标')
})
document.addEventListener('pointerlockchange',()=>{
 if(status==='lesson')return
 if(document.pointerLockElement===view){
  if(status==='play')pointerOwned=true
  else document.exitPointerLock()
 }else if(pointerOwned){
  pointerOwned=false
  pause()
 }
})
function pressPhysical(code,time){
 livePressed.add(code)
 const action=flightAction(bindings,code,s.airframe)
 if(!action||physical.has(code))return
 physical.set(code,action)
 if(keys.has(action))return
 keys.add(action);motion.changed(action,time)
 if(action==='Rear')changeView()
 if(action==='Zoom')changeView(()=>s.tapZoom())
 if(action==='KeyZ')s.toggleMode()
 if(action==='Digit1'||action==='Digit2')s.setSlot(action==='Digit1'?0:1)
 if(action==='Digit3')s.cycleSlot()
 if(action==='KeyV')changeView(()=>s.setPilot(!s.pilot))
 if(action==='KeyP')pause()
 if(action==='KeyH')pause('guide')
 if(action==='Flare')s.special()
 if(action==='Repair')s.repair()
 if(action==='KeyR')s.reset()
 if(action==='Fire')triggerFire()
 if(action==='Spot'&&!s.rear&&!s.freeLook){
  const result=s.vehicleTags.toggle(s,aim(s))
  if(result==='empty')s.event('message','准星未对准载具')
 }
}
function releasePhysical(code,time){
 livePressed.delete(code)
 const action=physical.get(code)
 physical.delete(code)
 if(action&&![...physical.values()].includes(action)&&![...touches.values()].some(el=>el.dataset.key===action)){
  keys.delete(action);motion.changed(action,time)
  if(action==='Rear')changeView()
 }
}
document.addEventListener('keydown',e=>{
 if(status==='lesson'||(status==='lobby'&&[opponent,enemyFire,styleChoice,terrainPicker].includes(e.target)))return
 const code=e.code
 if(preferences.pending){
  e.preventDefault();e.stopPropagation()
  if(!e.repeat)preferences.capture(code)
  return
 }
 if(code==='Backspace'&&!e.target.closest?.('input,textarea,[contenteditable]'))e.preventDefault()
 if(e.metaKey)return
 // Preserve system shortcuts. Option may modify a game binding while held.
 if(e.altKey&&(status!=='play'||!lookup(bindings,code)||
  (!code.startsWith('Alt')&&!physical.has('AltLeft')&&!physical.has('AltRight'))))return
 if(status==='lobby'&&!panel.open){
  if(e.ctrlKey)return
  if(code==='Enter'&&document.activeElement===document.body)start()
  else if(lookup(bindings,code)==='KeyH')show('guide')
  else if(code==='ArrowUp'||code==='ArrowDown'){
   const list=opt.airframe==='transport'?[2,4]:[2,3,4]
   mode=list[(list.indexOf(mode)+(code==='ArrowUp'?list.length-1:1))%list.length];update()
  }else if(code==='ArrowLeft'||code==='ArrowRight'){
   difficulty=(difficulty+(code==='ArrowLeft'?2:1))%3;update()
  }
  return
 }
 if(status==='paused'&&!e.repeat&&lookup(bindings,code)==='KeyP'&&current==='paused'){e.preventDefault();resume();return}
 if(status!=='play')return
 if(code==='Escape'){e.preventDefault();pause();return}
 if(e.ctrlKey&&!code.startsWith('Control')&&!lookup(bindings,'ControlLeft')&&!lookup(bindings,'ControlRight'))return
 if(lookup(bindings,code)||code==='Tab')e.preventDefault()
 if(!e.repeat)pressPhysical(code,e.timeStamp)
})
document.addEventListener('keyup',e=>releasePhysical(e.code,e.timeStamp))
document.addEventListener('mousemove',e=>{
 if(status!=='play'||touch)return
 if(!document.pointerLockElement&&e.target!==view)return
 if(opt.keyMouse)motion.move(e.movementX,e.movementY,e.timeStamp)
 input.dx+=e.movementX;input.dy+=e.movementY
})
document.addEventListener('mousedown',e=>{
 if(preferences.pending){
  if(e.target.closest('#dismiss,[data-tab],[data-action],[data-tune]')){preferences.cancel();return}
  e.stopPropagation();e.preventDefault()
  preferences.capture('Mouse'+e.button)
  return
 }
 if(status!=='play'||touch||e.target!==view)return
 e.preventDefault();lock();pressPhysical('Mouse'+e.button,e.timeStamp)
},true)
document.addEventListener('mouseup',e=>{
 if(e.button>2&&status==='play')e.preventDefault()
 releasePhysical('Mouse'+e.button,e.timeStamp)
})
document.addEventListener('auxclick',e=>{if(current==='settings'||status==='play'||status==='lesson')e.preventDefault()})
panel.oncontextmenu=e=>{if(current==='settings')e.preventDefault()}
arena.oncontextmenu=e=>e.preventDefault()
for(const b of all('#touch button')){
 const key=b.dataset.key
 b.onpointerdown=e=>{
  if(status!=='play')return
  e.preventDefault();b.setPointerCapture(e.pointerId);touches.set(e.pointerId,b);keys.add(key);motion.changed(key,e.timeStamp)
  if(key==='KeyZ')s.toggleMode()
  if(key==='Cycle')s.cycleSlot()
  if(key==='Flare')s.special()
  if(key==='Repair')s.repair()
  if(key==='Fire')triggerFire()
 }
 b.onlostpointercapture=e=>{
  if(touches.get(e.pointerId)!==b)return
  touches.delete(e.pointerId)
  if(![...touches.values()].includes(b)&&![...physical.values()].includes(key)){
   keys.delete(key);motion.changed(key,e.timeStamp)
  }
 }
}
for(const el of all('.stick')){
 const a=el.id==='collective'?['yaw','lift']:['roll','pitch']
 const move=e=>{
  const r=el.getBoundingClientRect(),d=r.width*.38
  const x=clamp((e.clientX-r.x-r.width/2)/d,-1,1),y=clamp((e.clientY-r.y-r.height/2)/d,-1,1)
  el.firstElementChild.style.transform='translate('+d*x+'px,'+d*y+'px)'
  input[a[0]]=x;input[a[1]]=-y
 }
 el.onpointerdown=e=>{
  if(status!=='play'||[...touches.values()].includes(el))return
  e.preventDefault();el.setPointerCapture(e.pointerId);touches.set(e.pointerId,el);move(e)
 }
 el.onpointermove=e=>{if(touches.get(e.pointerId)===el&&el.hasPointerCapture(e.pointerId))move(e)}
 el.onlostpointercapture=e=>{
  if(touches.get(e.pointerId)!==el)return
  touches.delete(e.pointerId);el.firstElementChild.style.transform='';input[a[0]]=input[a[1]]=0
 }
}
update()
