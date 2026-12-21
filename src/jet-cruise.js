// Flight 16 provides static tables, not a movement integrator. Units, gains
// and signal order below are Airshift calibration choices for wing-borne flight.
import data from '../assets/motion/jet-cruise16.json' with {type:'json'}

const {curves,rates,fields}=data
const rad=Math.PI/180
const clamp=(x,a,b)=>Math.min(b,Math.max(a,x))
export const cruise16=s=>s.airframe==='jet'&&s.opt.motionCurve==='recorded'&&(s.opt.cruise16===true||s.opt.cruise16==='v214')&&
 !s.vertical&&s.vtolBlend===0

export const fullCruise16=s=>s.opt.cruise16===true&&cruise16(s)

// [x,y,mode,incoming slope,outgoing slope]. Use the left key's mode.
// Endpoints are bounded by design; the export lacks extrapolation rules.
export function sample16(rows,x){
 if(x<=rows[0][0])return rows[0][1]
 for(let i=1;i<rows.length;i++){
  const b=rows[i]
  if(x>b[0])continue
  const a=rows[i-1],width=b[0]-a[0],t=(x-a[0])/width
  if(a[2]===0)return a[1]+(b[1]-a[1])*t
  const u=1-t
  return a[1]*u*u*(1+2*t)+b[1]*t*t*(1+2*u)+width*t*u*(a[4]*u-b[3]*t)
 }
 return rows[rows.length-1][1]
}

const table=(name,nominal,rate)=>{
 const accel=curves[name+'AccelerationCurvePC']
 const drag=curves[name+'VelocityDampingWithInputCurvePC']
 const reverse=name+'DampingWithReverse'+name+'AngularVel'
 return {nominal,rate,accel,drag,
  accRatio:curves[name+'AccRatioWithAngularVelocityCurvePC'],
  dampingScale:curves[name+'VelocityDampingWithForwardSpeedCurvePC'],
  camDelta:curves['ControlCam'+name+'InputDeltaAngleCurve'],
  coast:curves['Normal'+name+'VelocityDampingCurvePC'],
  reverse:curves[reverse+'CurvePC'],weight:curves[reverse+'ScalarCurvePC'],
  // Preserve calibrated steady rates at the recorded level cruise speed.
  steady:sample16(drag,nominal)+fields.AngularDampPC*nominal,
  power:sample16(accel,320),
  mouse:['TPP','FPP','OverShoulderCam'].map(view=>curves[view+'MouseInput'+name+'RatioPC'])}
}
const axes={pitch:table('Pitch',45.5,rates.Up),roll:table('Roll',150,rates.Roll),
 yaw:table('Yaw',21.7,rates.Steering)}

// Input interpolation is in full stick throws per second, not degrees/s.
// The internal state shares units with the other modes so Z never resets it.
export function cruiseDrive(u,axis,demand,full,gain,dt,level,speed){
 const a=axes[axis],pitch=axis==='pitch'
 if(!full){u.keys=u.press=u.spool=0;return}
 if(!demand&&!u.keys&&!u.press&&!u.spool)return
 const unit=full/a.nominal
 const target=clamp(demand/full,-1,1)
 const power=sample16(a.accel,speed)
 const damping=sample16(a.dampingScale,speed)
 const steps=Math.max(1,Math.ceil(dt*240-1e-7))
 // The D release in the minimap trace settles within about six degrees.
 // Adjust the yaw response time without changing steady yaw authority.
 // The 114.8–116.0 s attitude ladder also constrains roll onset and coast.
 const tempo=axis==='roll'?(target?1.15:1.1):axis==='yaw'&&!target?1.35:1
 const h=gain*dt/steps*tempo
 let input=clamp(u.press/full,-1,1),omega=u.spool/unit,rate=u.keys/unit
 for(let j=0;j<steps;j++){
  const slew=a.rate[!target||target*input<0||Math.abs(input)>Math.abs(target)?1:0]*h
  input+=clamp(target-input,-slew,slew)
  const load=Math.abs(input),speedAbs=Math.abs(omega)
  const sign=Math.sign(omega)
  const reverse=input*omega<0
  const stop=level?26:0
  const ratio=sample16(a.accRatio,speedAbs)
  const thrust=power*input*ratio
  const drag=(Math.max(0,sample16(a.drag,speedAbs))+fields.AngularDampPC*speedAbs)*a.power/a.steady
  const free=sample16(a.coast,speedAbs)+fields.AngularDampPC*speedAbs+
   (pitch?sample16(curves.PitchDampingWhenStopPitchInputCurvePC,speedAbs):0)
  const brake=reverse?sample16(a.reverse,speedAbs)*sample16(a.weight,load):0
  const loss=(drag*load+free*(1-load))*damping+brake+stop*speedAbs
  // Brake existing momentum, never generate a reverse kick from damping.
  const decel=Math.min(loss*h,speedAbs)
  omega=clamp(omega+thrust*h-sign*decel,-a.drag.at(-1)[0],a.drag.at(-1)[0])
  // The capture has slow initial pitch travel and a short residual roll.
  const response=level?30:pitch?(target*rate<0?4.5:target?5.2:4.6):axis==='roll'?28:16
  rate+=(omega-rate)*(-Math.expm1(-response*h))
 }
 if(!target&&Math.abs(omega)+Math.abs(rate)<.002)input=omega=rate=0
 u.press=input*full;u.spool=omega*unit;u.keys=rate*unit
}

