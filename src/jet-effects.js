import * as T from 'three'

// Translucent exhaust, dark at idle. The material is unique per engine,
// including cloned Viewer craft. Model-space +Z points out the back.
export function exhaustCone(sides){
 const geometry=new T.CylinderGeometry(.245,.53,1,sides,12,true)
 geometry.rotateX(Math.PI/2)
 geometry.translate(0,0,.5)
 const material=new T.ShaderMaterial({
  uniforms:{clock:{value:0},power:{value:0},burn:{value:0}},
  transparent:true,blending:T.AdditiveBlending,side:T.DoubleSide,
  forceSinglePass:true,depthWrite:false,
  vertexShader:`
   varying vec2 uv0;
   uniform float clock;
   void main(){
    uv0=uv;
    vec3 p=position;
    p.xy*=1.+.07*sin(p.z*28.-clock*9.)+.04*sin(uv.x*31.416+clock*7.)*p.z;
    gl_Position=projectionMatrix*modelViewMatrix*vec4(p,1.);
   }`,
  fragmentShader:`
   varying vec2 uv0;
   uniform float clock,power,burn;
   void main(){
    float t=uv0.y;
    float rings=pow(max(0.,cos(t*21.-clock*2.)),3.);
    float ripples=.85+.12*sin(uv0.x*75.398+sin(t*13.-clock*16.));
    vec3 hot=mix(vec3(1.,.19,.048),vec3(.94,.77,1.),burn);
    vec3 gas=mix(hot,vec3(.22,.16,.67),smoothstep(0.,.45,t));
    float fade=1.-smoothstep(.05,1.,t);
    gl_FragColor=vec4(gas,(.14+.54*rings)*ripples*power*fade);
    #include <colorspace_fragment>
   }`
 })
 const cone=new T.Mesh(geometry,material)
 cone.position.z=1.02
 return cone
}
export function driveExhaust(cone,s){
 const u=cone.material.uniforms
 const burn=s.jetMotion?.burn??+!!s.boost
 const power=Math.max(0,s.throttle||0)
 const v=s.vtolBlend??0
 u.clock.value=s.time;u.burn.value=burn
 u.power.value=.052+power*.18+1.14*burn
 cone.scale.z=(.19+.63*power+7.9*burn)*(1-.72*v)*(1+.024*Math.sin(s.time*40))
}

// Short, world-space condensation ribbons. Store previous wingtip
// positions, giving curved trails even when the camera is looking back.
export function wingWake(scene){
 const n=28,buffer=new Float32Array(n*2*3)
 const alpha=new Float32Array(n*2*4),indices=[]
 for(let i=0;i<n;i++){
  for(let k=0;k<2;k++)alpha.set([.78,.88,1,(1-i/(n-1))**1.4],(2*i+k)*4)
  if(i)indices.push(2*i-2,2*i-1,2*i,2*i,2*i-1,2*i+1)
 }
 const material=new T.MeshBasicMaterial({transparent:true,vertexColors:true,depthWrite:false,side:T.DoubleSide,forceSinglePass:true})
 const trails=[-1,1].map(side=>{
  const geo=new T.BufferGeometry()
  const pos=new T.BufferAttribute(buffer.slice(),3).setUsage(T.DynamicDrawUsage)
  geo.setAttribute('position',pos)
  geo.setAttribute('color',new T.BufferAttribute(alpha,4))
  geo.setIndex(indices)
  const mesh=new T.Mesh(geo,material)
  mesh.frustumCulled=false;mesh.visible=false
  scene.add(mesh)
  return {mesh,side,pos,points:Array.from({length:n},()=>new T.Vector3())}
 })
 const right=new T.Vector3(),edge=new T.Vector3(),v=new T.Vector3()
 let last=-10,previous=null,size=0
 return (s,camera,body)=>{
  const visible=s.airframe==='jet'&&!s.pilot&&!s.overview&&s.zoom<.06&&s.vtolBlend<.72
  if(!visible||previous!==s||s.time<last||s.time-last>.18||s.time-s.startTime<.025){
   size=0;last=-10;previous=s
  }
  const sample=s.time-last>=1/60-1e-6
  if(sample){last=s.time;size=Math.min(size+1,n)}
  const vapor=T.MathUtils.smoothstep(Math.hypot(s.appliedPitch,s.headingRate*.72,s.appliedRoll*.14),.24,.71)
  material.opacity=(.38*vapor+.046*(s.jetMotion?.burn||0))*(1-s.vtolBlend)
  for(const {mesh,side,pos,points} of trails){
   mesh.visible=false
   if(!visible)continue
   right.set(1,0,0).applyQuaternion(body.quaternion)
   const supplied=s.opt.modelDetail==='viewer'
   if(supplied&&s.opt.data210)v.set(5.2*side,-.06,3.67)
   else v.set((supplied?5.01:7.07)*side,supplied?-.34:.5,supplied?2.6:3.7)
   v.applyQuaternion(body.quaternion).add(body.position)
   if(size>1&&points[0].distanceToSquared(v)>22*22)size=1
   if(sample)points.unshift(points.pop())
   points[0].copy(v)
   if(size<3||material.opacity<.015)continue
   mesh.visible=true
   for(let i=0;i<size;i++){
    const p=points[i]
    edge.subVectors(camera.position,p).cross(v.subVectors(points[Math.min(size-1,i+1)],points[Math.max(0,i-1)])).normalize()
    if(edge.dot(right)<0)edge.negate()
    edge.multiplyScalar(.026+.069*i/n)
    pos.setXYZ(2*i,p.x+edge.x,p.y+edge.y,p.z+edge.z)
    pos.setXYZ(2*i+1,p.x-edge.x,p.y-edge.y,p.z-edge.z)
   }
   pos.needsUpdate=true;mesh.geometry.setDrawRange(0,(size-1)*6)
  }
 }
}
