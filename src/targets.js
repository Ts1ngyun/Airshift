import * as T from 'three'
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js'
import {box,mesh,paint,rail,rod} from './models.js'

// Front is +Z. Every axle uses the same contact plane as the road markers.
const road=4.1-6.45
const rubber=paint(0x111b23),trim=paint(0x344555),rim=paint(0x9fb5c0)
const glass=paint(0x10364b),white=paint(0xf2f9ed),red=paint(0xff4d32)
const blue=paint(0x2166ae),ice=paint(0x55deff),clay=paint(0xae7548),gold=paint(0xffb036)
const sage=paint(0x697861),moss=paint(0x455445),sand=paint(0xc7a16b)
const cobalt=paint(0x485767),ember=paint(0xf27d33),teal=paint(0x138680),mint=paint(0x7bdac9)

// Flat-sided sections from rear to front: z, bottom, top, lower and upper half-width.
function body(parent,material,sections){
 const vertices=[],indices=[]
 const face=(...points)=>{
  const i=vertices.length/3
  for(const p of points)vertices.push(...p)
  indices.push(i,i+1,i+2,i,i+2,i+3)
 }
 let previous
 for(const [z,b,t,w,v=w] of sections){
  const corners=[[-w,b,z],[w,b,z],[v,t,z],[-v,t,z]]
  if(previous){
   for(let i=0;i<4;i++){
    const j=(i+1)%4
    face(previous[i],previous[j],corners[j],corners[i])
   }
  }else face(...corners.slice().reverse())
  previous=corners
 }
 face(...previous)
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.Float32BufferAttribute(vertices,3))
 g.setIndex(indices);g.computeVertexNormals()
 return mesh(parent,g,material)
}

// A prototype and its clones share one opaque, vertex-coloured mesh.
function finish(group){
 const parts=group.children.map(m=>{
  m.updateMatrix()
  const g=m.geometry.clone().applyMatrix4(m.matrix)
  g.deleteAttribute('uv')
  const rgb=new Float32Array(g.attributes.position.count*3)
  for(let i=0;i<rgb.length;i+=3)m.material.color.toArray(rgb,i)
  g.setAttribute('color',new T.BufferAttribute(rgb,3))
  return g
 })
 group.clear()
 const mat=paint(0xffffff,22)
 mat.vertexColors=true
 const chassis=mesh(group,mergeGeometries(parts),mat)
 chassis.castShadow=chassis.receiveShadow=true
 return group
}
// Evenly spaced facets include the bottom of every tyre at all detail levels.
const tyres={
 low:new T.CylinderGeometry(1,1,1,8),
 auto:new T.CylinderGeometry(1,1,1,12),
 high:new T.CylinderGeometry(1,1,1,16)
}
function wheels(m,axles,r,inner,outer,accent){
 const {quality}=m.userData,y=road+r
 for(const z of axles)box(m,trim,0,y,z,inner*2+.35,.29,.34)
 for(const d of [-1,1])for(const z of axles){
  const disc=(mat,x,width,radius)=>{
   const part=mesh(m,tyres[quality],mat,d*x,y,z)
   part.scale.set(radius,width,radius)
   part.rotation.z=Math.PI/2
  }
  disc(rubber,(inner+outer)/2,outer-inner,r)
  disc(accent,outer,.08,r*.57)
  disc(trim,outer+.065,.08,r*.36)
  if(quality==='high'){
   disc(rim,outer+.1,.04,r*.18)
   for(let j=0;j<6;j++){
    const a=j*Math.PI/3
    box(m,rubber,d*(outer+.048),y+.46*r*Math.cos(a),z+.46*r*Math.sin(a),.024,.09,.17,0,a)
   }
  }
 }
}
function chevron(m,mat,y,z,w){
 for(const d of [-1,1])
  box(m,mat,d*w*.49,y,z,.29,.045,w*1.13).rotation.y=-d*1.08
}

