import {incoming} from './tuning.js'

export const choices=[...incoming.slice(1).map((_,i)=>i+1),'road','aa','laser']
export const presets=[
 ['我全都要',choices],
 ['模拟实战',[1,2,3,5,6,'aa','laser']],
 ['模拟实战（无 AA）',[1,2,6,'laser']]
]
export const opponents={cycle:'轮换机型',jet:'固定翼 F-45A',heavy:'突击直升机',scout:'侦查直升机'}
export function selection(value){
 if(!Array.isArray(value))return [...choices]
 return choices.filter(k=>value.includes(k)||k==='laser'&&value.some(i=>incoming[i]?.laser))
}
export function exercise(value){
 const keys=selection(value)
 const types=keys.filter(Number.isInteger)
 return {types,road:keys.includes('road'),aa:keys.includes('aa'),laser:keys.includes('laser')}
}
export function visible(s,a,b){
 if(!s.blocked)return true
 const ray=b.clone().sub(a),d=ray.length()
 return d<1e-6||!s.blocked(a,ray.normalize(),d,0)
}
export function menu(keys){
 const card=k=>{
  const spec=incoming[k]
  const image=spec?'<i class="typeModel" style="--row:'+((k-1)*100/(incoming.length-2))+'%"></i>':''
  return '<label><input type="checkbox" value="'+k+'" '+(keys.includes(k)?'checked':'')+'><span>'+(spec?.name??(k==='laser'?'镭射':k==='road'?'地载哈气':'AA 30 机炮'))+'<small>'+(spec?.originLabel??(k==='laser'?'镭射 AT4 / 标枪联动':k==='road'?'除 AA 外的地面车辆':'独立于 AA 导弹'))+'</small></span>'+image+'</label>'
 }
 return '<div class="pickHead"><b id="picked">已选 '+keys.length+' / '+choices.length+'</b><button data-all="yes">全选</button><button data-all="no">全不选</button></div>'+
 '<div class="arrivalPresets">'+presets.map(([name],i)=>'<button data-preset="'+i+'"><small>0'+(i+1)+'</small>'+name+'</button>').join('')+'</div>'+
 '<div class="pickGrid">'+choices.map(card).join('')+'</div><div class="pickFoot"><span>全不选可自由飞行、打靶。运直无武器。</span><button class="action primary" id="donePicking">完成</button></div>'
}
