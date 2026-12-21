import * as T from 'three'
import {roadX,roadZ,runway,crossing,depots} from './region.js'

// Paint the asphalt, shoulders and markings into the SAME depth sample.
// Trilinear mip filtering keeps subpixel paint stable in oblique views.
const pavement=0x39434a,edge=0x939995,white=0xe6e3cf,gold=0xefbc53
function sheet(width,height,scale){
 const w=width*scale,h=height*scale,bytes=new Uint8Array(w*h*4)
 const map=new T.DataTexture(bytes,w,h)
 map.colorSpace=T.SRGBColorSpace
 map.magFilter=T.LinearFilter;map.minFilter=T.LinearMipmapLinearFilter
 map.anisotropy=4;map.generateMipmaps=true;map.needsUpdate=true
 const rect=(color,x,z,a,b)=>{
  const x0=Math.max(0,Math.round((width/2+x-a/2)*scale)),x1=Math.min(w,Math.round((width/2+x+a/2)*scale))
  const z0=Math.max(0,Math.round((height/2+z-b/2)*scale)),z1=Math.min(h,Math.round((height/2+z+b/2)*scale))
  for(let j=z0;j<z1;j++)for(let i=x0;i<x1;i++){
   const k=4*(j*w+i)
   bytes[k]=color>>16;bytes[k+1]=(color>>8)&255;bytes[k+2]=color&255;bytes[k+3]=255
  }
 }
 function finish(){
  let seed=5671
  for(let i=0;i<bytes.length;i+=4){
   if(!bytes[i+3])continue
   seed=(Math.imul(seed,1664525)+1013904223)>>>0
   const noise=(seed>>>28)-7
   for(let j=0;j<3;j++)bytes[i+j]=Math.min(255,bytes[i+j]+noise)
  }
  const mat=new T.MeshLambertMaterial({map,polygonOffset:true,polygonOffsetUnits:-2})
  return mat
 }
 return {map,rect,finish}
}
function build(root,material,name){
 const positions=[],uv=[],indices=[]
 function strip(x0,x1,z0,z1,y,tiles=1,horizontal=false,flip=false){
  const n=positions.length/3
  positions.push(x0,y,z0,x0,y,z1,x1,y,z1,x1,y,z0)
  if(flip)uv.push(1,1,1,0,0,0,0,1)
  else if(horizontal)uv.push(0,0,1,0,1,tiles,0,tiles)
  else uv.push(0,0,0,tiles,1,tiles,1,0)
  indices.push(n,n+1,n+2,n,n+2,n+3)
 }
 function add(){
  const geo=new T.BufferGeometry()
  geo.setAttribute('position',new T.Float32BufferAttribute(positions,3))
  geo.setAttribute('uv',new T.Float32BufferAttribute(uv,2))
  geo.setIndex(indices);geo.computeVertexNormals()
  const mesh=new T.Mesh(geo,material)
  mesh.name=name;mesh.receiveShadow=true;root.add(mesh)
 }
 return {strip,add}
}
function streets(root){
 const road=sheet(21,34,12)
 road.rect(edge,0,0,21,34)
 road.rect(pavement,0,0,18,34)
 for(const side of [-1,1]){
  road.rect(white,8.45*side,0,.32,34)
  road.rect(0x717873,9.4*side,0,.12,34)
  for(const lane of [3.4,5.55])road.rect(0x333d43,lane*side,0,.69,34)
  road.rect(gold,0,side*8.5,.35,8)
 }
 road.map.wrapT=T.RepeatWrapping
 const lanes=build(root,road.finish(),'Valley · lanes')
 const junctions=build(root,new T.MeshLambertMaterial({color:pavement,polygonOffset:true,polygonOffsetUnits:-2}),'Valley · junctions')
 // Split every lane before the crossing, leaving one unmarked junction.
 for(const horizontal of [true,false]){
  const along=horizontal?roadX:roadZ,across=horizontal?roadZ:roadX
  const limit=horizontal?570:775
  for(const p of across){
   let a=-limit
   for(const cut of [...along,limit+10.5]){
    const b=cut-10.5
    const count=Math.max(1,Math.round((b-a)/34))
    if(horizontal)lanes.strip(a,b,p-10.5,p+10.5,4.235,count,true)
    else lanes.strip(p-10.5,p+10.5,a,b,4.235,count)
    a=cut+10.5
   }
  }
 }
 for(const x of roadX)for(const z of roadZ)junctions.strip(x-10.5,x+10.5,z-10.5,z+10.5,4.235)
 const {left,right,y,z}=crossing
 lanes.strip(left,right,z-12.5,z+12.5,y+.275,(right-left)/40,true)
 lanes.add();junctions.add()
}
function airfield(root){
 const {x:rx,z:rz,length}=runway
 const w=280,h=length+28
 const atlas=sheet(w,h,2)
 const paint=(c,x,z,a,b)=>atlas.rect(c,x-102,z,a,b)
 paint(edge,0,0,76,h)
 paint(pavement,0,0,66,length)
 paint(edge,147,0,180,660)
 for(let z=-325;z<330;z+=10)paint(0x848d8a,147,z,180,.5)
 for(let x=60;x<235;x+=12)paint(0x848d8a,x,0,.5,660)
 paint(0x303e47,75,0,26,length-80)
 paint(gold,75,0,1,length-80)
 for(let z=-495;z<=495;z+=45)paint(white,0,z,1.5,23)
 for(const d of [-1,1]){
  const end=d*length/2
  paint(0x303e47,54,end-d*54,66,28)
  paint(gold,51,end-d*54,48,1)
  paint(white,d*30,0,1,length)
  for(const side of [-1,1]){
   for(let i=0;i<6;i++)paint(white,side*(5+i*4),end-d*22,2.3,28)
   paint(white,side*19,end-d*151,6,39)
   paint(white,side*22,end-d*210,2,22)
  }
  const segments=[[0,-9,10,2],[4,-4.5,2,8],[4,4.5,2,8],[0,9,10,2],[-4,4.5,2,8],[-4,-4.5,2,8],[0,0,10,2]]
  const digits=d>0?['01236','023456']:['12','0123456']
  digits.forEach((digit,i)=>{
   for(const n of digit){
    const [x,z,a,b]=segments[n]
    paint(white,d*(x+i*14-7),end+d*(z-68),a,b)
   }
  })
 }
 for(const z of [-708,-540,-372])for(let i=-1;i<=1;i++){
  paint(gold,111,z-rz+i*31,38,1)
  paint(gold,126,z-rz+i*31,1,14)
 }
 const mat=atlas.finish()
 mat.alphaTest=.45
 const plane=build(root,mat,'Valley · runway')
 plane.strip(rx-38,rx-38+w,rz-h/2,rz+h/2,4.19)
 plane.add()
}
function aprons(root){
 const {rect,finish}=sheet(136,163,4)
 rect(0x92918b,0,0,136,163)
 for(let i=-64;i<=64;i+=8)rect(0x797d7d,i,0,.25,163)
 for(let i=-80;i<=80;i+=8)rect(0x797d7d,0,i,136,.25)
 rect(0x605f5b,0,-8,136,11)
 rect(gold,0,-8,136,.4)
 for(let i=-65;i<68;i+=6)rect(white,i,-12.5,3,.4)
 rect(pavement,-30,-61,38,38)
 for(let i=0;i<300;i++){
  const a=i*Math.PI/150
  rect(white,-30+14.5*Math.cos(a),-61+14.5*Math.sin(a),1,1)
 }
 for(const side of [-1,1])rect(gold,-30+side*5,-61,2,17)
 rect(gold,-30,-61,10,2)
 const yards=build(root,finish(),'Valley · aprons')
 for(const [x,z,dir,h] of depots){
  const center=z-32*dir
  yards.strip(x-68,x+68,center-81.5,center+81.5,h+.095,1,false,dir<0)
 }
 yards.add()
}
export function pavementNetwork(root){streets(root);airfield(root);aprons(root)}

// Increase precision smoothly with height. Preserve the close camera near
// the ground and keep the near plane inside the smallest chase radius.
export function nearAt(height){
 return .35+1.85*T.MathUtils.smoothstep(height,30,510)
}
