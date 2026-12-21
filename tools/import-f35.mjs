// Specific to the supplied, already exported F35N assets. Never read a
// game install. Reject other layouts instead of guessing offsets at runtime.
import {execFileSync} from 'node:child_process'
import {deflateRawSync} from 'node:zlib'
import {writeFileSync} from 'node:fs'
import {decode_bc7} from 'texture2ddecoder-wasm'
import sharp from 'sharp'
import assert from 'node:assert/strict'
const [mesh,hd,mips]=process.argv.slice(2)
const read=(file,entry)=>execFileSync('unzip',['-p',file,'*/'+entry],{maxBuffer:32*1024*1024})
const vertex=(b,o)=>[0,4,8].map(k=>b.readFloatLE(o+k))
const xyz=([x,y,z])=>[y,z,-x]
const i16=values=>Buffer.from(Int16Array.from(values).buffer)
function buffer(b,ix,base,sections,staticBody=false){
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
const body=read(mesh,'F35N_Body.ubulk')
const bodyMeta=read(mesh,'F35N_Body.uexp')
assert.deepEqual([0,4,8].map(k=>bodyMeta.readInt32LE(30085+k)),[1,26292,320])
const parts=[...buffer(body,219646,2,[[0,8764],[1,320]],true),
 ...buffer(read(mesh,'F35N_Base.uexp'),372464,565930,[[0,15423,14119],[1,724,182751],[2,16096,186211]])]
const [nozzle]=buffer(read(mesh,'Nozzle_3P_PC.uexp'),36407,46687,[[0,1712,9676]])
const cabin=buffer(read(mesh,'F35N_1P_Base.uexp'),158462,243814,[
 [0,246,2609],[1,724,4197],[2,13232,7657],[3,2,157451],[4,2,157567],[5,2,157683],
 [6,2,157799],[7,2,157915],[8,6,158031],[9,6,158239]])
async function albedo(hash,size){
 const name='T_VMGen_BaseColorMap_'+hash
 const pixels=read(hd,name+'.uptnl'),lower=read(mips,name+'.ubulk')
 assert.equal(pixels.length,size**2)
 assert.equal(lower.length,(size**2-128**2)/3)
 const bgra=await decode_bc7(pixels,size,size)
 assert.equal(bgra.length,4*size*size)
 for(let i=0;i<bgra.length;i+=4){
  const r=bgra[i+2];bgra[i+2]=bgra[i];bgra[i]=r
 }
 return (await sharp(bgra,{raw:{width:size,height:size,channels:4}})
  .removeAlpha().resize(2048).webp({quality:89,effort:5}).toBuffer()).toString('base64')
}
const textures=[await albedo('1235b2dbe82622075e5fd66cf5cb4e45',4096),null,await albedo('f4ed29120783195726d61f8ae884e485',2048)]
writeFileSync(new URL('../assets/f35n.json',import.meta.url),JSON.stringify({parts,nozzle,cabin,textures})+'\n')
console.log('Exterior, cockpit triangles',...[parts.concat(nozzle),cabin].map(rows=>rows.reduce((n,r)=>n+r.faces,0)))
