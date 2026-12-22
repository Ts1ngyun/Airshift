// Convert only the two known static mesh layouts in the supplied export.
import {readFileSync,writeFileSync} from 'node:fs'
import {join} from 'node:path'
import assert from 'node:assert/strict'
import {decode_bc1,decode_bc3,decode_bc7} from 'texture2ddecoder-wasm'
import sharp from 'sharp'
import {windowLight} from './cabin-light.mjs'
import {buffer} from './mesh-buffer.mjs'
const root=process.argv[2],dir='Models/Vehicles/'
const fish='Tiltrotor/Appearance_Base/',bird='LittleBird/Appearance_Base/'
const read=name=>readFileSync(join(root,'Content',dir+name+'.uexp'))
function mesh(name,index,position,slots){
 const b=read(name)
 const refs=JSON.parse(readFileSync(join(root,'JSON',dir+name+'.json'))).exports
 const mats=refs.find(x=>x.class==='StaticMesh').properties.StaticMaterials
 assert.equal(mats.length,slots)
 let offset=0
 const sections=mats.map((_,i)=>{
  const meta=position-14-36*(slots-i)
  const slot=b.readUInt32LE(meta),faces=b.readUInt32LE(meta+8)
  assert.equal(b.readUInt32LE(meta+4),offset)
  offset+=3*faces
  assert.ok(mats[slot].MaterialInterface)
  return [slot,faces]
 })
 return buffer(b,index,position,sections,true).map(part=>({...part,material:mats[part.slot].MaterialInterface}))
}
const scout=mesh(bird+'LittleBird_1P',389583,2247,3)
const transport=mesh(fish+'Tiltrotor_Inside_1P',897932,8960,13)
transport[0].sky=windowLight(transport[0])
const screens={}
async function encode(b,width,height,format){
 const decoder={PF_DXT1:decode_bc1,PF_DXT5:decode_bc3,PF_BC7:decode_bc7}[format]
 assert.ok(decoder)
 const bgra=await decoder(b,width,height)
 assert.equal(bgra.length,4*width*height)
 for(let i=0;i<bgra.length;i+=4){
  const red=bgra[i+2];bgra[i+2]=bgra[i];bgra[i]=red
 }
 return (await sharp(bgra,{raw:{width,height,channels:4}})
  .resize({width:1024,withoutEnlargement:true}).webp({quality:93,effort:5}).toBuffer()).toString('base64')
}
for(const key of ['Arrow','Warning','Warning_In',...['Top','Bottom','Left','Right'].flatMap(p=>['Green','Red'].map(c=>p+'_'+c))]){
 const b=read(fish+'Textures/T_UI_Tiltrotor_Inside_1P_Screen_'+key)
 const fmt=b.subarray(0,512).toString('latin1').match(/PF_\w+/)[0]
 const w=b.readUInt32LE(b.length-32),h=b.readUInt32LE(b.length-28)
 const length=w*h/(fmt==='PF_DXT1'?2:1),start=b.length-32-length
 assert.equal(b.readUInt32LE(start-12),length)
 screens[key]=await encode(b.subarray(start,start+length),w,h,fmt)
}
const output=JSON.stringify({scout,transport,screens})+'\n'
const file=new URL('../assets/cabins.json',import.meta.url)
if(process.argv.includes('--check'))assert.ok(readFileSync(file,'utf8')===output)
else writeFileSync(file,output)
console.log(scout.length,transport.length,Object.keys(screens).length,output.length)
