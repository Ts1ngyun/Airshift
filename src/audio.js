import {enhanced,warning} from './client212.js'
import {alertList,laserIntro} from './alert-state.js'
import {flightClips} from '../assets/audio/flight-clips.js'
import {recording} from './recordings.js'

const clipByEvent={
 UI_Missile_Aimed_Tracked:'pending',UI_Missile_Aimed_Locked:'locked',
 UI_Missile_Fired_Warning_Launch:'incoming'
}

function activeCue(s,laser){
 if(s.phase>0||!s.armed||!s.locked||s.rear||s.lockTime<=0||s.profile?.terminal)return null
 const ready=s.lockTime>=1
 const stage=laser?(ready?'laserReady':'laserSeek'):(ready?'ready':'seek')
 return {stage,object:s.locked,local:true}
}
function panFor(s,o){
 const x=o.pos.x-s.pos.x,z=o.pos.z-s.pos.z
 const yaw=s.yaw+((s.freeLook||s.headReturn)?s.lookYaw:0)
 return (s.rear?-.83:.83)*(x*Math.cos(yaw)+z*Math.sin(yaw))/Math.max(1,Math.hypot(x,z))
}

// Original percussion layered for the unrecorded game effects. No alert,
// radio clip or recorded 70 mm loop passes through this palette.
// Seconds, body note, treble, metal, wash, level.
const effects={
 mg762:     [.23,154,1.3,.85,0,.27],
 cannon20:  [.32,101,1.1,.7,0,.32],
 cannon25:  [.28,116,.97,.86,0,.3],
 cannon30:  [.44,73,.84,.56,0,.36],
 infantry:  [.56,95,.71,.23,.82,.34],
 vehicle:   [.65,80,.65,.18,.98,.36],
 wire:      [.76,99,.6,.65,1.05,.34],
 ground:    [.92,65,.45,.33,1.3,.36],
 airMissile:[.85,83,.52,.45,1.15,.37],
 jetRadar:  [.97,71,.49,.39,1.23,.37],
 hit:       [.21,371,.8,1.2,0,.15],
 dust:      [.29,120,.5,.12,.24,.13],
 burst:     [.52,102,1,.26,.45,.3],
 destroy:   [1.16,55,.86,.25,.51,.47],
 shift:     [.59,162,.92,.35,1.22,.23]
}
function renderEffect(ctx,id){
 const [duration,note,air,metal,wash,level]=effects[id]
 const rate=24000,n=Math.round(rate*duration),buffer=ctx.createBuffer(1,n,rate)
 const x=buffer.getChannelData(0)
 const rush=wash>.7,contact=id==='hit'||id==='dust'
 let seed=n+note,lo=0,mid=0,bass=0,phase=0,whistle=0,peak=.001
 const decay=Math.exp
 for(let i=0;i<n;i++){
  // The sound never consumes randomness from the game simulation.
  seed=(Math.imul(seed,1664525)+1013904223)>>>0
  const white=seed/2147483648-1
  const t=i/rate,age=i/n
  mid+=.35*(white-mid)
  lo+=.059*(white-lo)
  bass+=.022*(lo-bass)
  const edge=white-mid,grain=mid-lo
  const snap=(edge*.8+grain)*air*decay(-t*205)
  phase+=2*Math.PI*note*(.82+1.3*decay(-t*68))/rate
  const body=(.37*Math.sin(phase)+2.4*(lo-bass)+.43*grain)*decay(-age*14)
  const clack=t-.018-note*.000024
  const ring=metal*(.095*Math.sin(phase*6.43)+.07*Math.sin(phase*11.2))*decay(-t*43)
  const rattle=clack>0?metal*(grain+.44*edge)*(.82*decay(-clack*255)+
   (clack>.039?.5*decay(-(clack-.039)*205):0)):0
  const swell=wash*(1-decay(-t*28))*decay(-age*4)*(2.8*(lo-bass)+(.95-age*.68)*grain+.1*edge)
  const room=(3.3*(lo-bass)+grain*.29)*decay(-age*6.2)
  let raw=snap+body+rattle+ring+room+swell
  if(rush){
   // A soft falling air whistle follows the dry release. Shift uses a
   // brighter rising spray instead, without borrowing a warning sound.
   const rise=1-decay(-t*21)
   const f=id==='shift'?1460+2350*rise:note*(3.7+6.5*decay(-age*5))
   whistle+=2*Math.PI*f*(1+.12*lo)/rate
   const breath=rise*decay(-age*3.5)
   if(id==='shift')raw=.38*snap+.35*rattle+breath*(grain+edge*.65+.11*Math.sin(whistle))
   else raw=.55*raw+breath*((.22+mid*.35)*Math.sin(whistle)+grain*.62+lo*.94)
  }else if(contact){
   raw=.46*snap+rattle+ring*2+.3*body+grain*decay(-t*28)
   if(id==='dust')raw=.34*raw+lo*decay(-t*12)+.25*edge*decay(-t*41)
  }else if(id==='destroy'){
   raw+=.7*Math.sin(phase*.71)*decay(-age*5)+bass*7*decay(-age*3)
  }
  // Discrete, soft early reflections. The final fade also covers the
  // delayed taps, so a short burst can end without a cut or click.
  const tail=(x[i-839]||0)*.23+(x[i-1633]||0)*.14+(x[i-2679]||0)*.08
  x[i]=Math.tanh(raw*1.7+tail)*Math.min(1,i/9,(n-i-1)/500)
  peak=Math.max(peak,Math.abs(x[i]))
 }
 for(let i=0;i<n;i++)x[i]*=.94/peak
 return {buffer,level}
}
export class Sounds{
 constructor(){
  this.enabled=true;this.voices=new Set()
  this.alertStage=null;this.clips=new Map();this.builtins=new Map()
  this.laserFeedback=false
  this.bank='client'
  try{
   const bank=localStorage.getItem('airshift.alertBank')
   if(['alternate','recorded'].includes(bank))this.bank=bank
  }catch{}
  this.effects=new Map();this.beat=0
  try{this.laserFeedback=localStorage.getItem('airshift.lockSound')==='laser'}catch{}
 }
 setBank(bank){
  if(!['client','alternate','recorded'].includes(bank))return
  this.stopPreview();this.clearAlert();this.builtins.clear()
  this.bank=bank
  try{localStorage.setItem('airshift.alertBank',bank)}catch{}
 }
 setLaserFeedback(enable){
  this.laserFeedback=enable
  try{localStorage.setItem('airshift.lockSound',enable?'laser':'missile')}catch{}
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
  if(this.muted){this.stopPreview();this.clearAlert();this.stopEffects();gain.setValueAtTime(0,now)}
  else gain.setTargetAtTime(opt.volume*.01,now,.025)
 }
 play(s){
  if(!this.ctx||!this.enabled||this.muted)return
  if(this.preview)this.stopPreview()
  const now=this.ctx.currentTime
  const power=s.jetEngine?.power??s.drivePower??s.throttle
  this.motor.gain.setTargetAtTime(.123+Math.abs(power)*.056,now,.2)
  this.base.frequency.setTargetAtTime(62+(1-s.vtolBlend)*63+power*6+s.vel.length()*.12,now,.1)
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
  this.alertVoice=this.alertObject=this.alertStage=this.alertEvent=null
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
  const preview=this.preview={done,voice:this.signal(stage,0)}
  preview.voice.osc.addEventListener('ended',()=>{
   if(this.preview===preview)this.stopPreview()
  },{once:true})
  return true
 }
 stopPreview(){
  if(!this.preview)return
  const {voice,done}=this.preview
  this.preview=null
  this.stopVoice(voice)
  done?.()
 }
 signal(stage,pan,loop=false){
  let clip=this.clips.get(stage)||this.builtins.get(stage)
  if(!clip){
   clip=recording(this.ctx,stage,this.bank)
   this.builtins.set(stage,clip)
  }
  const source=this.ctx.createBufferSource(),amp=this.ctx.createGain()
  source.buffer=clip.buffer
  source.loop=loop
  // A mono mix keeps direction under the control of the game camera.
  amp.channelCountMode='explicit';amp.channelCount=1
  const t=this.ctx.currentTime,d=clip.buffer.duration,fade=Math.min(.005,d/3)
  const gain=clip.gain??.30
  amp.gain.setValueAtTime(0,t);amp.gain.linearRampToValueAtTime(gain,t+fade)
  if(!loop){
   amp.gain.setValueAtTime(gain,t+d-fade);amp.gain.linearRampToValueAtTime(0,t+d)
  }
  return this.startVoice(source,amp,t,loop?Infinity:d,pan,true)
 }
 alerts(s){
  // Keep timing the laser even while another warning takes priority.
  const list=alertList(s)
  if(list.some(item=>item.stage==='laser'))this.laserSince=s.laserAt??this.laserSince??s.time
  else this.laserSince=null
  const alert=list[0]||activeCue(s,this.laserFeedback)
  if(!alert){
   if(this.alertStage)this.clearAlert()
   return
  }
  const stage=alert.stage==='laser'&&s.time-this.laserSince>=laserIntro?'laserHeld':alert.stage
  // The closest object can change every frame. Preserve the loop position
  // while the warning itself stays the same, and only move its stereo image.
  const stereo=alert.local?0:panFor(s,alert)
  if(stage!==this.alertStage){
   this.clearAlert()
   this.alertStage=stage
   this.alertEvent=enhanced(s.opt)?warning.audio[stage]??null:null
   this.alertVoice=this.signal(clipByEvent[this.alertEvent]??stage,stereo,true)
  }else{
   const pan=this.alertVoice?.pan
   if(pan)pan.setTargetAtTime(stereo,this.ctx.currentTime,.012)
  }
  this.alertObject=alert.object
 }
 announce(stage){
  // The same score event can also trigger the lower-priority clear message.
  // Keep the new designation intelligible without interrupting the alarm.
  if(this.radioVoice?.stage==='marked'&&this.voices.has(this.radioVoice.osc))return
  this.stopVoice(this.radioVoice)
  this.radioVoice=this.signal(stage,0)
  this.radioVoice.stage=stage
 }
 stopEffects(){
  this.stopVoice(this.rocketVoice)
  this.stopVoice(this.radioVoice)
  this.rocketVoice=this.radioVoice=null
 }
 effect(id,pan=0,amount=1){
  if(!Object.hasOwn(effects,id))return
  if(!this.effects.has(id)){
   if(id==='hit'||id==='destroy'||Object.hasOwn(flightClips,id)){
    const {buffer,gain}=recording(this.ctx,id)
    this.effects.set(id,{buffer,level:Object.hasOwn(flightClips,id)?effects[id][5]:gain})
   }else this.effects.set(id,renderEffect(this.ctx,id))
  }
  const {buffer,level}=this.effects.get(id)
  const voice=this.ctx.createBufferSource(),amp=this.ctx.createGain()
  const n=++this.beat,rate=1+.04*Math.sin(n*2.39)
  voice.buffer=buffer
  if(voice.playbackRate)voice.playbackRate.value=rate
  // Centre the mechanical sound. Near misses and hits are placed in the
  // scene. Leave extra room in the mix for urgent looped announcements.
  amp.gain.value=level*amount*(.94+.06*Math.sin(n*1.8))*(this.alertStage ? .76 : 1)
  return this.startVoice(voice,amp,this.ctx.currentTime,buffer.duration/rate,pan)
 }
 stop(){
  this.laserSince=null
  this.stopEffects()
  for(const osc of this.voices)osc.stop()
  this.voices.clear()
  this.stopPreview()
  this.clearAlert()
  if(!this.ctx)return
  this.motor.gain.setValueAtTime(0,this.ctx.currentTime)
  this.ctx.suspend().catch(()=>{})
 }
 tone(f,g,length=.13,amount=.22,shape='sine',delay=0,pan=0){
  if(!this.ctx||!this.enabled||this.muted)return
  const osc=this.ctx.createOscillator(),amp=this.ctx.createGain(),t=this.ctx.currentTime+delay
  osc.type=shape;osc.frequency.setValueAtTime(f,t);osc.frequency.exponentialRampToValueAtTime(g,t+length)
  amp.gain.setValueAtTime(0,t);amp.gain.linearRampToValueAtTime(amount,t+.007)
  amp.gain.exponentialRampToValueAtTime(.0001,t+length)
  return this.startVoice(osc,amp,t,length,pan)
 }
 startVoice(osc,amp,t,length,pan,track=false){
  osc.connect(amp)
  let stereo
  if((track||pan)&&this.ctx.createStereoPanner){
   stereo=this.ctx.createStereoPanner()
   stereo.pan.value=pan;amp.connect(stereo);stereo.connect(this.master)
  }else amp.connect(this.master)
  this.voices.add(osc);osc.onended=()=>this.voices.delete(osc)
  osc.start(t);if(Number.isFinite(length))osc.stop(t+length)
  return {osc,gain:amp.gain,end:t+length,pan:track?stereo?.pan:null}
 }
 event(name,data,s){
  if(!this.ctx||!this.enabled||this.muted)return
  switch(name){
   case 'hit':
    if(s?.time!=null&&this.contactSession===s&&s.time-this.contactAt<.067)break
    this.contactSession=s;this.contactAt=s?.time
    this.effect('hit')
    break
   case 'burst':case 'dust':
    this.effect(name,data&&s?.pos?panFor(s,{pos:data}):0)
    break
   case 'marked':this.announce('marked');break
   case 'pulse':
    if(data.id==='rocket70'){
     this.stopVoice(this.rocketVoice)
     this.rocketVoice=this.signal('rocket70',0)
    }else this.effect(data.id,0,s?.pilot ? .87 : 1)
    break
   case 'destroy':
    this.effect('destroy',data&&s?.pos?panFor(s,{pos:data}):0)
    if(s?.duel||s?.aa?.some(t=>t.pos.equals(data)))this.announce('highThreat')
    break
   case 'impact':case 'crash':this.tone(145,36,.6,.39,'sawtooth');break
   case 'shift':
    this.clearAlert()
    for(const d of [-1,1])this.effect('shift',d*.8,.68)
    break
   case 'repair':
    for(const [i,f] of [392,494,587].entries())this.tone(f*.96,f,.32,.15,'sine',.09*i)
    break
   case 'evade':this.tone(660,1130,.28,.14);break
  }
 }
}
