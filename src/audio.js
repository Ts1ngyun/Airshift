import {primaryAlert} from './alert-state.js'

// Original Web Audio phrases. The cockpit feedback stays centred, while
// warnings follow the source. A warning pre-empts the quieter local voice.
const cues={
 laser:    {interval:.104,length:.082,gain:.043,shape:'sine',notes:[1680,1756],glide:1.022},
 pending:  {interval:.318,length:.156,gain:.086,shape:'triangle',notes:[1258],glide:.992},
 locked:   {interval:.153,length:.084,gain:.103,shape:'triangle',notes:[1492],glide:1.016},
 incoming: {interval:.115,length:.085,gain:.146,shape:'triangle',notes:[1142,1179],glide:.986},
 seek:     {interval:.148,length:.071,gain:.064,shape:'sine',notes:[1574],glide:1.04},
 ready:    {interval:.099,length:.058,gain:.068,shape:'sine',notes:[1833,1790],glide:.974}
}
const period=(stage,beat)=>stage==='laser'&&beat>5?.078:cues[stage].interval
function activeCue(s){
 if(!s.armed||!s.locked||s.rear||s.lockTime<=0)return null
 return {stage:s.lockTime>=1?'ready':'seek',object:s.locked,local:true}
}
function panFor(s,o){
 const x=o.pos.x-s.pos.x,z=o.pos.z-s.pos.z
 return (s.rear?-.83:.83)*(x*Math.cos(s.yaw)+z*Math.sin(s.yaw))/Math.max(1,Math.hypot(x,z))
}
export class Sounds{
 constructor(){
  this.enabled=true;this.voices=new Set()
  this.alertStage=null;this.clips=new Map()
 }
 init(decodeOnly=false){
  if(!this.enabled&&!decodeOnly)return
  if(this.ctx){if(!decodeOnly)this.ctx.resume().catch(()=>{});return}
  if(!globalThis.AudioContext)return
  const ctx=this.ctx=new AudioContext()
  const master=this.master=ctx.createGain()
  master.gain.value=0;master.connect(ctx.destination)
  const motor=this.motor=ctx.createGain(),tremolo=ctx.createGain()
  motor.gain.value=0;motor.connect(tremolo);tremolo.connect(master)
  const base=this.base=ctx.createOscillator()
  base.type='triangle';base.frequency.value=67;base.connect(motor);base.start()
  const noise=ctx.createBuffer(1,ctx.sampleRate*2,ctx.sampleRate)
  const samples=noise.getChannelData(0)
  for(let i=0;i<samples.length;i++)samples[i]=Math.random()*2-1
  const air=ctx.createBufferSource(),filter=this.filter=ctx.createBiquadFilter()
  air.buffer=noise;air.loop=true;air.connect(filter);filter.frequency.value=370;filter.connect(motor);air.start()
  const rotor=ctx.createOscillator(),amp=ctx.createGain()
  rotor.frequency.value=15;rotor.connect(amp)
  amp.gain.value=.42;amp.connect(tremolo.gain);rotor.start()
  if(this.level!=null)this.volume({volume:this.level})
  if(decodeOnly)ctx.suspend().catch(()=>{})
 }
 volume(opt){
  this.level=opt.volume
  this.muted=!this.enabled||!opt.volume
  if(!this.ctx)return
  const gain=this.master.gain,now=this.ctx.currentTime
  if(this.muted){this.stopPreview();this.clearAlert();gain.setValueAtTime(0,now)}
  else gain.setTargetAtTime(opt.volume*.01,now,.025)
 }
 play(s){
  if(!this.ctx||!this.enabled||this.muted)return
  if(this.preview)this.stopPreview()
  const now=this.ctx.currentTime
  this.motor.gain.setTargetAtTime(.123+Math.abs(s.throttle)*.056,now,.2)
  this.base.frequency.setTargetAtTime(62+(1-s.vtolBlend)*63+s.throttle*6+s.vel.length()*.12,now,.1)
  this.filter.frequency.setTargetAtTime(500+s.vel.length()*13,now,.26)
  this.alerts(s)
 }
 stopVoice(voice){
  if(!voice||!this.voices.delete(voice.osc))return
  const {osc,gain,end}=voice,now=this.ctx.currentTime
  // A short release avoids a click when the stage changes mid-note.
  if(gain.cancelAndHoldAtTime&&end>now+.005){
   gain.cancelAndHoldAtTime(now)
   gain.linearRampToValueAtTime(0,now+.005)
   osc.stop(now+.005)
  }else osc.stop()
 }
 clearAlert(){
  this.stopVoice(this.alertVoice)
  this.alertVoice=this.alertObject=this.alertStage=null
  this.nextBeat=this.beat=0
 }
 setClip(stage,clip){
  this.stopPreview()
  if(this.alertStage===stage)this.clearAlert()
  if(clip)this.clips.set(stage,clip)
  else this.clips.delete(stage)
 }
 previewAlert(stage,done){
  this.stopPreview()
  if(!this.enabled||this.muted)return false
  this.init()
  if(!this.ctx)return false
  // A short phrase lets the user compare the rhythms, including the
  // alternating notes of the most urgent alert. A chosen clip plays once.
  const preview=this.preview={done,beat:0}
  const play=()=>{
   if(this.preview!==preview)return
   const voice=preview.voice=this.signal(stage,preview.beat++,0)
   const spacing=period(stage,preview.beat)
   if(!this.clips.has(stage)&&preview.beat*spacing<1.5){
    preview.timer=setTimeout(play,spacing*1000)
   }else voice.osc.addEventListener('ended',()=>{
    if(this.preview===preview)this.stopPreview()
   },{once:true})
  }
  play()
  return true
 }
 stopPreview(){
  if(!this.preview)return
  const {voice,done,timer}=this.preview
  clearTimeout(timer)
  this.preview=null
  this.stopVoice(voice)
  done?.()
 }
 signal(stage,beat,pan){
  const cue=cues[stage],clip=this.clips.get(stage)
  if(!clip){
   const pitch=cue.notes[beat%cue.notes.length]
   const held=stage==='laser'&&beat>=5
   return this.tone(pitch,pitch*cue.glide,held?.066:cue.length,held?.055:cue.gain,cue.shape,0,pan,true)
  }
  const source=this.ctx.createBufferSource(),amp=this.ctx.createGain()
  source.buffer=clip.buffer
  // A mono mix keeps direction under the control of the game camera.
  amp.channelCountMode='explicit';amp.channelCount=1
  const t=this.ctx.currentTime,d=clip.buffer.duration,fade=Math.min(.006,d/3)
  amp.gain.setValueAtTime(0,t);amp.gain.linearRampToValueAtTime(.30,t+fade)
  amp.gain.setValueAtTime(.30,t+d-fade);amp.gain.linearRampToValueAtTime(0,t+d)
  return this.startVoice(source,amp,t,d,pan,true)
 }
 // Follow exactly the same highest-priority marker as the HUD. Generate
 // one note at a time, never a queue of notes that could survive a reset.
 alerts(s){
  const alert=primaryAlert(s)||activeCue(s)
  if(!alert){
   if(this.alertStage)this.clearAlert()
   return
  }
  if(alert.stage!==this.alertStage||alert.object!==this.alertObject){
   this.clearAlert()
   this.alertStage=alert.stage
   this.alertObject=alert.object
  }
  const stereo=alert.local?0:panFor(s,alert)
  if(s.time+1e-9<this.nextBeat){
   const pan=this.alertVoice?.pan
   if(pan)pan.setTargetAtTime(stereo,this.ctx.currentTime,.012)
   return
  }
  this.stopVoice(this.alertVoice)
  this.alertVoice=this.signal(alert.stage,this.beat++,stereo)
  // Longer user recordings finish before the next repeat of this stage.
  const duration=this.clips.get(alert.stage)?.buffer.duration||0
  this.nextBeat=s.time+Math.max(period(alert.stage,this.beat),duration+.025)
 }
 stop(){
  for(const osc of this.voices)osc.stop()
  this.voices.clear()
  this.stopPreview()
  this.clearAlert()
  if(!this.ctx)return
  this.motor.gain.setValueAtTime(0,this.ctx.currentTime)
  this.ctx.suspend().catch(()=>{})
 }
 tone(f,g,length=.13,amount=.22,shape='sine',delay=0,pan=0,warning=false){
  if(!this.ctx||!this.enabled||this.muted)return
  const osc=this.ctx.createOscillator(),amp=this.ctx.createGain(),t=this.ctx.currentTime+delay
  osc.type=shape;osc.frequency.setValueAtTime(f,t);osc.frequency.exponentialRampToValueAtTime(g,t+length)
  amp.gain.setValueAtTime(0,t);amp.gain.linearRampToValueAtTime(amount,t+.007)
  if(warning){
   // Hold the centre of a pulse and soften both edges to prevent clicks.
   amp.gain.linearRampToValueAtTime(amount*.76,t+length*.69)
   amp.gain.linearRampToValueAtTime(0,t+length)
  }else amp.gain.exponentialRampToValueAtTime(.0001,t+length)
  return this.startVoice(osc,amp,t,length,pan,warning)
 }
 startVoice(osc,amp,t,length,pan,track=false){
  osc.connect(amp)
  let stereo
  if((track||pan)&&this.ctx.createStereoPanner){
   stereo=this.ctx.createStereoPanner()
   stereo.pan.value=pan;amp.connect(stereo);stereo.connect(this.master)
  }else amp.connect(this.master)
  this.voices.add(osc);osc.onended=()=>this.voices.delete(osc)
  osc.start(t);osc.stop(t+length)
  return {osc,gain:amp.gain,end:t+length,pan:track?stereo?.pan:null}
 }
 event(name,data){
  switch(name){
   case 'hit':this.tone(1260,1020,.073,.11);break
   case 'pulse':this.tone([370,238,515][data.effect],74,[.1,.24,.39][data.effect],.16,'triangle');break
   case 'destroy':this.tone(170,32,.52,.42,'triangle');this.tone(790,1250,.26,.15);break
   case 'impact':case 'crash':this.tone(145,36,.6,.39,'sawtooth');break
   case 'shift':
    this.tone(235,92,.34,.2,'triangle')
    for(const d of [-1,1])this.tone(1480+d*100,320,.42,.13,'sine',d>0?.065:0,d*.8)
    break
   case 'repair':
    for(const [i,f] of [392,494,587].entries())this.tone(f*.96,f,.32,.15,'sine',.09*i)
    break
   case 'evade':this.tone(660,1130,.28,.14);break
  }
 }
}
