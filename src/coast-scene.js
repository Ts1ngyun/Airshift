import * as T from 'three'
import {coastGround as ground,coastFloor,coastReserved,noise2,pads,streets,strip,summit,port,shoreX,roadSurface} from './coast.js'
import {region} from './region.js'
import {landscape,sky,terrainChecks} from './valley.js'
import {mesh,box,rod,rail,batch,paint,solid,PI} from './models.js'

const {smoothstep,clamp}=T.MathUtils
function randomSequence(){
 let seed=2380731
 return ()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296}
}
// Paint the road finish on the actual terrain mesh. There are no second,
// coplanar road polygons to shimmer or to fall through at long range.
function groundFinish(){
 const scale=.8,w=region.x*2*scale,h=region.z*2*scale
 const bytes=new Uint8Array(w*h*4),rng=randomSequence()
 // At a bend, the nearest centre line owns the paint. Blending each
 // sample's end cap separately would stamp a chain of rings on the road.
 const nearest=new Uint16Array(w*h).fill(65535)
 function ink(i,j,hex,alpha=255){
  const k=(i+j*w)*4
  if(bytes[k+3]>alpha)return
  const dim=(rng()-.5)*11
  bytes[k]=(hex>>16)+dim;bytes[k+1]=((hex>>8)&255)+dim;bytes[k+2]=(hex&255)+dim;bytes[k+3]=alpha
 }
 function patch(x,z,width,depth,hex,alpha=255){
  const i0=Math.round((x-width/2+region.x)*scale),i1=Math.round((x+width/2+region.x)*scale)
  const j0=Math.round((z-depth/2+region.z)*scale),j1=Math.round((z+depth/2+region.z)*scale)
  for(let j=j0;j<j1;j++)for(let i=i0;i<i1;i++)ink(i,j,hex,alpha)
 }
 for(const [x,z,a,b] of pads.slice(0,13)){
  patch(x,z,a*2+7,b*2+7,0x696254,98)
  patch(x,z,a*2,b*2,0x454e52,224)
  for(let k=-b+10;k<b;k+=10)patch(x,z+k,2*a,1.1,0x43494c,227)
  for(let k=-a+10;k<a;k+=10)patch(x+k,z,1.1,2*b,0x42484b,227)
 }
 for(const {width,samples} of streets){
  let dist=0
  for(let k=1;k<samples.length;k++){
   const a=samples[k-1],b=samples[k],dx=b.x-a.x,dz=b.z-a.z
   const len=Math.hypot(dx,dz),pad=width/2+7
   const i0=Math.floor(scale*(Math.min(a.x,b.x)-pad+region.x)),i1=Math.ceil(scale*(Math.max(a.x,b.x)+pad+region.x))
   const j0=Math.floor(scale*(Math.min(a.z,b.z)-pad+region.z)),j1=Math.ceil(scale*(Math.max(a.z,b.z)+pad+region.z))
   for(let j=j0;j<=j1;j++)for(let i=i0;i<=i1;i++){
    const x=(i+.5)/scale-region.x-a.x,z=(j+.5)/scale-region.z-a.z
    const u=(x*dx+z*dz)/len
    const d=Math.sqrt((x*dz-z*dx)**2/(len*len)+(u-clamp(u,0,len))**2)
    const lip=width*.5-d
    if(lip< -6)continue
    const pos=i+w*j,rank=Math.round(1000*d/width)
    if(rank>=nearest[pos]||width<10&&bytes[pos*4+3]>=231)continue
    nearest[pos]=rank
    const alpha=bytes[pos*4+3]
    if(lip<0&&alpha>=220)continue
    bytes[pos*4+3]=0
    if(lip<0){ink(i,j,0x756f60,Math.round((1+lip/6)*147));continue}
    const line=width>=12&&lip>.73&&lip<1.32
    const track=Math.abs(d-width*.22)<1.02
    const mark=width>12&&d<.34&&(dist+u)%20<6.5
    ink(i,j,mark?0x958657:line?0x717570:track?0x363c40:0x414649,mark||line?252:width<10?195:231)
   }
   dist+=len
  }
 }
 const {x,z,length}=strip
 patch(x,z,68,length,0x313940)
 patch(x+88,z,23,length-75,0x3b4349)
 for(const side of [-1,1]){
  patch(x+side*31,z,1.8,length,0xc4c9c5)
  for(let j=0;j<10;j++)patch(x-23+5*j,z+side*(length/2-24),2.8,31,0xeef0e6)
  patch(x+44,z+side*(length/2-71),89,25,0x394147)
 }
 for(let i=-11;i<=11;i++)patch(x,z+i*41,1.7,20,0xcfd3cb)
 const t=new T.DataTexture(bytes,w,h)
 t.colorSpace=T.SRGBColorSpace;t.generateMipmaps=true;t.anisotropy=4
 t.minFilter=T.LinearMipmapLinearFilter;t.magFilter=T.LinearFilter;t.needsUpdate=true
 return t
}
function talus(root,rand,grain){
 const stone=new T.DodecahedronGeometry(1,0),p=stone.attributes.position
 for(let i=0;i<p.count;i++){
  const x=p.getX(i),y=p.getY(i),z=p.getZ(i)
  p.setXYZ(i,x+.18*y,Math.min(.69,y+.09*z),z-.15*x)
 }
 stone.computeVertexNormals()
 const geo=new T.IcosahedronGeometry(1,0)
 const rockMat=new T.MeshLambertMaterial({color:0xecf3ff})
 rockMat.onBeforeCompile=shader=>{
  shader.uniforms.noiseField={value:grain}
  const field='varying vec3 slab;varying float soil;\n'
  shader.vertexShader=field+shader.vertexShader.replace('#include <begin_vertex>',`
   #include <begin_vertex>
   slab=(instanceMatrix*vec4(position,1.)).xyz;
   soil=smoothstep(-.29,.68,position.y);`)
  shader.fragmentShader=field+'uniform sampler2D noiseField;\n'+shader.fragmentShader.replace('#include <color_fragment>',`
   #include <color_fragment>
   vec2 uv=vec2(slab.x+slab.z*.86,slab.y+.09*slab.z);
   float strata=texture2D(noiseField,uv/vec2(22.,7.)).r;
   float flecks=texture2D(noiseField,uv*.25).r;
   diffuseColor.rgb*=clamp(.62*strata+.52*flecks,.21,1.12)*(.43+.74*soil);
   diffuseColor.rgb+=vec3(.013,.021,.031)*(1.-soil);
  `)
 }
 const rocks=new T.InstancedMesh(stone,rockMat,4000)
 const shrub=new T.InstancedMesh(geo,new T.MeshLambertMaterial({color:0xf6efe7}),3400)
 const temp=new T.Object3D(),c=new T.Color()
 let r=0,n=0
 for(let j=0;j<14000&&(r<4000||n<3400);j++){
  const z=(rand()-.5)*2800
  const x=j%4?rand()*1680-710:shoreX(z)+rand()*128-38
  const y=ground(x,z)
  if(y< -1.8||coastReserved(x,z))continue
  const a=ground(x+3,z)-y,b=ground(x,z+3)-y
  const slope=Math.hypot(a,b)/3
  const dark=noise2(x/71,z/61)<.47
  if(r<4000&&(slope>.27||y<5||j%7===1)){
   const edge=slope>.55||y<2
   const size=edge?1+rand()**2*6.4:.5+rand()*1.7
   const face=slope>.35
   temp.position.set(x,y-size*(face?.56:.32),z)
   temp.scale.set(size*(1+rand()*.84),size*(face?1.53:edge?1:.54),size*(.64+rand()*.49))
   temp.rotation.set(.06*rand(),face?Math.atan2(a,b):rand()*PI,rand()*.29-.12)
   temp.updateMatrix();rocks.setMatrixAt(r,temp.matrix)
   rocks.setColorAt(r++,c.set(dark?0x5f6369:0x787674).multiplyScalar(.58+rand()*.44))
  }else if(n<3400&&y>4&&slope<.44&&noise2(x/38,z/51)>.46){
   const size=.8+rand()**2*2.6
   temp.position.set(x,y+.22*size,z);temp.rotation.set(0,rand()*PI,.18)
   temp.scale.set(size,.49*size,.83*size);temp.updateMatrix()
   shrub.setMatrixAt(n,temp.matrix)
   shrub.setColorAt(n++,c.set(dark?0x484f37:0x777747).multiplyScalar(.57+rand()*.58))
  }
 }
 rocks.receiveShadow=shrub.receiveShadow=true;root.add(rocks,shrub)
 return q=>{
  rocks.count=Math.round(r*(q==='low'?.4:q==='auto'?.72:1))
  shrub.count=Math.round(n*(q==='low'?.32:q==='auto'?.72:1))
  rocks.castShadow=shrub.castShadow=q==='high'
 }
}

