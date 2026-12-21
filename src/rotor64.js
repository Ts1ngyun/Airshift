// Client data exported as readable tables. Integrator, unit mapping and
// blend weights are Airshift estimates, anchored to measured input traces.
import {curves as shared} from './client210.js'
import data from '../assets/motion/rotor64.json' with {type:'json'}
import {sample16 as sample} from './jet-cruise.js'
const {frames}=data
const degree=180/Math.PI
const axisName={pitch:'Pitch',roll:'Roll',yaw:'Yaw'}
const inputRate={pitch:'UpInputRate',roll:'RollInputRate',yaw:'SteeringInputRate'}
const clamp=(v,lo,hi)=>Math.max(lo,Math.min(hi,v))
const mix=(a,b,t)=>a+(b-a)*t
const angle=v=>Math.acos(clamp(v,-1,1))*degree
const slew=(v,to,step)=>v+clamp(to-v,-step,step)
export const motion64=opt=>opt.rotor64&&opt.motionCurve==='recorded'?(frames[opt.airframe]??null):null

export function pointer64(profile,s,axis,raw,dt){
 if(!raw||!s.opt.mouseResponse)return 1
 const c=profile.curves,name=axisName[axis]
 const mouse=c[(s.pilot?'FPP':'TPP')+'MouseInput'+name+'RatioPC']
 // Compare physical sweep speeds before applying the user's sensitivity.
 // Always leave a linear path for very small aim corrections.
 const sweep=Math.abs(raw)/dt
 if(profile===frames.transport){
  const x=clamp(sweep/20000,.0001,.1)
  const delta=sample(c['ControlCam'+name+'InputDeltaAngleCurve'],sweep*.000074*degree)
  const correction=sample(c.MouseInputCorrectionCurvePC,clamp(delta,0,1))
  return clamp(.68+.32*sample(mouse,x)/(20*x)+.055*correction,.68,1.25)
 }
 const amount=clamp(sweep/1250,0,1)
 return 1+.38*(sample(mouse,amount)-sample(mouse,.35))
}

// Both pilot seats reference the shared arm. Use the recorded neutral
// framing, then apply part of the change in length to avoid clipping.
export function chaseArm210(s,base){
 if(!s.opt.data210||s.pilot||!motion64(s.opt)||s.airframe==='transport')return base
 const pitch=s.pitch*degree
 const arm=sample(shared.SpringLengthCurve_M1,pitch)-sample(shared.SpringLengthCurve_M1,0)
 const offset=sample(shared.SpringTargetOffsetXCurve_M1,pitch)
 return base+(.38*arm-offset)*.01
}

// The scout retains its own PC damping. Only the attack helicopter
// references the three generic PC damping curves in the supplied data.
export function rotorLag64(profile,axis,u,raw,extended=false){
 const c=profile.curves,f=profile.fields,n=axisName[axis]
 const omega=Math.abs(u.keys)*degree
 const drive=c[n+'AccelerationCurvePC'],drag=c[n+'DampingCurvePC']??(extended&&shared[n+'DampingCurvePC'])
 // The measured input envelope already includes linear drag. Apply
 // the residual around a representative turning rate, not a second
 // full braking force on release. Pitch tables are constant per frame.
 const power=sample(drive,omega)/(axis==='pitch'?700:sample(drive,axis==='roll'?60:0))
 const braking=!raw||raw*u.keys<0
 const residual=drag&&braking?(sample(drag,omega)-5*Math.min(omega,drag.at(-1)[0]))/550:0
 const weight=axis==='pitch'?.24:axis==='yaw'?.07:.02
 const base=1+weight*(power-1+residual+(braking?f.AngularDampPC:0))
 if(!extended)return base
 const movement=sample(shared['Movement'+(braking?'Damp':'')+n+'Curve'],omega)
 // Only shape the transient. The measured steady rate is authoritative.
 return base*(1+clamp((movement-(braking?200:100))/12000,-.025,.035))
}

export function balance64(profile,angleRad,axis){
 if(!profile||profile===frames.transport)return 1
 const name=axisName[axis],deg=Math.abs(angleRad)*degree
 if(deg>profile.fields[name+'BalanceThresholdPC'])return 1
 return 1+sample(profile.curves[name+'BalanceAccelerationPC'],deg)/720
}