// Default: enclosed four-door utility vehicle with a spare on the rear gate.
function standard(m,high){
 wheels(m,[-3.47,3.48],1.16,1.68,2.54,rim)
 body(m,trim,[[-5.06,-.85,.16,1.67,2.04],[-3.8,-1.31,.16,1.78,2.1],
  [4.02,-1.31,.16,1.78,2.1],[5.32,-.58,.14,1.91,2.11]])
 body(m,sage,[[-5,-.25,.85,2,2.08],[-4.52,-.3,1.02,2.1,2.15],
  [2.46,-.3,1.02,2.1,2.15],[5.26,-.22,.65,2.01,1.96]])
 body(m,glass,[[-4.78,.94,1.03,2.1,2.04],[-3.86,.95,2.19,2.1,1.8],
  [1.45,.95,2.19,2.1,1.8],[2.76,.92,.99,2.06,2.01]])
 box(m,moss,0,2.2,-1.19,3.85,.16,5.58)
 box(m,red,0,2.3,-1.14,2.81,.08,3.1)
 chevron(m,white,2.36,-.6,1.09)
 box(m,rubber,0,-.51,5.49,4.72,.56,.48)
 box(m,rubber,0,-.53,-5.06,4.72,.53,.45)
 box(m,rubber,0,.2,5.29,2.23,.78,.13)
 rod(m,rubber,[0,.49,-4.92],[0,.49,-5.68],1.07)
 rod(m,rim,[0,.49,-5.66],[0,.49,-5.74],.52)
 for(const d of [-1,1]){
  for(const z of [-3.47,3.48]){
   box(m,moss,2.36*d,.19,z,.64,.34,2.58)
   for(const f of [-1,1])box(m,moss,2.36*d,-.11,z+f*1.46,.64,.25,.81,0,f*.94)
  }
  box(m,trim,2.27*d,-.85,0,.64,.24,4.12)
  box(m,white,1.57*d,.29,5.29,.73,.37,.15)
  box(m,red,1.69*d,.36,-5.01,.38,.67,.13)
  rail(m,sage,[2.07*d,.97,2.75],[1.81*d,2.23,1.46],.19)
  rail(m,sage,[2.07*d,.97,-4.76],[1.81*d,2.23,-3.86],.29)
  for(const z of [-2.45,-.28])rail(m,moss,[2.12*d,.99,z],[1.82*d,2.23,z],.16)
  rail(m,trim,[1.65*d,2.44,-3.88],[1.65*d,2.44,1.48],.14)
  for(const z of [-3.62,1.21])box(m,trim,1.65*d,2.34,z,.14,.22,.25)
  if(high){
   for(const z of [-1.38,.86]){
    box(m,moss,2.14*d,.39,z,.13,1.2,2.1)
    box(m,sage,2.19*d,.4,z,.06,.97,1.96)
    box(m,rubber,2.24*d,.75,z-.65,.065,.12,.38)
   }
   box(m,trim,2.26*d,1.29,1.8,.58,.1,.1)
   box(m,rubber,2.54*d,1.45,1.8,.26,.44,.28)
   rail(m,moss,[1.36*d,1.04,2.87],[1.36*d,.73,5.08],.22,.07)
  }
 }
 if(high){
  for(const z of [-3.67,1.26])box(m,trim,0,2.45,z,3.32,.13,.15)
  for(let i=-3;i<=3;i++)box(m,rim,i*.29,.2,5.38,.083,.62,.06)
  for(let i=-2;i<=2;i++)box(m,moss,0,.88+i*.029,3.8-i*.22,1.58,.07,.095,0,.13)
  rod(m,trim,[0,.49,-5.73],[0,.49,-5.76],.29)
 }
}