function harborShade(x,z){
 if(x>port.pier+120||Math.abs(z-port.z)>122)return 1
 const u=Math.abs(z-port.z)
 const hull=Math.max(Math.abs(x-port.ship+3)-19+Math.max(0,u-63)*.37,u-port.length*.5)
 const jetty=Math.max(Math.abs(x-port.pier+3)-19,u-86)
 const belt=Math.max(Math.abs(x-port.pier-48)-66,u-6)
 return .46+.54*smoothstep(Math.min(hull,jetty,belt),-3,12)
}
export function seaCliffs(root,quality='low'){
 const rand=randomSequence()
 root.fog=new T.FogExp2(0x46667e,.000398)
 root.background=new T.Color(0xb2c8d5)
 const skyLight=new T.HemisphereLight(0xc9e0f1,0x899198,1.64)
 const sun=new T.DirectionalLight(0xffeed6,2.34)
 sun.castShadow=true;sun.shadow.mapSize.set(2048,2048)
 Object.assign(sun.shadow.camera,{left:-360,right:360,top:360,bottom:-360,near:10,far:1690})
 sun.shadow.camera.updateProjectionMatrix();sun.shadow.normalBias=.22;sun.shadow.bias=-.0002
 root.add(sun,sun.target,skyLight)
 const dome=sky(root,true),{terrain,water,indices}=landscape(root,rand,groundFinish(),harborShade)
 const detailLevel=talus(root,rand,terrain.material.map)
 const stamps=new Uint8Array(1024*1024).fill(255)
 function stamp(x,z,w,d){
  const a=512+x/3.25,b=512+z/3.25
  const sx=(w*.73+5)/3.25,sy=(d*.73+5)/3.25
  for(let j=Math.ceil(b-sy);j<=b+sy;j++)for(let i=Math.ceil(a-sx);i<=a+sx;i++){
   const q=Math.max(Math.abs((i-a)/sx),Math.abs((j-b)/sy))
   if(q<1)stamps[j*1024+i]=Math.min(stamps[j*1024+i],Math.round(255*(.13+.87*smoothstep(q,.43,1))))
  }
 }
 const atlas=new T.DataTexture(stamps,1024,1024,T.RedFormat)
 atlas.minFilter=T.LinearMipmapLinearFilter;atlas.magFilter=T.LinearFilter;atlas.generateMipmaps=true;atlas.needsUpdate=true
 terrain.material.userData.stamps=atlas
 const buildings=new T.Group(),extras=new T.Group(),obstacles=[]
 const shell=paint(0x9a9b94),zinc=paint(0xb7b8ab),slate=paint(0x394650),dark=paint(0x283137)
 const rust=paint(0xaa4a33),ochre=paint(0xd6a54d),jade=paint(0x28675e),navy=paint(0x384e6a)
 const glass=paint(0x294353,58),white=solid(0xe1e1d9),lamp=solid(0xff6339)
 const mats=[slate,navy,zinc,rust,jade,ochre]
 for(const mat of [shell,zinc,slate,dark,rust,ochre,jade,navy]){
  mat.specular.set(0x172532)
  mat.onBeforeCompile=shader=>{
   shader.uniforms.grain={value:terrain.material.map}
   const vary='varying vec3 yard;varying vec3 face;\n'
   shader.vertexShader=vary+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n yard=position; face=normal;')
   shader.fragmentShader=vary+'uniform sampler2D grain;\n'+shader.fragmentShader.replace('#include <color_fragment>',`
    #include <color_fragment>
    vec2 xy=mix(yard.xz,vec2(abs(face.x)>.71?yard.z:yard.x,yard.y),1.-abs(face.y));
    float ribs=sin(xy.x*7.7)*.13*(1.-smoothstep(.16,1.12,fwidth(xy.x)));
    float stain=texture2D(grain,xy/vec2(7.,25.)).x;
    float pits=texture2D(grain,xy/4.).x;
    diffuseColor.rgb*=clamp(.74+.61*(stain-.72)+.39*(pits-.7)+ribs,.3,1.15);
   `)
  }
 }
 function bounds(x,y,z,w,h,d){
  obstacles.push(new T.Box3(new T.Vector3(x-w/2,y,z-d/2),new T.Vector3(x+w/2,y+h,z+d/2)))
 }
 function block(mat,x,y,z,w,h,d){
  box(buildings,mat,x,y+h/2,z,w,h,d);bounds(x,y,z,w,h,d)
  if(y<=ground(x,z)+2){
   stamp(x,z,w,d)
   // Sink a plinth under the apron wherever a graded approach meets it.
   let bottom=y
   for(const a of [-.49,0,.49])for(const b of [-.49,0,.49])bottom=Math.min(bottom,ground(x+w*a,z+d*b))
   if(bottom<y-.12){
    const below=y-bottom+1.2
    box(buildings,slate,x,y-below*.5,z,w*.993,below+.04,d*.993)
    bounds(x,y-below,z,w*.993,below,d*.993)
   }
  }
 }
 function stack(x,y,z,w,d,h,tint){
  block(shell,x,y,z,w,h,d)
  box(buildings,tint,x,y+h,z,w+.9,.8,d+.9)
  for(const sign of [-1,1]){
   const front=z+sign*(d*.5+.12)
   box(buildings,dark,x,y+h*.33,front,w*.65,h*.66,.34)
   box(buildings,ochre,x,y+h*.77,front,w*.98,.7,.37)
   for(let i=-2;i<=2;i++)box(buildings,glass,x+sign*(w*.5+.12),y+h*.63,z+i*d*.18,.32,h*.29,d*.137)
   for(let i=0;i<5;i++)box(extras,shell,x,y+1.2*i,front+sign*.24,w*.63,.11,.12)
  }
  for(let i=-2;i<=2;i++)box(buildings,zinc,x+i*w*.185,y+h+.52,z,.36,.25,d)
  box(buildings,slate,x+w*.26,y+h+1,z-d*.26,4.5,1.6,7)
  box(extras,zinc,x+w*.26,y+h+1.85,z-d*.26,4.8,.18,7.25)
 }
 function fence(x,y,z,length,along=false){
  const dx=along?0:1,dz=along?1:0
  const n=Math.ceil(length/5)
  for(const above of [1.02,1.68])box(extras,above>1.4?ochre:dark,x,y+above,z,dx?length:.13,.15,dx?.13:length)
  for(let i=0;i<=n;i++){
   const f=(i/n-.5)*length
   box(extras,slate,x+f*dx,y+.88,z+f*dz,.18,1.77,.18)
  }
 }
 function tank(x,y,z,r,h,band=ochre){
  stamp(x,z,r*2,r*2)
  rod(buildings,zinc,[x,y-.6,z],[x,y+h,z],r)
  rod(buildings,band,[x,y+h*.68,z],[x,y+h*.78,z],r+.19)
  rod(buildings,slate,[x,y+h,z],[x,y+h+.7,z],r+.28)
  rod(buildings,shell,[x,y+h+.68,z],[x,y+h+1,z],r-.45)
  rod(buildings,slate,[x,y+h+1,z],[x,y+h+1.85,z],r*.23)
  for(const side of [-1,1])rail(extras,ochre,[x+side*.9,y,z-r-.41],[x+side*.9,y+h+2,z-r-.41],.18)
  for(let i=0;i<h;i+=1.45)box(extras,dark,x,y+i,z-r-.34,1.9,.13,.24)
  if(h>10){
   const path=i=>[x+Math.sin(i*PI/6)*(r-.67),y+h+2.3,z+Math.cos(i*PI/6)*(r-.67)]
   for(let i=0;i<12;i++){
    const p=path(i)
    rail(extras,ochre,p,path(i+1),.13)
    rail(extras,slate,p,[p[0],p[1]-1.29,p[2]],.15)
   }
   const start=[x-r*.92,y+.25,z+r*.46]
   rod(buildings,slate,start,[start[0],y+h*.96,start[2]],r*.043)
  }
  bounds(x,y,z,1.84*r,h+1,1.84*r)
 }
 function container(x,y,z,color){
  block(color,x,y,z,12.3,3.52,4.65)
  box(buildings,dark,x,y+.09,z,12.5,.31,4.73)
  box(buildings,slate,x,y+3.5,z,12.5,.22,4.84)
  for(let i=-4;i<5;i++)box(extras,slate,x+i*1.29,y+1.8,z,.09,3.16,4.7)
 }
 function mast(x,y,z,h){
  for(const a of [-1,1])for(const b of [-1,1]){
   rail(buildings,slate,[x+5*a,y,z+5*b],[x+.9*a,y+h,z+.9*b],1.1)
   for(let j=0;j<7;j++){
    const at=i=>[x+(i%2?-a:a)*(5-i*.58),y+h*i/7,z+b*(5-i*.58)]
    rail(buildings,j%2?rust:zinc,at(j),at(j+1),.54)
   }
  }
  for(const r of [.48,.76,.91]){
   box(buildings,dark,x,y+r*h,z,10,1.4,6)
   box(buildings,zinc,x,y+r*h+.87,z,10.3,.36,6.3)
   for(const d of [-1,1])box(buildings,zinc,x+5.6*d,y+r*h+2.3,z,.92,5.4,1.55)
  }
  rail(buildings,zinc,[x,y+h,z],[x,y+h+14,z],.71)
  box(buildings,lamp,x,y+h+14.7,z,1.6,1.6,1.6);bounds(x,y,z,8,h+14,8)
 }

 // A string of work sites, from the elevated intake to the coast. Use
 // different footprints and roof profiles for each landmark.
 function array(x,y,z,n){
  for(let i=0;i<n;i++){
   const px=x+i*12.3
   for(let j=0;j<4;j++){
    const pz=z+j*7
    const panel=box(buildings,navy,px,y+2.4,pz,11.5,.39,5.8)
    panel.rotation.x=-.31
    for(let k=-2;k<=2;k++)box(extras,zinc,px+k*2.2,y+2.63,pz,.09,.06,5.8,0,-.31)
    for(const d of [-1,1])box(extras,dark,px+d*4.7,y+1.15,pz,.46,2.3,.48)
   }
  }
  bounds(x+(n-1)*6.15,y,z+10.5,12*n,3.35,26)
 }
 // Service pipes track the exposed rock and gain clearance over roads.
 function pipeline(nodes,width=1.45,tracks=2){
  for(let j=1;j<nodes.length;j++){
   const [ax,az,ay]=nodes[j-1],[bx,bz,by]=nodes[j]
   const len=Math.hypot(bx-ax,bz-az),count=Math.max(1,Math.ceil(len/32))
   const nx=(bz-az)/len,nz=(ax-bx)/len
   const pos=(f,o,dy)=>[ax+(bx-ax)*f+nx*o,ay+(by-ay)*f+dy,az+(bz-az)*f+nz*o]
   for(let k=0;k<tracks;k++){
    const off=(k-(tracks-1)*.5)*(width*2+.65)
    rod(buildings,k%2?shell:zinc,pos(0,off,0),pos(1,off,0),width)
    for(let i=0;i<count;i++)rod(extras,dark,pos(i/count,off,0),pos((i+.045)/count,off,0),width+.22)
   }
   for(let k=0;k<count;k++){
    const f=k/count,next=(k+1)/count
    const [x,y,z]=pos(f,0,0),base=ground(x,z)
    const half=(tracks-.5)*(width+.42)
    if(y>base+width){
     rail(buildings,dark,pos(f,-half,-width),pos(f,half,-width),.94)
     for(const d of [-1,1]){
      const end=pos(f,d*half*.83,-width)
      if(roadSurface(end[0],end[2],13))continue
      const floor=ground(end[0],end[2])-2.1
      box(buildings,slate,end[0],(floor+end[1])*.5,end[2],1.06,Math.abs(end[1]-floor),1.06)
      if(end[1]>floor)bounds(end[0],floor,end[2],1.2,end[1]-floor,1.2)
     }
    }
    for(let i=0;i<4;i++){
     const t=f+(next-f)*(i+.5)/4,[px,py,pz]=pos(t,0,0)
     const size=len/(count*4)
     bounds(px,py-width-Math.abs(by-ay)/(count*8),pz,
      Math.abs(nx*half*2)+Math.abs(nz*size)+width,2*width+Math.abs(by-ay)/(count*4),Math.abs(nz*half*2)+Math.abs(nx*size)+width)
    }
   }
  }
 }
 // Covered siding and crane gantry at the cargo transfer points.
 function hoist(x,y,z,span,height){
  for(const s of [-1,1]){
   const a=x+s*span/2
   for(const d of [-1,1]){
    rail(buildings,ochre,[a,y,z+d*6],[a,y+height,z+d*2],1.19)
    box(buildings,dark,a,y+.5,z+d*6,2.7,1.12,4.1)
    box(extras,dark,a,y+.07,z+d*6,25,.15,.44)
   }
   box(buildings,zinc,a,y+height-2,z,1.05,1.3,6.5)
   bounds(a,y,z,1.8,height,9)
   box(buildings,ochre,x,y+height+.3,z+2*s,span+10,1.57,1.1)
  }
  box(buildings,slate,x-4,y+height-1,z,4.5,2.25,6)
  for(const s of [-1,1])box(extras,dark,x-4+1.35*s,y+height-5,z,.12,6.3,.12)
  box(buildings,rust,x-4,y+height-8,z,4.5,.92,1.45)
  bounds(x,y+height-.6,z,span+10,1.8,5)
  fence(x,y+height+1.1,z+2,span+9)
 }
 function intake(x,y,z){
  block(slate,x,y,z,20,8.4,12)
  box(buildings,zinc,x,y+8.3,z,21.3,.5,13.1)
  box(buildings,glass,x,y+5.25,z+6.1,18,2.8,.48)
  for(let i=-1;i<=1;i++){
   box(buildings,shell,x+i*6,y+9.35,z,4.8,1.7,7.7)
   for(let j=-1;j<=1;j++)box(extras,dark,x+i*6,y+10.27,z+j*2.3,3.7,.16,1.1)
  }
  box(buildings,rust,x,y+7.44,z+6.33,20,.68,.94)
 }
 // Twin stack skyline, stepped equipment deck, and the upper station.
 const {x:mx,z:mz,h:my}=summit
 block(slate,mx,my-.8,mz,143,8,94)
 stack(mx-16,my+7,mz,63,42,18,zinc)
 stack(mx+48,my+7,mz+16,31,41,14,ochre)
 for(let i=0;i<2;i++){
  const h=89+i*14,x=mx-34+i*14,z=mz-27
  rod(buildings,dark,[x,my+7,z],[x,my+h,z],4.35)
  for(let j=0;j<7;j++)rod(buildings,j%3?slate:rust,[x,my+h-8*j-3,z],[x,my+h-8*j,z],4.56)
  box(buildings,lamp,x,my+h+.3,z,2,1.2,2);bounds(x,my+7,z,8,h,8)
 }
 mast(mx+44,my+7,mz-28,83)
 for(const d of [-1,1])fence(mx+71*d,my+7,mz,91,true)
 for(let j=0;j<3;j++)tank(mx-58,my+7,mz-16+j*21,8.3,17-j,ochre)
 for(let j=0;j<4;j++)container(mx-35+14*j,my+7,mz+31,mats[j])
 for(let i=0;i<2;i++){
  const x=mx-34+i*14,z=mz-27
  for(const j of [0,1]){
   const h=my+49+j*22
   rod(buildings,zinc,[x,h,z],[x,h+.48,z],5.58)
   if(i===0)box(buildings,slate,x+7,h,z,14,.8,3.2)
  }
 }
 intake(mx+9,my+7,mz-32)
 for(const side of [-1,1])for(let j=-3;j<=3;j++){
  const x=mx+j*17,z=mz+side*53
  box(buildings,dark,x,my+.92,z,15.75,1.8,.65)
  box(extras,ochre,x,my+2,z,15.76,.31,.64)
 }
 // Shore outpost, loading platforms, and a switchyard by the inlet.
 stack(-451,36,-195,39,58,10,navy)
 array(-413,36,-219,3)
 tank(-397,36,-172,9,12,jade)
 mast(-461,36,-158,26)
 stack(-404,27,552,75,47,11,rust)
 for(let i=0;i<5;i++)container(-435+i*15,27,590,mats[i])
 hoist(-408,27,589,62,16)
 stack(-372,43,-634,55,31,11,slate)
 array(-392,43,-604,5)
 // A high covered conveyor links the storage shed to the jetty. The
 // carrier is moored, so the bridge openings and deck remain predictable.
 function harbor(){
  const {pier:x,ship:v,z,length,arm}=port
  const segments=10,step=(arm-x)/segments
  const bridge=i=>38.5-10*smoothstep(i,1,segments-1)
  for(let n=0;n<segments;n++){
   const a=arm-step*n,b=a-step,h=bridge(n),k=bridge(n+1)
   const span=(mat,y,side,w,d)=>rail(buildings,mat,[a,h+y,z+side],[b,k+y,z+side],w,d)
   span(dark,0,0,7.3,2.4);span(zinc,3.8,0,7,.42)
   for(const side of [-1,1]){
    span(n%3===0?ochre:slate,2.75,side*3.23,.36,1.8)
    for(let i=0;i<4;i++){
     const p=j=>[a-step*(i+j)/4,h+(k-h)*(i+j)/4+1.3+((i+j)%2)*2.6,z+side*3.27]
     rail(extras,shell,p(0),p(1),.27)
    }
    const floor=ground(b,z+side*2.65)-1.2
    const base=n===segments-1?7:floor
    if(k>base){
     box(buildings,slate,b,(k+base)/2,z+side*2.65,1.42,k-base,1.42)
     bounds(b,base,z+side*2.65,1.42,k-base,1.42)
     if(k-base>12)rail(buildings,zinc,[b,base+1,z+side*2.65],[b,k-1,z-side*2.65],.63)
    }
   }
   if(a> -650)stamp(b,z,5,10)
   bounds((a+b)/2,Math.min(k,h)-1.25,z,step,5.4+Math.abs(k-h),7.5)
  }
  block(slate,arm,27,z,14,16,17)
  box(buildings,zinc,arm,43,z,15,.72,17.6)
  for(const sign of [-1,1]){
   box(buildings,ochre,arm,40,z+8.6*sign,14.2,1.6,.33)
   for(let i=-5;i<=5;i++){
    const u=z+i*15
    rod(buildings,dark,[x+sign*12,-2,u],[x+sign*12,7,u],1.6)
    box(buildings,ochre,x+sign*17,7.38,u,.47,.65,9)
    if(!(i%2))box(buildings,dark,x+sign*17.3,4,u,1.3,4,3.6)
   }
  }
  box(buildings,slate,x,5.1,z,34,3.7,171)
  box(buildings,shell,x,7,z,34.25,.42,171.5)
  bounds(x,-1,z,34.5,8.4,171.5)
  for(let i=0;i<5;i++)container(x+6,7.2,z-72+i*6.5,mats[i])
  intake(x,7.2,z+65)
  for(const sign of [-1,1]){
   const centre=z+sign*26
   for(const a of [-1,1]){
    for(const b of [-1,1]){
     const bottom=[x+a*9,7.2,centre+b*7],top=[x+a*6,30,centre+b*3]
     rail(buildings,ochre,bottom,top,1.74)
     bounds(x+a*7.5,7,centre+b*5,3.4,22.9,5.7)
     box(buildings,dark,x+a*9,8.39,centre+b*7,3.5,2.4,4.4)
    }
    rail(buildings,ochre,[x+a*7,31,centre],[x,53,centre],1.29)
    rail(buildings,zinc,[x,53,centre+a*1.35],[v-8,37,centre+a*1.35],.39)
    rail(buildings,zinc,[x,52,centre+a*1.35],[x+17,30.5,centre+a*1.35],.37)
   }
   box(buildings,ochre,x,30,centre,36,2.12,11)
   box(buildings,slate,x+9,32.57,centre,9,4,8)
   box(buildings,glass,x-9,32,centre+4,6,4,4.5)
   box(buildings,lamp,x,53.9,centre,1.56,1.36,1.56)
   bounds(x,28.9,centre,36,5,11)
   bounds(x,31,centre,7,22.8,3)
   rail(buildings,ochre,[x,32,centre],[v-7,37,centre],4.7,3.62)
   for(let j=0;j<6;j++){
    const h=32+5*(j+.5)/6,u=x+(v-7-x)*(j+.5)/6
    bounds(u,h-2.15,centre,9,4.3,4.58)
    rail(extras,slate,[u+4,h+1.8,centre+2.34],[u-4,h-1.8,centre+2.34],.45)
   }
   rod(buildings,slate,[v,15,centre],[v,36,centre],1.67)
   bounds(v,15,centre,3.4,21,3.4)
  }
  // The narrower waterline and tapered bow are part of the mesh.
  function hull(w,h,y,paint){
   const g=new T.BoxGeometry(w,h,length,1,1,16)
   const scale=t=>1-.85*smoothstep(t,.53,1)-.37*smoothstep(-t,.77,1)
   const p=g.attributes.position
   for(let i=0;i<p.count;i++){
    const r=p.getZ(i)/(length*.5)
    p.setX(i,p.getX(i)*scale(r)*(p.getY(i)>0?1:.96))
   }
   g.computeVertexNormals()
   mesh(buildings,g,paint,v,y,z)
  }
  hull(34.1,4,0,rust);hull(35.8,9.5,6.7,navy);hull(36.2,.9,11.7,slate)
  for(let j=-7;j<=7;j++)bounds(v,-1,z+j*12,36*(1-.79*smoothstep(j,4,8)-.26*smoothstep(-j,6,8)),13.17,12.4)
  for(let j=-2;j<3;j++){
   const cut=z+j*25
   box(buildings,dark,v,12.5,cut,27,.93,21)
   box(buildings,j%2?rust:slate,v,13.23,cut,24.6,.81,18.6)
   for(let i=-3;i<=3;i++)box(extras,zinc,v+3.27*i,13.72,cut,.24,.18,18.7)
  }
  const aft=z-73
  block(zinc,v,12.1,aft,20,11,15)
  block(shell,v,23.1,aft,27,3.1,13)
  block(glass,v,26.2,aft,27.2,2.37,13.4)
  box(buildings,zinc,v,29,aft,28,.84,14)
  rod(buildings,rust,[v,16,aft-10],[v,32,aft-10],2.55)
  rod(buildings,slate,[v,32,aft-10],[v,34,aft-10],2.71)
  mast(v,12.2,z+71,16)
 }
 harbor()
 // B: the round settling basins stand out from the air.
 for(const x of [7,48]){
  tank(x,86,-350,16,11,jade)
  rod(buildings,jade,[x,98.9,-350],[x,99,-350],14.27)
 }
 stack(-20,86,-351,17,41,15,zinc)
 // C1, C2 and C3 all have unique ground silhouettes.
 stack(-114,49,-35,41,65,12,jade)
 stack(-78,49,-43,16,41,9,slate)
 for(let i=0;i<4;i++)container(-136+i*15,49,23,mats[(i+3)%mats.length])
 intake(-75,49,0)
 hoist(-116,49,24,56,14)
 fence(-151,49,-25,92,true)
 for(let k=0;k<3;k++){
  const width=52-k*10
  block(k&1?slate:shell,34,68+k*3,-6,width,3,width*.75)
 }
 rod(buildings,jade,[34,77,-6],[34,77.52,-6],10.8)
 for(const side of [-1,1])box(buildings,white,34+side*2.4,77.58,-6,1.18,.085,8)
 box(buildings,white,34,77.58,-6,5,.09,1.16)
 for(let i=0;i<16;i++){
  const ring=(j,r,h)=>[34+Math.sin(j*PI/8)*r,h,-6+Math.cos(j*PI/8)*r]
  rail(buildings,white,ring(i,9,77.58),ring(i+1,9,77.58),.31,.1)
  if(!(i%2))box(buildings,lamp,...ring(i,10.6,77.78),.37,.43,.37)
 }
 for(const d of [-1,1])fence(34,74,-6+d*15,40)
 // At C2 the landing deck sits above a cut in the rock. A concrete
 // retaining face and a recessed entrance give the drop a visible scale.
 for(let i=-3;i<=3;i++){
  const x=34+i*7.2
  const low=ground(x,14)-.5
  if(low<67){
   box(buildings,shell,x,(68.1+low)*.5,13.84,1.1,68.1-low,1.48)
   box(buildings,zinc,x,67.7,14.08,7.15,.59,1.88)
   box(buildings,ochre,x,66.3,13.84,7.14,.41,1.2)
   for(let h=64;h>low;h-=4)box(extras,shell,x,h,13.64,7.2,.33,.63)
  }
 }
 for(let i=0;i<2;i++){
  const x=18+i*12
  box(buildings,slate,x,68.34,15,9,1.27,.8)
  for(let j=-2;j<=2;j++)box(extras,ochre,x+j*1.8,68.34,15.5,.8,1.11,.18,.52)
 }
 fence(13,71,-6,29,true)
 for(let i=0;i<4;i++)container(129+i*15,48,183,mats[i+1])
 stack(146,48,132,46,40,17,rust)
 hoist(150,48,183,63,14)
 for(let i=0;i<2;i++)container(140+i*16,48,171,mats[3+i])
 for(let i=0;i<6;i++)box(buildings,i%2?zinc:ochre,202,49,101+i*15,1.8,2,13.9)
 for(let i=0;i<2;i++)tank(189,48,124+i*25,9,16+i*6,ochre)
 // Long shore-side materials shed. Recessed bays and structural ribs.
 for(let j=-2;j<=2;j++){
  const z=33+j*54
  block(slate,261,53,z,49,11,52)
  box(buildings,j&1?shell:zinc,261,64.1,z,51.7,1.12,53)
  for(const i of [-1,1]){
   box(buildings,dark,236.31,57.1,z+11*i,.75,8.2,15)
   box(buildings,ochre,236.19,62.16,z+11*i,1,.61,21)
   box(extras,slate,261,65,z+18*i,48,1.12,.85)
  }
  if(j!==0)tank(269,64.5,z,8.15,3.7,jade)
 }
 // D, E, F and the freight apron.
 stack(-209,42,329,54,34,12,slate)
 for(const i of [-1,0,1])container(-223+i*17,42,296,mats[2+i])
 for(let j=0;j<3;j++){
  tank(453+j*36,80,-84,14.3,16+j*1.7,jade)
  tank(453+j*31,80,-42,8,28,rust)
 }
 intake(539,80,-34)
 stack(474,55,350,57,38,20,shell)
 for(let i=0;i<3;i++)tank(520,55,326+20*i,8.3,14.8,navy)
 for(let i=0;i<6;i++)container(446+i*15,55,382,mats[i])
 mast(272,51,579,45)
 // Pipe runs join the industrial terraces. Taller spans bridge the lanes.
 pipeline([[265,-61,66],[290,-107,69],[301,-201,84],[303,-362,114],[288,-491,119],[272,-609,160],[266,-659,214],[251,-709,329],[245,-813,324]],1.85,3)
 pipeline([[501,347,78],[605,372,80],[754,369,78],[808,343,60],[930,337,49],[1172,356,49]],1.88,4)
 pipeline([[556,-65,86],[574,-86,97],[694,-175,86],[728,-337,68],[719,-471,63],[612,-646,120]],1.1)
 pipeline([[-347,-588,49],[-313,-570,57],[-248,-451,75],[-106,-374,96],[2,-366,96]],1.03)
 // Eastern runway. The centre line and sidings are painted in the same
 // filtered texture as the road network.
 for(const side of [-1,1])for(let i=0;i<33;i++)
  box(extras,white,strip.x+side*32.4,12.28,strip.z-480+i*30,.92,.7,.92)
 for(const z of [-588,-458,-328])stack(1084,12,z,56,89,20,navy)
 block(shell,1087,12,-188,15,39,15)
 block(glass,1087,51,-188,28,7,24)
 box(buildings,rust,1087,58.2,-188,29,1,25)
 mast(1087,59,-188,17)
 // A few distant silhouettes beyond the flight boundary give the sea scale.
 for(let j=0;j<8;j++){
  const x=-1570-rand()*1480,z=-1520+rand()*3000
  const hull=mesh(buildings,new T.CylinderGeometry(1,.86,1,10),slate,x,3.6,z)
  hull.scale.set(19,9,95)
  box(buildings,shell,x,13,z-36,22,14,31)
  box(buildings,dark,x,24,z-34,24,9,19)
  for(let i=0;i<6;i++)box(buildings,mats[(j+i)%6],x,10,z+i*12,24,6,10)
 }
 root.add(batch(buildings),batch(extras))
 const checks=terrainChecks(obstacles,coastFloor)
 const sunlight=new T.Vector3(400,590,-392)
 function setQuality(q){
  terrain.geometry.setIndex(indices[q]??indices.low)
  extras.visible=q!=='low'
  detailLevel(q)
 }
 setQuality(quality)
 return {
  ...checks,terrain,setQuality,
  tick(camera,s){
   dome.position.copy(camera.position)
   dome.material.uniforms.wind.value=s.time
   water.material.uniforms.uTime.value=s.time
   sun.target.position.copy(s.pos)
   sun.position.copy(s.pos).add(sunlight)
  }
 }
}
