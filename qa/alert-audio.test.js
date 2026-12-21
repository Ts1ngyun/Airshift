import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,floorAt,vec} from '../src/flight.js'
import {queueWave} from '../src/arcade.js'
import {primaryAlert} from '../src/alert-state.js'
import {Sounds} from '../src/audio.js'
import {durationOf,recording} from '../src/recordings.js'
import {samples} from '../assets/audio/samples.js'
import {decodeAlertClip} from '../src/alert-clips.js'

function practice(variant=2){
 const s=new Flight(1,1,variant,{...defaults,startHeight:120})
 s.time=5
 return s
}
function capture(){
 const audio=new Sounds(),notes=[]
 audio.signal=(stage,pan,loop)=>{notes.push({stage,pan,loop})}
 return {audio,notes}
}

test('all twelve original recordings have different PCM, sufficient headroom and intact rhythm',()=>{
 const {audio}=instrument(),keys=Object.keys(samples),encoded=new Set()
 assert.equal(keys.length,12)
 for(const id of keys){
  const {gain,buffer}=recording(audio.ctx,id)
  const pcm=buffer.getChannelData(0)
  assert.equal(buffer.duration,durationOf(id))
  assert(buffer.duration>.2&&buffer.duration<=(id==='marked'?3.9:2.1))
  const peak=pcm.reduce((m,x)=>Math.max(m,Math.abs(x)),0)
  assert(peak>.8&&peak<.95&&peak*gain<.35)
  assert(pcm.subarray(0,1200).some(x=>Math.abs(x)>.02),id+' first 50 ms')
  encoded.add(samples[id][1])
 }
 assert.equal(encoded.size,keys.length)
 // Check the long and short pulse trains in the supplied recordings.
 for(const [stage,period] of [['pending',.307],['locked',.153],['seek',.2],['ready',.15]]){
  const pcm=recording(audio.ctx,stage).buffer.getChannelData(0)
  const block=240,levels=[]
  for(let i=0;i<pcm.length;i+=block)levels.push(Math.sqrt(pcm.subarray(i,i+block).reduce((a,x)=>a+x*x,0)/block))
  const mean=levels.reduce((a,b)=>a+b,0)/levels.length
  const delay=Math.round(period*100)
  const correlation=lag=>levels.slice(lag).reduce((a,x,i)=>a+(x-mean)*(levels[i]-mean),0)
  assert(correlation(delay)>correlation(Math.round(delay/2)),stage)
 }
})

test('one continuous recording per stage, laser switches to held and higher priority audio interrupts it',()=>{
 const {audio,notes}=capture(),s=practice()
 audio.alerts(s);s.time+=.6;audio.alerts(s)
 s.time+=.1;audio.alerts(s)
 assert.deepEqual(notes.map(n=>n.stage),['laser','laserHeld'])
 assert(queueWave(s,2,2,floorAt))
 const [o]=s.threats
 for(const [stage,delay] of [['pending',1],['locked',.3],['incoming',0]]){
  o.delay=delay;o.started=delay===0
  assert.equal(primaryAlert(s).stage,stage)
  for(let i=0;i<220;i++){s.time+=.01;audio.alerts(s);audio.alerts(s)}
  assert.equal(notes.at(-1).stage,stage)
 }
 s.threats=[];audio.alerts(s)
 assert.deepEqual(notes.map(n=>n.stage),['laser','laserHeld','pending','locked','incoming','laserHeld'])
 assert(notes.every(n=>n.loop))
 assert(s.special());audio.alerts(s)
 s.phase=0;audio.alerts(s)
 assert.equal(notes.at(-1).stage,'laser')
})

