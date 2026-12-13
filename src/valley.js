import * as T from 'three'
import {stalls,glintSites} from './region.js'
import {vec,clamp,smooth} from './flight.js'
import {terrainEdge,cell,ground,floorAt,roadX,roadZ,river,runway,island,depots,tanks,crossing,conveyor,yards} from './region.js'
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
 const low=new T.Color(0xbfa670),rock=new T.Color(0x816855),snow=new T.Color(0xe6e6dc)
 const color=new T.Color(),greens=new T.Color(0x3c6948)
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
  color.copy(low).lerp(greens,smooth(.16,.87,n)).lerp(rock,smooth(105,320,h+n*64))
  color.lerp(snow,smooth(365,580,h+n*79))
  if(h<4)color.set(0xaeab8b)
  color.multiplyScalar(.9+.18*rand())
  col.push(color.r,color.g,color.b)
 }
 geo.setAttribute('color',new T.Float32BufferAttribute(col,3))
 geo.computeVertexNormals()
 const normal=geo.attributes.normal,tint=geo.attributes.color
 const cliff=new T.Color(0xa98f78),ambient=new T.Color(0x233643)
 // Slope-based lithology separates forested benches from bare rock walls.
 // Bake contact shading into vertex colours so low quality keeps depth.
 for(let j=1;j<nz;j++)for(let i=1;i<nx;i++){
  const k=i+j*(nx+1),h=p.getY(k),up=normal.getY(k)
  const slope=smooth(.11,.80,1-up)
  const strata=Math.sin(h*.142+p.getX(k)*.022+p.getZ(k)*.007)
  const basin=.25*(p.getY(k-1)+p.getY(k+1)+p.getY(k-nx-1)+p.getY(k+nx+1))-h
  // Directional self-shadow baked from the actual height field. The
  // shadow map is reserved for moving and built objects near the viewer.
  let horizon=-1
  for(const r of [1,2,3,5,8,12,16,21,27,35]){
   const u=i+r,v=j-Math.round(.78*r)
   if(u>=nx||v<=0)break
   horizon=Math.max(horizon,(p.getY(u+v*(nx+1))-h)/(cell*1.27*r))
  }
  const shade=smooth(.78,1.42,horizon)
  const occ=smooth(-1,10,basin)
  const dim=(1-.46*occ)*(1+slope*.17*strata)
  color.fromBufferAttribute(tint,k).lerp(cliff,slope*.91).multiplyScalar(dim)
  color.lerp(ambient,.54*shade)
  const cloud=noise(p.getX(k)/477,p.getZ(k)/493)
  color.multiplyScalar(.65+.56*smooth(.19,.81,cloud))
  tint.setXYZ(k,color.r,color.g,color.b)
 }
 const material=new T.MeshLambertMaterial({vertexColors:true,map:surface(512,27,128)})
 // Project the same material from three axes. On a vertical cliff an
 // overhead-only UV would stretch one texel over the full height.
 material.onBeforeCompile=shader=>{
  shader.uniforms.ambientStamps={value:material.userData.stamps}
  const fields='varying vec3 rockPoint; varying vec3 rockNormal;\n'
  shader.vertexShader=fields+shader.vertexShader.replace('#include <begin_vertex>',`
   #include <begin_vertex>
   rockPoint=position; rockNormal=normal;`)
  shader.fragmentShader=fields+'uniform sampler2D ambientStamps;\n'+shader.fragmentShader.replace('#include <map_fragment>',`
   vec3 p=rockPoint;
   vec3 w=rockNormal*rockNormal;
   w*=w;
   w/=max(0.001,w.x+w.y+w.z);
   float stone=texture2D(map,p.zy/vec2(109.,67.)).r*w.x
              +texture2D(map,vMapUv).r*w.y
              +texture2D(map,p.xy/vec2(109.,67.)).r*w.z;
   float steep=1.-w.y;
   vec2 wall=vec2(dot(p.xz,vec2(.71,.86)),p.y);
   vec2 details=wall;
   float fleck=mix(texture2D(map,p.xz/28.).r,texture2D(map,details/28.).r,steep);
   float lichen=mix(texture2D(map,p.xz/23.).r,texture2D(map,details/vec2(19.,36.)+(stone-.7)*.12).r,steep);
   float grit=mix(texture2D(map,p.xz/6.1).r,texture2D(map,details/6.1).r,steep);
   float level=p.y+.083*p.x+.055*p.z+sin(p.x*.027+p.z*.018)*2.+(stone-.7)*4.+(fleck-.8)*1.75;
   float seam=sin(level*.51)*.10+sin(level*1.47)*.075+sin(level*3.5)*.04;
   float dark=1.-smoothstep(.03,.32,abs(sin(level*.354)));
   float grain=clamp(stone*.96+.76*(fleck-.68)+.78*(grit-.77),.23,1.25);
   float crags=clamp(grain*1.18+seam-.16-.22*dark+.37*(lichen-.8),.17,1.23);
   vec3 tint=mix(vec3(.65,.83,.69),vec3(1.14,1.03,.88),smoothstep(.48,.86,lichen));
   diffuseColor.rgb*=tint*mix(grain,crags,steep);
   diffuseColor.rgb+=vec3(.026,.042,.062)*steep*(1.-crags);
   float wet=1.-smoothstep(.1,3.3,p.y);
   diffuseColor.rgb*=1.-.44*wet;
   float contact=texture2D(ambientStamps,p.xz/3328.+.5).r;
   diffuseColor.rgb*=mix(vec3(.30,.4,.49),vec3(1.),contact);`)
 }
 const terrain=mesh(root,geo,material)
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
  uniforms:{uTime:{value:0},chop:{value:material.map}},
  vertexShader:`varying vec3 p;void main(){p=(modelMatrix*vec4(position,1.)).xyz;gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}`,
  fragmentShader:`varying vec3 p;uniform float uTime;uniform sampler2D chop;
  void main(){
   vec3 v=normalize(cameraPosition-p);
   float ripple=.6*sin(p.z*1.8+sin(p.x*.8+uTime)+uTime*1.3)+.4*sin(p.x*.42+p.z*2.2+uTime);
   float swell=.3*sin(p.z*.18+sin(p.x*.075+uTime*.39)+uTime*.6)+.22*sin(p.x*.13+p.z*.17+uTime);
   float wave=mix(ripple,swell,smoothstep(.4,2.,fwidth(p.z)+.3*fwidth(p.x)));
   float shine=pow(max(0.,dot(normalize(vec3(.52,.7,-.5)),reflect(-v,normalize(vec3(.15*wave,1.,.14*wave))))),35.);
   vec2 uv=p.xz*vec2(.018,.071);
   float small=texture2D(chop,uv+uTime*vec2(.003,.019)).r;
   float bend=texture2D(chop,p.xz*.0027+uTime*.002).r;
   float facet=texture2D(chop,uv*vec2(.345,.39)-uTime*.013+bend*.11).r;
   float fresnel=pow(1.-max(0.,v.y),3.);
   vec3 deep=mix(vec3(.009,.067,.092),vec3(.025,.201,.183),smoothstep(.28,.96,bend));
   vec3 color=mix(deep,vec3(.26,.49,.58),fresnel);
   color+=vec3(.7,.89,.95)*(.026*wave+.10*(small-.8)+.146*(facet-.76));
   color+=vec3(1.,.89,.67)*(shine*.42+.09*smoothstep(.90,.97,small*facet+.24*wave));
   gl_FragColor=vec4(mix(color,vec3(.52,.69,.76),smoothstep(345.,2150.,length(cameraPosition-p))*.75),1.);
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
   vec3 c=mix(vec3(.67,.84,.92),vec3(.015,.139,.344),smoothstep(.0,.87,pow(f,.72)));
   vec2 uv=3.*d.xz/(.13+f);
   float cloud=n(uv)*.6+n(uv*2.1)*.25+n(uv*5.1)*.1+n(uv*12.)*.05;
   float tufts=n(uv*23.)*.044+n(uv*52.)*.016-.024;
   vec3 vapor=mix(vec3(.49,.59,.67),vec3(1.,.975,.928),smoothstep(.53,.68,cloud+tufts));
   c=mix(c,vapor,smoothstep(.46,.64,cloud+tufts)*.94*smoothstep(.025,.19,f));
   c+=vec3(1.,.88,.63)*(.38*pow(s,10.)+.48*pow(s,80.)+pow(s,500.));
   c=mix(haze,c,smoothstep(-.13,.10,d.y));
   gl_FragColor=vec4(c,1.);
   #include <colorspace_fragment>
  }`
 }))
 // Opaque surfaces can reject the cloud shader by depth before it runs.
 sphere.renderOrder=10;return sphere
}
const clearings=[...stalls,...glintSites]
const reserved=(x,z)=>clearings.some(([a,b])=>(a-x)**2+(b-z)**2<16**2)||
 yards.some(([a,b,w,d])=>Math.abs(a-x)<w+6&&Math.abs(b-z)<d+6)||
 Math.abs(z-crossing.z)<27&&x>=crossing.left&&x<=crossing.right