// Resolve both drive modes against the same angular state during nacelle
// travel. In particular a reversal must brake the previous turn first.
export function transportDrive64(s,axis,u,raw,full,dt,response,kmh,level){
 const {curves:c,fields:f}=frames.transport,n=axisName[axis]
 const wing=1-s.vtolBlend,omega=Math.abs(u.keys)*degree
 const rate=f[inputRate[axis]]
 const step=(Math.abs(raw)>Math.abs(u.press)?rate.RiseRate:rate.FallRate)*dt*full
 u.press=slew(u.press,raw,step)
 const demand=full?Math.abs(u.press/full):0
 const tilted=axis==='pitch'?s.pitch:axis==='roll'?s.bank:0
 const liftTorque=sample(c['Susp'+n+'AccelerationCurvePC'],omega)*
  sample(c['Susp'+n+'AccelerationScalarCurvePC'],Math.abs(tilted)*degree)
 const liftDamp=sample(c['SuspNormal'+n+'VelocityDampingCurvePC'],omega)
 const torque=sample(c[n+'AccelerationCurvePC'],kmh)*sample(c[n+'AccRatioWithAngularVelocityCurvePC'],omega)
 const holding=sample(c[n+'VelocityDampingWithInputCurvePC'],omega)
 const free=sample(c['Normal'+n+'VelocityDampingCurvePC'],omega)+
  (axis==='pitch'?sample(c.PitchDampingWhenStopPitchInputCurvePC,omega):0)
 const reverse=n+'DampingWithReverse'+n+'AngularVel'
 const brake=u.keys*u.press<0?sample(c[reverse+'CurvePC'],omega)*sample(c[reverse+'ScalarCurvePC'],demand):0
 const drag=mix(free,holding,demand)*sample(c[n+'VelocityDampingWithForwardSpeedCurvePC'],kmh)+brake
 const drive=mix(liftTorque,torque,wing)
 const damp=mix(liftDamp,drag,wing)+f.AngularDampPC*omega
 const ratio=(drive*demand+damp)/Math.max(1,full*degree)
 const gain=level?26:response*clamp(.64+.085*ratio,.64,1.75)
 u.keys=mix(u.keys,u.press,-Math.expm1(-gain*dt))
 u.spool=u.keys
 return u.keys
}

export function advanceRotor64(s,profile,dt){
 if(!profile){s.rotorMotion=null;return}
 const tilt=profile===frames.transport
 const f=profile.fields,c=profile.curves
 const high=tilt?f.SuspMaxLiftRpmPC:f.MaxLiftRpmPC
 const low=tilt?f.SuspMinLiftRpmPC:f.MinLiftRpmPC
 const trim=tilt?c.SuspLiftAccelerationCurvePC[1][0]:s.opt.data210?shared.LiftAccelerationCurvePC[1][0]:(low+high)*.5
 const state=s.rotorMotion??={liftRpm:trim,rpm:trim,engine:f.IdleRpmPC||0,blade:s.time*31}
 const target=trim+s.throttle*(s.throttle<0?trim-low:high-trim)
 const climbing=target>state.liftRpm
 // A 120 Hz reference tick for the helicopters. The tiltrotor has
 // separate explicit up/down slew values interpreted as RPM per second.
 const rate=tilt?(climbing?f.SuspUpLiftChangeSpeedPC:f.SuspDownLiftChangeSpeedPC):
  (climbing?f.LiftChangeSpeed:f.DownLiftChangeSpeedPC)*120
 state.liftRpm=slew(state.liftRpm,target,rate*dt)
 state.rpm=state.liftRpm
 if(tilt){
  const control=s.returnHeading==null?s.throttle:0
  const rpm=f.IdleRpmPC+control*(control<0?f.IdleRpmPC-f.MinRpmPC:f.MaxRpmPC-f.IdleRpmPC)
  state.engine=slew(state.engine,rpm,f.UpRpmChangeSpeedPC*120*dt)
  state.rpm=mix(state.engine,state.liftRpm,s.vtolBlend)
  state.blade=(state.blade+sample(c.PropellerRotMaxSpeedWithRPMCurve,state.rpm)*dt/degree)%(2*Math.PI)
 }
 state.load=(state.liftRpm-trim)/(state.liftRpm<trim?trim-low:high-trim)
}

