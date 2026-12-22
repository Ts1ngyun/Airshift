// Packed maps from the supplied F35N export. Convert to Three's tangent
// normal and Phong specular formats. This is a fit, not the original shader.
import {execFileSync} from 'node:child_process'
import {writeFileSync,readFileSync} from 'node:fs'
import {decode_bc7} from 'texture2ddecoder-wasm'
import assert from 'node:assert/strict'
import sharp from 'sharp'
const [hd,mips]=process.argv.slice(2)
const read=(file,id)=>execFileSync('unzip',['-p',file,'*/T_VMGen_'+id],{maxBuffer:32*1024*1024})
const rows=[
 [0,4096,'51f8b997a418d1fdd274de3383402a12','03f5671553fc8d0582e619b891196647'],
 [2,2048,'cffabd6cd0c104b5e500aa6e7f63354c','0f2c3661b5b4ee9be01c80a312864b1e']
]
const output={}
for(const [slot,n,mra,nce] of rows){
 const layers=output[slot]={}
 for(const [kind,id] of [['normal','NCEMap_'+nce],['specular','MRAMap_'+mra]]){
  const bytes=read(hd,id+'.uptnl')
  assert.equal(bytes.length,n*n)
  assert.ok(read(mips,id+'.uexp').includes('PF_BC7'))
  assert.equal(read(mips,id+'.ubulk').length,(n*n-128**2)/3)
  const data=await decode_bc7(bytes,n,n)
  for(let i=0;i<data.length;i+=4){
   const r=data[i+2],g=data[i+1],b=data[i]
   if(kind==='normal'){
    const z=Math.sqrt(Math.max(0,1-(r/127.5-1)**2-(g/127.5-1)**2))
    data[i]=r;data[i+2]=Math.round(127.5*(1+z))
   }else{
    const spec=(1-g/255)*(.64+.36*r/255)*(.68+.32*b/255)
    data[i]=data[i+1]=data[i+2]=Math.round(255*spec)
   }
   data[i+3]=255
  }
  layers[kind]=(await sharp(data,{raw:{width:n,height:n,channels:4}})
   .removeAlpha().resize(1024).webp({quality:94,effort:5}).toBuffer()).toString('base64')
 }
}
const file=new URL('../assets/finishes.json',import.meta.url)
const result=JSON.stringify(output)+'\n'
if(process.argv.includes('--check'))assert.ok(readFileSync(file,'utf8')===result)
else writeFileSync(file,result)
console.log('F35N surface layers',result.length)
