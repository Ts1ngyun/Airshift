// Specific to the supplied, already exported F35N assets. Never read a
// game install. Reject other layouts instead of guessing offsets at runtime.
import {execFileSync} from 'node:child_process'
import {buffer} from './mesh-buffer.mjs'
import {writeFileSync} from 'node:fs'
import {decode_bc7} from 'texture2ddecoder-wasm'
import sharp from 'sharp'
import assert from 'node:assert/strict'
const [mesh,hd,mips]=process.argv.slice(2)
const read=(file,entry)=>execFileSync('unzip',['-p',file,'*/'+entry],{maxBuffer:32*1024*1024})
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