// Cut the edges of the existing instanced cone tiers into uneven sprays.
// Filtering the alpha texture keeps distant spruce silhouettes stable.
function needles(){
 const n=128,rgba=new Uint8Array(n*n*4)
 for(let j=0;j<n;j++)for(let i=0;i<n;i++){
  const k=(i+n*j)*4,f=j/n,t=i/n
  const stripe=noise(t*11,f*13),tuft=noise(t*47,f*35)
  const value=clamp(74+108*stripe+70*tuft+f*33,0,255)
  rgba[k]=rgba[k+1]=rgba[k+2]=value
  rgba[k+3]=Math.round(255*smooth(.012,.16,f-.14*stripe-.13*tuft+.031*Math.sin(10*f+79*t)))
 }
 const tex=new T.DataTexture(rgba,n,n)
 tex.wrapS=T.RepeatWrapping;tex.generateMipmaps=true
 tex.magFilter=T.LinearFilter;tex.minFilter=T.LinearMipmapLinearFilter;tex.needsUpdate=true
 return new T.MeshLambertMaterial({map:tex,alphaTest:.36,side:T.DoubleSide})
}
function pines(root,rand,foliage){
 const tree=new T.ConeGeometry(1,1,6)
 const trees=new T.InstancedMesh(tree,foliage,28500)
 const dummy=new T.Object3D(),color=new T.Color()
 let index=0
 for(let i=0;i<26200&&index<28496;i++){
  const x=(rand()*2-1)*reachX,z=(rand()*2-1)*reachZ
  if(x>750&&x<1140&&Math.abs(z-runway.z)<705)continue
  if(Math.abs(x-island.x)<38&&Math.abs(z-island.z)<38)continue
  const h=mountain(x,z)
  if(h<3.8||h>295||roadX.some(r=>Math.abs(x-r)<18)||roadZ.some(r=>Math.abs(z-r)<18))continue
  if((Math.abs(x)<535&&Math.abs(z)<785)&&(noise(x/97,z/87)<.51 || (x>-102&&x<268&&z<365&&z>-430)))continue
  if(noise(x/79,z/87)<.27)continue
  const height=7+rand()*16,radius=height*(.21+.12*rand())
  color.set(0x204d35).lerp(new T.Color(0x649147),rand()).multiplyScalar(.76+rand()*.37)
  dummy.rotation.y=rand()*PI
  if(reserved(x,z)||Math.abs(ground(x+2,z)-h)>3||Math.abs(ground(x,z+2)-h)>3)continue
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
// A crossed pair of cutouts catches the sky between the twigs even at
// low altitude. Rasterise a repeatable spray texture once on scene load.
function spruce(){
 const w=128,h=256,rgba=new Uint8Array(w*h*4),rng=seedRandom(4441)
 // Colour the transparent texels as well to avoid dark fringes at a distance.
 for(let i=0;i<w*h;i++)rgba[i*4]=rgba[i*4+1]=rgba[i*4+2]=155
 function dab(x,y,r,b){
  for(let i=Math.max(0,Math.floor(x-r));i<=Math.min(w-1,x+r);i++)
  for(let j=Math.max(0,Math.floor(y-r));j<=Math.min(h-1,y+r);j++){
   if((x-i)**2+(y-j)**2>r*r)continue
   const k=(i+w*j)*4
   rgba[k]=rgba[k+1]=rgba[k+2]=Math.round(255*b)
   rgba[k+3]=255
  }
 }
 for(let j=0;j<251;j++)dab(64,j,1.5+1.5*(1-j/h),.32)
 for(let i=0;i<138;i++){
  const y=25+i*1.637,t=y/h
  const l=(1-t)*51+4
  for(const d of [-1,1]){
   const n=l*(.29+.85*rng()),slope=.14+rng()*.45
   const b=.36+rng()*.42+.22*t
   for(let j=0;j<n;j+=.65){
    const k=j/n,px=64+d*j,py=y+slope*j-(1-k)*8
    dab(px,py,.9+(1-k)*2.8,b)
    for(let r=0;r<4;r++)dab(px+d*rng()*5,py-4+rng()*10,.86+rng()*1.56,b*(.65+rng()*.48))
   }
  }
 }
 const tex=new T.DataTexture(rgba,w,h)
 tex.generateMipmaps=true;tex.minFilter=T.LinearMipmapLinearFilter;tex.magFilter=T.LinearFilter;tex.needsUpdate=true
 const points=[],uv=[],indices=[]
 for(let j=0;j<3;j++){
  const a=Math.PI*j/3,x=Math.cos(a),z=Math.sin(a)
  points.push(-x,-.5,-z,x,-.5,z,x,.5,z,-x,.5,-z)
  uv.push(0,0,1,0,1,1,0,1)
  const i=j*4;indices.push(i,i+1,i+2,i,i+2,i+3)
 }
 const geo=new T.BufferGeometry()
 geo.setIndex(indices)
 geo.setAttribute('position',new T.Float32BufferAttribute(points,3))
 geo.setAttribute('uv',new T.Float32BufferAttribute(uv,2))
 const mat=new T.MeshBasicMaterial({map:tex,side:T.DoubleSide,alphaTest:.36})
 return new T.InstancedMesh(geo,mat,1800)
}
function banks(root){
 const rand=seedRandom(894231)
 const stones=new T.InstancedMesh(new T.DodecahedronGeometry(1,0),new T.MeshLambertMaterial({flatShading:true}),960)
 const trees=spruce()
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
 for(let j=0;j<2700&&count<1800;j++){
  const z=rand()*1540-770
  let x=river(z)+(j%2?1:-1)*(68+rand()*41)
  if(j%7===0)x=14+rand()*18
  if(Math.abs(z+92)<97&&x>-145&&x<0||Math.abs(z-15)<50&&x<-254)continue
  if(roadZ.some(r=>Math.abs(z-r)<17)||noise(x/41,z/61)<.39)continue
  const h=4+rand()*11
  color.set(0x315044).lerp(new T.Color(0x718250),rand()).multiplyScalar(.44+rand()*.94)
  const base=ground(x,z)
  if(reserved(x,z)||base>130||base<3.8||Math.abs(ground(x+2,z)-base)>3)continue
  dummy.position.set(x,base+h*.49-.5,z)
  dummy.scale.set(h*.32,h*1.08,h*.32)
  dummy.rotation.y=rand()*PI
  dummy.updateMatrix();trees.setMatrixAt(count,dummy.matrix);trees.setColorAt(count++,color)
 }
 trees.count=count;trees.castShadow=trees.receiveShadow=stones.castShadow=stones.receiveShadow=true
 root.add(stones,trees)
 return {trees,stones}
}
export function valley(root,quality='low'){
 // Keep the legacy hangars, cargo stacks and turbines independent of foliage density.
 const rand=seedRandom(3271093386)
 root.fog=new T.FogExp2(0xaec8d3,.00043)
 root.background=new T.Color(0xcde0eb)
 root.add(new T.HemisphereLight(0xd6edff,0xadb2bf,1.37))
 const sun=new T.DirectionalLight(0xffedca,3.24)
 sun.castShadow=true
 sun.shadow.mapSize.set(2048,2048)
 Object.assign(sun.shadow.camera,{left:-335,right:335,top:335,bottom:-335,near:10,far:1650})
 sun.shadow.camera.updateProjectionMatrix()
 sun.shadow.normalBias=.21;sun.shadow.bias=-.00022
 root.add(sun,sun.target)
 const dome=sky(root)
 const {water,terrain,indices}=landscape(root,seedRandom(212))
 const foliage=needles()
 const forest=pines(root,seedRandom(6148),foliage),pineCount=forest.count
 const {trees,stones}=banks(root),bankCount=trees.count
 // Static diffuse occlusion at the foot of the forest and industrial pads.
 // Stamps live in one small height-independent texture, never extra draws.
 const n=1024,k=n/3328,ao=new Uint8Array(n*n).fill(255)
 function stamp(x,z,w,d,weight){
  const u=n/2+x*k,v=n/2+z*k,rx=w*k,ry=d*k
  for(let j=Math.ceil(v-ry);j<=v+ry;j++)for(let i=Math.ceil(u-rx);i<=u+rx;i++){
   const a=((i-u)/rx)**2+((j-v)/ry)**2
   if(a<1)ao[j*n+i]=Math.min(ao[j*n+i],255*(1-weight*(1-a)**2))
  }
 }
 for(const m of [forest,trees]){
  const step=m===forest?2:1,arr=m.instanceMatrix.array
  for(let i=0;i<m.count;i+=step){
   const x=arr[i*16+12],z=arr[i*16+14],h=arr[i*16+5]
   stamp(x-h*.17,z+h*.12,h*.78,h*.58,.75)
  }
 }
 const stamps=new T.DataTexture(ao,n,n,T.RedFormat)
 stamps.magFilter=T.LinearFilter;stamps.minFilter=T.LinearMipmapLinearFilter
 stamps.generateMipmaps=true;stamps.needsUpdate=true
 terrain.material.userData.stamps=stamps
 const buildings=new T.Group(),roads=new T.Group(),details=new T.Group()
 const obstacles=[],mills=[]
 const asphalt=paint(0x424c54),white=paint(0xecebd8),cement=paint(0xa4a8a5),yellow=paint(0xdbb34b),ink=paint(0x303e47)
 const rust=paint(0xc15736),blue=paint(0x357d94),green=paint(0x377174),sand=paint(0xbfb497)
 const beacon=solid(0xff6633),lights=solid(0xfff2a1)
 const colors=[rust,blue,green,white,sand]
 // One shared texture in world coordinates keeps the pavement and hangars
 // continuous after merging individual panels into a handful of draws.
 for(const mat of [asphalt,white,cement,yellow,ink,rust,blue,green,sand]){
  mat.specular.set(0x182127)
  mat.onBeforeCompile=shader=>{
   shader.uniforms.patina={value:terrain.material.map}
   const fields='varying vec3 surfacePt; varying vec3 surfaceDir;\n'
   shader.vertexShader=fields+shader.vertexShader.replace('#include <begin_vertex>',`#include <begin_vertex>
    surfacePt=position; surfaceDir=normal;`)
   shader.fragmentShader=fields+'uniform sampler2D patina;\n'+shader.fragmentShader.replace('#include <color_fragment>',`
    #include <color_fragment>
    float upright=1.-abs(surfaceDir.y);
    vec2 q=mix(surfacePt.xz,vec2(abs(surfaceDir.x)>.65?surfacePt.z:surfacePt.x,surfacePt.y),upright);
    float breakup=texture2D(patina,q/73.).r;
    float streak=texture2D(patina,q/vec2(7.,13.)).r;
    float fine=texture2D(patina,q/3.).r;
    float corrugation=sin(q.x*8.53)*.106*(1.-smoothstep(.15,1.2,fwidth(q.x)));
    vec2 joint=abs(fract(q/5.)-.5)*5.;
    float seam=(1.-smoothstep(.0,.065+min(.15,fwidth(q.y)),min(joint.x,joint.y)))*(1.-smoothstep(.19,.95,fwidth(q.y)));
    float grad=clamp(.85+.46*(breakup-.8)+.29*(streak-.8)+.31*(fine-.8)-.21*seam,.38,1.03);
    diffuseColor.rgb*=grad+upright*corrugation;
    diffuseColor.rgb*=1.-.34*upright*(1.-smoothstep(4.,9.,surfacePt.y));
   `)
  }
 }
 let deck=0
 function building(mat,x,z,w,h,d,y=4){
  y+=deck
  if(y<=ground(x,z)+1)stamp(x,z,w*.92+4,d*.92+4,.86)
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
  if(horizontal){
   const x=river(coord)
   for(const side of [-1,1]){
    slab(rust,side*10,5.85,x,.67,.42,160)
    for(const stop of [-52,-19,19,52]){
     slab(ink,side*8,0,x+stop,2.8,8,4)
    }
    slab(cement,0,2.7,x+side*41,20,2,82)
   }
  }
  for(let j=-len/2;j<len/2;j+=17)slab(yellow,0,4.29,j,.34,.057,8)
 }
 // Hangars, warehouses, observation towers and painted landing aprons.
 for(const [x,z,dir,base] of depots){
  deck=base-4
  const floorZ=z-32*dir
  box(roads,cement,x,base+.035,floorZ,136,.12,163)
  for(let i=-1;i<=1;i++){
   const px=x+i*40,h=10+rand()*6
   building(i===0?white:sand,px,z,34,h,54)
   box(buildings,i===0?blue:ink,px,h+base,z,36,.92,56)
   for(let d of [-1,1]){
    box(buildings,ink,px,h*.36+base,z+27.05*d,21,h*.72,.25)
    box(buildings,yellow,px,h+base-1.9,z+27.2*d,32,.59,.3)
    box(buildings,cement,px+d*9,h+base+1.6,z+14*d,5,2,7)
    for(let j=0;j<6;j++)box(buildings,cement,px,h*.103*j+base+1,z+27.19*d,20,.105,.05)
    for(let j=-3;j<=3;j++)box(buildings,ink,px+17.1*d,h*.644+base,z+j*7,.28,2.75,5.3)
   }
   for(let j=0;j<7;j++)box(buildings,cement,px-15+j*5,h+base+.6,z,.35,.2,52)
  }
  for(let i=0;i<11;i++){
   const px=x-55+i%6*21,pz=z-(53+Math.floor(i/6)*15)*dir
   for(let j=0;j<1+rand()*1.5;j++){
    building(colors[Math.floor(rand()*colors.length)],px,pz,16,4.1,6,4+j*4.1)
    box(buildings,ink,px,base+.13+j*4.1,pz,16.2,.3,6.18)
   }
  }
  // Guard rails and painted edges keep the high loading terraces legible.
  if(base>4){
   for(const side of [-1,1]){
    box(buildings,ink,x+side*67,base+.9,floorZ,1.5,2,161)
    box(buildings,yellow,x+side*67,base+1.9,floorZ,1.6,.32,161)
    for(let i=-3;i<=3;i++)box(details,lights,x+side*67,base+2.8,floorZ+i*25,.5,1.4,.5)
   }
  }
  // Service walkways, alternating apron guides and stepped control decks.
  for(let j=0;j<9;j++){
   const u=x-58+j*14
   box(details,yellow,u,base+.186,z-42*dir,8,.055,.33)
   box(details,white,u,base+.186,z-32*dir,.3,.055,8)
  }
  const tower=x+dir*49,tz=z-dir*95
  building(white,tower,tz,8,27,8);building(ink,tower,tz,15,6,15,31)
  box(buildings,rust,tower,deck+37,tz,16,1,16)
  box(buildings,cement,tower,deck+30.5,tz,17,1,17)
  box(buildings,white,tower,deck+32,tz,15.4,.83,15.4)
  for(const d of [-1,1]){
   box(buildings,ink,tower+3.5*d,deck+18,tz,1.6,26,8.15)
   for(let j=-2;j<=2;j++){
    box(details,cement,tower+3.57*j,deck+34,tz+7.55*d,.24,4.5,.29)
    box(details,cement,tower+7.55*d,deck+34,tz+3.57*j,.29,4.5,.24)
   }
  }
  box(details,cement,tower+3,deck+38.25,tz+2,5,1.6,4)
  box(details,blue,tower+3,deck+39.1,tz+2,5.4,.24,4.4)
  rod(buildings,white,[tower,deck+37,tz],[tower,deck+45,tz],.4)
  box(buildings,beacon,tower,deck+45,tz,1,1,1)
  const padX=x-dir*30,padZ=z-dir*93
  box(roads,asphalt,padX,deck+4.16,padZ,37,.14,37)
  const ring=mesh(roads,new T.RingGeometry(14,15,40),white,padX,deck+4.26,padZ)
  ring.rotation.x=-PI/2
  for(let d of [-1,1])box(roads,yellow,padX+d*5,deck+4.28,padZ,2,.08,17)
  box(roads,yellow,padX,deck+4.28,padZ,10,.08,2)
 }
 for(const [x,z,base] of tanks){
  deck=base-4
  for(let i=-1;i<=1;i++)for(let j=0;j<2;j++){
   const px=x+28*i,pz=z+32*j
   rod(buildings,white,[px,deck+4,pz],[px,deck+18,pz],11)
   rod(buildings,rust,[px,deck+14,pz],[px,deck+16,pz],11.1)
   rod(buildings,cement,[px,deck+18,pz],[px,deck+18.5,pz],10.33)
   rod(details,ink,[px,deck+18.5,pz],[px,deck+19,pz],1.7)
   box(details,cement,px,deck+18.53,pz-5,2.8,.14,10)
   for(const sign of [-1,1]){
    box(details,yellow,px+sign*1.2,deck+11.85,pz-11.22,.18,15.7,.22)
    box(details,yellow,px+sign*1.2,deck+19.6,pz-6,.18,.18,10.7)
   }
   for(let j=0;j<12;j++)box(details,ink,px,deck+5+j*1.18,pz-11.08,2.28,.16,.28)
   obstacles.push(new T.Box3(vec(px-10,base,pz-10),vec(px+10,base+14,pz+10)))
  }
 }
 deck=0
 // A suspended conveyor connects the hilltop depot to the processing
 // terrace. Its truss follows the incline, leaving the road open below.
 {
  const {x,z0,z1,y0,y1}=conveyor,n=12
  const point=(i,side,h)=>[x+side*5.6,T.MathUtils.lerp(y0,y1,i/n)+h,T.MathUtils.lerp(z0,z1,i/n)]
  for(const side of [-1,1]){
   for(const h of [0,7])rod(buildings,rust,point(0,side,h),point(n,side,h),.85)
   for(let j=0;j<n;j++){
    rod(buildings,cement,point(j,side,0),point(j,side,7),.46)
    rod(buildings,yellow,point(j,side,j%2?7:0),point(j+1,side,j%2?0:7),.56)
   }
  }
  const angle=Math.atan2(y0-y1,z1-z0),length=Math.hypot(z1-z0,y0-y1)
  for(const h of [0,7])box(buildings,ink,x,(y0+y1)*.5+h,(z0+z1)*.5,12,1.5,length,0,angle)
  for(let j=0;j<n;j++){
   const a=point(j,-1,8),b=point(j+1,1,-1)
   obstacles.push(new T.Box3(vec(a[0],b[1],a[2]),vec(b[0],a[1],b[2])))
  }
  for(const j of [0,3,9,n]){
   const [,y,z]=point(j,0,0)
   const h=ground(x,z)-6
   if(y>h)building(cement,x,z,9,y-h,6,h)
   box(buildings,rust,x,y-2,z,14,3,8)
  }
 }
 // The causeway clears the inlet in one long centre span. The deck is a
 // suspended obstacle, never part of the height field: pilots can pass below.
 {
  const {left,right,y,z,towers}=crossing
  const span=right-left,mid=(right+left)/2
  const concrete=paint(0xb6b5a9),steel=paint(0x394e59),signal=paint(0xd65f32)
  const slab=(material,x,h,l,w,d,t)=>{
   box(buildings,material,x,h,l,w,d,t)
   obstacles.push(new T.Box3(vec(x-w/2,h-d/2,l-t/2),vec(x+w/2,h+d/2,l+t/2)))
  }
  slab(steel,mid,y-3,z,span,6,27)
  box(roads,asphalt,mid,y+.1,z,span,.35,25)
  for(const side of [-1,1]){
   box(roads,white,mid,y+.31,z+10*side,span,.08,.42)
   box(roads,concrete,mid,y+.6,z+13*side,span,1.6,1)
   box(buildings,signal,mid,y-3.25,z+13.56*side,span,2.4,.5)
   const end=side<0?left:right
   box(roads,asphalt,end+side*20,y-1.6,z,40,3.7,27)
   for(let j=0;j<3;j++)box(roads,yellow,end+side*(8+j*5),y+.3,z,1,.09,23)
  }
  for(let x=left+7;x<right;x+=20){
   box(roads,yellow,x,y+.36,z,11,.05,.55)
   box(details,steel,x,y-5.5,z,1,2,28)
   if((x-left-7)%80===0)for(const side of [-1,1]){
    rod(details,steel,[x,y,z+12*side],[x,y+7,z+12*side],.35)
    box(details,lights,x,y+7,z+11*side,1,.6,3)
   }
  }
  for(const t of towers){
   const foot=Math.min(ground(t,z),ground(t,z-15),ground(t,z+15))
   slab(concrete,t,(foot+y)/2-9,z,14,y-foot+18,29)
   for(const side of [-1,1]){
    const sideZ=z+side*15
    slab(concrete,t,y+67,sideZ,11,144,6)
    box(buildings,ink,t,y+68,sideZ+side*3.05,5,126,.34)
    for(const j of [0,1]){
     box(buildings,signal,t,y+125+j*10,sideZ,11.15,5.5,6.15)
     box(buildings,beacon,t+j*7-3.5,y+140,sideZ,1.7,1.5,1.7)
    }
    for(const sign of [-1,1]){
     const offset=sign*Math.min(260,(sign<0?t-left:right-t)-15)
     for(let i=1;i<=9;i++){
      const dst=t+offset*i/9
      rod(buildings,white,[t,y+67+6*i,sideZ],[dst,y+1,z+side*13],.56)
     }
    }
   }
   for(const h of [52,111])slab(concrete,t,y+h,z,10,8,28)
  }
 }
 // East airfield. The runway, paved apron and taxiway stay clear of the
 // existing wind farm. Keep large, legible markings even at low detail.
 const {x:rx,z:rz,length}=runway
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
  forest.count=2*Math.floor(pineCount/2*(low?.135:high?1:.55))
  trees.count=Math.floor(bankCount*(low?.41:high?1:.7))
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
