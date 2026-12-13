import * as T from 'three'
import {stalls,glintSite} from './stage.js'
import {vec,clamp,smooth} from './flight.js'
import {terrainEdge,cell,ground,floorAt,roadX,roadZ,river,runway,island} from './region.js'
import {mesh,box,rod,batch,paint,solid,PI} from './models.js'

function seedRandom(seed){
 return ()=>{seed=(1664525*seed+1013904223)>>>0;return seed/4294967296}
}
function noise(x,z){
 const hash=(x,z)=>{const r=Math.sin(135.51*x+192.13*z)*81645.323;return r-Math.floor(r)}
 const i=Math.floor(x),j=Math.floor(z),s=smooth(0,1,x-i),t=smooth(0,1,z-j)
 return (hash(i,j)*(1-s)+hash(i+1,j)*s)*(1-t)+(hash(i,j+1)*(1-s)+hash(i+1,j+1)*s)*t
}
const {x:reachX,z:reachZ}=terrainEdge
function mountain(x,z){
 const mask=smooth(0,670,Math.max(Math.abs(x)-reachX,Math.abs(z)-reachZ))
 if(mask===0)return ground(x,z)
 const acc=(d)=>Math.abs(noise(x/d,z/d)-.5)
 const ridge=1.06-acc(480)*1.33-acc(185)*.52-acc(62)*.26-acc(25)*.13
 return T.MathUtils.lerp(ground(x,z),(400+530*noise(x/850,z/850))*ridge,mask)
}
// A repeatable layered surface gives the player ground motion cues at low altitude.
function surface(size,tiles,contrast){
 const bytes=new Uint8Array(size*size*4)
 const rng=seedRandom(323311)
 const layers=[4,8,16,32,64,128].map(scale=>{
  const data=Float32Array.from({length:scale*scale},()=>rng()-.5)
  const sample=(x,y)=>data[(x%scale)+(y%scale)*scale]
  return (u,v)=>{
   const a=u*scale,b=v*scale,i=Math.floor(a),j=Math.floor(b)
   const s=smooth(0,1,a-i),t=smooth(0,1,b-j)
   return (sample(i,j)*(1-s)+sample(i+1,j)*s)*(1-t)+(sample(i,j+1)*(1-s)+sample(i+1,j+1)*s)*t
  }
 })
 for(let i=0;i<size*size;i++){
  let n=(rng()-.5)*.43
  for(let j=0;j<layers.length;j++)n+=layers[j](i%size/size,Math.floor(i/size)/size)*(.8-j*.075)
  const b=clamp(204+n*contrast,36,255)
  bytes[i*4]=bytes[i*4+1]=bytes[i*4+2]=b;bytes[i*4+3]=255
 }
 const texture=new T.DataTexture(bytes,size,size)
 texture.wrapS=texture.wrapT=T.RepeatWrapping
 texture.repeat.set(tiles,tiles);texture.generateMipmaps=true
 texture.magFilter=T.LinearFilter;texture.minFilter=T.LinearMipmapLinearFilter;texture.anisotropy=4
 texture.needsUpdate=true
 return texture
}
function landscape(root,rand){
 const rim=40,nx=2*(reachX/cell+rim),nz=2*(reachZ/cell+rim)
 const geo=new T.PlaneGeometry(nx*cell,nz*cell,nx,nz)
 geo.rotateX(-PI/2)
 const p=geo.attributes.position,col=[]
 const low=new T.Color(0xa0a96b),rock=new T.Color(0x506171),snow=new T.Color(0xf4f6f9)
 const color=new T.Color(),greens=new T.Color(0x34624e)
 // Stretch only the distant mesh rows. All quality levels share the exact
 // same triangles inside the valley and its chase camera margin.
 const extend=(v,limit)=>v+Math.sign(v)*.025*Math.max(0,Math.abs(v)-limit)**2
 for(let i=0;i<p.count;i++){
  const x=extend(p.getX(i),reachX),z=extend(p.getZ(i),reachZ)
  const far=smooth(750,1150,Math.max(Math.abs(x)-reachX,Math.abs(z)-reachZ))
  let h=mountain(x,z)
  if(far)h=h*(1-far)+far*(80+530*noise(x/440,z/440)+180*noise(x/220,z/220))
  p.setXYZ(i,x,h,z)
  geo.attributes.uv.setXY(i,.5+x/4850,.5-z/4850)
  const n=noise(x/122,z/133)*.69+noise(x/41,z/53)*.31
  color.copy(low).lerp(greens,smooth(.16,.9,n)).lerp(rock,smooth(30,190,h+n*56))
  color.lerp(snow,smooth(280,410,h+n*98))
  if(h<4)color.set(0xaeab8b)
  color.multiplyScalar(.9+.18*rand())
  col.push(color.r,color.g,color.b)
 }
 geo.setAttribute('color',new T.Float32BufferAttribute(col,3))
 geo.computeVertexNormals()
 const terrain=mesh(root,geo,new T.MeshLambertMaterial({vertexColors:true,flatShading:true,map:surface(512,32,98)}))
 terrain.receiveShadow=true
 function distantIndex(stride){
  const step=(i,n)=>i<rim||i>=n-rim?stride:1
  const count=n=>(n-2*rim)+2*rim/stride
  const indices=new Uint32Array(count(nx)*count(nz)*6)
  let k=0
  for(let j=0;j<nz;j+=step(j,nz)){
   const dz=step(j,nz)*(nx+1)
   for(let i=0;i<nx;i+=step(i,nx)){
    const a=i+j*(nx+1),b=a+dz,d=a+step(i,nx),c=d+dz
    indices[k++]=a;indices[k++]=b;indices[k++]=d
    indices[k++]=b;indices[k++]=c;indices[k++]=d
   }
  }
  return new T.BufferAttribute(indices,1)
 }
 const indices={low:distantIndex(4),auto:distantIndex(2),high:geo.index}
 const water=mesh(root,new T.PlaneGeometry(990,4190),new T.ShaderMaterial({
  uniforms:{uTime:{value:0}},
  vertexShader:`varying vec3 p;void main(){p=(modelMatrix*vec4(position,1.)).xyz;gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}`,
  fragmentShader:`varying vec3 p;uniform float uTime;
  void main(){
   vec3 v=normalize(cameraPosition-p);
   float ripple=.6*sin(p.z*1.8+sin(p.x*.8+uTime)+uTime*1.3)+.4*sin(p.x*.42+p.z*2.2+uTime);
   float swell=.3*sin(p.z*.18+sin(p.x*.075+uTime*.39)+uTime*.6)+.22*sin(p.x*.13+p.z*.17+uTime);
   float wave=mix(ripple,swell,smoothstep(.4,2.,fwidth(p.z)+.3*fwidth(p.x)));
   float shine=pow(max(0.,dot(normalize(vec3(.52,.7,-.5)),reflect(-v,normalize(vec3(.15*wave,1.,.14*wave))))),35.);
   vec3 color=mix(vec3(.014,.185,.216),vec3(.28,.61,.77),pow(1.-max(0.,v.y),3.));
   color+=vec3(shine+.035*wave);
   gl_FragColor=vec4(mix(color,vec3(.63,.76,.84),smoothstep(200.,1700.,length(cameraPosition-p))*.8),1.);
   #include <colorspace_fragment>
  }`
 }),-439,0,0)
 water.rotation.x=-PI/2
 return {water,terrain,indices}
}
function sky(root){
 const sphere=mesh(root,new T.SphereGeometry(4700,48,32),new T.ShaderMaterial({
  side:T.BackSide,depthWrite:false,
  uniforms:{haze:{value:root.fog.color}},
  vertexShader:`varying vec3 p;void main(){p=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(p,1.);}`,
  fragmentShader:`varying vec3 p;uniform vec3 haze;
  float hash(vec2 p){return fract(sin(dot(p,vec2(23.21,71.98)))*4358.42);}
  float n(vec2 p){vec2 f=fract(p);f=f*f*(3.-2.*f);vec2 b=floor(p);
  return mix(mix(hash(b),hash(b+vec2(1,0)),f.x),mix(hash(b+vec2(0,1)),hash(b+1.),f.x),f.y);}
  void main(){
   vec3 d=normalize(p);float f=max(0.,d.y);
   vec3 light=normalize(vec3(.52,.7,-.5));float s=max(0.,dot(d,light));
   vec3 c=mix(vec3(.76,.86,.91),vec3(.04,.22,.48),smoothstep(.0,.87,pow(f,.72)));
   vec2 uv=3.*d.xz/(.13+f);
   float cloud=n(uv)*.6+n(uv*2.1)*.25+n(uv*5.1)*.1+n(uv*12.)*.05;
   c=mix(c,vec3(1.,.98,.952),smoothstep(.47,.72,cloud)*.83*smoothstep(.04,.25,f));
   c+=vec3(1.,.88,.63)*(.38*pow(s,10.)+.48*pow(s,80.)+pow(s,500.));
   c=mix(haze,c,smoothstep(-.13,.10,d.y));
   gl_FragColor=vec4(c,1.);
   #include <colorspace_fragment>
  }`
 }))
 // Opaque surfaces can reject the cloud shader by depth before it runs.
 sphere.renderOrder=10;return sphere
}
const clearings=[...stalls,glintSite]
const reserved=(x,z)=>clearings.some(([a,b])=>(a-x)**2+(b-z)**2<16**2)
function pines(root,rand){
 const tree=new T.ConeGeometry(1,1,6)
 const trees=new T.InstancedMesh(tree,new T.MeshLambertMaterial({flatShading:true}),28500)
 const dummy=new T.Object3D(),color=new T.Color()
 let index=0
 for(let i=0;i<19700&&index<28496;i++){
  const x=(rand()*2-1)*reachX,z=(rand()*2-1)*reachZ
  if(x>750&&x<1140&&Math.abs(z-runway.z)<705)continue
  if(Math.abs(x-island.x)<38&&Math.abs(z-island.z)<38)continue
  const h=mountain(x,z)
  if(h<3.8||h>295||roadX.some(r=>Math.abs(x-r)<18)||roadZ.some(r=>Math.abs(z-r)<18))continue
  if((Math.abs(x)<535&&Math.abs(z)<785)&&(noise(x/97,z/87)<.51 || (x>-102&&x<268&&z<365&&z>-430)))continue
  if(noise(x/79,z/87)<.27)continue
  const height=7+rand()*16,radius=height*(.15+.1*rand())
  color.set(0x183f37).lerp(new T.Color(0x476343),rand()).multiplyScalar(.76+rand()*.37)
  dummy.rotation.y=rand()*PI
  if(reserved(x,z))continue
  for(let j=0;j<2;j++){
   dummy.position.set(x,h+height*(.33+.31*j)-.4,z)
   dummy.scale.set(radius*(1-.28*j),height*(.82-.06*j),radius*(1-.28*j))
   dummy.updateMatrix();trees.setMatrixAt(index,dummy.matrix);trees.setColorAt(index++,color)
   color.multiplyScalar(1.18)
  }
 }
 trees.count=index;trees.castShadow=true;trees.receiveShadow=true;root.add(trees)
 return trees
}
function banks(root){
 const rand=seedRandom(894231)
 const stones=new T.InstancedMesh(new T.DodecahedronGeometry(1,0),new T.MeshLambertMaterial({flatShading:true}),960)
 const trees=new T.InstancedMesh(new T.ConeGeometry(1,1,7),new T.MeshLambertMaterial({flatShading:true}),3400)
 const dummy=new T.Object3D(),color=new T.Color()
 let count=0
 for(let j=0;j<960;j++){
  const z=rand()*1760-880
  const x=river(z)+(j%2?1:-1)*(51+rand()*15)
  dummy.position.set(x,ground(x,z)-.5,z);dummy.rotation.set(rand(),rand(),rand())
  dummy.scale.set(1+rand()*3,1+rand()*3,1+rand()*5)
  dummy.updateMatrix();stones.setMatrixAt(j,dummy.matrix)
  stones.setColorAt(j,color.set(0x737f7e).multiplyScalar(.75+rand()*.65))
 }
 dummy.rotation.set(0,0,0)
 for(let j=0;j<2700&&count<3396;j++){
  const z=rand()*1540-770
  let x=river(z)+(j%2?1:-1)*(68+rand()*41)
  if(j%7===0)x=14+rand()*18
  if(Math.abs(z+92)<97&&x>-145&&x<0||Math.abs(z-15)<50&&x<-254)continue
  if(roadZ.some(r=>Math.abs(z-r)<17)||noise(x/41,z/61)<.39)continue
  const h=4+rand()*11
  color.set(0x255347).multiplyScalar(.45+rand()*.83)
  if(reserved(x,z))continue
  for(let k=0;k<3;k++){
   dummy.position.set(x,4+h*(.23+.226*k),z)
   dummy.scale.set(h*(.22-.035*k),h*.65,h*(.22-.035*k))
   dummy.updateMatrix();trees.setMatrixAt(count,dummy.matrix);trees.setColorAt(count++,color)
   color.multiplyScalar(1.16)
  }
 }
 trees.count=count;trees.castShadow=trees.receiveShadow=stones.castShadow=stones.receiveShadow=true
 root.add(stones,trees)
 return {trees,stones}
}
export function valley(root,quality='low'){
 // Keep the legacy hangars, cargo stacks and turbines independent of foliage density.
 const rand=seedRandom(3271093386)
 root.fog=new T.FogExp2(0xbdd8ec,.00052)
 root.background=new T.Color(0xcde0eb)
 root.add(new T.HemisphereLight(0xd6edff,0x99a5ad,1.26))
 const sun=new T.DirectionalLight(0xffedc7,2.87)
 sun.castShadow=true
 sun.shadow.mapSize.set(2048,2048)
 Object.assign(sun.shadow.camera,{left:-335,right:335,top:335,bottom:-335,near:10,far:1650})
 sun.shadow.camera.updateProjectionMatrix()
 sun.shadow.normalBias=.21;sun.shadow.bias=-.00022
 root.add(sun,sun.target)
 const dome=sky(root)
 const {water,terrain,indices}=landscape(root,seedRandom(212))
 const forest=pines(root,seedRandom(6148)),pineCount=forest.count
 const {trees,stones}=banks(root),bankCount=trees.count
 const buildings=new T.Group(),roads=new T.Group()
 const obstacles=[],mills=[]
 const asphalt=paint(0x424c54),white=paint(0xecebd8),cement=paint(0xa4a8a5),yellow=paint(0xdbb34b),ink=paint(0x303e47)
 const rust=paint(0xc15736),blue=paint(0x357d94),green=paint(0x377174),sand=paint(0xbfb497)
 const beacon=solid(0xff6633),lights=solid(0xfff2a1)
 const colors=[rust,blue,green,white,sand]
 function building(mat,x,z,w,h,d,y=4){
  const o=box(buildings,mat,x,y+h*.5,z,w,h,d)
  obstacles.push(new T.Box3(vec(x-w/2,y,z-d/2),vec(x+w/2,y+h,z+d/2)))
  return o
 }
 for(let [dirs,horizontal] of [[roadX,false],[roadZ,true]])for(const coord of dirs){
  function slab(mat,lane,y,offset,w,h,len){
   if(horizontal)box(roads,mat,offset,y,coord+lane,len,h,w)
   else box(roads,mat,coord+lane,y,offset,w,h,len)
  }
  const len=horizontal?1140:1550
  slab(cement,0,3.9,0,21,.53,len)
  slab(asphalt,0,4.16,0,18,.15,len)
  for(let d of [-1,1]){
   slab(white,d*8.48,4.26,0,.31,.06,len)
   if(horizontal)slab(cement,10*d,4.95,river(coord),.57,1.61,160)
  }
  for(let j=-len/2;j<len/2;j+=17)slab(yellow,0,4.29,j,.34,.057,8)
 }
 // Hangars, warehouses, observation towers and painted landing aprons.
 for(const [x,z,dir] of [[113,208,1],[-73,-116,-1],[420,-172,-1],[116,-511,-1],[-482,568,1],[404,559,1],[-474,-502,-1]]){
  const floorZ=z-32*dir
  box(roads,cement,x,4.035,floorZ,136,.12,163)
  for(let i=-1;i<=1;i++){
   const px=x+i*40,h=10+rand()*6
   building(i===0?white:sand,px,z,34,h,54)
   box(buildings,i===0?blue:ink,px,h+4,z,36,.92,56)
   for(let d of [-1,1]){
    box(buildings,ink,px,h*.36+4,z+27.05*d,21,h*.72,.25)
    box(buildings,yellow,px,h+2.1,z+27.2*d,32,.59,.3)
    box(buildings,cement,px+d*9,h+5.6,z+14*d,5,2,7)
    for(let j=0;j<6;j++)box(buildings,cement,px,h*.103*j+5,z+27.19*d,20,.105,.05)
    for(let j=-3;j<=3;j++)box(buildings,ink,px+17.1*d,h*.644+4,z+j*7,.28,2.75,5.3)
   }
   for(let j=0;j<7;j++)box(buildings,cement,px-15+j*5,h+4.6,z,.35,.2,52)
  }
  for(let i=0;i<11;i++){
   const px=x-55+i%6*21,pz=z-(53+Math.floor(i/6)*15)*dir
   for(let j=0;j<1+rand()*1.5;j++){
    building(colors[Math.floor(rand()*colors.length)],px,pz,16,4.1,6,4+j*4.1)
    box(buildings,ink,px,4.13+j*4.1,pz,16.2,.3,6.18)
   }
  }
  const tower=x+dir*49,tz=z-dir*95
  building(white,tower,tz,8,27,8);building(ink,tower,tz,15,6,15,31)
  box(buildings,rust,tower,37,tz,16,1,16)
  rod(buildings,white,[tower,37,tz],[tower,45,tz],.4)
  box(buildings,beacon,tower,45,tz,1,1,1)
  const padX=x-dir*30,padZ=z-dir*93
  box(roads,asphalt,padX,4.16,padZ,37,.14,37)
  const ring=mesh(roads,new T.RingGeometry(14,15,40),white,padX,4.26,padZ)
  ring.rotation.x=-PI/2
  for(let d of [-1,1])box(roads,yellow,padX+d*5,4.28,padZ,2,.08,17)
  box(roads,yellow,padX,4.28,padZ,10,.08,2)
 }
 for(const [x,z] of [[-311,0],[357,240],[-310,540],[184,-160]]){
  for(let i=-1;i<=1;i++)for(let j=0;j<2;j++){
   const px=x+28*i,pz=z+32*j
   rod(buildings,white,[px,4,pz],[px,18,pz],11)
   rod(buildings,rust,[px,14,pz],[px,16,pz],11.1)
   rod(buildings,cement,[px,18,pz],[px,18.5,pz],10.33)
   obstacles.push(new T.Box3(vec(px-10,4,pz-10),vec(px+10,18,pz+10)))
  }
 }
 // East airfield. The runway, paved apron and taxiway stay clear of the
 // existing wind farm. Keep large, legible markings even at low detail.
 const {x:rx,z:rz,length}=runway
 const details=new T.Group()
 box(roads,cement,rx,4.025,rz,76,.1,length+28)
 box(roads,asphalt,rx,4.12,rz,66,.14,length)
 box(roads,cement,1023,4.025,rz,180,.1,660)
 box(roads,ink,951,4.1,rz,26,.1,length-80)
 box(roads,yellow,951,4.18,rz,1,.05,length-80)
 for(let z=rz-495;z<=rz+495;z+=45)box(roads,white,rx,4.23,z,1.5,.06,23)
 for(const d of [-1,1]){
  const end=rz+d*length/2
  box(roads,ink,rx+54,4.11,end-d*54,66,.12,28)
  box(roads,yellow,rx+51,4.18,end-d*54,48,.05,1)
  box(roads,white,rx+d*30,4.23,rz,1,.06,length)
  for(let i=0;i<=35;i++)box(details,lights,rx+d*35,4.4,rz-612+i*35,1.1,.8,1.1)
  for(const side of [-1,1]){
   for(let i=0;i<6;i++)box(roads,white,rx+side*(5+i*4),4.23,end-d*22,2.3,.06,28)
   box(roads,white,rx+side*19,4.23,end-d*151,6,.06,39)
   box(roads,white,rx+side*22,4.23,end-d*210,2,.06,22)
  }
  // Seven-segment runway numbers 36 and 18 face the two approaches.
  const segments=[[0,-9,10,2],[4,-4.5,2,8],[4,4.5,2,8],[0,9,10,2],[-4,4.5,2,8],[-4,-4.5,2,8],[0,0,10,2]]
  const digits=d>0?['01236','023456']:['12','0123456']
  digits.forEach((digit,i)=>{
   for(const n of digit){
    const [x,z,w,h]=segments[n]
    box(roads,white,rx+d*(x+i*14-7),4.23,end+d*(z-68),w,.06,h)
   }
  })
 }
 for(const z of [-708,-540,-372]){
  building(white,1050,z,80,20,108)
  const roof=mesh(buildings,new T.CylinderGeometry(1,1,1,14,1,false,0,PI),blue,1050,24,z)
  roof.rotation.z=PI/2;roof.scale.set(11,83,56)
  obstacles.push(new T.Box3(vec(1010,24,z-41),vec(1090,35,z+41)))
  box(buildings,ink,1009.7,13,z,.8,18,84)
  box(buildings,yellow,1009.6,23,z,1,1.6,103)
  for(let i=-3;i<=3;i++)box(details,cement,1009,13,z+i*12,.66,18,.78)
  for(let i=-1;i<=1;i++){
   box(roads,yellow,987,4.12,z+i*31,38,.06,.8)
   box(roads,yellow,1002,4.12,z+i*31,.85,.06,14)
  }
 }
 building(white,1044,-210,14,46,14)
 building(ink,1044,-210,27,8,27,50)
 box(buildings,rust,1044,58,-210,29,2,29)
 for(let i=0;i<5;i++)rod(buildings,i%2?white:rust,[1044,59+i*4,-210],[1044,63+i*4,-210],.9)
 box(buildings,beacon,1044,79,-210,2.5,2.5,2.5)
 // A striped light on the island marks the northern end of the valley.
 const {x:ix,z:iz}=island,base=ground(ix,iz)
 rod(buildings,cement,[ix,base-5,iz],[ix,base+2,iz],17)
 for(let i=0;i<5;i++)rod(buildings,i%2?white:rust,[ix,base+2+i*8,iz],[ix,base+10+i*8,iz],8-i*.64)
 rod(buildings,ink,[ix,base+42,iz],[ix,base+44,iz],9)
 rod(buildings,lights,[ix,base+44,iz],[ix,base+51,iz],5)
 mesh(buildings,new T.ConeGeometry(8,5,12),rust,ix,base+53.5,iz)
 obstacles.push(new T.Box3(vec(ix-8,base,iz-8),vec(ix+8,base+54,iz+8)))
 for(let d of [-1,1])for(let i=0;i<7;i++){
  const x=(602+rand()*96)*d,z=i*262-821,y=ground(x,z)
  rod(buildings,white,[x,y-1,z],[x,y+75,z],2.15)
  rod(buildings,rust,[x,y+9,z],[x,y+13,z],2.28)
  box(buildings,cement,x,y+75,z,5.1,5,9)
  const spinner=new T.Object3D()
  spinner.position.set(x,y+75,z+5);spinner.rotation.z=rand()*6
  mills.push(spinner)
 }
 // All fourteen rotating blade sets share two draws and update in place.
 const rotor=new T.Group()
 for(let a=0;a<6;a+=2){
  const b=a*PI/3
  box(rotor,white,Math.sin(b)*18,Math.cos(b)*18,0,2.5,37,1,-b)
  box(rotor,rust,Math.sin(b)*34,Math.cos(b)*34,0,2.55,3,1.1,-b)
 }
 const blades=batch(rotor).children.map(part=>{
  const group=new T.InstancedMesh(part.geometry,part.material,mills.length)
  group.castShadow=group.receiveShadow=true
  group.instanceMatrix.setUsage(T.DynamicDrawUsage)
  root.add(group)
  return group
 })
 function turnMills(time){
  for(const [i,m] of mills.entries()){
   m.rotation.z=time*(.64+i*.01)+i
   m.updateMatrix()
   for(const group of blades)group.setMatrixAt(i,m.matrix)
  }
  for(const group of blades)group.instanceMatrix.needsUpdate=true
 }
 turnMills(0)
 root.add(batch(buildings),batch(roads),batch(details))
 function setQuality(level){
  const low=level==='low',high=level==='high'
  terrain.geometry.setIndex(indices[level]??indices.low)
  forest.count=2*Math.floor(pineCount/2*(low?.22:high?1:.55))
  trees.count=3*Math.floor(bankCount/3*(low?.35:high?1:.65))
  stones.visible=!low;stones.count=high?960:320
  details.visible=!low
  forest.castShadow=trees.castShadow=stones.castShadow=high
 }
 setQuality(quality)
 const ray=new T.Ray(),test=vec()
 return {
  setQuality,
  collide(pos){return obstacles.some(b=>b.distanceToPoint(pos)<1.65)},
  blocked(cam,dir,dist,margin=2){
   ray.set(cam,dir)
   for(const b of obstacles)if(ray.intersectBox(b,test)&&test.distanceTo(cam)<dist-margin)return true
   for(let n=12;n<dist-4;n+=16){
    test.copy(cam).addScaledVector(dir,n)
    if(test.y<floorAt(test.x,test.z))return true
   }
   return false
  },
  tick(camera,s){
   dome.position.copy(camera.position)
   water.material.uniforms.uTime.value=s.time
   sun.target.position.copy(s.pos);sun.position.copy(s.pos).add(vec(400,590,-392))
   turnMills(s.time)
  },terrain
 }
}
