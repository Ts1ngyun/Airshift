import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene,Vector3,Object3D,NormalBlending} from 'three'
import {vapourPool} from '../src/vapour.js'

const vec=(...args)=>new Vector3(...args)
const near=(a,b)=>assert(Math.abs(a-b)<1e-4,a+' ≠ '+b)
const rows=mesh=>1+mesh.geometry.drawRange.count/24
const point=(mesh,row,col=2)=>vec().fromBufferAttribute(mesh.geometry.attributes.position,row*5+col)
const alpha=(mesh,row,col=2)=>mesh.geometry.attributes.color.getW(row*5+col)
function setup(){
 const scene=new Scene(),pool=vapourPool(scene),model=new Object3D(),cam=vec(0,0,500),item={}
 function sample(time,x,object=item){
  model.position.set(x,0,0)
  pool.paint(object,model,time,cam)
 }
 function frame(time,x){
  sample(time,x)
  pool.finish()
  return scene.children[0]
 }
 return {scene,pool,model,cam,item,sample,frame}
}

test('smoke starts at the displayed tail and keeps its actual curved path across model reuse',()=>{
 const {scene,pool,model,cam,item}=setup()
 model.scale.setScalar(5)
 model.position.set(6,2,0)
 model.rotation.z=-Math.PI/2
 pool.paint(item,model,0,cam);pool.finish()
 assert(!scene.children.some(o=>o.visible))
 model.scale.setScalar(2)
 model.rotation.z=0
 model.position.set(8,10,0)
 pool.paint(item,model,.1,cam);pool.finish()
 model.position.set(12,23,0)
 pool.paint(item,model,.2,cam);pool.finish()
 const [mesh]=scene.children
 assert(mesh.visible)
 assert(point(mesh,0).equals(vec(12,21,0)))
 assert(point(mesh,1).equals(vec(8,8,0)))
 assert(point(mesh,2).distanceTo(vec(1,2,0))<1e-6)
 assert.equal(alpha(mesh,2),0)
})

test('soft grey edges, normal blending and a narrow apparent width at a distance',()=>{
 const {frame,cam}=setup()
 for(let i=0;i<12;i++)frame(i/60,i-12)
 const mesh=frame(.2,0),mat=mesh.material
 assert(mat.transparent&&mat.depthTest&&!mat.depthWrite&&mat.forceSinglePass)
 assert.equal(mat.blending,NormalBlending)
 const rgb=mat.color.toArray()
 assert(Math.max(...rgb)-Math.min(...rgb)<.05)
 assert.equal(alpha(mesh,0,0),0)
 assert.equal(alpha(mesh,0,4),0)
 assert(alpha(mesh,0,1)>0&&alpha(mesh,0,1)<alpha(mesh,0))
 assert(alpha(mesh,0)<.6&&alpha(mesh,0)>.54&&alpha(mesh,0)>alpha(mesh,2))
 assert(alpha(mesh,2)>alpha(mesh,5))
 assert(point(mesh,5,0).distanceTo(point(mesh,5,4))>point(mesh,0,0).distanceTo(point(mesh,0,4)))
 const pixels=point(mesh,0,1).distanceTo(point(mesh,0,3))*360/cam.distanceTo(point(mesh,0))/Math.tan(65*Math.PI/360)
 assert(pixels>1&&pixels<2)
})

test('the history is bounded in simulation time across frame rates and pause',()=>{
 for(const fps of [17,30,60,120,240]){
  const {frame,scene}=setup()
  for(let i=0;i<=fps;i++)frame(i/fps,100*i/fps)
  const [mesh]=scene.children,n=rows(mesh)
  assert(n<=47)
  near(point(mesh,n-1).x,52)
  near(point(mesh,0).x,100)
  const before=mesh.geometry.attributes.position.array.slice()
  for(let i=0;i<120;i++)frame(1,100)
  assert.equal(rows(mesh),n)
  assert.deepEqual(mesh.geometry.attributes.position.array,before)
  frame(1.5,170)
  assert(!mesh.visible)
  frame(1.6,180)
  assert(mesh.visible)
  frame(0,0)
  assert(!mesh.visible)
 }
})

test('end-on and stationary views do not brighten the model or generate invalid geometry',()=>{
 const {cam,frame}=setup()
 cam.set(50,-1,0)
 frame(0,0)
 const mesh=frame(.1,10)
 assert(!mesh.visible)
 cam.set(10,-1,0)
 frame(.2,10)
 assert(!mesh.visible)
 for(const a of Object.values(mesh.geometry.attributes))assert(a.array.every(Number.isFinite))
 cam.set(0,0,500)
 frame(.3,20)
 assert(mesh.visible)
})

test('reordering, disappearing and returning objects never exchange histories or leave stale strips',()=>{
 const {sample,scene,cam,pool}=setup(),a={},b={}
 sample(0,10,a);sample(0,90,b);pool.finish()
 sample(.1,15,b);sample(.1,95,a);pool.finish()
 const [one,two]=scene.children
 assert.equal(one.material,two.material)
 near(point(one,1).x,90)
 near(point(two,1).x,10)
 sample(.2,100,a);pool.finish()
 assert(one.visible&&!two.visible)
 near(point(one,1).x,95)
 pool.paint(a,undefined,.25,cam);pool.finish()
 assert(!one.visible&&!two.visible)
 for(let i=0;i<20;i++){
  sample(.3,200,b);pool.finish()
  assert(!one.visible)
  sample(.32,210,b);pool.finish()
  assert(one.visible&&rows(one)===2)
  near(point(one,1).x,200)
  pool.finish()
 }
 assert.equal(scene.children.length,2)
})