// LightMiddle: a short, open-sided twin-seat car with a swept frame.
function runner(m,high){
 wheels(m,[-2.74,2.72],1.12,1.57,2.37,ice)
 body(m,trim,[[-4.16,-.99,-.31,1.12,1.32],[-2.2,-1.39,-.46,1.29,1.63],
  [1.98,-1.39,-.46,1.29,1.63],[4.16,-.87,-.55,1.09,1.39]])
 body(m,blue,[[1.18,-.88,.15,1.55,1.46],[2.23,-.95,.04,1.54,1.53],[4.17,-.92,-.39,1.45,1.39]])
 body(m,blue,[[-4.15,-.95,-.11,1.3,1.43],[-1.49,-.89,.16,1.55,1.54]])
 rail(m,glass,[0,.03,1.89],[0,.98,.69],2.79,.13)
 box(m,blue,0,1.05,-.23,3.02,.17,2.04)
 chevron(m,white,1.16,-.24,1.17)
 box(m,rubber,0,-.86,4.17,3.48,.3,.35)
 box(m,trim,0,-.71,-4.14,3.43,.4,.33)
 for(const d of [-1,1]){
  box(m,rubber,.74*d,-.24,-.34,1.02,.44,1.35)
  box(m,rubber,.74*d,.05,-.89,1.04,1.07,.28,0,-.2)
  box(m,trim,.74*d,.65,-1.03,.64,.36,.29)
  box(m,blue,1.59*d,-.68,0,.24,.56,3.64)
  rail(m,ice,[1.62*d,-.44,1.89],[1.38*d,1.06,.72],.17)
  rail(m,ice,[1.6*d,-.42,-1.42],[1.38*d,1.06,-1.11],.16)
  rail(m,ice,[1.36*d,1.06,-1.12],[1.4*d,-.05,-3.73],.14)
  rail(m,ice,[1.78*d,-.97,1.81],[1.78*d,-.97,-1.71],.14)
  for(const z of [-2.74,2.72]){
   box(m,blue,1.94*d,.07,z,1.12,.18,1.69)
   box(m,ice,2.39*d,.17,z,.2,.056,1.68)
  }
  box(m,white,1.02*d,-.56,4.19,.7,.19,.08)
  box(m,red,1.12*d,-.41,-4.16,.58,.21,.08)
  if(high){
   rail(m,trim,[1.67*d,-.5,-1.5],[1.67*d,-.15,1.58],.115)
   rail(m,ice,[1.65*d,-.45,1.43],[1.65*d,-.95,-1.36],.12)
   rail(m,ice,[1.15*d,.03,2.48],[.52*d,-.28,3.94],.16,.06)
   for(const z of [-2.74,2.72]){
    for(const f of [-1,1])box(m,blue,2.04*d,-.13,z+f*1.12,.92,.16,.72,0,f*.65)
   }
   box(m,white,.74*d,.14,-.72,.19,.87,.045,0,-.2)
  }
 }
 for(let j=0;j<(high?7:3);j++){
  const z=-2.04-j*(high?.26:.61)
  box(m,trim,0,.35+z*.102,z,1.94,.11,.15,0,-.1)
 }
}

// Middle: a single faceted eight-wheel hull, raised roof panels and rear doors.
function hauler(m,high){
 wheels(m,[-3.9,-1.3,1.3,3.9],1.18,1.85,2.8,clay)
 body(m,trim,[[-5.71,-.62,.47,1.85,2.46],[-4.98,-1.13,.49,1.84,2.57],
  [4.22,-1.13,.44,1.84,2.56],[5.91,.08,.42,2.14,2.52]])
 body(m,sand,[[-5.83,.16,1.68,2.58,2.29],[-5.14,.16,2.36,2.79,2.01],
  [1.32,.16,2.36,2.79,2.01],[2.81,.16,1.55,2.79,2.21],[5.89,.18,.43,2.53,2.37]])
 rail(m,glass,[0,2.33,1.51],[0,1.73,2.64],3.98,.15)
 rail(m,clay,[0,2.39,1.43],[0,1.66,2.81],.19,.21)
 box(m,clay,0,2.41,-2.16,3.82,.16,5.69)
 box(m,trim,0,2.52,-3.28,3.23,.13,2.11)
 box(m,gold,0,2.59,-3.28,2.98,.09,1.88)
 chevron(m,trim,2.66,-3.33,1.17)
 for(const d of [-1,1]){
  box(m,trim,.92*d,2.6,-.48,1.62,.27,2.07)
  box(m,sand,.92*d,2.79,-.48,1.46,.13,1.88)
  box(m,clay,2.64*d,.24,-.14,.55,.26,10.83)
  for(const z of [-3.9,-1.3,1.3]){
   box(m,clay,2.52*d,1.07,z,.17,1.44,2.41,.34*d)
   box(m,sand,2.61*d,1.1,z,.1,1.09,2.14,.34*d)
  }
  box(m,trim,1.05*d,.71,-5.84,2.02,1.96,.1)
  box(m,clay,1.05*d,.71,-5.9,1.81,1.78,.07)
  box(m,red,2.25*d,.87,-5.85,.25,.54,.09)
  box(m,trim,1.94*d,.69,5.19,.92,.33,.63,0,.31)
  box(m,white,1.94*d,.73,5.51,.71,.23,.09)
  if(high){
   box(m,trim,.91*d,2.89,.12,.62,.105,.1)
   for(const z of [-3.9,-1.3,1.3]){
    box(m,trim,2.33*d,1.85,z,.12,.26,1.48,.34*d)
    box(m,glass,2.41*d,1.86,z,.055,.16,1.32,.34*d)
    box(m,clay,2.75*d,.71,z,.09,.15,.55,.34*d)
   }
   rail(m,gold,[1.36*d,1.51,3.09],[1.36*d,.76,5.19],.17,.07)
   box(m,rim,.34*d,.8,-5.97,.1,.41,.07)
   for(const y of [.19,1.32])box(m,rubber,1.94*d,y,-5.97,.28,.16,.09)
  }
 }
 if(high)for(let i=-3;i<=3;i++)box(m,trim,i*.26,1.02,4.44,.13,.08,1.79,0,.35)
}

