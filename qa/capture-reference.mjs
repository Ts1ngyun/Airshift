// Run directly with Node 24 or via npm run measure.
import {pathToFileURL} from 'node:url'
import {tracks,rollTrace,replayDrift,replayKeys,jetTurn,heavyRollTrace} from '../src/flight-comparison.js'

export function metrics(profile){
 return {roll:rollTrace(profile),seat:replayKeys(tracks.seat,profile),
  check:replayKeys(tracks.check,profile),taps:replayKeys(tracks.heavyTaps,profile),
  heavy:tracks.heavyRoll.map(t=>heavyRollTrace(t,profile)),drift:tracks.drift.map(row=>replayDrift(row,profile)),jet:jetTurn(profile)}
}
if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
 const summary={}
 for(const profile of ['classic','kiana']){
  const {roll,seat,check,drift,jet,taps,heavy}=metrics(profile)
  const fmt=v=>Number(v.toFixed(2))
  summary[profile]={'2.2s roll °':fmt(roll.angle),'seat heading MAE °':fmt(seat.yaw),
   'seat bank MAE °':fmt(seat.bank),'check heading MAE °':fmt(check.yaw),
   'scout m/s':fmt(drift[0]),'heavy A m/s':fmt(drift[1]),'heavy B m/s':fmt(drift[2]),
   'jet °/s':fmt(jet.actual)}
  console.log(profile,'heavy reversal peak Δ°',fmt(heavy[0].peak),'bank MAE° (seat, long, A, B)',heavy.map(h=>fmt(h.mae)),
   'short yaw MAE°',fmt(taps.yaw))
  console.log(profile,'roll crossings (s)',roll.crossings.map(fmt).join(' / '),'jet reference',fmt(jet.rate))
 }
 console.log('E reference (s)',tracks.roll.observedSec.join(' / '))
 console.table(summary)
 console.log('Seat pitch and drift attitudes are supplied. The other heading trace starts level. No mouse counts were recorded.')
}
