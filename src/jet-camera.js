// Camera curves are sampled on physics ticks. aim(), HUD, replay and the
// renderer can all read the same state without advancing the filters.
import data from '../assets/motion/jet-cruise16.json' with {type:'json'}
import {fullCruise16,sample16} from './jet-cruise.js'
import {Quaternion,Vector3} from 'three'
const localZ=new Vector3(0,0,1)
const {camera:c,speeds}=data
const rad=Math.PI/180
const clip=(x,limit)=>Math.max(-limit,Math.min(limit,x))
const mix=(a,b,t)=>a+(b-a)*t
export function updateOptics16(s,dt){
 const v=s.jetMotion
 if(!fullCruise16(s)){
  if(v.rig){
   v.rig.weight*=Math.exp(-16*dt)
   if(s.opt.cruise16!==true||s.opt.motionCurve!=='recorded'||v.rig.weight<.001)v.rig=null
  }
  return
 }
 sampleRig16(s,v,dt,c,speeds)
}
export function sampleRig16(s,v,dt,c,speeds){
 const r=v.rig??={weight:0}
 r.weight=mix(r.weight,1,-Math.expm1(-16*dt))
 const follow=(name,value)=>r[name]=mix(r[name]??0,value,-Math.expm1(-(speeds[name]??speeds['Jet'+name])*dt))
 const pitch=s.pitch/rad,bank=s.bank/rad
 const p=s.appliedPitch/rad,q=s.appliedRoll/rad,y=s.headingRate/rad
 // Direction cosines stay continuous across both poles of a loop.
 const up=Math.cos(s.bank)*Math.cos(s.pitch),right=-Math.sin(s.bank)*Math.cos(s.pitch)
 const forward=Math.sin(s.pitch),inverted=Math.max(0,-up)
 const yawRoll=mix(sample16(c.JetYawRotationOffsetFromRoll,q),
  sample16(c.JetYawReverseRotationOffsetFromRoll,q)*
  sample16(c.JetYawReverseRotationOffsetFromRoll_PitchScalar,pitch),inverted)
 follow('YawRotationOffset',sample16(c.JetYawRotationOffsetFromYaw,y)+yawRoll+
  sample16(c.JetYawRotationOffsetFromUpRightCos,right))
 follow('RollRotationOffset',sample16(c.JetRollRotationOffsetFromRoll,q))
 follow('PitchRotationOffset',sample16(c.JetPitchRotationOffsetFromUpUpCos,up))
 follow('SpringOriginYOffset',sample16(c.JetSpringOriginYOffsetFromRollVel,q)+
  sample16(c.JetSpringOriginYOffsetFromUpRightCos,right)+sample16(c.JetSpringOriginYOffsetFromYawVel,y))
 follow('SpringOriginZOffset',sample16(c.JetSpringOriginZOffsetFromUpCos,up))
 // Map the captured full-rate pitch to the +/-50 deg/s knots, retaining
 // asymmetric reticle travel in the 1080p push and pull reference clips.
 const bend=sample16(c.JetPitchRotationOffsetFromPitch,50*v.pitch/.79)
 r.chasePitch=bend*(bend>0?.046/14:.076/10)*sample16(c.JetPitchRotationOffsetFromPitch_RollScalar,q)
 // The generic pilot targets move the instrument surround. The Jet camera
 // offsets move the projection centre. Never apply both as body rotation.
 follow('FPPRightTargetOffsetWithAngularVelocity',sample16(c.FPPRightTargetOffsetWithAngularVelocity,y))
 follow('FPPPitchTargetRotationOffset',sample16(c.FPPPitchTargetRotationOffset,pitch))
 follow('FPPRollTargetRotationOffset',sample16(c.FPPRollTargetRotationOffset,bank))
 follow('FPPRollTargetRotationScalarOffsetWithPitch',sample16(c.FPPRollTargetRotationScalarOffsetWithPitch,pitch))
 follow('FPPPitchVelocityTargetRotationOffset[0]',sample16(c['FPPPitchVelocityTargetRotationOffset[0]'],p))
 follow('FPPCamPitchRotOffset',sample16(c.JetFPPCamPitchRotOffsetFromPitchAngle,pitch)+
  sample16(c.JetFPPCamPitchRotOffsetFromPitchVel,p))
 follow('FPPCamYawRotOffset',sample16(c.JetFPPCamYawRotOffsetFromYawVel,y))
 follow('FPPCamRollRotOffset',sample16(c.JetFPPCamRollRotOffsetFromRollAngle,bank)*
  sample16(c.JetFPPCamRollRotOffsetScalarFromPitchAngle,pitch)+
  sample16(c.JetFPPCamRollRotOffsetFromRollVel,q))
 follow('OverShoulderPitchRotationOffset',sample16(c.JetOverShoulderPitchRotOffsetFromPitchVel,p)*
  sample16(c.JetOverShoulderPitchRotOffsetScalarFromForwardUpCos,forward))
 follow('OverShoulderRollRotationOffset',sample16(c.JetOverShoulderRollRotOffsetFromRollVel,q)*
  sample16(c.JetOverShoulderRollRotOffsetScalarFromRightUpCos,right))
 follow('OverShoulderYawRotationOffset',sample16(c.JetOverShoulderYawRotOffsetFromYawVel,y))
}

export function chaseOffsets16(r,look,pad,t){
 const weight=pad*r.weight
 const near=weight*t
 const x=clip(-r.YawRotationOffset*.0053,.07)
 look.offsetX=mix(look.offsetX,x*pad*(1-t),r.weight)
 look.offset=mix(look.offset,(.003+pad*(r.chasePitch+r.PitchRotationOffset*.002))*(1-t),r.weight)
 look.offsetX-=near*.006*r.OverShoulderYawRotationOffset
 look.offset+=near*.005*r.OverShoulderPitchRotationOffset
 const roll=near*r.OverShoulderRollRotationOffset*rad*.35
 if(roll){
  look.rot.multiply(new Quaternion().setFromAxisAngle(localZ,-roll))
  look.up.set(0,1,0).applyQuaternion(look.rot)
 }
}

export function pilotOffsets16(s,look){
 const r=s.jetMotion?.rig
 if(!r)return
 const weight=r.weight*s.opt.follow*.01*(1-s.zoom*.75)*
  (1-Math.min(1,Math.hypot(s.lookPitch,s.lookYaw)*2))
 // Project the same forward ray as the sight. Horizon and initial bank
 // stay tied to the aircraft when switching views under roll.
 look.offsetX-=weight*r.FPPCamYawRotOffset*.005
 look.offset+=weight*clip(r.FPPCamPitchRotOffset*.004,.035)
}