// The mouse overlay has no DPI observations. Map a 1000 CSS px/s sweep
// to the common 0.05 knot. Keep all user gains outside the table lookup.
// Smooth the speed used to choose gain, never the signed displacement.
export function cruisePointer(s,u,axis,delta,dt,radiansPerPixel=.00074){
 const speed=Math.abs(delta)/dt
 const end=speed+(u.swipe-speed)*Math.exp(-dt*38)
 const x=Math.min(.1,Math.max(.0001,(end+u.swipe)/40000))
 u.swipe=end
 if(!delta)return 1
 const m=axes[axis].mouse
 const base=sample16(m[s.pilot?1:0],x)
 const y=!s.pilot&&s.zoom?base+(sample16(m[2],x)-base)*s.zoom:base
 const gain=clamp(.25+.75*y/(20*x),.32,1.55)
 if(!fullCruise16(s))return gain
 // Use angular travel over a fixed 100 ms horizon, not a frame delta.
 // The Hermite segment undershoots zero at small angles. Clip the
 // correction alone so slow tracking cannot reverse or hit a dead zone.
 const travel=end*.1*radiansPerPixel/rad
 const amount=clamp(sample16(axes[axis].camDelta,travel),0,1)
 return gain*(.96+.10*sample16(curves.MouseInputCorrectionCurvePC,amount))
}

export const lift16=speed=>clamp(sample16(curves.LiftAccelerationCurvePC,speed)/980,0,1)
export const rollLag16=rate=>sample16(data.camera.JetRollRotationOffsetFromRoll,rate/rad)*rad
export const rollFollow16=fields.FollowJetLerpSpeedRoll_TPP
// Retain the observed 145 ms shoulder travel, i.e. 4.35 time constants.
export const shoulderTime16=4.35/fields.OverShoulderCamFOVLerpSpeed
export function boostView16(v,boost,dt){
 const on=+boost
 v.rush=on+(v.rush-on)*Math.exp(-fields.SpeedUpCameraShakeInterpSpeed*dt)
 v.extraFov=fields.SpeedUpExtraFOV*sample16(curves.SpeedUpExtraFOVChangeCurve,v.rush)
 // Let an existing vibration decay when letting go early.
 if(boost&&!v.wasBoosting)v.pulse=0
 v.pulse=boost||v.pulse?Math.min(.75,v.pulse+dt):0
 v.wasBoosting=boost
}
export function boostOffset16(v,local){
 const t=v.pulse
 // Single decaying translation in the camera basis, in metres. The first
 // sample is longitudinal, then lateral, then vertical. No aim rotation.
 return local.set(sample16(curves.SpeedUpCameraShakeYOffsetCurve,t),
  sample16(curves.SpeedUpCameraShakeZOffsetCurve,t),
  -sample16(curves.SpeedUpCameraShakeXOffsetCurve,t)).multiplyScalar(.01*v.rush)
}
