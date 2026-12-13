import * as T from 'three'
import {incomingModels,playerModels} from './projectile-models.js'

const {low,banked,float}=incomingModels
const {jetRadar,wire,airMissile,ground}=playerModels
export function flightEffect(style){
 if(style===low||style===banked||style===jetRadar)return 'smoke'
 if(style===float||style===wire)return 'fire'
 if(style===ground||style===airMissile||arrivals.has(style))return 'point'
 return 'plain'
}
const arrivals=new Set(Object.values(incomingModels))

// One tiny, depth-tested point. The alpha falls off before the edge so it
// stays gold on bright clouds as well as on dark terrain.
function glint(){
 const n=64,pixels=new Uint8Array(n*n*4)
 for(let j=0;j<n;j++)for(let i=0;i<n;i++){
  const x=(i+.5)*2/n-1,y=(j+.5)*2/n-1,r=Math.hypot(x,y)
  const cross=Math.exp(-Math.min(x*x,y*y)*610)*Math.max(0,1-r)**1.65
  const core=Math.exp(-r*r*55),haze=.43*Math.exp(-r*r*7)
  const at=(j*n+i)*4
  pixels[at]=255;pixels[at+1]=Math.floor(147+108*Math.exp(-r*r*9))
  pixels[at+2]=Math.floor(171*core)
  pixels[at+3]=255*Math.min(1,haze+core*1.4+cross)
 }
 const map=new T.DataTexture(pixels,n,n)
 map.colorSpace=T.SRGBColorSpace;map.magFilter=map.minFilter=T.LinearFilter;map.needsUpdate=true
 return new T.SpriteMaterial({map,depthWrite:false,rotation:.24,transparent:true,fog:false})
}

// Tapered tongues of colour, drawn in model space. No sprite or point
// light is used on the flame, so it disappears naturally behind the body.
function makeFlame(){
 const pos=[],rgba=[],index=[]
 const slices=9
 for(const [dx,dz,length,radius] of [[0,0,1,.085],[.059,.032,.61,.047],[-.045,-.046,.73,.054]]){
  const start=pos.length/3
  const rows=[[0,.42,0xffe6a0,.96],[.2,1,0xffbe42,.93],[.55,.59,0xff5a14,.8],[1,0,0xbf3310,0]]
  rows.forEach(([t,r,paint,a],j)=>{
   const c=new T.Color(paint)
   for(let k=0;k<slices;k++){
    const ang=Math.PI*2*k/slices
    pos.push(dx*t+radius*r*Math.cos(ang),-t*length,dz*t+radius*r*Math.sin(ang))
    rgba.push(c.r,c.g,c.b,a)
    if(j){
     const lo=start+j*slices+k,hi=start+j*slices+(k+1)%slices
     index.push(lo-slices,hi-slices,lo,lo,hi-slices,hi)
    }
   }
  })
 }
 const geo=new T.BufferGeometry()
 geo.setAttribute('position',new T.Float32BufferAttribute(pos,3))
 geo.setAttribute('color',new T.Float32BufferAttribute(rgba,4));geo.setIndex(index)
 const material=new T.MeshBasicMaterial({transparent:true,vertexColors:true,depthWrite:false,side:T.DoubleSide,forceSinglePass:true})
 return new T.Mesh(geo,material)
}
export function flightEffects(scene){
 const points=[],flames=[],toward=new T.Vector3()
 let count=0,hot=0,pointMat,flame
 function add(o,group,name){
  o.name=name
  group.push(o);scene.add(o)
  return o
 }
 return {
  paint(kind,model,cam,time){
   const size=model.scale.y
   if(kind==='point'){
    const mark=points[count]||add(new T.Sprite(pointMat??=glint()),points,'AIRSHIFT • gold')
    count++
    const distance=toward.subVectors(cam,model.position).length()
    // A small offset avoids burying the marker inside the curved front.
    mark.position.copy(model.position).addScaledVector(toward.normalize(),size*.031)
    mark.scale.setScalar(Math.min(size*.94,distance*.049)*(1+.055*Math.sin(time*23)))
    mark.visible=true
   }else if(kind==='fire'){
    const obj=flames[hot]||add((flame??=makeFlame()).clone(),flames,'AIRSHIFT • flame')
    hot++
    obj.quaternion.copy(model.quaternion)
    obj.position.set(0,-size,0).applyQuaternion(obj.quaternion).add(model.position)
    const scale=.48+.075*Math.sin(46*time)+.039*Math.sin(77*time)
    obj.scale.set(size,size*scale,size)
    obj.rotateY(time*8)
    obj.visible=true
   }
  },
  finish(){
   for(let i=count;i<points.length;i++)points[i].visible=false
   for(let i=hot;i<flames.length;i++)flames[i].visible=false
   count=hot=0
  }
 }
}
