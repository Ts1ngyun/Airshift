import {enhanced,optics,shake} from './client212.js'
import {sample16} from './jet-cruise.js'
import {sampleRig16} from './jet-camera.js'
const deg=180/Math.PI
const clip=(x,m)=>Math.max(-m,Math.min(m,x))
export function updateSeat(s,dt){
 const table=optics[s.airframe]
 if(!enhanced(s.opt)||!table||s.opt.rotor64===false||s.opt.motionCurve!=='recorded'){
  s.seatMotion=null
  return
 }
 if(!(dt>0))return
 const v=s.seatMotion??={rates:{},roll:0,arm:0}
 const p=s.appliedPitch*deg,y=s.headingRate*deg,bank=s.bank*deg
 if(s.airframe==='transport'){
  v.pitch=clip(s.appliedPitch,.79)
  sampleRig16(s,v,dt,table.curves,table.speeds)
  const r=v.rig
  v.side=clip(-.003*r.YawRotationOffset+.0001*r.SpringOriginYOffset,.034)
  v.up=clip(r.chasePitch*.24+.00015*r.SpringOriginZOffset+.001*r.PitchRotationOffset,.032)
  v.dx=clip(r.FPPRightTargetOffsetWithAngularVelocity*.006,.032)
  v.dy=clip((r.FPPPitchTargetRotationOffset+r['FPPPitchVelocityTargetRotationOffset[0]']+r.FPPCamPitchRotOffset)*.003,.022)
  v.roll=clip((r.FPPCamRollRotOffset-.55*r.FPPRollTargetRotationOffset*r.FPPRollTargetRotationScalarOffsetWithPitch)/deg*.5,.056)
  v.yaw=clip(r.FPPCamYawRotOffset/deg*.5,.023)
  return
 }
 // Curves carry centimetres and signed angular inputs. Fixed-tick filtering
 // precedes presentation so rendering twice never applies two impulses.
 const at=(key,input)=>{
  const c=table.curves[key]
  if(!c)return 0
  const a=v.rates[key]??0,b=sample16(c,input)
  return v.rates[key]=a+(b-a)*(-Math.expm1(-table.speeds[key]*dt))
 }
 const accel=(y-(v.y??0))/dt,nod=(p-(v.p??0))/dt
 v.p=p;v.y=y
 v.dx=.01*(at('FPPRightTargetOffsetWithAngularVelocity',y)+at('FPPRightTargetOffsetWithAngularAcceleration',accel))
 v.dy=.01*(at('FPPUpTargetOffset',s.vel.y)+at('FPPPitchTargetOffsetWithAngularAcceleration',nod))
 v.dz=.01*at('FPPPitchTargetOffset',s.pitch*deg)
 v.angle=at('FPPPitchTargetRotationOffset',s.pitch*deg)/deg
 const up=Math.cos(s.pitch)*Math.cos(s.bank)
 v.side=clip(.00019*(at('RightTargetOffsetCurves[0]',bank)+at('RightTargetOffsetCurveWithAngularVelocities[0]',y))+
  Math.sin(s.bank)*.000065*at('UpAngleTargetOffsetWithSide[0]',up),.045)
 v.up=clip(.00026*at('UpTargetOffsetCurves[0]',s.vel.y)+.00008*at('UpAngleTargetOffset[0]',up)+
  .00007*at('HelicopterLiftRpmTargetOffsetCurve',s.rotorMotion?.liftRpm??3000),.045)
 v.arm=-.005*at('ForwardTargetOffsetCurves[0]',s.pitch*deg)
}
// Smooth 1-D gradient noise. Repeated hits restart one envelope.
// Inherited axes without a documented amplitude are left to the base camera.
function noise(x,seed){
 const i=Math.floor(x),u=x-i,t=u*u*u*(10+u*(6*u-15))
 const grad=j=>Math.sin(j*127.1+seed*49.7)
 return 2*(grad(i)*u*(1-t)+grad(i+1)*(u-1)*t)
}
export function hitMotion(s,camera){
 if(!enhanced(s.opt)||!s.opt.shake)return
 const row=s.pilot?shake.pilot:shake.chase
 const age=s.time-s.hitAt
 if(!(age>=0&&age<row.seconds))return
 const fade=(1-age/row.seconds)**1.5
 const signal=(key,i)=>{
  const axis=row[key]
  return axis?axis[0]*fade*noise(1.27+age*axis[1]+s.hitAt*.07,i):0
 }
 camera.rotateY(signal('Yaw',1)/deg)
 camera.rotateZ(signal('Roll',2)/deg)
 camera.rotateX(signal('Pitch',3)/deg)
 camera.translateX(signal('X',4)*.01)
 camera.translateY(signal('Y',5)*.01)
}
