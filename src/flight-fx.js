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

// These scale factors only change the artwork. The white smoke cards
// and the wire flame never pick up a shared amber sprite.
const silhouette=new Map([
 [incomingModels.drift,[.92,.74,.77]],[incomingModels.pair,[.84,1,.98]],
 [incomingModels.rush,[1.06,.46,.62]],[incomingModels.loft,[.81,.67,.92]],
 [incomingModels.chase,[.78,.76,.8]],[incomingModels.drop,[.72,.35,.46]]
])
export function trailProfile(style){return silhouette.get(style)??[1,1,1]}

// The pale centre and saturated amber edge stay distinct against both
// clouds and dark rock. Use normal alpha so the halo survives a bright sky.
function glint(){
 const n=96,pixels=new Uint8Array(n*n*4)
 for(let j=0;j<n;j++)for(let i=0;i<n;i++){
  const x=(i+.5)*2/n-1,y=(j+.5)*2/n-1,r=Math.hypot(x,y)
  const streak=Math.exp(-Math.min(x*x*1.9,y*y)*620)*Math.max(0,1-r)**1.5
  const core=1-T.MathUtils.smoothstep(r,.058,.16)
  const gold=1-T.MathUtils.smoothstep(r,.16,.31)
  const at=(j*n+i)*4
  pixels[at]=255
  pixels[at+1]=Math.round(121+96*gold+38*core)
  pixels[at+2]=Math.round(24*gold+218*core)
  pixels[at+3]=Math.round(255*Math.min(1,gold+.69*Math.exp(-r*r*6.6)+streak*1.18))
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
// Animated ribbon for the player's cursor-following visual. Its position
// is the model's actual tail and it uses the scene depth buffer.
function makePlume(){
 const material=new T.ShaderMaterial({
  transparent:true,depthWrite:false,side:T.DoubleSide,forceSinglePass:true,
  uniforms:{clock:{value:0}},
  vertexShader:`
   varying vec2 tex;
   void main(){
    tex=uv;
    vec4 p=modelViewMatrix*vec4(0.,0.,0.,1.);
    vec2 scale=vec2(length(modelViewMatrix[0].xyz),length(modelViewMatrix[1].xyz));
    vec2 xy=position.xy*scale;
    xy.y-=.12*xy.x;
    p.xy+=xy;
    gl_Position=projectionMatrix*p;
   }`,
  fragmentShader:`
   uniform float clock;
   varying vec2 tex;
   void main(){
    float x=tex.x*2.-1.,t=clock*23.;
    float u=abs(x),side=sign(x),phase=t+side*2.1;
    float z=tex.y-.5+.045*sin(phase*.63+x*8.)+.021*cos(t+x*18.);
    float wake=sin((u-.05)*3.3);
    float grain=sin(43.*z+phase+u*13.)*.55+sin(102.*z-24.*u+phase*1.52)*.26;
    float tail=u+grain*.122*u;
    float taper=smoothstep(.0,.55,u)*(1.-smoothstep(.54,1.,tail));
    float width=.057+.243*taper+.032*wake+.025*u*sin(u*23.-phase);
    float band=abs(z)+.055*u*grain;
    float inner=(1.-smoothstep(width*.38,width*.89,band))*(1.-smoothstep(.35,.83,tail));
    float body=(1.-smoothstep(width*.72,width+.024,band))*(1.-smoothstep(.66,1.,tail));
    vec3 col=mix(vec3(1.,.28,.055),vec3(1.,.65,.14),body);
    col=mix(col,vec3(1.,.998,.872),inner);
    float opacity=clamp(body*1.4+.2*inner,.0,1.)*(1.-smoothstep(.83,1.,u));
    gl_FragColor=vec4(col,opacity);
   }`
 })
 const plume=new T.Mesh(new T.PlaneGeometry(),material)
 plume.frustumCulled=false
 return plume
}
export function flightEffects(scene){
 const points=[],flames=[],plumes=[],toward=new T.Vector3()
 let count=0,hot=0,lit=0,pointMat,flame
 function add(o,group,name){
  o.name=name
  group.push(o);scene.add(o)
  return o
 }
 return {
  paint(kind,model,cam,time,localWire=false,style){
   const size=model.scale.y
   if(kind==='point'){
    const mark=points[count]||add(new T.Sprite(pointMat??=glint()),points,'AIRSHIFT • gold')
    count++
    const distance=toward.subVectors(cam,model.position).length()
    // A small offset avoids burying the marker inside the curved front.
    mark.position.copy(model.position).addScaledVector(toward.normalize(),size*.068)
    // A head-on speck grows in the last part of a fly-by, then dims
    // against the tail. Never move a camera-facing sprite through terrain.
    const near=1-T.MathUtils.smoothstep(distance,32,186)
    const factor=trailProfile(style)[0]*(.9+.36*near)
    mark.scale.setScalar(distance*(.070+.003*Math.sin(time*15))*factor)
    mark.visible=true
   }else if(localWire){
    const obj=plumes[lit]||add(makePlume(),plumes,'AIRSHIFT • wire flame')
    const distance=cam.distanceTo(model.position)
    const width=distance*(.113+.009*Math.sin(time*38))
    obj.position.set(0,-size,0).applyQuaternion(model.quaternion).add(model.position)
    obj.scale.set(width,width*.32,1)
    obj.material.uniforms.clock.value=time+lit*.31
    obj.visible=distance>2.5
    lit++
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
   for(let i=lit;i<plumes.length;i++)plumes[i].visible=false
   count=hot=lit=0
  }
 }
}
