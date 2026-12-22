// Paired 2.1.2 and final supplements. These layouts apply to the supplied exports only.
import {readFileSync,writeFileSync,globSync} from 'node:fs'
import {join,basename} from 'node:path'
import assert from 'node:assert/strict'
import {decode_bc1,decode_bc3,decode_bc7} from 'texture2ddecoder-wasm'
import sharp from 'sharp'
import {windowLight} from './cabin-light.mjs'
import {buffer} from './mesh-buffer.mjs'
const root=process.argv[2]
const files=globSync('**/*.uexp',{cwd:root}).map(f=>join(root,f))
function read(name,ext='.uexp'){
 const list=files.filter(f=>basename(f,'.uexp')===name||name.length===32&&basename(f,'.uexp').endsWith('_'+name))
 assert.equal(list.length,1,name)
 return readFileSync(list[0].replace(/\.uexp$/,ext))
}
const b=read('AH_64E_Inside_01_1P'),base=2946
const sections=Array.from({length:5},(_,i)=>{
 const at=base-14-(5-i)*36
 return [b.readUInt32LE(at),b.readUInt32LE(at+8)]
})
assert.deepEqual(sections,[[0,34601],[1,216],[2,516],[4,6],[3,6]])
const heavy=buffer(b,1226958,base,sections,true)
heavy[0].sky=windowLight(heavy[0])
for(const part of heavy)part.material='MI_AH-64E_'+['inside','glass','Screen_1P','Number02','Number01'][part.slot]
async function texture(name,external=0){
 const bytes=read(name),fmt=bytes.subarray(0,1200).toString('latin1').match(/PF_\w+/)[0]
 const at=bytes.indexOf(fmt),width=bytes.readUInt32LE(at-16),height=bytes.readUInt32LE(at-12)
 const size=width*height/(fmt==='PF_DXT1'?2:1)
 let data
 if(external)data=read(name,external)
 else{
  const start=at+fmt.length+33
  assert.equal(bytes.readUInt32LE(start-12),size,name)
  data=bytes.subarray(start,start+size)
 }
 assert.equal(size,data.length,name)
 const decoder={PF_DXT1:decode_bc1,PF_DXT5:decode_bc3,PF_BC7:decode_bc7}[fmt]
 const rgba=await decoder(data,width,height)
 for(let i=0;i<rgba.length;i+=4){
  const red=rgba[i+2];rgba[i+2]=rgba[i];rgba[i]=red
 }
 return sharp(rgba,{raw:{width,height,channels:4}})
}
const output={heavy,screens:{},surface:{},sprites:{}}
async function save(img,size,lossless=false){
 return (await img.resize({width:size,withoutEnlargement:true}).webp({quality:94,lossless,effort:5}).toBuffer()).toString('base64')
}
for(const name of ['BgGreen','DashboardGreen','F35Model','Warning','Cursor']){
 output.screens[name]=await save(await texture('T_UI_F35N_Screen_'+name),1024)
}
for(const [key,id] of Object.entries({
 transport:'a09794a63f0274faed9e9cccba17098b',transportNormal:'23b1e4d67af57b88468d69f8275022ad',
 bird0:'672d4a989dd6f93be1bcbbb5cf5a655f',bird1:'a70de2f223cf96f6c02e953bd3b2ca9f'
})){
 const img=await texture(id,'.uptnl')
 if(key==='transport')output.surface[key]=await save(img.removeAlpha(),2048)
 else{
  const {data,info}=await img.removeAlpha().resize(768).raw().toBuffer({resolveWithObject:true})
  for(let i=0;i<data.length;i+=3){
   const x=data[i]/127.5-1,y=data[i+1]/127.5-1
   data[i+2]=Math.round(127.5*(1+Math.sqrt(Math.max(0,1-x*x-y*y))))
  }
  output.surface[key]=await save(sharp(data,{raw:info}),768)
 }
}
const regions=JSON.parse(readFileSync(new URL('seat-regions.json',import.meta.url)))
for(const sheet of new Set(Object.values(regions).map(x=>x[0]))){
 const img=await texture(sheet)
 for(const [id,[src,left,top,width,height]] of Object.entries(regions)){
  if(sheet!==src)continue
  output.sprites[id]=await save(img.clone().extract({left,top,width,height}),width,true)
 }
}
const dest=new URL('../assets/seats213.json',import.meta.url)
const result=JSON.stringify(output)+'\n'
if(process.argv.includes('--check'))assert.ok(result===readFileSync(dest,'utf8'))
else writeFileSync(dest,result)
console.log('Converted',heavy.length,'seat sections,',Object.keys(regions).length,'regions,',result.length,'bytes')
