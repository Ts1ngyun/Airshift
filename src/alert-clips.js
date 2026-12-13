const labels={laser:'镭射锁定',pending:'导弹锁定中',locked:'导弹锁定',incoming:'导弹来袭',seek:'本机 · 锁定中',ready:'本机 · 锁定完成'}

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
 return {buffer,name:file.name}
}

export function mountAlertClips(container,audio){
 if(!container||container.firstElementChild)return
 container.innerHTML=`<details style="margin-top:15px;background:#102632b5;border:1px solid #9bccdc39;font-size:13px">
  <summary style="cursor:pointer;padding:12px;color:var(--acid);font-weight:650">自定义警报音</summary>
  <div class="tuneBallistics" style="padding:0 12px 4px">
   <p style="color:#b1c7d2;font-size:13px;line-height:1.6;margin:0 0 12px">请选择有权使用的短音频，每段最多 10 秒、4 MB。仅本页使用，不上传，刷新后恢复合成音。前四项是来袭警报，后两项是本机反馈。来袭警报优先播放。</p>
   ${Object.entries(labels).map(([id,label])=>`<section class="feelItem" data-clip="${id}">
    <div class="feelHeading" style="flex-wrap:wrap">
     <b style="margin-right:auto">${label}</b>
     <input type="file" hidden accept="audio/*,.wav,.mp3,.m4a,.ogg" aria-label="${label}音频">
     ${['选择','预听','恢复'].map(name=>`<button type="button" style="margin-left:0" aria-label="${name}${label}提示音">${name}</button>`).join('')}
    </div>
    <div role="status" style="margin:6px 0 0 12px;color:#bdeaff;overflow-wrap:anywhere"></div>
   </section>`).join('')}
  </div>
 </details>`
 const panel=container.firstElementChild
 panel.ontoggle=()=>{if(!panel.open)audio.stopPreview()}
 for(const row of panel.querySelectorAll('[data-clip]')){
  const id=row.dataset.clip,input=row.querySelector('input'),note=row.querySelector('[role=status]')
  const [open,preview,reset]=row.querySelectorAll('button')
  let playing=false
  function show(message=''){
   const clip=audio.clips.get(id)
   reset.disabled=!clip
   note.textContent=message+(clip?clip.name+' · '+clip.buffer.duration.toFixed(2)+' 秒':'内置合成音')
  }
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
