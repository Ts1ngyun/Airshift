// Imported properties are kept separate from the calibration choices below.
import client from '../assets/motion/client212.json' with {type:'json'}
export const {station,warning,views,optics,shake,threat,zoom,maps,trails,laserAngle}=client
export const enhanced=opt=>!!(opt?.data210&&opt.data212)
export const seatView=id=>views[id]??views.jet
export const aircraftKey=id=>id==='heavy'||id==='transport'?id:'air'
export function hitData(opt,id){
 if(!enhanced(opt))return null
 if(id==='airMissile')id=opt.airframe==='jet'?'jetAir':'heavyAir'
 return client.damage[id]??null
}
export function hitParts(hit,key,total){
 const direct=hit?.direct[key]
 if(direct==null)return null
 // Air targets have independently archived viewer totals. For ground
 // classes without a linked explosion keep the existing non-direct part.
 const residual=hit.residual[key]??Math.max(0,Number((total-direct).toFixed(3)))
 return {direct,residual,total:Number((direct+residual).toFixed(3))}
}
export const predictionRule=hit=>client.predict[hit?.prediction]
export function trialSkills(opt,base){
 return enhanced(opt)&&maps[opt.mapRule]?{...base,...maps[opt.mapRule]}:base
}
export function nextCheck(s){
 if(s.opt.markDelay!==-1)return s.time+(s.opt.markDelay||Infinity)
 return Math.max(s.time+threat.interval,s.threatCooldown??0)
}
export function checkScore(s){
 if(s.opt.markDelay!==-1)return true
 if((s.score-s.markBase)*threat.ratio*threat.multiplier>=threat.threshold){
  s.markBase=s.score
  return true
 }
 s.nextMarkAt=nextCheck(s)
 return false
}
// A table is selected explicitly. There is no known aircraft-to-slot map.
export const opticalZoom=s=>enhanced(s.opt)&&!s.rear&&(s.pilot||s.airframe!=='jet')&&zoom[s.opt.opticalZoom]
export function lensFov(s){
 const f=s.opt.fov
 if(s.rear)return f
 if(!opticalZoom(s))return f*(1-s.zoom*.49)
 return Math.atan(Math.tan(f*Math.PI/360)/(1+(s.opt.opticalZoom-1)*s.zoom))*360/Math.PI
}
export function lensGain(s){
 const row=opticalZoom(s)
 if(!row)return 1
 const gain=row.gain[(s.opt.zoomTable||1)-1][0]
 const projection=Math.tan(s.opt.fov*Math.PI/360)*row.mdv
 // Same pointer travel at the reference screen fraction as the 2x lens.
 return 1+s.zoom*(gain*Math.atan(projection/s.opt.opticalZoom)/Math.atan(projection/2)-1)
}
export function glintVisible(s,marker,cam){
 if(!marker?.linked||marker.respawn!==0||s.lockProtected)return false
 if(!enhanced(s.opt))return true
 const a=s.pos.clone().sub(marker.pos),b=cam.clone().sub(marker.pos)
 return a.angleTo(b)<=laserAngle*Math.PI/180
}
