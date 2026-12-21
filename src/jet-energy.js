// Flight 16 tables are static. The unit mapping, thrust trim and energy
// integration are Airshift's model. Speed is normalised by the player slider.
import data from '../assets/motion/jet-cruise16.json' with {type:'json'}
import {sample16,lift16} from './jet-cruise.js'
const {fields:f,curves:c}=data
const clamp=(x,a,b)=>Math.min(b,Math.max(a,x))
const angle=cos=>Math.acos(clamp(cos,-1,1))*180/Math.PI
const rpmForce=rpm=>.01*sample16(c.RpmAccelerationCurvePC,rpm)
const idleThrust=rpmForce(f.IdleRpmPC)
const axialDrag=v=>f.LinearDampPC*v+.01*sample16(c.NormalLinearVelocityDampingCurveXPC,3.6*v)
export const newEngine=()=>({rpm:f.IdleRpmPC,power:0,lift:1,accel:0,side:0,normal:0})

export function liftRatio16(kmh,upY,noseY){
 return lift16(kmh)*sample16(c.LiftAccRatioWithVelocityCurvePC,kmh)*
  sample16(c.LiftAccRatioWithUpVectorCurvePC,angle(upY))*
  sample16(c.LiftAccRatioWithForwardVectorCurvePC,angle(noseY))
}

// Resolve slip in the aircraft's local frame. The Z table has a separate
// negative branch. Y provides only the magnitude of the damping force.
function oppose(v,table,dt,stability){
 const signed=table===c.NormalLinearVelocityDampingCurveZPC
 const a=Math.abs(sample16(table,(signed?v:Math.abs(v))*3.6))*.01
 return Math.sign(v)*Math.max(0,Math.abs(v)*Math.exp(-stability*dt)-a*dt)
}
export function flyCruise16(s,nose,up,inertia,dt){
 const motor=s.jetEngine,vel=s.vel,frame=s.frame,scale=s.speedFactor
 const side=nose.clone().cross(up)
 const control=s.returnHeading==null?s.drivePower:0
 const target=f.IdleRpmPC+control*(control<0?f.IdleRpmPC-f.MinRpmPC:f.MaxRpmPC-f.IdleRpmPC)
 const peak=frame.top+frame.extra
 // Neutral throttle trims to 320.4 km/h. S deploys speed brakes as
 // RPM falls. Shift has an independent thrust increment and heat limit.
 const trim=idleThrust-axialDrag(frame.cruise)
 const brake=rpmForce(f.MinRpmPC)-trim-axialDrag(frame.min)
 // Compensate for extra drag up to the governed boost speed. The
 // exported 800 cm/s² is the acceleration reserve at that speed.
 const boost=s.boost?axialDrag(peak)-rpmForce(f.MaxRpmPC)+trim+.01*f.SpeedupEngineExtraForce:0
 const zRatio=sample16(c.EngineAccRatioWithZAngleCurvePC,angle(nose.y))
 const dive=clamp((-nose.y-.01)/.098,0,1)
 const limit=frame.top+4.2*dive*dive*(3-2*dive)
 const load=Math.min(1,Math.hypot(s.appliedPitch*.82,s.turn*.55))
 const loss=load*6.4*(s.boost?.6:1)
 const count=Math.max(1,Math.ceil(dt*60*f.HighForwardSpeedSubStepCount-1e-8)),h=dt/count
 // UpRpmChangeSpeedPC is interpreted as a per-tick slew at 120 Hz.
 const slew=f.UpRpmChangeSpeedPC*120*h
 for(let j=0;j<count;j++){
  motor.rpm+=clamp(target-motor.rpm,-slew,slew)
  const speed=vel.length()/scale
  const axial=vel.dot(nose)/scale
  const kmh=Math.max(0,axial*3.6)
  const lift=liftRatio16(kmh,up.y,nose.y)
  const thrust=rpmForce(motor.rpm)*sample16(c.EngineAccRatioWithVelocityCurvePC,kmh)*zRatio
  const braking=brake*Math.max(0,(f.IdleRpmPC-motor.rpm)/(f.IdleRpmPC-f.MinRpmPC))
  const net=thrust-trim+boost-braking-axialDrag(speed)-loss
  // Gravity acts once along the path and once in its perpendicular plane.
  // Steering redirects momentum. Side slip and normal slip decay separately.
  const accel=net*inertia-9.8*nose.y
  const cap=s.boost?peak:Math.min(peak,Math.max(limit,speed-15*h))
  const next=clamp(speed+accel*h,0,cap)
  const stability=1.45+2.35*lift16(kmh)+f.LinearDampPC
  const y=oppose(vel.dot(side)/scale,c.NormalLinearVelocityDampingCurveYPC,h*inertia,stability)
  const z=oppose(vel.dot(up)/scale,c.NormalLinearVelocityDampingCurveZPC,h*inertia,stability)
  const g=(1-lift*Math.max(0,up.y))*9.8*h
  const lateral=y-g*side.y,normal=z-g*up.y
  // Preserve direction on VTOL exit or returning from the map boundary,
  // even if the old velocity points behind the nose.
  const x=axial<0?axial+(next-axial)*(1-Math.exp(-stability*h*inertia)):
   Math.sqrt(Math.max(0,next*next-lateral*lateral-normal*normal))
  vel.copy(nose).multiplyScalar(x).addScaledVector(side,lateral).addScaledVector(up,normal)
  vel.clampLength(0,next).multiplyScalar(scale)
  motor.lift=lift;motor.accel=accel;motor.side=lateral;motor.normal=normal
 }
 motor.power=(motor.rpm-f.IdleRpmPC)/(motor.rpm<f.IdleRpmPC?f.IdleRpmPC-f.MinRpmPC:f.MaxRpmPC-f.IdleRpmPC)
}
