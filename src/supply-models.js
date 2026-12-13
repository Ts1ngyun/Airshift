import * as T from 'three'
import {supplySites,supplyRadius} from './supply.js'

// The ring is a visual guide. Keep its entire interior clear so a pilot
// crossing the centre never flies through a billboard or an opaque floor.
function ringGeometry(){
 const vertices=[],colours=[]
 const mint=0x4dffbb,white=0xe6fff2,dark=0x064239
 const rgb=new T.Color()
 const quad=(a,b,c,d,color,alpha=1)=>{
  rgb.setHex(color)
  for(const v of [a,b,c,a,c,d]){
   vertices.push(...v)
   colours.push(rgb.r,rgb.g,rgb.b,alpha)
  }
 }
 const r=supplyRadius,tau=Math.PI*2
 const at=(a,radius,y)=>[Math.sin(a)*radius,y,Math.cos(a)*radius]
 // Split the circumference into sectors with interrupted strips of light.
 for(let i=0;i<72;i++){
  const a=i*tau/72,b=a+(i%6===5?.7:1)*tau/72
  const band=(r0,y0,r1,y1,color,alpha)=>quad(at(a,r0,y0),at(b,r0,y0),at(b,r1,y1),at(a,r1,y1),color,alpha)
  band(r,-1.8,r,1.8,dark,.73)
  band(r+.06,-.6,r+.06,.6,i%6===0?white:mint)
  band(r,1.8,r-2.4,1.8,mint,.87)
  if(i%3===0)band(r-4,0,r-9,0,white,.94)
 }
 // Floating chevrons and white crosses landmark the ring from four sides.
 for(let i=0;i<4;i++){
  const a=i*tau/4,s=Math.sin(a),c=Math.cos(a)
  const v=(x,y,z=0)=>[s*(r+z)+c*x,y,c*(r+z)-s*x]
  const bar=(x,y,w,h,z,color,alpha)=>quad(v(x,y,z),v(x+w,y,z),v(x+w,y+h,z),v(x,y+h,z),color,alpha)
  for(const side of [-1,1]){
   const l=side*10
   quad(v(0,5),v(l,10),v(l,13),v(0,8),mint)
   quad(v(0,-5),v(l,-10),v(l,-13),v(0,-8),mint,.65)
   bar(side*12-1,-10,2,20,0,mint,.86)
  }
  quad(v(0,11),v(14,25),v(0,39),v(-14,25),mint)
  quad(v(0,13),v(12,25),v(0,37),v(-12,25),dark)
  bar(-2,17,4,16,.1,white)
  bar(-8,23,16,4,.1,white)
 }
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.Float32BufferAttribute(vertices,3))
 g.setAttribute('color',new T.Float32BufferAttribute(colours,4))
 return g
}

export function makeSupplyModels(scene){
 const material=new T.MeshBasicMaterial({
  vertexColors:true,side:T.DoubleSide,transparent:true,depthWrite:false,forceSinglePass:true
 })
 const rings=new T.InstancedMesh(ringGeometry(),material,supplySites.length)
 rings.name='Airshift supply zones'
 const transform=new T.Matrix4(),tint=new T.Color()
 for(const [i,site] of supplySites.entries()){
  rings.setMatrixAt(i,transform.makeTranslation(site.x,site.y,site.z))
  rings.setColorAt(i,tint.setScalar(1))
 }
 rings.instanceColor.setUsage(T.DynamicDrawUsage)
 scene.add(rings)
 return {tick(s){
  const pulse=.5+.5*Math.sin(s.time*3.5)
  for(const [i,site] of supplySites.entries()){
   if(s.supplySite===site){
    if(s.supplyReady&&s.supplyPause>0)tint.setRGB(3.2,.64,.24)
    else tint.setScalar(s.supplyReady?2.1+.7*pulse:1.35)
   }else tint.setScalar(.8+.32*pulse)
   rings.setColorAt(i,tint)
  }
  rings.instanceColor.needsUpdate=true
 }}
}
