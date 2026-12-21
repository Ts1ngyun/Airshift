import {wideTitles} from './alert-state.js'

// A cue is played in isolation using the same audio graph as the lesson.
const baseCues=[
 ['laser','镭射锁定','黄条','初始提示，比较末尾的停顿。'],
 ['pending','导弹锁定中','黄条','这是黄色预告，和紧接着的红色提示分别试听。'],
 ['locked','导弹锁定','红条','与同色的来袭提示对照，注意节奏变化。'],
 ['incoming','导弹来袭','红条','游戏界面还会显示一段红色圆弧。'],
 ['marked','我方被标记','通报','右上角会出现一段倒计时。'],
 ['highThreat','高威胁已清除','通报','对照听上一条通报，留意语音的后半句。']
]
export function listen(sheet,audio,opt){
 const cues=opt.alertLayout==='wide'?baseCues.map(([id,name,tint,hint])=>[id,wideTitles[id]||name,tint,hint]):baseCues
 const order=cues.map((_,i)=>i)
 for(let i=order.length-1;i>0;i--){
  const j=Math.floor(Math.random()*(i+1))
  ;[order[i],order[j]]=[order[j],order[i]]
 }
 const errors=[]
 let round=0,answered=false
 function question(){
  const list=cues.map(([,label],i)=>'<button data-answer="'+i+'" disabled>'+label+'</button>').join('')
  sheet.innerHTML='<div class="listening"><header><span>第 '+(round+1)+' / '+order.length+' 题</span><span>答对 '+(round-errors.length)+' 题</span></header>'+
   '<div class="listenActions"><button class="selected" data-sample>▶　播放提示音</button><small>可反复试听，选择对应的游戏提示</small></div>'+
   '<div class="answers">'+list+'</div><div role="status"></div><button data-forward hidden></button></div>'
  answered=false
 }
 function playback(i){
  const el=sheet.querySelector('[data-sample]'),status=sheet.querySelector('[role=status]')
  audio?.init();audio?.volume(opt)
  if(audio?.previewAlert(cues[i][0],()=>el.textContent='▶　再听一次')){
   el.textContent='◼　重新播放'
   if(!answered)for(const b of sheet.querySelectorAll('[data-answer]'))b.disabled=false
  }else status.textContent='请先在大厅开启音效并调高游戏音量。'
 }
 function answer(i){
  const correct=order[round],[,label,tint,tip]=cues[correct],ok=i===correct
  answered=true
  audio.stopPreview()
  if(!ok)errors.push(correct)
  for(const b of sheet.querySelectorAll('[data-answer]')){
   b.disabled=true
   if(+b.dataset.answer===correct)b.classList.add('correct')
   else if(+b.dataset.answer===i)b.classList.add('wrong')
  }
  sheet.querySelector('header span:last-child').textContent='答对 '+(round+1-errors.length)+' 题'
  sheet.querySelector('[role=status]').innerHTML='<b class="'+(tint==='黄条'?'yellow':tint==='红条'?'red':'')+'">'+label+'</b>'+(ok?'答对了。':'再听一次。')+tip+
   (ok?'':' <button data-compare="'+i+'">对比所选音效</button>')
  const next=sheet.querySelector('[data-forward]')
  next.hidden=false;next.className='selected';next.textContent=round===order.length-1?'查看成绩':'下一题 ›'
 }
 function finish(){
  sheet.innerHTML='<div class="listening"><h3>本轮答对 '+(order.length-errors.length)+' / '+order.length+' 题</h3>'+
   (errors.length?'<p>点击重听本轮错题</p>'+errors.map(i=>'<button data-compare="'+i+'">'+cues[i][1]+'</button>').join(' '):'<p>已认出全部六段提示音。</p>')+
   '<div class="listenActions"><button data-restart class="selected">再练一轮</button></div></div>'
 }
 question()
 return el=>{
  if(!el.closest('.listening'))return
  const d=el.dataset
  if(d.sample!=null)playback(order[round])
  if(d.answer!=null&&!answered&&!el.disabled)answer(+d.answer)
  if(d.compare!=null){
   audio.stopPreview()
   if(audio.previewAlert(cues[+d.compare][0],()=>el.classList.remove('selected')))el.classList.add('selected')
  }
  if(d.forward!=null){
   audio.stopPreview()
   if(++round===order.length)finish()
   else question()
  }
  if(d.restart!=null){
   audio.stopPreview()
   return listen(sheet,audio,opt)
  }
 }
}
