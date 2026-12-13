import * as T from 'three'
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js'
import {vec} from './flight.js'
export const PI=Math.PI
export function mesh(parent,geo,mat,x=0,y=0,z=0){
 const m=new T.Mesh(geo,mat)
 m.position.set(x,y,z);parent.add(m);return m
}
export const solid=c=>new T.MeshBasicMaterial({color:c})
export const paint=(c,s=24)=>new T.MeshPhongMaterial({color:c,specular:0x37454a,shininess:s})
const cube=new T.BoxGeometry()
const tube=new T.CylinderGeometry(1,1,1,12)
const slimTube=new T.CylinderGeometry(1,1,1,8)
const simpleTube=new T.CylinderGeometry(1,1,1,6)
const roundTube=new T.CylinderGeometry(1,1,1,16)
const balls={low:new T.SphereGeometry(1,8,5),auto:new T.SphereGeometry(1,12,8),high:new T.SphereGeometry(1,16,10)}
// Detail belongs to each assembly, never to the shared primitive geometry.
export function airPart(quality){
 const part=new T.Group()
 part.userData.quality=quality
 return part
}
export const sectionsFor=group=>group.userData.quality==='low'?8:group.userData.quality==='high'?16:12
export function box(parent,mat,x,y,z,w,h,d,rz=0,rx=0){
 const m=mesh(parent,cube,mat,x,y,z);m.scale.set(w,h,d);m.rotation.set(rx,0,rz);return m
}
function sphere(parent,mat,x,y,z,w,h,d){
 const m=mesh(parent,balls[parent.userData.quality]||balls.auto,mat,x,y,z);m.scale.set(w,h,d);return m
}
export function rod(parent,mat,start,end,r){
 const a=vec(...start),b=vec(...end)
 const quality=parent.userData.quality
 const geo=quality==='low'?simpleTube:quality==='high'&&r>.22?roundTube:quality==='auto'&&r<.16?slimTube:tube
 const m=mesh(parent,geo,mat,...a.clone().lerp(b,.5).toArray())
 m.quaternion.setFromUnitVectors(vec(0,1,0),b.clone().sub(a).normalize())
 m.scale.set(r,b.distanceTo(a),r);return m
}
// Narrow rectangular rails and window frames, including sloped sections.
export function rail(group,mat,start,end,width,depth=width){
 const a=vec(...start),b=vec(...end),mid=a.clone().lerp(b,.5)
 const bar=box(group,mat,mid.x,mid.y,mid.z,width,depth,a.distanceTo(b))
 bar.quaternion.setFromUnitVectors(vec(0,0,1),b.sub(a).normalize())
 return bar
}
// Batch repeated primitives by material to keep each model cheap to draw.
export function batch(group){
 const sets=new Map(),paints=new Map()
 for(const m of group.children){
  if(!m.isMesh)continue
  m.updateMatrix()
  const g=m.geometry.clone().applyMatrix4(m.matrix)
  g.deleteAttribute('uv')
  let material=m.material
  // Bake airframe paint into vertices. Keep different finishes (glass,
  // navigation lamps, metal) separate without drawing every trim colour.
  if(group.userData.quality&&!material.transparent){
   const key=material.isMeshBasicMaterial?'lamp':material.shininess
   if(!paints.has(key)){
    const mat=material.clone()
    mat.color.set(0xffffff);mat.vertexColors=true
    paints.set(key,mat)
   }
   const colour=material.color,normal=g.attributes.normal
   const rgb=new T.BufferAttribute(new Float32Array(normal.count*3),3)
   for(let i=0;i<normal.count;i++){
    const height=normal.getY(i)
    if(material.shininess>40){
     // The upper facets pick up the colour of the sky.
     const sky=Math.max(0,height)**2
     rgb.setXYZ(i,colour.r+.089*sky,colour.g+.206*sky,colour.b+.25*sky)
    }else{
     const shade=material.isMeshBasicMaterial?1:1+height*.14
     rgb.setXYZ(i,colour.r*shade,colour.g*shade,colour.b*shade)
    }
   }
   g.setAttribute('color',rgb);material=paints.get(key)
  }
  if(!sets.has(material))sets.set(material,[])
  sets.get(material).push(g)
 }
 group.clear()
 for(const [mat,arr] of sets){
  const obj=mesh(group,mergeGeometries(arr),mat)
  obj.castShadow=true;obj.receiveShadow=true
 }
 return group
}
// Rounded, rectangular cross sections along the longitudinal axis.
export function hull(parent,mat,sections,offset=0,power=.78){
 const positions=[],indices=[],n=sectionsFor(parent)
 const shape=x=>Math.sign(x)*Math.pow(Math.abs(x),power)
 for(const [z,y,w,h] of sections){
  for(let i=0;i<n;i++){
   const a=i/n*2*PI+PI/n
   positions.push(offset+shape(Math.sin(a))*w,shape(Math.cos(a))*h+y,z)
  }
 }
 for(let i=1;i<sections.length;i++)for(let j=0;j<n;j++){
  const a=(i-1)*n+j,b=(i-1)*n+(j+1)%n
  indices.push(a,a+n,b,b,a+n,b+n)
 }
 const end=(sections.length-1)*n
 for(let i=1;i<n-1;i++)indices.push(0,i,i+1,end,end+i+1,end+i)
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.Float32BufferAttribute(positions,3));g.setIndex(indices);g.computeVertexNormals()
 return mesh(parent,g,mat)
}
// Swept, translucent blades with contrasting tips. One indexed mesh also
// carries the motion blur, with no canvas texture or extra shadow pass.
export function rotorSweep(parent,radius,count,colour,direction=1){
 const steps=sectionsFor(parent),positions=[],rgba=[],indices=[]
 const ink=new T.Color(0x162739),tip=new T.Color(colour)
 for(let j=0;j<count;j++){
  const root=j*2*PI/count
  for(let i=0;i<=steps;i++){
   const t=i/steps,a=root-direction*t*t*2*PI/count
   const strength=.02+.16*(1-t)**2+.46*Math.max(0,1-t*t*27)
   const start=positions.length/3
   for(const [k,r] of [.12,.935,.935,1].entries()){
    const c=k<2?ink:tip,angle=a-direction*r*r*.085
    positions.push(radius*r*Math.sin(angle),radius*.009*r*r,radius*r*Math.cos(angle))
    rgba.push(c.r,c.g,c.b,strength*(k<2?1:1.48))
   }
   if(i)for(const k of [start,start+2])indices.push(k-4,k-3,k,k-3,k+1,k)
  }
 }
 const geo=new T.BufferGeometry()
 geo.setAttribute('position',new T.Float32BufferAttribute(positions,3))
 geo.setAttribute('color',new T.Float32BufferAttribute(rgba,4));geo.setIndex(indices)
 const mat=new T.MeshBasicMaterial({vertexColors:true,transparent:true,side:T.DoubleSide,depthWrite:false,forceSinglePass:true})
 return mesh(parent,geo,mat)
}
export function aircraft(quality='auto'){
 const group=airPart(quality),frame=airPart(quality),rotor=airPart(quality),tail=airPart(quality)
 const steel=paint(0x465969),graphite=paint(0x1e303c),silver=paint(0x91a9b8),black=paint(0x0b141d)
 const glass=new T.MeshPhongMaterial({color:0x0c354b,specular:0xb7dcff,shininess:48})
 const lime=paint(0xb5ec21),shine=solid(0xdfff52)
 group.add(frame,rotor,tail)
 hull(frame,steel,[[-4,-.42,.08,.09],[-3.65,-.35,.73,.52],[-2.6,-.16,1.1,.99],[-1,.02,1.32,1.27],[.7,.03,1.31,1.35],[1.9,.16,1.03,1.04],[2.7,.25,.55,.59],[3,.26,.08,.12]])
 hull(frame,glass,[[-3.93,-.13,.34,.24],[-3.65,-.09,.74,.45],[-3.32,.04,.95,.62],[-2.41,.23,1.21,.88],[-1.38,.36,1.33,.97],[-.2,.32,1.36,.94],[.11,.3,1.23,.77]])
 hull(frame,graphite,[[-4,-.39,.11,.16],[-3.92,-.4,.43,.29],[-3.63,-.46,.76,.33]])
 box(frame,silver,0,-.33,-4,.32,.21,.08)
 box(frame,shine,0,-.33,-4.05,.22,.127,.036)
 hull(frame,graphite,[[.9,.4,.76,.6],[2.5,.4,.63,.59],[6.5,.78,.27,.28],[8.4,.95,.17,.18],[8.65,.98,.04,.06]])
 hull(frame,lime,[[5.79,.705,.353,.355],[6.18,.75,.317,.335]])
 hull(frame,steel,[[6.8,.78,.03,.09],[7.65,1.23,.12,.62],[8.55,1.74,.135,1.21],[9.05,2.82,.06,.17]])
 box(frame,lime,0,2.58,8.49,.27,.22,.65,0,.03)
 box(frame,graphite,0,.85,6.68,3.73,.105,.68)
 box(frame,black,0,.85,6.45,3.7,.135,.12)
 rail(frame,graphite,[0,-.17,-3.96],[0,.67,-3.34],.084)
 rail(frame,graphite,[0,.67,-3.34],[0,1.11,-2.41],.084)
 rail(frame,graphite,[0,1.11,-2.41],[0,1.32,-1.25],.084)
 // A bright fork and shoulder plates give the smallest frame a readable
 // silhouette even when the tail boom overlaps the cabin.
 box(frame,lime,0,1.03,8.6,.34,.21,.31)
 box(frame,shine,0,.84,8.72,.29,.082,.15)
 box(frame,lime,0,2.38,0,.47,.14,.47)
 for(let d of [-1,1]){
  for(const z of [-1.66,-.18]){
   rail(frame,graphite,[1.34*d,-.07,z],[1.21*d,.94,z+.1],.094)
   rail(frame,graphite,[1.21*d,.94,z+.1],[.61*d,1.246,z+.15],.094)
  }
  rail(frame,lime,[.36*d,-.63,-3.86],[.87*d,-.54,-3.41],.103)
  rail(frame,lime,[.87*d,-.54,-3.41],[1.17*d,-.43,-2.49],.103)
  rail(frame,lime,[1.17*d,-.43,-2.49],[1.36*d,-.31,-.81],.103)
  rod(frame,black,[1.29*d,.01,-1.82],[1.38*d,.01,.7],.052)
  box(frame,graphite,d*1.255,-.33,.07,.22,.56,2.1)
  box(frame,lime,d*1.372,-.32,.07,.024,.14,1.64)
  box(frame,lime,d*1.298,-.25,1.03,.06,.61,.26,0,.33)
  sphere(frame,graphite,.69*d,1.04,.61,.62,.55,1.67)
  rod(frame,silver,[.77*d,1.02,1.22],[.88*d,1.07,2.21],.4)
  rod(frame,black,[.88*d,1.07,2.18],[.89*d,1.08,2.26],.326)
  rail(frame,lime,[1.31*d,.81,.65],[1.1*d,1.34,.65],.093,.25)
  rail(frame,lime,[1.24*d,.25,1.19],[1.01*d,-.19,2.06],.17)
  rail(frame,lime,[1.24*d,.25,1.19],[1.35*d,-.21,.94],.142)
  rail(frame,lime,[1.01*d,-.19,2.06],[.46*d,-.42,2.64],.17)
  box(frame,lime,d*1.4,.87,6.68,.46,.14,.7)
  box(frame,shine,d*1.77,.84,7.01,.29,.086,.067)
  if(quality!=='low'){
   for(let j=0;j<6;j++)box(frame,black,1.27*d,1,.05+.14*j,.115,.31,.064,0,.24)
   rod(frame,steel,[.89*d,1.08,2.26],[.89*d,1.08,2.3],.164)
   rail(frame,silver,[.11*d,1.3,7.74],[.14*d,2.43,8.43],.052)
   box(frame,silver,d*1.38,-.14,.62,.04,.06,.32)
  }
  if(quality==='high'){
   for(let k=0;k<6;k++){
    const a=k*PI/3
    box(frame,steel,.89*d+.22*Math.cos(a),1.08+.22*Math.sin(a),2.28,.19,.036,.02,a+.42)
   }
   rail(frame,black,[.6*d,-.79,1.38],[.49*d,-.65,2.04],.066)
   rail(frame,black,[.49*d,-.65,2.04],[.41*d,-.49,2.52],.08)
  }
  for(let z of [-1.57,1.28])rod(frame,graphite,[.82*d,-.63,z],[1.59*d,-1.68,z+.15],.09)
  rod(frame,black,[1.59*d,-1.68,-2.29],[1.59*d,-1.68,2.15],.1)
  rod(frame,graphite,[1.59*d,-1.68,-2.29],[1.59*d,-1.44,-2.84],.093)
  box(frame,lime,d*1.59,-1.68,1.78,.215,.209,.51)
  box(frame,lime,1.84*d,.85,6.68,.16,.155,.68)
  sphere(frame,solid(d>0?0x49ffd8:0xff5433),1.86*d,.87,6.8,.072,.08,.09)
 }
 rod(frame,graphite,[0,1.05,0],[0,2.32,0],.19)
 for(let y of [1.61,1.91,2.24])rod(frame,silver,[0,y,0],[0,y+.09,0],.39)
 for(let i=0;i<4;i++){
  const a=i*PI/2,x=Math.sin(a),z=Math.cos(a)
  rod(frame,steel,[x*.6,1.2,z*.6],[x*.21,1.99,z*.21],.048)
  rod(rotor,black,[0,0,0],[x*1.15,0,z*1.15],.072)
  box(rotor,graphite,x*.82,.01,z*.82,.17,.083,1).rotation.y=a
 }
 batch(rotor);rotorSweep(rotor,7.25,4,0xcfff54)
 rotor.position.y=2.34
 tail.position.set(.27,1.15,8.29)
 rod(frame,silver,[-.25,1.15,8.29],[.36,1.15,8.29],.126)
 for(let i=0;i<4;i++){
  const a=i*PI/2
  box(tail,black,.02,Math.sin(a)*.61,Math.cos(a)*.61,.05,.145,1.12,0,-a)
  box(tail,lime,.02,Math.sin(a)*1.06,Math.cos(a)*1.06,.059,.152,.13,0,-a)
 }
 batch(tail)
 if(quality!=='low')rotorSweep(tail,1.14,4,0xcfff54,-1).rotation.z=PI/2
 const beacon=sphere(group,solid(0xff4231),0,2.99,8.77,.084,.066,.07)
 batch(frame)
 return {group,rotor,tail,beacon}
}
export function truck(){
 const m=new T.Group()
 const shell=paint(0x46525c),cab=paint(0x27323d),wheel=paint(0x10171b),red=paint(0xff5422),white=solid(0xffe6a2)
 box(m,wheel,0,-.95,0,3.7,1,10.5)
 box(m,shell,0,.15,0,4.86,1.75,11.3)
 box(m,red,0,1.35,3.45,4.67,2,3.8)
 box(m,cab,0,1.59,4,4.8,1,2.9)
 box(m,shell,0,2.25,3.45,4.99,.43,4.1)
 box(m,red,0,1.4,-2,4.55,1.65,6.3)
 for(let x of [-1,1]){
  for(let z of [-3.94,-1.46,1.25,4]){
   rod(m,wheel,[x*1.92,-1.19,z],[x*2.61,-1.19,z],1.19)
   rod(m,shell,[x*2.56,-1.19,z],[x*2.68,-1.19,z],.64)
  }
  box(m,white,x*1.71,.25,5.7,.93,.36,.2)
  box(m,red,x*2.5,.49,0,.2,.3,10.6)
  box(m,cab,x*1.76,2.25,-2,.37,.14,6)
 }
 for(let z of [-4.5,-.4,3.5])box(m,white,0,2.52,z,3.61,.1,.51)
 return batch(m)
}
