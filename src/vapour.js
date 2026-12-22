import * as T from 'three'

// A sample is a position left behind by a rendered model, in scene coordinates.
// Keep an extra point either side of the interval for high refresh rates.
const lifetime=.48,step=1/90,rows=Math.ceil(1.6/step)+3
const offsets=[-1,-.44,0,.44,1],opacity=[0,.48,1,.48,0],cols=offsets.length
const indices=[]
for(let r=1;r<rows;r++)for(let j=0;j<cols-1;j++){
 const k=r*cols+j
 indices.push(k-cols,k-cols+1,k,k,k-cols+1,k+1)
}
function record(history,model,now,duration){
 const {points}=history
 let n=history.count
 const cutoff=now-duration
 if(n&&(now<points[0].time||points[0].time<=cutoff))n=0
 // Row zero follows the current frame. Only freeze a new sample when
 // simulation time advances, even if the paused view is still rendering.
 if(!n||now>points[0].time&&(n===1||points[0].time-points[1].time>=step)){
  points.unshift(points.pop())
  n=Math.min(rows,n+1)
 }
 points[0].time=now
 points[0].pos.set(0,-model.scale.y,0).applyQuaternion(model.quaternion).add(model.position)
 while(n>2&&points[n-2].time<=cutoff)n--
 const end=points[n-1]
 if(end.time<cutoff){
  const next=points[n-2]
  end.pos.lerp(next.pos,(cutoff-end.time)/(next.time-end.time))
  end.time=cutoff
 }
 history.count=n
}
function strip(scene,material){
 const geometry=new T.BufferGeometry()
 const attr=(size,fill)=>new T.BufferAttribute(new Float32Array(rows*cols*size).fill(fill),size).setUsage(T.DynamicDrawUsage)
 geometry.setIndex(indices)
 geometry.setAttribute('position',attr(3,0))
 geometry.setAttribute('color',attr(4,1))
 const mesh=new T.Mesh(geometry,material)
 mesh.frustumCulled=false
 scene.add(mesh)
 return mesh
}

export function vapourPool(scene){
 const active=new Map(),free=[],strips=[]
 const material=new T.MeshBasicMaterial({
  color:0xffffff,vertexColors:true,transparent:true,depthWrite:false,side:T.DoubleSide,forceSinglePass:true
 })
 const side=new T.Vector3(),previous=new T.Vector3(),view=new T.Vector3()
 let used=0
 function draw(mesh,{points,count},now,cam,white,profile,life){
  const g=mesh.geometry,{position,color}=g.attributes
  g.setDrawRange(0,(count-1)*(cols-1)*6)
  mesh.visible=false
  previous.set(0,0,0)
  for(let i=0;i<count;i++){
   const {pos,time}=points[i],age=Math.min(1,(now-time)/(life*(profile?.[1]??1)))
   view.subVectors(cam,pos)
   const distance=view.length()
   // Along the path the strip is edge-on. Fade rather than piling
   // translucent triangles over the model in the centre of the screen.
   side.subVectors(points[Math.max(0,i-1)].pos,points[Math.min(count-1,i+1)].pos)
   side.normalize().cross(view.normalize())
   const angleFade=T.MathUtils.smoothstep(side.length(),.02,.18)
   if(previous.dot(side)<0)side.negate()
   side.normalize()
   previous.copy(side)
   const width=(white?1.55:profile?.[2]??1)*(.0029*distance+Math.min(.055,.002*distance))*(1+.72*age)
   const alpha=(white?.9:.58)*angleFade*(1-age)**1.26*Math.min(1,(count-1-i)*.72)
   if(alpha>.001)mesh.visible=true
   for(let j=0;j<cols;j++){
    const k=i*cols+j,d=width*offsets[j]
    position.setXYZ(k,pos.x+side.x*d,pos.y+side.y*d,pos.z+side.z*d)
    color.setXYZW(k,white?1:.86,white?1:.88,white?1:.86,alpha*opacity[j])
   }
  }
  position.needsUpdate=color.needsUpdate=true
 }
 return {
  paint(object,model,time,cam,white=false,profile=null,life=lifetime){
   if(!model)return
   let h=active.get(object)
   if(!h){
    h=free.pop()||{points:Array.from({length:rows},()=>({time:0,pos:new T.Vector3()})),count:0}
    active.set(object,h)
   }
   h.seen=true
   record(h,model,time,life)
   if(h.count<2)return
   if(used===strips.length)strips.push(strip(scene,material))
   draw(strips[used++],h,time,cam,white,profile,life)
  },
  finish(){
   for(const [object,h] of active){
    if(h.seen)h.seen=false
    else{active.delete(object);h.count=0;free.push(h)}
   }
   for(let i=used;i<strips.length;i++)strips[i].visible=false
   used=0
  }
 }
}
