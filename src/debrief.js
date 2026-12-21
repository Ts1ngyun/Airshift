// One life, in game-clock order. Health can be repaired between hits,
// so total loss can exceed 100. Never count excess damage as lost health.
import {concise} from './scoring.js'
import {unitName} from './units.js'

export function recordLoss(s,amount,source,detail,locked=false){
 const value=concise(Math.min(s.energy,amount))
 if(!(value>0))return
 const name=source?.kind==='ground'?'步兵':source?unitName(source):'环境'
 // Preserve the cause even if the original actor later respawns.
 const cause=source?.kind==='aa'?'aa':locked?'lock':null
 s.losses.push({cause,at:concise(s.time-s.startTime),name,detail:detail||'撞击',value,left:concise(Math.max(0,s.energy-amount))})
}
export function reportFor(s){
 const entries=s.losses.slice()
 const total=concise(entries.reduce((sum,item)=>sum+item.value,0))
 return {index:s.crashes,life:concise(s.time-s.startTime),total,entries}
}
const esc=t=>String(t).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;')
const stamp=t=>[Math.floor(t/60),Math.floor(t%60)].map(n=>String(n).padStart(2,'0')).join(':')
const amount=n=>Number(n.toFixed(2)).toString()
export function reportHTML(report){
 const {entries,total,index,life}=report
 const last=entries.at(-1)
 const picture=last.cause==='aa'?'<img class="lossPicture" alt="AA 区…" src="assets/debrief/aaqu.jpg">':
  last.cause==='lock'?'<img class="lossPicture" alt="导弹来袭" src="assets/debrief/ddlx.png">':''
 const rows=entries.slice().reverse().map((item,i)=>
  '<li><time>'+stamp(item.at)+'</time><div><b>'+esc(item.detail)+'</b><small>'+esc(item.name)+'</small></div>'+
  '<strong>−'+amount(item.value)+'%</strong><span>'+(i?amount(item.left)+'%':'致命')+'</span></li>').join('')
 return '<section class="lossReport"><div class="lossCause"><div><small>第 '+index+' 次坠毁　/　存活 '+stamp(life)+'</small>'+
  '<h3>'+esc(last.detail)+'</h3><span>'+esc(last.name)+'</span></div>'+picture+'</div>'+
  '<div class="lossSummary"><span>累计损失 <b>'+amount(total)+'%</b></span><span>伤害记录 <b>'+entries.length+' 次</b></span></div>'+
  '<div class="lossHead"><span>时间</span><span>伤害来源</span><span>扣除</span><span>剩余</span></div>'+
  '<ol class="lossRows">'+rows+'</ol></section>'
}
