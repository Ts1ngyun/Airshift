// Only normalized client fields live here. Timings not defined in the tables
// (e.g. lock meter size and protection overlap) are exercise conventions.
import {trialSkills} from './client212.js'
import data from '../assets/motion/client210.json' with {type:'json'}
export const {weapons,curves,frames}=data
const classic={flare:{seconds:5,cooldown:30},repair:{seconds:2,cooldown:20}}
export const skillsFor=opt=>opt?.data210?trialSkills(opt,data.skills):classic
export function rowFor(opt,id){
 if(!opt?.data210)return null
 return weapons[id==='airMissile'?(opt.airframe==='jet'?'jetAir':'heavyAir'):id]??null
}
export function weaponBase(opt,id,p){
 const row=rowFor(opt,id)
 if(!row||!p)return p
 // Calibrate the unknown full meter to the existing 1.1 s at 23 units/s.
 const lockTime=p.lock?Number((row.pre+13.8/row.progress).toFixed(3)):0
 return {...p,row,range:row.range,knownRange:true,interval:row.interval,
  lock:p.lock?row.lock:0,lockTime,speed:row.top??row.speed,flat:row.flat,
  drop:p.drop?row.gravity:0}
}
const names=[null,'stinger','at4','aaPair','javelin','aaRadar','at4','footWire','jetRadar','heavyAir']
export function waveProfile(opt,type,base,source){
 if(!opt?.data210||!base)return base
 const row=weapons[type===9&&source==='jet'?'jetAir':names[type]]
 // The laser-assisted limits are explicit practice settings. A detector
 // envelope, an acquisition limit and a projectile path are separate values.
 const lock=base.lock&&!base.laser?row.lock:base.lock
 const speed=base.silent?row.speed:row.top
 return {...base,lock,range:row.range,row,estimate:false,seconds:base.span/speed,
  gap:base.gap?row.interval:undefined,speed}
}
export function dropAt(p,d){
 return .5*p.drop*(Math.max(0,d-(p.flat||0))/p.speed)**2
}
// Integral of the game's linear launch ramp. Both the UI and the flight
// step use the same clock. A speed slider scales the whole curve.
function motion(p){
 const w=p.row
 if(!w?.top||w.top<=w.speed||p.silent||!w.acc)return null
 return {v:w.speed*p.speed/w.top,delay:w.delay,a:w.acc*p.speed/w.top,duration:(w.top-w.speed)/w.acc}
}
export function distanceAt(p,t){
 const m=motion(p)
 if(!m)return t*p.speed
 const powered=Math.max(0,t-m.delay)
 return t*m.v+.5*m.a*(powered**2-Math.max(0,powered-m.duration)**2)
}
export function flightTime(p,d){
 const m=motion(p)
 if(!m||d<=m.delay*m.v)return d/(m?.v??p.speed)
 const end=m.delay+m.duration,reach=distanceAt(p,end)
 return d>=reach?end+(d-reach)/p.speed:m.delay+(Math.sqrt(m.v*m.v+2*m.a*(d-m.delay*m.v))-m.v)/m.a
}
export function turnRate(row,frame){
 return (row.targets?.[frames[frame]]??row.turn)*Math.PI/180
}
// Bounded interpolation for the on-screen flight direction. The client
// angular fields are scaled as degrees/s, not a recovered runtime solver.
export function steer(dir,to,limit){
 const angle=dir.angleTo(to)
 if(angle<1e-8||limit>=angle)return dir.copy(to)
 const axis=dir.clone().cross(to)
 if(axis.lengthSq()<1e-12)axis.set(Math.abs(dir.x)<.8?1:0,Math.abs(dir.x)<.8?0:1,0).cross(dir)
 return dir.applyAxisAngle(axis.normalize(),limit).normalize()
}
