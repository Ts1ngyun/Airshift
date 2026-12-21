import {incoming,showsAlert} from './tuning.js'
import {laserLinked} from './stage.js'

// Presentation phases share the existing exercise clock. Splitting the
// countdown into two colours does not move the start of any animation.
export const lockedSeconds=.45
export const laserIntro=.65
export const yellow='#ffdb51',danger='#ff4248'
export const wideTitles={laser:'镭射锁定',pending:'即将锁定',locked:'锁定警告',incoming:'导弹来袭'}
const states={
 laser:   {rank:1,label:'镭射锁定',color:yellow},
 pending: {rank:2,label:'导弹锁定中',color:yellow},
 locked:  {rank:3,label:'导弹锁定',color:danger},
 incoming:{rank:4,label:'导弹来袭',color:danger}
}
function entry(stage,object,pos,progress=1){
 return {stage,object,pos,progress,...states[stage]}
}
export function alertList(s){
 const list=[]
 if(s.phase>0)return list
 for(const unit of s.lasers||[s.laser]){
  if(laserLinked(s,unit))list.push(entry('laser',unit,unit.pos))
 }
 for(const o of s.threats){
  if(!showsAlert(o)||o.interrupted)continue
  if(o.started){
   list.push(entry('incoming',o,o.pos))
   continue
  }
  if(s.lockProtected)continue
  // A linked exercise first shows only the yellow marker. The second
  // bearing belongs to the moving object's actual source on the map.
  if(o.designator&&!laserLinked(s,o.designator))continue
  const intro=o.designator?laserIntro:0
  const lead=(o.lead??incoming[o.type].wait)-intro
  if(o.delay>lead+1e-8)continue
  const pos=o.source?.pos||o.pos
  if(o.delay<=lockedSeconds+1e-8)list.push(entry('locked',o,pos))
  else list.push(entry('pending',o,pos,Math.max(0,(lead-o.delay)/Math.max(.001,lead-lockedSeconds))))
 }
 // Keep the first cue stable for both sound and banner. Do not let an
 // overlapping second countdown overwrite an already airborne cue.
 if(list.length>1)list.sort((a,b)=>b.rank-a.rank||(a.stage==='incoming'
  ?a.pos.distanceToSquared(s.pos)-b.pos.distanceToSquared(s.pos)
  :(a.object.delay||0)-(b.object.delay||0)))
 return list
}
export const primaryAlert=s=>alertList(s)[0]||null
