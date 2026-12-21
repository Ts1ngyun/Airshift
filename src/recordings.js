import {flightClips} from '../assets/audio/flight-clips.js'
import {contacts} from '../assets/audio/contacts.js'
import {samples} from '../assets/audio/samples.js'

// PCM keeps the short loops sample-accurate and works offline without
// media permissions, a network fetch or a particular browser codec.
export const durationOf=id=>Math.floor(samples[id][1].replace(/=+$/,'').length*3/4)/48000
export function recording(ctx,id){
 const [gain,encoded]=samples[id]??[id==='hit'?.21:.38,contacts[id]??flightClips[id]]
 const pcm=atob(encoded),buffer=ctx.createBuffer(1,pcm.length/2,24000)
 const values=buffer.getChannelData(0)
 for(let i=0;i<values.length;i++){
  const word=pcm.charCodeAt(i*2)|(pcm.charCodeAt(i*2+1)<<8)
  values[i]=(word>=32768?word-65536:word)/32768
 }
 return {gain,buffer}
}