test('the highest-priority marker changes stereo direction without restarting the same warning',()=>{
 const {audio,voices}=instrument(),s=practice(0)
 audio.ctx.createStereoPanner=()=>({pan:{setTargetAtTime(value){this.value=value}},connect(){}})
 s.laser.pos.x=-80
 audio.alerts(s)
 assert(audio.alertVoice.pan.value<0)
 assert(queueWave(s,1,1,floorAt))
 const [first]=s.threats
 first.source.pos.x=80
 audio.alerts(s)
 assert(audio.alertVoice.pan.value>0)
 first.delay=.3
 audio.alerts(s)
 assert.equal(voices.length,3)
 const left={...first,type:3,started:true,delay:0,pos:s.pos.clone().add(vec(-100,0,0))}
 const right={...left,type:9,pos:s.pos.clone().add(vec(50,0,0))}
 s.threats.push(left,right)
 audio.alerts(s)
 assert.equal(voices.length,4)
 const voice=audio.alertVoice
 assert(voice.pan.value>0)
 assert.equal(audio.alertObject,right)
 right.pos.x=s.pos.x+120
 audio.alerts(s)
 assert.equal(audio.alertObject,left)
 assert.equal(audio.alertVoice,voice)
 assert(voice.pan.value<0)
 s.threats.splice(s.threats.indexOf(left),1)
 s.time+=8
 audio.alerts(s)
 assert(voice.pan.value>0)
 assert.equal(voices.length,4,'a skipped frame must not restart the loop')
 assert.deepEqual(voice.osc.stops,[])
})

// Track scheduled ends and forced stops independently, just like Web Audio.
function instrument(){
 const audio=new Sounds(),voices=[]
 const param={setValueAtTime(){},linearRampToValueAtTime(){},exponentialRampToValueAtTime(){},setTargetAtTime(){}}
 audio.ctx={
  currentTime:0,
  createOscillator(){
   const osc={frequency:param,connect(){},start(){},stop(t){this.stops.push(t)},stops:[]}
   voices.push(osc)
   return osc
  },
  createBuffer(channels,n,rate){
   const values=new Float32Array(n)
   return {duration:n/rate,getChannelData:()=>values}
  },
  createBufferSource(){return this.createOscillator()},
  createGain:()=>({gain:param,connect(){}}),
  async suspend(){this.suspended=true}
 }
 audio.master=audio.motor=audio.ctx.createGain()
 audio.base=audio.filter={frequency:param}
 return {audio,voices}
}

test('X stops the live loop immediately, a normal fly-by has a short grace interval',()=>{
 for(const reason of ['X','passed','outrun']){
  const {audio,voices}=instrument(),s=practice(1)
  assert(queueWave(s,1,1,floorAt))
  audio.play(s)
  const [o]=s.threats
  o.delay=0;o.started=true
  audio.play(s)
  assert.equal(voices[0].stops.length,1,'loop stopped at the stage change')
  audio.event('hit')
  if(reason==='X'){assert(s.special());assert(o.diverted)}
  else o[reason]=true
  audio.play(s)
  s.time+=2;audio.play(s)
  assert.equal(voices.length,3)
  if(reason==='X')assert.equal(audio.alertVoice,null)
  else{
   assert.equal(voices[1].stops.length,0)
   assert.equal(audio.alertVoice.osc,voices[1])
   o.clearTime=.35;audio.play(s)
   assert.equal(audio.alertVoice,null)
  }
  s.threats.length=0;audio.play(s)
  assert.equal(voices[1].stops.length,1)
  assert.equal(voices[2].stops.length,1)
  assert.deepEqual([...audio.voices],[voices[2]])
 }
})

test('X stops pending audio immediately and never creates an alert for straight silent events',()=>{
 for(const delay of [.3,1]){
  const {audio,voices}=instrument(),s=practice(1)
  assert(queueWave(s,1,delay,floorAt))
  audio.play(s)
  assert.equal(audio.alertStage,delay<.45?'locked':'pending')
  assert(s.special())
  audio.play(s)
  assert.equal(audio.alertStage,null)
  assert.equal(voices[0].stops.length,1)
  for(const type of [5,6,8]){
   s.threats=[{type,started:true,delay:0,pos:s.pos.clone()}]
   audio.play(s)
   assert.equal(voices.length,1)
  }
 }
})

test('a stalled audio clock cannot stack warnings or replay them after clearing',()=>{
 const {audio,voices}=instrument(),s=practice()
 const holds=[]
 audio.master.gain.cancelAndHoldAtTime=t=>holds.push(t)
 for(let i=0;i<3;i++){
  s.time+=2
  audio.play(s)
  assert.equal(audio.voices.size,1)
 }
 assert(s.special())
 audio.play(s)
 assert.equal(audio.voices.size,0)
 assert.deepEqual(holds,[0,0])
 assert(voices.every(v=>v.stops.at(-1)===.005))
})

