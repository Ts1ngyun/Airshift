// Pooled impact artwork. Each quad samples the simulation clock so a paused
// frame stays still and a missed render never changes the flight or score.
import * as T from 'three'

const vertex=`
attribute vec4 launch, drift, config;
uniform float clock;
varying vec2 coord;
varying float phase, kind, salt, alpha;
void main(){
 float age=clock-launch.w;
 phase=age/drift.w;
 kind=config.z;
 salt=config.w;
 coord=position.xy*2.;
 if(age<0.||phase>=1.){
  gl_Position=vec4(-2.,-2.,-2.,1.);
  return;
 }
 bool dust=kind>1.5;
 bool spark=kind>.5&&!dust;
 float k=dust?1.42:2.6;
 float move=(1.-exp(-age*k))/k;
 vec3 p=launch.xyz+drift.xyz*move;
 if(spark)p.y-=12.5*age*age;
 if(dust)p.y+=2.2*age*age;
 vec4 viewP=viewMatrix*vec4(p,1.);
 vec2 size=config.xy;
 float depth=-viewP.z;
 float clarity=clamp(depth/245.,1.,2.6);
 alpha=smoothstep(1.5,5.5,depth);
 float angle=salt*6.28+(dust?.47*age:0.);
 vec2 dir=vec2(cos(angle),sin(angle));
 if(spark){
  vec3 speed=drift.xyz*exp(-age*k);
  speed.y-=25.*age;
  vec2 v=mat3(viewMatrix)[0].xy*speed.x+mat3(viewMatrix)[1].xy*speed.y+mat3(viewMatrix)[2].xy*speed.z;
  if(dot(v,v)>.001)dir=normalize(v);
  size.x*=max(.33,length(v)*.023)*(.92-.52*phase)*min(1.37,clarity);
  size.y*=clarity*(1.-.44*phase);
 }else if(dust){
  size*=.34+.85*sqrt(phase);
 }else{
  size*=min(1.4,clarity)*(.8+.42*sin(min(1.,phase*2.)*1.57));
 }
 viewP.xy+=dir*position.x*size.x+vec2(-dir.y,dir.x)*position.y*size.y;
 gl_Position=projectionMatrix*viewP;
}
`
const fragment=`
varying vec2 coord;
varying float phase, kind, salt, alpha;
float hash(vec2 uv){
 vec3 s=fract(vec3(uv.xyx)*.1031);
 s+=dot(s,s.yzx+33.33);
 return fract((s.x+s.y)*s.z);
}
float noise(vec2 v){
 vec2 f=fract(v);
 f=f*f*(3.-2.*f);
 vec2 k=floor(v);
 return mix(mix(hash(k),hash(k+vec2(1.,0.)),f.x),mix(hash(k+vec2(0.,1.)),hash(k+1.),f.x),f.y);
}
void main(){
 float r=length(coord);
 if(r>=1.)discard;
 vec3 color;float opacity;
 if(kind<.5){
  vec2 v=coord*4.+salt*11.;
  float d=r*(.71+.57*noise(v+phase*.35)+.19*noise(v*4.));
  color=mix(vec3(1.,.066,.004),vec3(1.,.82,.39),1.-smoothstep(.15,.42,d+phase*.23));
  color=mix(color,vec3(1.),1.-smoothstep(.06,.19,d+phase*.22));
  opacity=(1.-smoothstep(.06,1.,phase))*(.38*exp(-r*r*4.)+.68*(1.-smoothstep(.18,.54,d)));
 }else if(kind<1.5){
  float tip=.5+coord.x*.5;
  color=mix(vec3(1.,.21,.019),vec3(1.,.91,.55),salt*tip*(1.-phase*.55));
  opacity=(1.-smoothstep(.24,1.,phase))*smoothstep(.04,.54,tip)*(1.-smoothstep(.18,1.,r));
 }else{
  vec2 uv=coord*2.9+vec2(salt*79.,phase*.73);
  float puff=.57*noise(uv)+.28*noise(uv*2.3)+.15*noise(uv*5.8);
  float density=1.-smoothstep(.08,.98,r+.57*(puff-.47));
  float hot=kind>2.5?(1.-smoothstep(.02,.24,phase)):0.;
  color=mix(vec3(.017,.02,.026),vec3(.21,.205,.19),puff*.78+coord.y*.22);
  color=mix(color,vec3(.81,.203,.025),hot*max(0.,1.-puff*1.48));
  opacity=density*smoothstep(0.,.1,phase)*(1.-smoothstep(.13,1.,phase))*(kind>2.5?.86:.53);
 }
 gl_FragColor=vec4(color,alpha*opacity);
 #include <colorspace_fragment>
}
`
function layer(scene,capacity,additive){
 const geo=new T.InstancedBufferGeometry().copy(new T.PlaneGeometry(1,1))
 const attr=name=>{
  const a=new T.InstancedBufferAttribute(new Float32Array(capacity*4),4).setUsage(T.DynamicDrawUsage)
  geo.setAttribute(name,a)
  return a
 }
 const launch=attr('launch'),drift=attr('drift'),config=attr('config')
 const material=new T.ShaderMaterial({
  uniforms:{clock:{value:0}},vertexShader:vertex,fragmentShader:fragment,
  depthWrite:false,transparent:true,blending:additive?T.AdditiveBlending:T.NormalBlending
 })
 const mesh=new T.Mesh(geo,material)
 mesh.name=additive?'Airshift impact light':'Airshift dust'
 mesh.frustumCulled=false;mesh.renderOrder=additive?6:5
 mesh.visible=false
 scene.add(mesh)
 let head=0,end=-1,dirty=false
 geo.instanceCount=0
 return {
  append(point,t,x,y,z,span,width,height,type,salt){
   launch.setXYZW(head,point.x,point.y,point.z,t)
   drift.setXYZW(head,x,y,z,span)
   config.setXYZW(head,width,height,type,salt)
   geo.instanceCount=Math.min(capacity,geo.instanceCount+1)
   head=(head+1)%capacity;dirty=true
   end=Math.max(end,t+span)
  },
  clear(){head=0;end=-1;mesh.visible=false;geo.instanceCount=0},
  tick(time){
   if(time>=end){this.clear();return}
   if(dirty){launch.needsUpdate=drift.needsUpdate=config.needsUpdate=true;dirty=false}
   mesh.visible=geo.instanceCount>0
   material.uniforms.clock.value=time
  }
 }
}