// The two tracked designs have a continuous contact strip on either side.
// Their flat wheel faces sit inside the dark silhouette of the tread.
function tracks(m,high,light){
 const end=light?4.82:6.08,outer=light?2.71:3.22,width=light?1.12:1.42
 const n=light?5:6,r=light?.64:.72,span=end-1.73
 const face=new T.CircleGeometry(1,{low:8,auto:12,high:16}[m.userData.quality])
 for(const d of [-1,1]){
  const x=d*(outer-width/2)
  body(m,rubber,[[-end,-1.1,-.68,width/2],[-end+.68,-1.91,-.39,width/2],
   [-end+1.5,road,-.28,width/2],[end-1.5,road,-.28,width/2],
   [end-.68,-1.91,-.39,width/2],[end,-1.1,-.68,width/2]]).position.x=x
  const disc=(mat,z,y,radius,offset)=>{
   const o=mesh(m,face,mat,d*(outer+offset),y,z)
   o.rotation.y=d*Math.PI/2;o.scale.set(radius,radius,1)
  }
  for(let i=0;i<n;i++){
   const z=(i*2/(n-1)-1)*span,y=road+r+.24
   disc(light?teal:cobalt,z,y,r,.016)
   disc(rubber,z,y,r*.72,.038)
   disc(light?mint:ember,z,y,r*.36,.06)
   if(high)disc(trim,z,y,r*.16,.08)
  }
  for(const side of [-1,1]){
   disc(trim,side*(end-.72),-1.09,.39,.02)
   disc(rim,side*(end-.72),-1.09,.16,.046)
   if(high)for(let i=0;i<4;i++){
    box(m,trim,x,-1.14-i*.18,side*(end-.08-i*.15),width+.04,.09,.18,0,side*.82)
   }
  }
  if(high)for(let i=0;i<2*n+2;i++){
   const z=(i*2/(2*n+1)-1)*(end-1.58)
   box(m,trim,x,road+.12,z,width+.05,.13,.41)
  }
 }
}

// Broad graphite hull with stepped shoulders and a burnt-orange roof band.
function tank(m,high){
 tracks(m,high,false)
 body(m,trim,[[-6.06,-.51,.31,2.17,2.94],[-4.24,-1.35,.66,1.98,3.03],
  [4.06,-1.35,.66,1.98,3.03],[6.16,-.48,.22,2.25,2.85]])
 body(m,cobalt,[[-6.06,.18,.56,2.92,2.56],[-4.81,.19,1.04,3.1,2.54],
  [2.89,.19,1.04,3.1,2.54],[6.15,.09,.31,2.85,2.64]])
 body(m,trim,[[-3.7,1,1.28,2.05,1.92],[-2.76,1,2.29,2.36,1.74],
  [.72,1,2.29,2.36,1.74],[2.61,1,1.28,1.91,1.86]])
 rail(m,glass,[0,2.24,.91],[0,1.59,2.14],3.57,.17)
 box(m,ember,0,2.31,-1.04,3.32,.14,3.29)
 chevron(m,white,2.41,-1.04,1.32)
 for(const d of [-1,1]){
  box(m,trim,2.74*d,-.13,0,1.27,.56,11.49)
  for(let j=-2;j<=2;j++){
   box(m,j===-2?ember:cobalt,3.02*d,.08,j*2.15,.73,.94,2.03)
   if(high)box(m,trim,3.39*d,.31,j*2.15,.049,.13,1.47)
  }
  rail(m,ember,[1.83*d,1.05,3.03],[1.83*d,.36,6.12],.52,.08)
  box(m,white,2.39*d,.13,6.17,.65,.22,.12)
  box(m,red,2.31*d,.07,-6.08,.75,.24,.14)
  if(high){
   rail(m,rim,[d*.92,2.27,.84],[d*.92,1.56,2.21],.09)
   for(const z of [-2.22,-.39])box(m,cobalt,2.12*d,1.58,z,.23,1.13,1.52,.44*d)
   for(let i=0;i<5;i++)box(m,rubber,1.22*d,1.07,-4.62+i*.21,1.7,.09,.109)
   for(let i=0;i<5;i++)box(m,trim,.66*d,.77+i*.057,4.37-i*.25,1.14,.09,.127,0,.22)
  }
 }
}