test('mute and pause clear warning rhythm, resuming never revives cancelled notes',()=>{
 const {audio,voices}=instrument(),s=practice()
 s.time=4
 audio.play(s)
 assert.equal(voices.length,0)
 s.time=5
 audio.play(s)
 audio.volume({volume:0})
 audio.play(s)
 assert.equal(voices.length,1)
 assert.equal(voices[0].stops.length,1)
 audio.volume(defaults)
 audio.play(s)
 assert.equal(voices.length,2)
 audio.stop()
 assert(audio.ctx.suspended)
 assert.equal(voices[1].stops.length,1)
 assert.equal(audio.voices.size,0)
 s.laser.respawn=Infinity
 audio.play(s)
 assert.equal(voices.length,2)
})

test('local samples decode on the game context and invalid files cannot replace a good clip',async()=>{
 const {audio}=instrument()
 const file=new File(['fixture'],'本地.wav')
 audio.ctx.decodeAudioData=async()=>({duration:.25})
 const clip=await decodeAlertClip(audio,file)
 assert.equal(clip.name,file.name)
 audio.setClip('incoming',clip)
 await assert.rejects(decodeAlertClip(audio,{size:4*1024*1024+1}),/4 MB/)
 audio.ctx.decodeAudioData=async()=>({duration:11})
 await assert.rejects(decodeAlertClip(audio,file),/10 秒/)
 audio.ctx.decodeAudioData=async()=>{throw Error('unknown codec')}
 await assert.rejects(decodeAlertClip(audio,file),/无法读取/)
 assert.equal(audio.clips.get('incoming'),clip)
 assert.equal(new Sounds().clips.size,0)
})

test('long samples follow rear view without retriggering, stop at phase changes and restore by slot',()=>{
 const {audio,voices}=instrument(),s=practice()
 audio.ctx.createBufferSource=audio.ctx.createOscillator
 audio.ctx.createStereoPanner=()=>({pan:{setTargetAtTime(value){this.value=value}},connect(){}})
 assert(queueWave(s,2,2,floorAt))
 const o=s.threats[0]
 for(const [stage,delay] of [['laser',2],['pending',1],['locked',.3],['incoming',0]]){
  const buffer={duration:2}
  audio.setClip(stage,{buffer})
  o.delay=delay;o.started=!delay
  s.rear=false
  audio.play(s)
  const count=voices.length,pan=audio.alertVoice.pan
  assert.equal(voices.at(-1).buffer,buffer)
  assert(pan.value<0)
  if(count>1)assert.equal(voices.at(-2).stops.length,1)
  assert(voices.at(-1).loop)
  s.rear=true;s.time+=stage==='laser'?.45:5.3;audio.play(s)
  assert(pan.value>0)
  assert.equal(voices.length,count)
 }
 audio.setClip('incoming',null)
 assert.equal(audio.clips.size,3)
 audio.play(s)
 assert.equal(voices.at(-1).buffer,audio.builtins.get('incoming').buffer)
 assert(voices.at(-1).loop)
 audio.stop()
 assert.equal(audio.voices.size,0)
})

test('preview shares master mute, ends on replacement and cannot leak into play or pause',()=>{
 const {audio,voices}=instrument(),s=practice()
 audio.ctx.resume=async()=>{}
 audio.ctx.createBufferSource=()=>{
  const source=audio.ctx.createOscillator()
  source.addEventListener=(_,fn)=>{source.finish=fn}
  return source
 }
 audio.setClip('laser',{buffer:{duration:2}})
 let ended=0
 const preview=()=>audio.previewAlert('laser',()=>ended++)
 assert(preview())
 assert(preview())
 assert.equal(ended,1)
 voices[0].finish()
 assert.equal(ended,1)
 audio.volume({volume:0})
 assert.equal(ended,2)
 assert(!preview())
 audio.volume(defaults)
 assert(preview())
 audio.play(s)
 assert.equal(ended,3)
 assert.equal(audio.voices.size,1)
 assert(s.special())
 audio.play(s)
 assert.equal(audio.voices.size,0)
 assert(preview())
 audio.stop()
 assert.equal(ended,4)
 assert.equal(audio.voices.size,0)
})