// Hover velocity tables use cm/s and cm/s². Keep the captured unpowered
// coast and apply directional corrections as the rotor takes up load.
export function rotorForces64(s,profile,forward,right,up,travel,drift,thrust,accelY,descent,r,pace){
 const {fields:f,curves:c}=profile
 const tilt=profile===frames.transport
 const get=(key,x)=>sample(c[(tilt?'Susp':'')+key],x)
 const sx=up.dot(forward),sy=up.dot(right)
 const vz=s.vel.y,active=Math.max(0,s.throttle),down=Math.max(0,-s.throttle)
 const rpm=s.rotorMotion
 const positive=get('LinearVelocityWithInputCurvePCW',vz*100)*
  get('LinearVelocityRatioWithInputCurvePCW',Math.max(0,up.y))*.01
 const negative=get('LinearVelocityWithInputCurvePCS',vz*100)*.01
 const upGain=tilt?get('UpAccelerationRatioCurvePC',angle(up.y)):get('UpAccelerationRatioCurvePC',up.y)
 const lift=tilt?get('LiftAccelerationCurvePC',rpm.liftRpm)/get('LiftAccelerationCurvePC',f.SuspMaxLiftRpmPC):
  s.opt.data210?clamp((sample(shared.LiftAccelerationCurvePC,rpm.liftRpm)-980)/(sample(shared.LiftAccelerationCurvePC,f.MaxLiftRpmPC)-980),0,1):Math.max(0,rpm.load)
 const climbMix=active*clamp(upGain,0,1)*clamp(1-Math.max(0,s.pitch*degree-15)/3,0,1)
 // Retain the supplied ±15 degree positive-lift window and the manual
 // descent slider. Use the shared curve relative to its gravity trim.
 if(accelY>0)accelY=mix(accelY,positive*s.opt.liftPower*.01*(.6+.4*lift),.34*climbMix)
 else if(down>0&&up.y>0)accelY=mix(accelY,negative*descent,.38*down*up.y)
 const forwardRatio=tilt?get('ForwardAccelerationRatioCurvePC',angle(sx)):
  get('ForwardAccelerationRatioCurvePC',sx)
 const rightRatio=tilt?get('RightAccelerationRatioCurvePC',angle(sy)):s.opt.data210?sample(shared.RightAccelerationRatioCurvePC,sy):sy
 const debuff=get('LinearVelocityAccelerationDebuffCurvePC',Math.hypot(travel,drift)*100/pace)
 const resist=(axis,v)=>Math.sign(v)*get('NormalLinearVelocityDampingCurve'+axis+'PC',Math.abs(v)*100)*.01+f.LinearDampPC*v
 const gains=thrust*(.52+.48*debuff)*(.88+.12*lift)
 const targetX=forwardRatio*gains*(tilt?.72:.60)-resist('X',travel/pace)*100/s.opt.drift
 const targetY=rightRatio*gains*(tilt?.42:.78)-resist('Y',drift/pace)*100/s.opt.drift
 const targetZ=resist('Z',vz)
 const zDrag=mix((.51+.011*Math.abs(vz))*vz,targetZ,.45)
 s.vel.y+=(accelY-zDrag)*r
 return {x:pace*targetX,y:pace*targetY,blend:tilt?.68:.48*active}
}

// Forward flight of the player tiltrotor only. No jet boost. Retain
// Airshift's 319 km/h limit and transition from the rotating propellers.
export function transportCruise64(s,nose,up,pace,dt,inertia,desired){
 const c=frames.transport.curves
 const speed=s.vel.length()/pace,kmh=Math.max(0,s.vel.dot(nose)/pace*3.6)
 const rpm=s.rotorMotion.engine
 const tilt=sample(c.EngineAccRatioWithZAngleCurvePC,angle(nose.y))
 const force=sample(c.RpmAccelerationCurvePC,rpm)*tilt*sample(c.EngineAccRatioWithVelocityCurvePC,kmh)
 const drag=sample(c.NormalLinearVelocityDampingCurveXPC,speed*3.6)
 const lift=sample(c.LiftAccelerationCurvePC,kmh)/980*sample(c.LiftAccRatioWithVelocityCurvePC,kmh)*
  sample(c.LiftAccRatioWithUpVectorCurvePC,angle(up.y))*sample(c.LiftAccRatioWithForwardVectorCurvePC,angle(nose.y))
 // Set the governor's zero at the existing level trim. Cruise below
 // that speed still sags, and banking loses the vertical component.
 const trim=s.frame.cruise*3.6
 const neutral=sample(c.RpmAccelerationCurvePC,frames.transport.fields.IdleRpmPC)-
  sample(c.NormalLinearVelocityDampingCurveXPC,trim)
 const drive=clamp((force-drag-neutral)*.01,-20,35)
 const change=(desired-speed)*.83+drive*.37-8*nose.y-Math.abs(s.pitchRate)*4
 const gain=change*inertia*dt*pace
 const right=nose.clone().cross(up)
 const slip=(v,axis)=>{
  const value=s.vel.dot(v)
  const damp=Math.abs(sample(c['NormalLinearVelocityDampingCurve'+axis+'PC'],(axis==='Y'?Math.abs(value):value)*3.6/pace))
  return Math.sign(value)*Math.min(Math.abs(value),damp*.01*dt*pace)
 }
 const a=slip(right,'Y'),b=slip(up,'Z')
 s.vel.addScaledVector(right,-a).addScaledVector(up,-b)
 const bend=1-Math.exp(-(1.9+2.6*lift)*inertia*dt)
 // Accelerate along the fuselage. At transition from a stationary
 // hover the previous velocity can point almost straight down.
 const speedNow=s.vel.length()
 s.vel.multiplyScalar(1-bend).addScaledVector(nose,speedNow*bend+gain)
 const support=clamp(lift/(sample(c.LiftAccelerationCurvePC,trim)/980),0,1)
 const sink=(1-support*Math.max(0,up.y))*9.8*dt
 s.vel.y-=sink
 s.vel.addScaledVector(nose,nose.y*sink)
 s.vel.clampLength(0,s.frame.top*pace)
}
