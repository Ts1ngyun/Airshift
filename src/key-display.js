import {actions,keyName} from './bindings.js'

const rows=[
 [...'12345'].map(x=>'Digit'+x),
 ['Tab',...[...'QWERT'].map(x=>'Key'+x)],
 ['ShiftLeft',...[...'ASDFG'].map(x=>'Key'+x)],
 ['AltLeft',...[...'ZXCVB'].map(x=>'Key'+x)],
 ['ControlLeft','Space']
]
const short={Escape:'Esc',Backspace:'⌫',CapsLock:'Caps',Tab:'Tab',Enter:'↵',ShiftLeft:'Shift',ShiftRight:'Shift',MetaLeft:'⌘',AltLeft:'Alt',AltRight:'Alt',ControlLeft:'Ctrl',ControlRight:'Ctrl',Space:'Space'}
const mouse=['Mouse0','Mouse1','Mouse2','Mouse4','Mouse3']
export function installInputDisplay(root,bindings){
 const visible=new Set([...rows.flat(),...mouse])
 const row=codes=>'<div>'+codes.map(code=>'<i data-code="'+code+'">'+(short[code]??keyName(code))+'</i>').join('')+'</div>'
 root.innerHTML='<div class="physicalKeys">'+rows.map(row).join('')+'</div>'+
 '<div class="mousePad"><div class="mouseShape">'+mouse.map(k=>'<i data-code="'+k+'" title="'+keyName(k)+'"></i>').join('')+'<b></b></div><small>鼠标</small></div>'
 const cells=[...root.querySelectorAll('[data-code]')],needle=root.querySelector('.mouseShape b')
 const names=new Map()
 for(const a of actions)for(const code of bindings[a.id])if(code)names.set(code,a.label)
 for(const cell of cells){
  const code=cell.dataset.code
  cell.title=names.get(code)||keyName(code)
  if(names.has(code))cell.classList.add('bound')
 }
 return (pressed,hints,example,dx,dy)=>{
  // Reuse the last digit positions for out-of-layout actions (e.g. arrows).
  const outside=[...new Set([...pressed,...example,...hints])].filter(k=>k&&!visible.has(k)&&keyName(k)!=='—')
  let spare=0
  for(let i=rows[0].length-1;i>=0;i--){
   const original=rows[0][i]
   const next=(!pressed.has(original)&&!example.has(original)&&!hints.has(original)&&outside[spare])?outside[spare++]:original
   if(cells[i].dataset.code!==next){
    cells[i].dataset.code=next;cells[i].textContent=short[next]??keyName(next)
    cells[i].title=names.get(next)||keyName(next)
    cells[i].classList.toggle('bound',names.has(next))
   }
  }
  for(const cell of cells){
   const code=cell.dataset.code
   cell.classList.toggle('on',pressed.has(code))
   cell.classList.toggle('demoKey',example.has(code))
   cell.classList.toggle('needed',hints.has(code))
  }
  needle.style.transform='translate('+Math.max(-17,Math.min(17,dx))+'px,'+Math.max(-13,Math.min(13,dy))+'px)'
  needle.style.background=dx||dy?'#fff464':'#ffed7c'
 }
}
export function bindingList(bindings){
 return actions.map(a=>'<div><span>'+a.label+'</span><b>'+bindings[a.id].filter(Boolean).map(keyName).join(' / ')+'</b></div>').join('')
}
