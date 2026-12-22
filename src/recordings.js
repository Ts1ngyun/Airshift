import {flightClips} from '../assets/audio/flight-clips.js'
import {contacts} from '../assets/audio/contacts.js'
import media from '../assets/audio/alerts213.json' with {type:'json'}
import {samples} from '../assets/audio/samples.js'

// PCM keeps the short loops sample-accurate and works offline without
// media permissions, a network fetch or a particular browser codec.
export const durationOf=id=>Math.floor(samples[id][1].replace(/=+$/,'').length*3/4)/48000
// The three stages are distinct Wwise loops. The alternate bank is
// available for comparison. Never substitute a Stop event for a sample.
const alarms={pending:875881470,locked:426771474,incoming:65960749,
 laserHeld:732761059,seek:544176213,ready:12554961}
const alternate={pending:268727452,locked:768089127,incoming:418048168}
export const mediaId=(id,bank)=>bank==='recorded'?null:
 (bank==='alternate'&&alternate[id])||alarms[id]||null
export function mediaDuration(id,bank){
 const m=media[mediaId(id,bank)]
 return m?m.n/m.sampleRate:durationOf(id)
}
export function recording(ctx,id,bank='recorded'){
 const m=media[mediaId(id,bank)]
 if(m)return decode(ctx,m.pcm,m.sampleRate,id==='incoming'?.24:.29)
 const [gain,encoded]=samples[id]??[id==='hit'?.21:.38,contacts[id]??flightClips[id]]
 return decode(ctx,encoded,24000,gain)
}
function decode(ctx,encoded,rate,gain){
 const pcm=atob(encoded),buffer=ctx.createBuffer(1,pcm.length/2,rate)
 const values=buffer.getChannelData(0)
 for(let i=0;i<values.length;i++){
  const word=pcm.charCodeAt(i*2)|(pcm.charCodeAt(i*2+1)<<8)
  values[i]=(word>=32768?word-65536:word)/32768
 }
 return {gain,buffer}
}
