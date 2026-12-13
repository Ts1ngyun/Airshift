import test from 'node:test'
import assert from 'node:assert/strict'
import {Box3,Color,Vector3} from 'three'
import {makeTarget} from '../src/targets.js'

const road=4.1-6.45
const vehicles={
 standard:{wheels:4,width:5.36,length:11.45,height:4.95},
 runner:{wheels:4,width:4.99,length:8.67,height:3.54},
 hauler:{wheels:8,width:5.86,length:11.79,height:5.4},
 tank:{tracked:true,width:6.8,length:12.38,height:4.78},
 lightTank:{tracked:true,width:5.72,length:9.88,height:4.17}
}

function checkMesh(model){
 assert.equal(model.children.length,1)
 const part=model.children[0],{geometry,material}=part
 assert.ok(part.isMesh&&part.castShadow&&part.receiveShadow)
 assert.ok(!Array.isArray(material)&&material.vertexColors)
 assert.equal(geometry.attributes.color.count,geometry.attributes.position.count)
 assert.ok(geometry.attributes.normal.array.every(Number.isFinite))
 assert.equal(model.clone().children[0].geometry,geometry)
 const bounds=new Box3().setFromObject(model)
 assert.ok(bounds.containsPoint(new Vector3()))
 assert.ok(Math.abs(bounds.min.y-road)<1e-4)
 return {geometry,size:bounds.getSize(new Vector3())}
}

for(const [kind,expected] of Object.entries(vehicles)){
 test(kind+' keeps road contact, +Z headlights and a single draw at every detail level',()=>{
  const triangles=[]
  for(const quality of ['low','auto','high']){
   const {geometry,size}=checkMesh(makeTarget(kind,quality))
   assert.ok(Math.abs(size.x-expected.width)<.15)
   assert.ok(Math.abs(size.y-expected.height)<.25)
   assert.ok(Math.abs(size.z-expected.length)<.16)
   const {position,color}=geometry.attributes
   const contacts=new Set(),paint=new Color(),strips=[new Box3(),new Box3()]
   let front=false,rear=false
   for(let i=0;i<position.count;i++){
    const x=position.getX(i),y=position.getY(i),z=position.getZ(i)
    if(Math.abs(y-road)<1e-4){
     contacts.add(Math.sign(x)+'/'+z.toFixed(2))
     strips[Number(x>0)].expandByPoint(new Vector3(x,y,z))
    }
    paint.fromBufferAttribute(color,i)
    if(z>size.z*.42&&paint.getHex()===0xf2f9ed)front=true
    if(z<-size.z*.42&&paint.getHex()===0xff4d32)rear=true
   }
   if(expected.tracked){
    for(const strip of strips){
     const extent=strip.getSize(new Vector3())
     assert.ok(extent.x>1&&extent.z>size.z*.65)
     assert.ok(strip.min.z<0&&strip.max.z>0)
    }
    assert.ok(strips[0].max.x<-1.4&&strips[1].min.x>1.4)
   }else assert.equal(contacts.size,expected.wheels)
   assert.ok(front&&rear)
   triangles.push(geometry.index.count/3)
  }
  assert.ok(triangles[0]<triangles[1]&&triangles[1]<triangles[2])
  assert.ok(triangles[0]<1400&&triangles[2]<4000)
  assert.equal(makeTarget(kind).children[0].geometry.index.count,triangles[0]*3)
 })
}

test('the cardboard marker stays on its base and aerial models are handled separately',()=>{
 checkMesh(makeTarget('dummy'))
 assert.equal(makeTarget('air'),null)
 assert.equal(makeTarget('__proto__'),null)
})
