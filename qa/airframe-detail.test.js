import test from 'node:test'
import assert from 'node:assert/strict'
import {Box3,Vector3} from 'three'
import {makeAirframe} from '../src/airframes.js'

// Count all mesh resources, even if temporarily hidden by an animation.
function measure(model){
 let triangles=0,meshes=0
 model.group.traverse(m=>{
  if(!m.isMesh)return
  const g=m.geometry,{position,color}=g.attributes
  assert.ok(position.count>0&&position.array.every(Number.isFinite))
  if(m.material.vertexColors){
   assert.equal(position.count,color.count)
   assert.ok(color.array.every(Number.isFinite))
  }
  triangles+=(g.index?.count??position.count)/3
  meshes++
 })
 return {triangles,meshes}
}

for(const id of ['scout','heavy','jet','transport']){
 test(id+' preserves its animated silhouette at every quality',()=>{
  const models=['low','auto','high'].map(q=>makeAirframe(id,q))
  const [low,auto,high]=models.map(measure)
  assert.deepEqual(measure(makeAirframe(id)),auto)
  assert.ok(low.triangles<auto.triangles*.72)
  assert.ok(auto.triangles<high.triangles)
  assert.ok(low.meshes<=auto.meshes&&high.meshes<20)
  for(const t of [0,.25,.5,.75,1]){
   const sizes=models.map(m=>{
    m.animate({time:t,throttle:.7,boost:true,vtolBlend:t})
    const size=new Box3().setFromObject(m.group,true).getSize(new Vector3())
    assert.ok(size.x>10&&size.y>2&&size.z>10)
    return size
   })
   for(const size of sizes)for(const axis of ['x','y','z']){
    assert.ok(Math.abs(size[axis]/sizes[1][axis]-1)<.06,`${id} changed ${axis} size at ${t}`)
   }
  }
 })
}
