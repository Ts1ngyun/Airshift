import {updateOptics16,chaseOffsets16} from './jet-camera.js'
import {cruise16,boostView16,boostOffset16} from './jet-cruise.js'
import {MathUtils,Vector3} from 'three'

const {clamp,degToRad,smoothstep,damp}=MathUtils
export const recordedJet=s=>s.airframe==='jet'&&s.opt.motionCurve==='recorded'
export const shoulderView=s=>s.airframe==='jet'&&!s.pilot&&!s.rear&&!s.overview

// Fit to the side-button runs in the 60 Hz capture. The second pole
// models angular momentum. No frame-count delays or stored key events.
export function pitchDrive(u,demand,gain,dt,level){
 const braking=u.keys*demand<0
 const rate=(level?30:braking?6.15:demand?5.45:5.85)*gain
 const prior=u.press
 u.press=damp(prior,demand,22*gain,dt)
 const a=(u.press+prior)*.5
 const velocity=u.spool-a
 const k=Math.exp(-rate*dt)
 u.spool=a+velocity*k
 u.keys=a+(u.keys-a+velocity*rate*dt)*k
}

// Chase offsets are measured as a fraction of the screen height. The
// reticle and aircraft move in opposite directions before they settle.
export function updateChase(s,dt){
 const v=s.jetMotion
 const pitch=s.appliedPitch,turn=s.headingRate,roll=s.appliedRoll
 const load=Math.hypot(pitch-v.pitch,turn-v.yaw,(roll-v.roll)*.54)
 v.shudder=damp(v.shudder,Math.min(1,load*2.7),load*2.7>v.shudder?16:4.6,dt)
 v.pitch=damp(v.pitch,pitch,9.5,dt)
 v.yaw=damp(v.yaw,turn,8.5,dt)
 v.roll=damp(v.roll,roll,7,dt)
 updateOptics16(s,dt)
 // A Z transition during afterburner should ease back to the normal
 // lens, even though cruise control has already yielded to hover.
 if(cruise16(s)||v.rush>.00001)boostView16(v,cruise16(s)&&s.boost,dt)
 else{v.rush=v.pulse=v.extraFov=0;v.wasBoosting=false}
 v.burn=damp(v.burn,+s.boost,s.boost?6.5:4.3,dt)
}
export function newChase(){
 return {pitch:0,yaw:0,roll:0,burn:0,shudder:0,rush:0,pulse:0,extraFov:0,wasBoosting:false}
}

export function chaseView(s,look,side,blend){
 const {opt,jetMotion:v}=s
 const flight=recordedJet(s)
 const follow=opt.follow*.01
 const pitch=clamp(v.pitch/.79,-1,1),yaw=clamp(v.yaw/.38,-1,1)
 const lens=Math.tan(degToRad(opt.fov*.5))
 const base=1+.39*follow
 const wide=cruise16(s)||v.rush>0?Math.tan(Math.atan(lens*base)+degToRad(.5*v.extraFov*Math.min(1,follow)))/lens:
  flight?base+.095*v.burn*follow:1
 const zoomLens=lens*.55
 const normal=2*lens*wide
 // Keep a stable wingspan as the field of view is adjusted. The local
 // mesh has a wider span than the supplied model.
 const span=opt.modelDetail==='viewer'?35:46
 const distance=clamp(span/(normal/(1+.055*v.burn))+1.15,16.4,47)
 if(flight){
  const {cam,dir,up}=look
  const pad=clamp(follow,0,1.35)
  const x=.016*pad*yaw
  const y=.003+pad*pitch*(pitch>0?.046:.076)
  const scale=normal*distance
  const ride=clamp(s.cameraLift,-1.5,1.5)*.064*pad
  // Leave space between the sight and the vertical fins, including
  // at wide FOV and full forward input.
  const drop=pad*pitch*(pitch>0?.036:.048)
  // Apply spring displacement before the shoulder arc. The raw inverted
  // Z offset can be -3 m and would put the sight through the fuselage.
  const rig=v.rig,weight=rig?rig.weight*pad*.01:0
  const shift=scale*x*1.88+(rig?rig.SpringOriginYOffset*weight:0)
  const rise=scale*(.081+drop)+ride+(rig?rig.SpringOriginZOffset*weight:0)
  const clearance=1.84+(rig?rig.weight*((opt.modelDetail==='viewer'?.14:.86)+Math.abs(shift)*.34):0)
  cam.copy(s.pos).addScaledVector(dir,-distance)
   .addScaledVector(up,Math.max(clearance,rise))
   .addScaledVector(side,shift)
  look.offsetX=x;look.offset=y
 }
 const t=smoothstep(blend,0,1)
 if(t>0){
  // Travel over the port side of the canopy. Lift the path above the
  // fins, then settle next to the front windscreen. The sight stays clear.
  const down=smoothstep(-look.dir.y,.06,.96)
  const eye=s.pos.clone().addScaledVector(look.dir,-.5+2.87*down)
   .addScaledVector(side,-1.19+.12*down).addScaledVector(look.up,1.24-.50*down)
  look.cam.lerp(eye,t).addScaledVector(look.up,Math.sin(t*Math.PI)*1.35)
  look.offset*=1-t;look.offsetX*=1-t
  // In the close view, the ring still moves when the nose slews.
  // Match the captured horizontal offset without feeding it back into
  // attitude, or shifting it on a V glance.
  if(flight)look.offsetX+=.065*t*follow*smoothstep(s.vtolBlend,0,1)*clamp(v.yaw/.741,-1,1)
 }
 if(flight&&v.rig)chaseOffsets16(v.rig,look,clamp(follow,0,1.35),t)
 look.fov=MathUtils.radToDeg(2*Math.atan(lens*wide*(1-t)+zoomLens*t))
 look.cam.y=Math.max(look.cam.y,s.floor(look.cam.x,look.cam.z)+1)
 return look
}

// Rendering only. Apply a tiny local displacement to the visible hull,
// never the controls, position history, collision volume or HUD. A turn
// held at a constant rate is quiet. Load changes excite the short motion.
const local=new Vector3()
export function boostShake(s,camera){
 if(!cruise16(s)||!s.opt.shake||s.rear||s.overview||s.freeLook||!s.jetMotion.pulse)return
 const offset=boostOffset16(s.jetMotion,local).applyQuaternion(camera.quaternion)
 camera.position.addScaledVector(offset,(1-s.zoom)*(s.pilot?.2:1))
}
export function animateHull(s,model,look){
 const v=s.jetMotion
 if(!s.opt.shake||!v||s.pilot||s.rear||s.overview)return
 const t=s.time,load=v.shudder
 const amp=(.001+.011*v.burn+.021*load+.034*s.flash)*(1-.92*s.zoom)
 const a=Math.sin(t*39.7)+.42*Math.sin(t*65.3+.6)
 const b=Math.sin(t*52.9+.9)+.45*Math.sin(t*23.7)
 local.set(a*.46,b,.32*a).applyQuaternion(look.rot)
 model.position.addScaledVector(local,amp)
 model.rotateZ((load*.0031+v.burn*.0007)*a)
 model.rotateX(amp*.064*b)
}
