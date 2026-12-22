import {deflateRawSync} from 'node:zlib'
import assert from 'node:assert/strict'
const vertex=(b,o)=>[0,4,8].map(k=>b.readFloatLE(o+k))
const xyz=([x,y,z])=>[y,z,-x]
const i16=values=>Buffer.from(Int16Array.from(values).buffer)
export function buffer(b,ix,base,sections,staticBody=false){
 const u=o=>b.readUInt32LE(o)
 const count=u(base+4),stride=staticBody?8:4
 assert.deepEqual([u(base),u(base+8),u(base+12)],[12,12,count])
 const pos=base+16,normal=pos+12*count+30,uv=normal+count*8+8
 assert.deepEqual([u(normal-8),u(normal-4),u(uv-8),u(uv-4)],[8,count,4,count*stride/4])
 const weights=uv+count*stride+22
 const indices=u(ix+4)/(staticBody?2:1)
 assert.equal(u(ix),staticBody?1:2)
 const out=[]
 let offset=0
 for(const [slot,faces,meta] of sections){
  if(!staticBody)assert.deepEqual([b.readUInt16LE(meta),u(meta+2),u(meta+6)],[slot,offset,faces])
  const groups=new Map()
  for(let i=0;i<faces;i++){
   const tri=[0,1,2].map(j=>b.readUInt16LE(ix+8+2*(offset+i*3+j)))
   assert(Math.max(...tri)<count)
   const bone=base===565930&&!slot?b[weights+8*tri[0]]:-1
   // Gear is extended in the rest pose. The airborne silhouette omits
   // wheels, struts and open bay covers. The nozzle has its own mesh.
   if(bone>=27||[0,6,7,8,18,19,20,21].includes(bone))continue
   const part=[9,10,11,12,13,14].includes(bone)?'control'+bone:'shell'
   if(!groups.has(part))groups.set(part,[])
   groups.get(part).push(...tri)
  }
  offset+=faces*3
  for(const [joint,group] of groups){
   const unique=[...new Set(group)],lookup=new Map(unique.map((v,i)=>[v,i]))
   const coords=[],tex=[],norm=[]
   for(const v of unique){
    coords.push(...xyz(vertex(b,pos+12*v)).map(x=>Math.round(x*20.48)))
    tex.push(b.subarray(uv+stride*v,uv+stride*v+4))
    norm.push(...xyz([4,5,6].map(k=>b.readInt8(normal+8*v+k))))
   }
   assert(coords.every(x=>Number.isFinite(x)&&Math.abs(x)<32768))
   // The left-handed source has clockwise faces. Axis conversion reverses winding.
   const data=deflateRawSync(Buffer.concat([i16(group.map(v=>lookup.get(v))),i16(coords),...tex,Buffer.from(norm)]))
   out.push({slot,joint,count:unique.length,faces:group.length/3,data:data.toString('base64')})
  }
 }
 assert.equal(offset,indices)
 return out
}
