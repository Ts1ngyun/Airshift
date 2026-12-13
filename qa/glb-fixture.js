// A single off-centre triangle with a node translation, generated in memory.
export function triangle(edit=()=>{},name='sample.glb'){
 const points=new Float32Array([12,3,-9,16,3,-9,12,5,-8])
 const json={
  asset:{version:'2.0'},scene:0,scenes:[{nodes:[0]}],nodes:[{mesh:0,translation:[3,1,2]}],
  meshes:[{primitives:[{attributes:{POSITION:0}}]}],
  buffers:[{byteLength:points.byteLength}],bufferViews:[{buffer:0,byteLength:points.byteLength}],
  accessors:[{bufferView:0,componentType:5126,count:3,type:'VEC3',min:[12,3,-9],max:[16,5,-8]}]
 }
 edit(json)
 const text=new TextEncoder().encode(JSON.stringify(json))
 const bytes=(text.byteLength+3)&~3
 const buffer=new ArrayBuffer(28+bytes+points.byteLength)
 const view=new DataView(buffer)
 const header=[0x46546c67,2,buffer.byteLength,bytes,0x4e4f534a]
 header.forEach((v,i)=>view.setUint32(4*i,v,true))
 new Uint8Array(buffer,20,bytes).fill(32).set(text)
 view.setUint32(20+bytes,points.byteLength,true)
 view.setUint32(24+bytes,0x004e4942,true)
 new Float32Array(buffer,28+bytes).set(points)
 return new File([buffer],name,{type:'model/gltf-binary'})
}

