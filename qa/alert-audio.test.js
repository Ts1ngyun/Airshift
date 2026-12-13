import test from 'node:test'
import assert from 'node:assert/strict'
import {Flight,defaults,floorAt,vec} from '../src/flight.js'
import {queueWave} from '../src/arcade.js'
import {primaryAlert} from '../src/alert-state.js'
import {Sounds} from '../src/audio.js'
import {decodeAlertClip} from '../src/alert-clips.js'

function practice(variant=2){
 const s=new Flight(1,1,variant,{...defaults,startHeight:120})
 s.time=5
 return s
}
function capture(){
 const audio=new Sounds(),notes=[]
 audio.tone=(pitch,end,length,gain,shape,delay,pan)=>{notes.push({pitch,end,length,gain,shape,delay,pan})}
 return {audio,notes}
}

test('distinct laser shimmer, spaced pending pulses, close locked pulses and urgent alternating notes',()=>{
 const s=practice()
 assert(queueWave(s,2,2,floorAt))
 const [o]=s.threats
 let priorCount=0,priorGain=0
 for(const [stage,delay] of [['laser',2],['pending',1],['locked',.3],['incoming',0]]){
  const {audio,notes}=capture()
  o.delay=delay;o.started=delay===0
  assert.equal(primaryAlert(s).stage,stage)
  // Hold the animation at this stage, advancing only the rhythm clock.
  for(let i=0;i<220;i++){
   s.time=5+i/100
   audio.alerts(s)
   audio.alerts(s)
  }
  if(stage==='pending')assert(notes.length<priorCount)
  else assert(notes.length>priorCount)
  assert(notes[0].gain>priorGain)
  assert(notes.every(n=>n.gain<=.17&&n.delay===0))
  assert.equal(new Set(notes.map(n=>n.pitch)).size,['laser','incoming'].includes(stage)?2:1)
  priorCount=notes.length;priorGain=notes[0].gain
 }
})

test('the top HUD object alone determines pan, with immediate stage and source changes',()=>{
 const {audio,notes}=capture(),s=practice(0)
 s.laser.pos.x=-80
 audio.alerts(s)
 assert(notes[0].pan<0)
 assert(queueWave(s,1,1,floorAt))
 const [first]=s.threats
 first.source.pos.x=80
 audio.alerts(s)
 assert(notes[1].pan>0)
 first.delay=.3
 audio.alerts(s)
 assert.equal(notes.length,3)
 const left={...first,type:3,started:true,delay:0,pos:s.pos.clone().add(vec(-100,0,0))}
 const right={...left,type:9,pos:s.pos.clone().add(vec(50,0,0))}
 s.threats.push(left,right)
 audio.alerts(s)
 assert.equal(notes.length,4)
 assert(notes[3].pan>0)
 right.passed=true
 audio.alerts(s)
 assert.equal(notes.length,5)
 assert.deepEqual(notes[4],{...notes[3],pan:-notes[3].pan})
 s.time+=8
 audio.alerts(s)
 assert.equal(notes.length,6,'a skipped frame must not replay missed beats')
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
  createGain:()=>({gain:param,connect(){}}),
  async suspend(){this.suspended=true}
 }
 audio.master=audio.motor=audio.ctx.createGain()
 audio.base=audio.filter={frequency:param}
 return {audio,voices}
}

test('X or a cleared alert stops the live warning immediately and leaves other sounds alone',()=>{
 for(const remove of ['X','passed']){
  const {audio,voices}=instrument(),s=practice(1)
  assert(queueWave(s,1,1,floorAt))
  audio.play(s)
  const [o]=s.threats
  o.delay=0;o.started=true
  audio.play(s)
  assert.equal(voices[0].stops.length,2,'old stage ended early')
  audio.event('hit')
  if(remove==='X')assert(s.special())
  else o.passed=true
  audio.play(s)
  s.time+=1;audio.play(s)
  assert.equal(voices.length,3)
  assert.equal(voices[1].stops.length,2)
  assert.equal(voices[2].stops.length,1)
  assert.deepEqual([...audio.voices],[voices[2]])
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
 assert.deepEqual(holds,[0,0,0])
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
 assert.equal(voices[0].stops.length,2)
 audio.volume(defaults)
 audio.play(s)
 assert.equal(voices.length,2)
 audio.stop()
 assert(audio.ctx.suspended)
 assert.equal(voices[1].stops.length,2)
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
  if(count>1)assert.equal(voices.at(-2).stops.length,2)
  s.rear=true;s.time+=1.3;audio.play(s)
  assert(pan.value>0)
  assert.equal(voices.length,count)
 }
 audio.setClip('incoming',null)
 assert.equal(audio.clips.size,3)
 audio.play(s)
 assert.equal(voices.at(-1).type,'triangle')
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
 assert.notEqual(notes[0].pitch,notes[1].pitch)
 assert(notes.every(n=>!n.pan))
 assert(queueWave(s,1,1,floorAt))
 audio.alerts(s)
 assert.equal(audio.alertStage,'pending')
 s.threats=[]
 s.rear=true
 audio.alerts(s)
 assert.equal(audio.alertStage,null)
})