export function contactEffects(scene){
 const light=layer(scene,384,true),dust=layer(scene,104,false)
 // Isolate the artwork RNG from the randomisation used by the game.
 let seed=72629
 const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296}
 return {
  clear(){light.clear();dust.clear()},
  tick(time){light.tick(time);dust.tick(time)},
  play(type,p,time){
   if(!p||!Number.isFinite(p.x+p.y+p.z+time))return
   const kill=type==='destroy',hit=type==='hit',burst=type==='burst',impact=type==='dust'
   if(!(kill||hit||burst||impact||type==='evade'))return
   const n=kill?56:burst?27:hit?16:impact?5:8
   const size=kill?10:burst?6:hit?4.8:impact?2.4:3.8
   for(let i=0;i<(kill?6:hit||burst?2:1);i++){
    const speed=i?12+19*rand():0
    const w=size*(i?.51+rand()*.4:1.45)
    light.append(p,time+i*.013,(rand()-.5)*speed,speed*rand()*.71,(rand()-.5)*speed,
     kill?.34:hit?.168:impact?.103:.228,w,w,0,rand())
   }
   for(let i=0;i<n;i++){
    const a=rand()*Math.PI*2
    const speed=(21+rand()*46)*(kill?1.72:impact?.59:1.18)
    const slope=(burst?rand()-.5:rand()-.18)*1.53
    const radial=Math.cos(slope)*speed
    light.append(p,time+rand()*.031,radial*Math.cos(a),Math.sin(slope)*speed,radial*Math.sin(a),
     (.16+.39*rand())*(kill?1.32:hit?.8:1),.85+rand()*2.4,.128+rand()*.164,1,rand())
   }
   for(let i=0;i<(kill?16:burst?6:hit?4:3);i++){
    const r=(.39+rand()*.75)*size*(kill?1.4:1.1)
    const age=(.67+.84*rand())*(kill?1.34:hit?.72:.88)
    const u=(rand()-.5)*size*1.97,v=(rand()-.5)*size*1.65
    dust.append(p,time+rand()*.08,u,size*(.51+.97*rand()),v,age,r,r*(.91+rand()*.45),kill||burst?3:2,rand())
   }
  }
 }
}
