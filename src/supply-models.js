import * as T from 'three'
import {enhanced,station} from './client212.js'
import {inBox,supplySites,supplyCooldown,supplyDelay} from './supply.js'

// All beacons share a small, camera-facing disc. Only a centre mark is
// shown in the world. At close range the HUD provides a precise distance
// and the progress arc in screen pixels, even while the camera rolls.
function beaconGeometry(){
 const xyz=[],rgb=[]
 function vertex(x,y,ink,z=0){
  xyz.push(x,y,z);rgb.push(ink,ink,ink)
 }
 for(let i=0;i<32;i++){
  const a=i*Math.PI/16,b=a+Math.PI/16
  vertex(0,0,.07)
  vertex(.48*Math.cos(a),.48*Math.sin(a),.07)
  vertex(.48*Math.cos(b),.48*Math.sin(b),.07)
 }
 for(const sign of [-1,1]){
  const bar=(x,y,w,h)=>{
   for(const [i,j] of [[-1,-1],[1,-1],[1,1],[-1,-1],[1,1],[-1,1]]){
    const u=x+i*w,v=y+j*h
    vertex(.82*u-sign*.57*v,sign*.57*u+.82*v,1,.003)
   }
  }
  bar(0,0,.32,.044);bar(-.25,0,.024,.105)
 }
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.Float32BufferAttribute(xyz,3))
 g.setAttribute('color',new T.Float32BufferAttribute(rgb,3))
 return g
}
export function makeSupplyModels(scene){
 const material=new T.MeshBasicMaterial({vertexColors:true,side:T.DoubleSide,depthWrite:false,fog:false})
 const beacons=new T.InstancedMesh(beaconGeometry(),material,supplySites.length)
 beacons.name='Airshift supply stations'
 beacons.frustumCulled=false
 beacons.instanceMatrix.setUsage(T.DynamicDrawUsage)
 const matrix=new T.Matrix4(),tint=new T.Color(),scale=new T.Vector3(),facing=new T.Quaternion()
 for(const [i,site] of supplySites.entries()){
  beacons.setMatrixAt(i,matrix.makeTranslation(site.x,site.y,site.z))
  beacons.setColorAt(i,tint.setHex(0xe8f2f5))
 }
 beacons.instanceColor.setUsage(T.DynamicDrawUsage)
 scene.add(beacons)
 return {tick(s,camera){
  beacons.visible=!s.tutor
  if(!beacons.visible)return
  if(camera)facing.copy(camera.quaternion)
  for(const [i,site] of (s.supplySites||supplySites).entries()){
   const distance=(camera?.position||s.pos).distanceTo(site)
   const close=s.pos.distanceTo(site)<supplyDisplayRange
   const size=close?0:Math.min(distance*.016*Math.tan((camera?.fov||65)*Math.PI/360)/.637,17)
   beacons.setMatrixAt(i,matrix.compose(site,facing,scale.setScalar(size)))
   beacons.setColorAt(i,tint.setHex(s.supplyCool>0?0x8998a1:0xe7eff6))
  }
  beacons.instanceMatrix.needsUpdate=beacons.instanceColor.needsUpdate=true
 }}
}
export const supplyDisplayRange=180
export function stampStation(ctx,x,y,r,color,progress=0){
 ctx.save()
 ctx.translate(x,y)
 ctx.fillStyle='#101621ad'
 ctx.beginPath();ctx.arc(0,0,r,0,Math.PI*2);ctx.fill()
 ctx.lineCap='round'
 ctx.strokeStyle=color
 if(progress>0){
  ctx.lineWidth=Math.max(1,r*.115)
  ctx.beginPath();ctx.arc(0,0,r+.8,-Math.PI/2,Math.PI*(2*progress-.5));ctx.stroke()
 }
 ctx.lineWidth=Math.max(1.25,r*.18)
 for(const side of [-1,1]){
  ctx.save();ctx.rotate(side*.59)
  ctx.beginPath()
  ctx.moveTo(-r*.64,0);ctx.lineTo(r*.56,0);ctx.lineTo(r*.7,0)
  ctx.moveTo(-r*.49,-r*.17);ctx.lineTo(-r*.49,r*.17)
  ctx.moveTo(r*.26,-r*.14);ctx.lineTo(r*.26,r*.14)
  ctx.stroke();ctx.restore()
 }
 ctx.restore()
}
export function drawStations(s,{ctx,camera,pt,w,h,text}){
 for(const spot of s.supplySites||supplySites){
  const distance=s.pos.distanceTo(spot)
  if(distance>=supplyDisplayRange||distance<10)continue
  const pos=new T.Vector3().copy(spot)
  const p=pt(pos)
  if(!p.inside||p.x<15||p.x>w-15||p.y<18||p.y>h-28)continue
  const dir=pos.sub(camera.position),length=dir.length()
  if(s.blocked?.(camera.position,dir.normalize(),length,1))continue
  const r=Math.max(8.5,Math.min(14,h*.0126))
  const progress=s.supplyCool>0?s.supplyCool/supplyCooldown:s.supplySite===spot?s.supplyTime/supplyDelay:0
  ctx.save()
  ctx.shadowColor='#020b10';ctx.shadowBlur=3
  const alpha=Math.min(1,(distance-10)/35)
  ctx.globalAlpha=alpha
  stampStation(ctx,p.x,p.y,r,'#f3f7f9',progress)
  // Do not obscure the sight with text when the marker crosses it.
  const above=p.y>92&&!(Math.abs(p.x-w/2)<76&&p.y>h*.5&&p.y<h*.5+62)
  const base=p.y+(above?-1:1)*(r+14)
  ctx.globalAlpha=alpha*Math.min(1,(supplyDisplayRange-distance)/20)
  const near=enhanced(s.opt)&&inBox(s.pos,spot,station.hint)
  text(near?(s.supplySite?'已进站':'靠近中心'):'空中补给站',p.x,base,12,near?'#92ffda':'#f0f3f7','center',500)
  text(Math.round(distance)+'米',p.x,base+(above?-15:15),13,'#fff','center',500)
  ctx.restore()
 }
}
