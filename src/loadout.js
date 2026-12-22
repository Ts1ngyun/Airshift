import {enhanced} from './client212.js'
import {skillsFor} from './client210.js'
import {pictogram} from './pictograms.js'
import {makeMagazine} from './magazine.js'
import {concise} from './scoring.js'
import {craft,slotsFor,slotNames,equipment,loadoutFor,shotProfile,pointsFor,selectable,lockSeconds} from './tuning.js'

const arrow='<svg aria-hidden="true"><use href="#right"/></svg>'
export function hangarSummary(opt){
 const frame=craft[opt.airframe],ids=loadoutFor(opt)
 const [alias,type,limit]=document.querySelector('.aircraft .model').children
 alias.textContent=frame.alias
 type.textContent=frame.model||frame.name
 limit.textContent='限高  '+frame.ceiling+' m'
 const rack=document.querySelector('#loadout')
 rack.disabled=!ids.length
 rack.innerHTML=ids.length?ids.map((id,i)=>'<span><small>'+slotNames[i]+'</small>'+pictogram(id)+equipment[id].name+'</span>').join('')+
  '<strong>配装'+arrow+'</strong>':'<span>无武器</span><small>自由飞行 · 导弹规避</small>'
}

const targets=[
 ['轻型战术车',{category:'light'}],['突击车',{category:'light',kind:'runner'}],
 ['G1 / AA',{category:'armor'}],['小鸟 / Jet',{category:'air'}],
 ['武直',{category:'air',airframe:'heavy'}],['运直',{category:'air',airframe:'transport'}],['M1A4',{category:'armor',kind:'tank'}],['GTQ-35',{category:'armor',kind:'lightTank'}],['步兵靶*',{category:'dummy'}]
]
export function comparison(opt,duel=false){
 const ids=loadoutFor(opt),viewer=opt.scoring!=='classic'
 const rows=ids.map((id,i)=>{
  const p=shotProfile(i,opt,ids,duel)
  const cells=targets.map(([,t])=>{
   const value=pointsFor(p,t)
   const state=!value?'none':selectable(p,t)?'direct':'contact'
   return '<td data-result="'+state+'">'+(value?concise(value):'—')+'</td>'
  }).join('')
  return '<tr><th scope="row">'+p.name+'</th>'+cells+'</tr>'
 }).join('')
 return '<h3>伤害来源<small>'+(duel?'狗斗 · ':'')+''+(viewer?'Viewer 对照 · 单次扣减 %':'经典 5.2 · 单次扣减 HP')+'</small></h3>'+
  '<div class="scores"><table><thead><tr><th>当前配装</th>'+targets.map(([name])=>'<th scope="col">'+name+'</th>').join('')+'</tr></thead><tbody>'+rows+'</tbody></table></div>'+
  '<p class="provisional"><b>—</b> 无伤害　<i>蓝色</i> 能碰撞扣血，无法锁定。<br>'+
  (viewer?'G1 与 AA 同属中型装甲。* 步兵靶采用练习分值。':'经典保留原靶场分值。')+' ≈ 为训练估值。有弹仓的配装备弹无限，自动逐发装填。</p>'
}
export function loadoutPanel(opt,keys,duel=false){
 const ids=loadoutFor(opt),frame=craft[opt.airframe]
 const groups=slotsFor(opt.airframe).map((options,i)=>{
  const cards=options.map(id=>{
   const p=shotProfile(i,opt,{[i]:id}),active=id===ids[i]
   const range=(p.knownRange?'':'≈ ')+p.range+' m'
   const attr=options.length===1?' aria-disabled="true"':''
   const mag=makeMagazine(id,opt)
   const rounded=n=>Number(n.toFixed(3))
   const style=p.lock?(p.lockTargets.includes('air')?'对空锁定':'对地锁定'):p.terminal?'末段制导':p.wire?'跟随准星':'直接命中'
   const heat=mag.mode==='heat'
   const supply=heat?'弹药无限　过热冷却 <b>'+rounded(mag.coolTime)+' s</b>':
    '弹仓 <b>'+mag.capacity+' 发</b>　装填 <b>'+rounded(mag.reloadTime)+' s / 发</b>'
   const note=heat?'连续 '+mag.burst+' 发过热':p.terminal?'无需锁定':''
   const timing=(p.lock?'锁定 <b>'+(p.lockTime||lockSeconds)+' s</b>　':'')+(p.keepLock?'同目标连发间隔':'发射间隔')+
    ' <b>'+rounded(p.interval)+' s</b>'+(note?'　'+note:'')
   return '<button type="button" class="choice" data-pick="'+id+'" data-index="'+i+'" aria-pressed="'+active+'"'+attr+'>'+
    '<strong>'+p.name+'</strong>'+pictogram(id)+
    '<div>'+style+((p.lock||p.terminal)?' '+(p.lock||p.terminal)+' m':'')+(p.lock?' · ±'+p.lockAngle+'°':'')+'　射程 <b>'+range+'</b></div>'+
    '<div>'+supply+'</div><div>'+timing+'</div></button>'
  }).join('')
  return '<section><h3><kbd>'+keys('Digit'+(i+1))+'</kbd>'+slotNames[i]+'<small>'+(options.length===1?'固定':options.length===3?'三选一':'二选一')+'</small></h3><div class="choices">'+cards+'</div></section>'
 }).join('')
 const {flare,repair}=skillsFor(opt)
 const tools=(opt.defense!==false?[['Flare','热诱弹','持续 '+flare.seconds+' s　冷却 '+flare.cooldown+' s']]:[]).concat([
  ['Repair','快速修理',repair.seconds+' s 恢复 35　冷却 '+repair.cooldown+' s'],
  ['Rear',frame.vtol?'后视 / 座舱自由观察':'后视','按住观察，松开回正']
 ])
 const utilities=tools.map(([id,label,hint])=>'<div class="rackTool">'+pictogram(id)+
   '<div><strong>'+label+'</strong><small>'+hint+'</small></div><kbd>'+keys(id)+'</kbd></div>').join('')
 return '<div class="rackInfo"><b>'+(enhanced(opt)?'2.1.3　':opt.data210?'2.1.0　':'')+(frame.model||frame.alias)+'　'+frame.name+'</b><span>驾驶位　 /　 限高 '+frame.ceiling+' m</span></div>'+
  '<div class="rackColumns"><div class="rackSlots">'+groups+'</div><section class="rackTools"><h3>机载设备</h3>'+utilities+'</section></div>'+
  '<section id="comparison" aria-live="polite">'+comparison(opt,duel)+'</section>'+
  '<div class="tuneBar"><button data-action="feel">调整弹道</button><small role="status" id="loadoutState">按机型保存</small><button class="primary" data-action="close">完成</button></div>'
}