test('own seek and ready tones stay centred and yield immediately to a cockpit warning',()=>{
 const {audio,notes}=capture(),s=practice(1)
 Object.assign(s,{armed:true,locked:{},lockTime:.35})
 audio.alerts(s)
 assert.equal(audio.alertStage,'seek')
 s.lockTime=1
 audio.alerts(s)
 assert.equal(audio.alertStage,'ready')
 assert.notEqual(notes[0].stage,notes[1].stage)
 audio.setLaserFeedback(true)
 audio.alerts(s)
 assert.equal(audio.alertStage,'laserReady')
 s.lockTime=.3;audio.alerts(s)
 assert.equal(audio.alertStage,'laserSeek')
 assert(notes.every(n=>!n.pan))
 assert(queueWave(s,1,1,floorAt))
 audio.alerts(s)
 assert.equal(audio.alertStage,'pending')
 s.threats=[]
 s.rear=true
 audio.alerts(s)
 assert.equal(audio.alertStage,null)
})

test('radar never plays either local lock feedback set',()=>{
 const {audio,notes}=capture()
 const s={armed:true,locked:{},threats:[],profile:{terminal:100},time:1}
 for(const laser of [false,true]){
  audio.setLaserFeedback(laser)
  for(const lockTime of [.4,1]){s.lockTime=lockTime;audio.alerts(s)}
 }
 assert.equal(notes.length,0)
})

test('rocket70 trigger and AA or duel clear use dedicated clips, not generic targets or other slots',()=>{
 const {audio}=instrument(),s=practice(0)
 audio.event('pulse',{id:'vehicle',effect:1},s)
 audio.event('destroy',vec(0,0,0),s)
 assert.equal(audio.builtins.size,0)
 audio.event('pulse',{id:'rocket70',effect:1},s)
 assert.equal(audio.rocketVoice.osc.buffer,audio.builtins.get('rocket70').buffer)
 assert(!audio.rocketVoice.osc.loop)
 audio.event('destroy',s.aa[0].pos.clone(),s)
 const firstRadio=audio.radioVoice.osc
 assert.equal(firstRadio.buffer,audio.builtins.get('highThreat').buffer)
 audio.event('destroy',vec(0,0,0),{duel:true})
 assert.equal(firstRadio.stops.length,2)
 assert(!audio.radioVoice.osc.loop)
 assert.equal(audio.radioVoice.osc.buffer,firstRadio.buffer)
 audio.volume({volume:0})
 assert(!audio.radioVoice&&!audio.rocketVoice)
 audio.event('pulse',{id:'rocket70',effect:1},s)
 assert(!audio.rocketVoice)
})

test('own marked call is a single distinct radio phrase and never cuts off an incoming loop',()=>{
 const {audio,voices}=instrument(),s=practice(1)
 assert(queueWave(s,1,1,floorAt))
 Object.assign(s.threats[0],{started:true,delay:0})
 audio.play(s)
 const warning=audio.alertVoice
 audio.event('destroy',vec(0,0,0),{duel:true})
 const clear=audio.radioVoice.osc
 audio.event('marked')
 const marked=audio.radioVoice.osc
 assert.equal(marked.buffer,audio.builtins.get('marked').buffer)
 assert.notEqual(clear.buffer,marked.buffer)
 assert.equal(marked.buffer.duration,3.9)
 assert.equal(clear.buffer.duration,1.99)
 assert(!marked.loop)
 assert.deepEqual(marked.stops,[3.9])
 assert.equal(clear.stops.length,2)
 audio.event('marked')
 audio.event('destroy',s.aa[0].pos.clone(),s)
 s.time+=8;audio.play(s)
 assert.equal(audio.radioVoice.osc,marked)
 assert.equal(audio.alertVoice,warning)
 assert.equal(voices.filter(v=>v.buffer===marked.buffer).length,1)
 assert.deepEqual(warning.osc.stops,[])
 marked.onended()
 audio.event('destroy',s.aa[0].pos.clone(),s)
 assert.equal(audio.radioVoice.osc.buffer,clear.buffer)
 audio.event('marked')
 audio.stop()
 assert.equal(audio.voices.size,0)
 assert(!audio.radioVoice)
 audio.volume({volume:0})
 audio.event('marked')
 assert(!audio.radioVoice)
})

test('entering or resuming audio while an existing laser has been held uses its current phase',()=>{
 const s=practice()
 s.next=Infinity
 const hold={key:k=>+(k==='Space'),dx:0,dy:0,pitch:0,roll:0,lift:0,yaw:0}
 for(let i=0;i<120;i++)s.step(1/120,hold)
 const {audio,notes}=capture()
 audio.alerts(s)
 assert.equal(notes[0].stage,'laserHeld')
 audio.stop()
 audio.alerts(s)
 assert.equal(notes[1].stage,'laserHeld')
})
