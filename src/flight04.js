// Project-owned adaptation of the two static Windows input snapshots.
// These are optional comparisons. The files don't identify an active slot.
import snapshot from '../assets/motion/flight04.json' with {type:'json'}

const {main,axes,groups,settings}=snapshot
const codes={SpaceBar:'Space',LeftControl:'ControlLeft',LeftAlt:'AltLeft',LeftShift:'ShiftLeft',
 ThumbMouseButton:'Mouse3',ThumbMouseButton2:'Mouse4',RightMouseButton:'Mouse2'}
const keyCode=key=>codes[key]||(/^[A-Z]$/.test(key)?'Key'+key:'')
const isX=name=>axes[name]?.[0]==='MouseX'
export const snapshotAxis=frame=>frame==='jet'&&isX('AirRoll')?'roll':'yaw'
export const isWindows=id=>id==='windows'||id==='windowsB'

export function applySnapshot(keys,frame,scheme){
 const jet=frame==='jet',prefix=jet?'Air':'Heli'
 const delta=groups[scheme==='windowsB'?'B':'A']
 // A missing secondary is not proof it was cleared. In particular the
 // main pitch buttons remain available when B has only a mouse axis.
 const mapping=name=>{
  const original=main[name],diff=delta[name]
  const first=keyCode(diff?.Key?.[0])||keyCode(original[0])
  const second=keyCode(diff?.Key_Second?.[0])||keyCode(original[1])
  return [first,second===first?'':second]
 }
 for(const [id,part] of Object.entries({KeyW:'ThrottleUp',KeyS:'ThrottleDown',
   KeyQ:'RollLeft',KeyE:'RollRight',KeyA:'YawLeft',KeyD:'YawRight'})){
  keys[id]=mapping(prefix+part)
 }
 for(const [id,part] of [['ArrowUp','PitchDown'],['ArrowDown','PitchUp']]){
  keys[id][1]=mapping(prefix+part)[0]
 }
 keys.KeyV=mapping('VehicleSwitchXPP')
 keys.Rear=mapping(jet?'AirLockVehicleCamera':'LockVehicleCamera')
 keys.KeyZ=mapping('JetDriveModeChange')
 keys.Balance[0]=mapping('AirVehicleBlanceAssist')[0]
 keys.ShiftLeft[0]=mapping('VehicleSpeedup')[0]
 if(jet)keys.Zoom[0]=mapping('ToggleJetAim')[0]
 if(!jet){
  keys.Space[0]='KeyF'
  // Explicit bank controls take priority over inherited alternates.
  const bank=[...keys.KeyQ,...keys.KeyE].filter(Boolean)
  if(bank.includes(keys.KeyS[1]))keys.KeyS[1]=''
  if(bank.includes(keys.ShiftLeft[0]))keys.ShiftLeft=['ShiftRight','']
 }
 return keys
}

export const verticalRatio=settings.VerticalSensitivity/settings.HorizontalSensitivity
const jetRatios=['Pitch','Roll','Yaw'].map(axis=>settings['JetAxisSensitivity.FPP'+axis]/settings['JetAxisSensitivity.TPP'+axis])
// One mouse-only override is appropriate only when all three ratios agree.
export const seatRatio=jetRatios.every(v=>v===jetRatios[0])?jetRatios[0]:1
export const seatTrial=opt=>opt.airframe==='jet'&&opt.seat04===true
export const seatGain=opt=>seatTrial(opt)?seatRatio:opt.firstSens*.01
export const pitchGain=opt=>opt.aspect04?verticalRatio:1

export function snapshotPreview(opt){
 const jet=opt.airframe==='jet'
 const pct=n=>Number((n*100).toFixed(2))+'%'
 const line=(name,value)=>'<div class="measure"><span>'+name+'</span><b>'+value+'</b></div>'
 return '<section class="snap04"><div class="tuneTitle">04 鼠标对照<small>试用</small></div>'+
  line('纵向修正',pct(pitchGain(opt)))+line('第一人称倍率',pct(seatGain(opt)))+
  '<p>通用配置横向 '+settings.HorizontalSensitivity+'，纵向 '+settings.VerticalSensitivity+'。开启后只调整鼠标上下微调。按键和侧键速度不变。</p>'+
  (jet?'<p>固定翼三轴配置均为机尾 '+settings['JetAxisSensitivity.TPPPitch']+'、座舱 '+settings['JetAxisSensitivity.FPPPitch']+'。开启后用两者的比值代替原倍率，关闭恢复 '+opt.firstSens+'%。</p>':
   '<p>直升机的分视角数据属于驾驶员武器设置，未用于机身转向。</p>')+
  '<details><summary>查看资料范围</summary><p>资源版本 '+snapshot.resourceVersion+'。两个文件合并后有 '+snapshot.counts.inputRows+' 行主映射。未标明启用的改键组。这里展示的是试用倍率，实际转角仍受机型、限速和自定义设置影响。</p></details></section>'
}
