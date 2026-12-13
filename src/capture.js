// Bundle the plain-text checklist into the offline edition as well as the
// project build. Only the headings, paragraphs, tables and lists used here.
import {flightBaseline} from './fit.js'
import {craft} from './tuning.js'
import source from '../实测录屏清单.md'
const inline=text=>text.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;')
 .replace(/\*\*(.*?)\*\*/g,'<strong>$1</strong>').replace(/`(.*?)`/g,'<code>$1</code>')
function block(text){
 const lines=text.split('\n')
 if(text.startsWith('|')){
  const rows=lines.filter(row=>!row.startsWith('|---')).map((row,i)=>{
   const tag=i?'td':'th'
   return '<tr>'+row.slice(1,-1).split('|').map(cell=>'<'+tag+'>'+inline(cell.trim())+'</'+tag+'>').join('')+'</tr>'
  })
  return '<div class="tableScroll"><table>'+rows.join('')+'</table></div>'
 }
 if(text.startsWith('- '))return '<ul>'+lines.map(line=>'<li>'+inline(line.slice(2))+'</li>').join('')+'</ul>'
 return '<p>'+inline(text)+'</p>'
}
function baseline(opt){
 const values=flightBaseline(opt)
 return '<div class="baseline"><b>'+craft[opt.airframe].alias+' · AIRSHIFT 当前设置的模拟值</b>'+
 '<div>'+values.map(item=>'<span>'+item.code+' '+item.label+'<strong>'+item.value+'</strong></span>').join('')+'</div></div>'
}
export function capturePanel(opt){
 const [intro,...groups]=source.replaceAll('\r','').trim().split(/^## /m)
 return '<article>'+block(intro.slice(intro.indexOf('\n')).trim())+
 groups.map((group,i)=>{
  const [name,...items]=group.trim().split(/\n\n+/)
  return '<details '+(i?'':'open')+'><summary>'+inline(name)+'</summary>'+items.map(block).join('')+(i===0?baseline(opt):'')+'</details>'
 }).join('')+'</article><button class="action primary" data-action="close">返回大厅</button>'
}