// A shorter sea-green wedge with a raised glass cabin and split white trim.
function lightTank(m,high){
 tracks(m,high,true)
 body(m,trim,[[-4.87,-.44,.08,1.99,2.64],[-3.17,-1.34,.49,1.72,2.73],
  [3.24,-1.34,.42,1.72,2.68],[4.89,-.39,.02,2.05,2.49]])
 body(m,teal,[[-4.87,-.23,.44,2.25,2.16],[-3.75,-.28,.85,2.58,2.03],
  [2.16,-.28,.85,2.58,2.03],[4.89,-.27,.09,2.48,2.21]])
 body(m,glass,[[-2.13,.8,.95,1.51],[-1.37,.8,1.69,1.94,1.34],
  [1.27,.8,1.69,1.94,1.34],[2.83,.58,.69,1.78,1.69]])
 box(m,mint,0,1.7,-.06,2.82,.15,2.8)
 chevron(m,trim,1.8,-.07,1.08)
 for(const d of [-1,1]){
  box(m,teal,2.23*d,-.16,0,1.17,.39,8.68)
  box(m,mint,2.59*d,.03,-1.21,.51,.44,5.52)
  box(m,white,2.59*d,.03,2.04,.51,.44,.67)
  rail(m,white,[.69*d,.76,2.72],[.69*d,.13,4.87],.32,.09)
  box(m,white,1.91*d,-.14,4.91,.78,.21,.09)
  box(m,red,1.89*d,.09,-4.88,.66,.16,.09)
  rail(m,teal,[1.39*d,1.72,1.33],[1.73*d,.69,2.81],.13)
  if(high){
   rail(m,mint,[1.39*d,1.73,-.32],[1.96*d,.81,-.32],.13)
   rail(m,trim,[1.97*d,.87,-3.75],[2.04*d,.87,2.01],.1)
   for(let i=0;i<5;i++)box(m,trim,d*.95,.88,-3.55+i*.26,1.36,.08,.15)
   for(let i=0;i<3;i++)box(m,teal,d*2.86,.03,-3.09+i*.46,.045,.45,.16,0,-.38)
  }
 }
}

// A double-sided scoring board tipped back towards the overhead camera.
function dummy(){
 const m=new T.Group(),yellow=paint(0xffdc29)
 const profile=[[-1.18,.93],[-.62,1.21],[.67,1.42],[1.16,.96],
  [1.21,.48],[2.08,.48],[2.29,.31]]
 // The section helper builds along Z. Stand the plate upright first.
 body(m,rubber,profile.map(([h,w])=>[h,-.18,.18,w])).rotation.x=-Math.PI/2
 body(m,yellow,profile.map(([h,w])=>[h*.94,-.2,.2,w-.095])).rotation.x=-Math.PI/2
 for(const d of [-1,1]){
  const disc=(r,z,mat)=>rod(m,mat,[0,.03,d*(z-.04)],[0,.03,d*z],r)
  disc(.85,.23,rubber);disc(.69,.26,white);disc(.5,.29,rubber);disc(.29,.32,yellow)
 }
 const tilt=new T.Quaternion().setFromAxisAngle(new T.Vector3(1,0,0),-.51)
 for(const part of m.children){
  part.position.applyQuaternion(tilt)
  part.quaternion.premultiply(tilt)
 }
 rod(m,trim,[0,road+.28,0],[0,-.85,.5],.24)
 rod(m,rubber,[0,road,0],[0,road+.32,0],1.79)
 rod(m,yellow,[0,road+.31,0],[0,road+.41,0],1.63)
 rod(m,trim,[0,road+.4,0],[0,road+.47,0],1.26)
 return finish(m)
}
const vehicles={standard,runner,hauler,tank,lightTank}
export function makeTarget(kind,quality='low'){
 if(kind==='dummy')return dummy()
 if(!Object.hasOwn(vehicles,kind))return null
 const m=new T.Group()
 m.userData.quality=Object.hasOwn(tyres,quality)?quality:'low'
 vehicles[kind](m,quality==='high')
 return finish(m)
}
