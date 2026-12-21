import {pathToFileURL} from 'node:url'
import {presets} from '../src/flight.js'
import {jetTurn} from '../src/flight-comparison.js'
import {jetRollTrace,jetSamples} from '../src/jet-reference.js'
export {jetSamples}
if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
 const table=[]
 for(const cruise16 of [false,'v214',true]){
  const opt={...presets.kiana,cruise16}
  const {trajectory}=jetTurn(opt)
  const turn=trajectory.reduce((v,[,x,y])=>v+Math.abs(x-y),0)/trajectory.length
  const row={cruise:cruise16===true?'2.0.15':cruise16?'2.0.14':'2.0.13','D (deg)':turn.toFixed(3)}
  for(const hz of [60,120,240]){
   const metrics={'Q (deg)':jetRollTrace(opt,hz).error.toFixed(3)}
   for(const {name,mae} of jetSamples(opt,hz))metrics[name+' (px)']=mae.toFixed(3)
   table.push({...row,'roll/pitch Hz':hz,...metrics})
  }
 }
 console.log('01-39-07 mean absolute errors. Turn trace at 120 Hz. Ring position in 1080p.')
 console.table(table)
}
