import {mediaDuration,mediaId} from './recordings.js'

const labels={
 laser:'镭射锁定中',laserHeld:'镭射锁定完成',pending:'即将锁定 · 导弹锁定中',locked:'锁定警告 · 导弹锁定完成',incoming:'导弹来袭',
 seek:'导弹 · 锁定中',ready:'导弹 · 锁定完成',laserSeek:'镭射 · 锁定中',laserReady:'镭射 · 锁定完成',
 rocket70:'70 mm 火箭弹',marked:'我方被标记为高威胁',highThreat:'敌方高威胁已清除'
}
// Decode the selected bytes on the existing game context. Only the decoded
// samples and the display name live in memory for this page.
export async function decodeAlertClip(audio,file){
 if(!file.size||file.size>4*1024*1024)throw Error('请选择 4 MB 以内的非空音频文件。')
 audio.init(true)
 if(!audio.ctx)throw Error('此浏览器不支持本地音频解码。')
 let buffer
 try{buffer=await audio.ctx.decodeAudioData(await file.arrayBuffer())}
 catch{throw Error('无法读取音频，请尝试 WAV 或 MP3。')}
 if(!(buffer.duration>0&&buffer.duration<=10))throw Error('请选择 10 秒以内的短音频。')
 // Loop user clips on the audio clock as well. Soften the two cut edges
 // to avoid a click without adding a gap between repetitions.
 const fade=Math.min(Math.floor(buffer.length/3),Math.round(buffer.sampleRate*.002))
 for(let channel=0;channel<buffer.numberOfChannels;channel++){
  const pcm=buffer.getChannelData(channel)
  for(let i=0;i<fade;i++){
   pcm[i]*=i/fade
   pcm[pcm.length-1-i]*=i/fade
  }
 }
 return {buffer,name:file.name}
}

export function mountAlertClips(container,audio){
 if(!container||container.firstElementChild)return
 // The audio panel spans the width of the settings view. Present both
 // perspectives side-by-side when space permits, and stack them on phones.
 container.closest('.tuneBody')?.append(container)
 container.style.gridColumn='1 / -1'
 const rows=ids=>ids.map(id=>{
  const label=labels[id]
  return `<section class="feelItem" data-clip="${id}">
   <div class="feelHeading" style="flex-wrap:wrap">
    <b style="margin-right:auto">${label}</b>
    <input type="file" hidden accept="audio/*,.wav,.mp3,.m4a,.ogg" aria-label="${label}音频">
    ${['选择','预听','恢复'].map(name=>`<button type="button" style="margin-left:0" aria-label="${name}${label}提示音">${name}</button>`).join('')}
   </div>
   <div role="status" style="margin:6px 0 0 12px;color:#bdeaff;overflow-wrap:anywhere"></div>
  </section>`
 }).join('')
 const columns='display:grid;grid-template-columns:repeat(auto-fit,minmax(min(320px,100%),1fr));column-gap:20px'
 container.innerHTML=`<details style="background:#102632b5;border:1px solid #9bccdc39;font-size:13px">
  <summary style="cursor:pointer;padding:12px;color:var(--acid);font-weight:650">警报与音效　·　${Object.keys(labels).length} 段原声</summary>
  <div class="tuneBallistics" style="padding:0 12px 4px">
   <label class="tune">警报音源
    <select id="alertBank"><option value="client">驾驶位原声</option><option value="alternate">备用原声</option><option value="recorded">旧版录音</option></select>
   </label>
   <p style="color:#b1c7d2;font-size:13px;line-height:1.6;margin:0 0 12px">来袭警报会打断本机锁定音。可选择本地音频临时替换，每段最多 10 秒、4 MB。刷新后恢复内置原声。</p>
   <div style="${columns}">
    <div>
     <div class="tuneTitle" style="margin-bottom:12px">来袭警报</div>
     ${rows(['laser','laserHeld','pending','locked','incoming'])}
    </div>
    <div>
     <div class="tuneTitle" style="margin-bottom:12px">本机反馈</div>
     <label class="tune" style="gap:5px;height:36px">本机锁定音色
      <select id="lockSound"><option value="missile">导弹</option><option value="laser">镭射</option></select>
     </label>
     <p style="color:#b1c7d2;margin:6px 0 12px">仅改变本机的锁定提示音，雷达仍免锁定。</p>
     ${rows(['seek','ready','laserSeek','laserReady'])}
    </div>
   </div>
   <div class="tuneTitle" style="margin:8px 0 12px">发射与通报<small>我方被标记和敌方被清除各有独立的通报</small></div>
   <div style="${columns}">${rows(['marked','highThreat','rocket70'])}</div>
  </div>
 </details>`
 const panel=container.firstElementChild
 const bank=panel.querySelector('#alertBank'),refresh=[]
 bank.value=audio.bank
 bank.onchange=()=>{audio.setBank(bank.value);for(const show of refresh)show()}
 const soundSet=panel.querySelector('#lockSound')
 soundSet.value=audio.laserFeedback?'laser':'missile'
 soundSet.onchange=()=>{audio.stopPreview();audio.setLaserFeedback(soundSet.value==='laser')}
 panel.ontoggle=()=>{if(!panel.open)audio.stopPreview()}
 for(const row of panel.querySelectorAll('[data-clip]')){
  const id=row.dataset.clip,input=row.querySelector('input'),note=row.querySelector('[role=status]')
  const [open,preview,reset]=row.querySelectorAll('button')
  let playing=false
  function show(message=''){
   const clip=audio.clips.get(id)
   reset.disabled=!clip
   note.textContent=message+(clip?clip.name+' · '+clip.buffer.duration.toFixed(2)+' 秒':(mediaId(id,audio.bank)?'原声':'录音')+' · '+mediaDuration(id,audio.bank).toFixed(2)+' 秒')
  }
  refresh.push(show)
  open.onclick=()=>{audio.stopPreview();input.click()}
  input.onchange=async()=>{
   const file=input.files?.[0]
   if(!file)return
   input.value=''
   audio.stopPreview()
   open.disabled=preview.disabled=reset.disabled=true
   note.textContent='正在读取音频…'
   try{
    const clip=await decodeAlertClip(audio,file)
    if(!row.isConnected)return
    audio.setClip(id,clip)
    show()
   }catch(error){show(error.message+' 当前使用 ')}
   finally{open.disabled=preview.disabled=false}
  }
  const displayPlayback=active=>{
   playing=active
   preview.textContent=active?'停止':'预听'
   preview.setAttribute('aria-label',preview.textContent+labels[id]+'提示音')
  }
  preview.onclick=()=>{
   if(playing){audio.stopPreview();return}
   show()
   if(audio.previewAlert(id,()=>displayPlayback(false)))displayPlayback(true)
   else show('请先开启音效并调高音量。当前使用 ')
  }
  reset.onclick=()=>{audio.setClip(id,null);show()}
  show()
 }
 for(const event of ['input','change','click'])panel.addEventListener(event,e=>e.stopPropagation())
}
