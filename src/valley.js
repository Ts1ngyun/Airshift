import {pavementNetwork} from './pavement.js'
import {coastGround} from './coast.js'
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
function mountain(x,z,coastal=false){
 const margin=Math.max(Math.abs(x)-reachX,Math.abs(z)-reachZ)
 if(margin<=0)return coastal?coastGround(x,z):ground(x,z)
 if(coastal&&x<-reachX)return -8
 // Offset the watershed from the edges of the rectangular flight area.
 // Sample broad, rotated ridges on the progressively coarser outer mesh.
 const u=.8*x+.6*z,v=.8*z-.6*x
 const warp=noise(u/398,v/398)-.5
 const mask=smooth(0,870+420*warp,margin)
 const crest=1-Math.abs(2*noise((u+warp*186)/640,v/540)-1)
 const spur=1-Math.abs(2*noise(v/252,(u+warp*80)/278)-1)
 const peak=120+390*crest+171*spur+180*warp+290*smooth(780,1700,margin)
 if(coastal){
  const back=noise((u+warp*213)/790,v/743)
  const ridge=noise(v/375+back*1.2,u/243)
  const chain=16+93*crest+54*spur+76*back+smooth(650,2200,margin)*(84+195*back+103*crest+137*ridge)
  const edge=x+238*warp+182*(noise(u/316,v/451)-.5)
  return T.MathUtils.lerp(coastGround(x,z),-9+(chain+9)*smooth(-901,-43,edge),mask)
 }
 return T.MathUtils.lerp(ground(x,z),peak,mask)
}
// A repeatable layered surface gives the player ground motion cues at low altitude.
function surface(size,tiles,contrast,vapor=false){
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
  let n=(rng()-.5)*(vapor?.025:.43)
  for(let j=0;j<layers.length;j++)n+=layers[j](i%size/size,Math.floor(i/size)/size)*(vapor?.95*.60**j:.8-j*.075)
  const b=clamp((vapor?177:204)+n*contrast,36,255)
  bytes[i*4]=bytes[i*4+1]=bytes[i*4+2]=b;bytes[i*4+3]=255
 }
 const texture=new T.DataTexture(bytes,size,size)
 texture.wrapS=texture.wrapT=T.RepeatWrapping
 texture.repeat.set(tiles,tiles);texture.generateMipmaps=true
 texture.magFilter=T.LinearFilter;texture.minFilter=T.LinearMipmapLinearFilter;texture.anisotropy=4
 texture.needsUpdate=true
 return texture
}
export function landscape(root,rand,finish=null,waterShadow=null){
 const coastal=!!finish
 const rim=40,nx=2*(reachX/cell+rim),nz=2*(reachZ/cell+rim)
 const geo=new T.PlaneGeometry(nx*cell,nz*cell,nx,nz)
 geo.rotateX(-PI/2)
 const p=geo.attributes.position,col=[]
 const low=new T.Color(0xa18d66),rock=new T.Color(0x6c645d),snow=new T.Color(0xbab6a9)
 const color=new T.Color(),greens=new T.Color(0x426d45)
 const straw=new T.Color(0x948365),shale=new T.Color(0x49535a)
 // Stretch only the distant mesh rows. All quality levels share the exact
 // same triangles inside the valley and its chase camera margin.
 const extend=(v,limit)=>v+Math.sign(v)*.048*(Math.max(0,Math.abs(v)-limit)/cell)**3
 for(let i=0;i<p.count;i++){
  const x=extend(p.getX(i),reachX),z=extend(p.getZ(i),reachZ)
  const h=mountain(x,z,coastal)
  p.setXYZ(i,x,h,z)
  geo.attributes.uv.setXY(i,.5+x/4850,.5-z/4850)
  const n=noise(x/167,z/188)*.61+noise(x/41,z/53)*.39
  if(coastal){
   color.set(0x777064).lerp(straw,smooth(.16,.51,n))
    .lerp(shale,smooth(.46,.76,n))
    .lerp(greens,smooth(.70,.91,n)*.22)
  }
  else color.copy(low).lerp(greens,smooth(.12,.80,n)).lerp(rock,smooth(105,320,h+n*64))
  color.lerp(snow,smooth(365,580,h+n*79))
  if(h<4)color.set(coastal?0x77756d:0xaeab8b)
  color.multiplyScalar(.9+.18*rand())
  col.push(color.r,color.g,color.b)
 }
 geo.setAttribute('color',new T.Float32BufferAttribute(col,3))
 geo.computeVertexNormals()
 const normal=geo.attributes.normal,tint=geo.attributes.color
 const shoulder=new T.Color(0x887d67)
 const cliff=new T.Color(coastal?0x626975:0x99887a),ambient=new T.Color(0x1c3648)
 // Slope-based lithology separates forested benches from bare rock walls.
 // Bake contact shading into vertex colours so low quality keeps depth.
 for(let j=1;j<nz;j++)for(let i=1;i<nx;i++){
  const k=i+j*(nx+1),h=p.getY(k),up=normal.getY(k)
  const slope=coastal?smooth(.008,.195,1-up):smooth(.11,.80,1-up)
  const strata=Math.sin(h*.142+p.getX(k)*.022+p.getZ(k)*.007)
  const basin=.25*(p.getY(k-1)+p.getY(k+1)+p.getY(k-nx-1)+p.getY(k+nx+1))-h
  // Directional self-shadow baked from the actual height field. The
  // shadow map is reserved for moving and built objects near the viewer.
  let horizon=-1
  for(const r of [1,2,3,5,8,12,16,21,27,35]){
   const u=i+r,v=j-Math.round(.78*r)
   if(u>=nx||v<=0)break
   const m=u+v*(nx+1),dx=p.getX(m)-p.getX(k),dz=p.getZ(m)-p.getZ(k)
   horizon=Math.max(horizon,(p.getY(m)-h)/Math.sqrt(dx*dx+dz*dz))
  }
  const shade=smooth(.78,1.42,horizon)
  const footprint=(p.getX(k+1)-p.getX(k-1)+p.getZ(k+nx+1)-p.getZ(k-nx-1))/(4*cell)
  const occ=smooth(-1,10,basin/footprint)
  const dim=(1-.46*occ)*(1+slope*.14*strata/footprint)
  color.fromBufferAttribute(tint,k).lerp(cliff,slope*.91).multiplyScalar(dim)
  color.lerp(ambient,(coastal?.80:.54)*shade)
  const cloud=noise(p.getX(k)/477,p.getZ(k)/493)
  if(coastal){
   const sun=smooth(.23,.76,cloud)
   color.multiplyScalar(.68+.57*sun)
   color.r*=.52+.40*sun
   color.g*=.68+.27*sun
   color.b*=.98+.06*sun
  }else color.multiplyScalar(.55+.61*smooth(.19,.81,cloud))
  // Weathered gravel shoulders tie the paved network into the valley floor.
  const x=p.getX(k),z=p.getZ(k)
  if(!coastal&&h>3.6&&h<9&&Math.abs(x)<608&&Math.abs(z)<813){
   let margin=100
   for(const a of roadX)margin=Math.min(margin,Math.abs(x-a))
   for(const a of roadZ)margin=Math.min(margin,Math.abs(z-a))
   color.lerp(shoulder,(1-smooth(10,24+noise(x/52,z/46)*11,margin))*.57)
  }
  tint.setXYZ(k,color.r,color.g,color.b)
 }
 const material=new T.MeshLambertMaterial({vertexColors:true,map:surface(512,27,128)})
 material.customProgramCacheKey=()=>coastal?'coast-ground-v1':'valley-ground-v1'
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
   // Bend the short texture axes with longer wavelengths. Roads and
   // shorelines below use unmodified world coordinates.
   mat2 turn=mat2(.823,.568,-.568,.823);
   vec2 strata=turn*p.xz;
   vec2 warp=vec2(texture2D(map,strata/346.+.13).r,
                  texture2D(map,p.xz/271.+.55).r)-.72;
   vec2 bedrock=strata+warp*7.5;
   vec2 grainUV=turn*bedrock;
   float stone=texture2D(map,p.zy/vec2(109.,67.)+warp*.08).r*w.x
              +texture2D(map,vMapUv+warp*.135).r*w.y
              +texture2D(map,p.xy/vec2(109.,67.)+warp*.075).r*w.z;
   float steep=1.-w.y;
   vec2 wall=vec2(dot(p.xz,vec2(.71,.86)),p.y);
   vec2 details=wall+warp*4.;
   float fleck=mix(texture2D(map,bedrock/vec2(31.,19.)).r,texture2D(map,details/28.).r,steep);
   float lichen=mix(texture2D(map,grainUV/vec2(26.,42.)).r,texture2D(map,details/vec2(19.,36.)+(stone-.7)*.12).r,steep);
   float grit=mix(texture2D(map,(grainUV+warp*2.)/6.1).r,texture2D(map,details/6.1).r,steep);
   float level=p.y+.083*p.x+.055*p.z+sin(p.x*.027+p.z*.018)*2.+(stone-.7)*4.+(fleck-.8)*1.75;
   float footprint=fwidth(level);
   float seam=sin(level*.51)*.10*(1.-smoothstep(1.,6.,footprint))
             +sin(level*1.47)*.075*(1.-smoothstep(.5,2.,footprint))
             +sin(level*3.5)*.04*(1.-smoothstep(.25,.9,footprint));
   float dark=(1.-smoothstep(.03,.32,abs(sin(level*.354))))*(1.-smoothstep(.35,2.7,footprint));
   float grain=clamp(stone*.96+.64*(fleck-.68)+.49*(grit-.77),.26,1.25);
   float crags=clamp(grain*1.1+seam-.11-.17*dark+.29*(lichen-.8),.17,1.23);
   vec3 tint=mix(vec3(.65,.83,.69),vec3(1.14,1.03,.88),smoothstep(.48,.86,lichen));
   diffuseColor.rgb*=tint*mix(grain,crags,steep);
   diffuseColor.rgb+=vec3(.026,.042,.062)*steep*(1.-crags);
   float wet=1.-smoothstep(.1,3.3,p.y);
   diffuseColor.rgb*=1.-.44*wet;
   float contact=texture2D(ambientStamps,p.xz/3328.+.5).r;
   diffuseColor.rgb*=mix(vec3(.30,.4,.49),vec3(1.),contact);`)
  if(coastal){
   shader.uniforms.coastAtlas={value:finish}
   shader.fragmentShader='uniform sampler2D coastAtlas;\n'+shader.fragmentShader.replace('#include <color_fragment>',`
    #include <color_fragment>
    float scrape=texture2D(map,(grainUV+p.y*.21)/vec2(164.,59.)+.54).r;
    float field=mix(.68,1.26,smoothstep(.42,.94,scrape-.15*dark));
    float barren=smoothstep(.22,.92,steep+(1.-smoothstep(.46,.81,scrape))*.61);
    float ridge=clamp((crags-.65)*.72+.4*(stone-.6)+.5*grit,.13,1.21);
    diffuseColor.rgb=mix(diffuseColor.rgb*field,vec3(.115,.146,.17)*ridge,barren*.59);
    diffuseColor.rgb+=vec3(.005,.01,.014)*(1.-steep);
    vec4 overlay=texture2D(coastAtlas,rockPoint.xz/vec2(2400.,3000.)+.5);
    vec3 layer=overlay.rgb*(.7+.44*grit+.18*(stone-.7))*mix(.5,1.,contact);
    diffuseColor.rgb=mix(diffuseColor.rgb,layer,overlay.a);
    float weather=texture2D(map,strata/vec2(574.,902.)+warp*.08).r;
    float shadow=smoothstep(.31,.95,weather+warp.x*.42);
    diffuseColor.rgb*=mix(vec3(.51,.67,.79),vec3(1.19,1.12,1.02),shadow);
    // Weathered ledges and pale chips catch light along the cliff.
    float mineral=smoothstep(.57,.91,stone*.45+lichen*.31+fleck*.24);
    diffuseColor.rgb*=mix(.8,1.15,mineral);
    diffuseColor.rgb+=vec3(.027,.029,.028)*steep*mineral*contact;
   `)
  }
 }
 const terrain=mesh(root,geo,material)
 terrain.receiveShadow=true
 function distantIndex(stride){
  // Retain the near foothills on low; skip more rows beyond the first ridge.
  const step=(i,n)=>{
   const r=Math.min(i,n-1-i)
   return r>=rim?1:r>=rim-20?Math.min(2,stride):stride
  }
  const count=n=>n-2*rim+40/stride+40/Math.min(2,stride)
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
 // One compact depth map follows the existing river bed, including the bay.
 // Bake it once to keep the shallows independent of camera and screen size.
 const waterWidth=coastal?2860:990,waterCenter=coastal?0:-439,columns=coastal?768:256
 const depth=new Uint8Array(columns*1024*2)
 const spans=[...roadZ.map(z=>[z+3,10]),[crossing.z+crossing.y*.66,14]]
 for(let z=0;z<1024;z++)for(let x=0;x<columns;x++){
  const pz=((z+.5)/512-1)*reachZ,px=waterCenter+((x+.5)/columns-.5)*waterWidth
  const h=coastal?coastGround(px,pz):ground(px,pz),k=2*(z*columns+x)
  depth[k]=Math.round(255*clamp(-h/(coastal?7:3),0,1))
  // Water uses a separate shader; project bridge shading into its second channel.
  let light=waterShadow&&h<1?waterShadow(px,pz):1
  if(!coastal&&h<1)for(const [center,width] of spans)light*=.53+.47*smooth(width-2,width+5,Math.abs(pz-center))
  depth[k+1]=Math.round(light*255)
 }
 const bed=new T.DataTexture(depth,columns,1024,T.RGFormat)
 bed.magFilter=bed.minFilter=T.LinearFilter;bed.needsUpdate=true
 const water=mesh(root,new T.PlaneGeometry(coastal?10600:990,coastal?12300:4190),new T.ShaderMaterial({
  uniforms:{uTime:{value:0},bed:{value:bed},chop:{value:material.map},marineHaze:{value:root.fog.color},marine:{value:+coastal}},
  vertexShader:`varying vec3 p;void main(){p=(modelMatrix*vec4(position,1.)).xyz;gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}`,
  fragmentShader:`varying vec3 p;uniform float uTime,marine;uniform sampler2D chop,bed;uniform vec3 marineHaze;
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
   vec2 riverbed=texture2D(bed,(p.xz-vec2(${waterCenter}.,0.))/vec2(${waterWidth}.,${2*reachZ}.)+.5).rg;
   float edge=riverbed.x+.11*(small-.7)+.05*wave;
   deep=mix(vec3(.12,.38,.29),deep,smoothstep(.08,.87,edge));
   vec3 color=mix(deep,vec3(.19,.40,.51),fresnel);
   color+=vec3(.17,.24,.21)*(1.-smoothstep(.01,.18,edge))*(.74+.25*wave);
   color+=vec3(.7,.89,.95)*(.022*wave+.068*(small-.8)+.102*(facet-.76));
   color+=vec3(1.,.89,.67)*(shine*.42+.09*smoothstep(.90,.97,small*facet+.24*wave));
   float dist=length(cameraPosition-p);
   if(marine>.5){
    // Two advected, mip-filtered waves prevent bright parallel bands on
    // oblique views. The shoal mask comes from the actual seabed.
    vec2 across=mat2(.74,.68,-.68,.74)*p.xz;
    float chopB=texture2D(chop,across*vec2(.007,.037)+uTime*vec2(.006,-.019)).r;
    float low=texture2D(chop,across*.00094+vec2(.26,.35)).r;
    float wind=(chopB-.74)*.64+(facet-.74)*.75+(small-.74)*.47;
    vec3 normal=normalize(vec3(.19*(small-chopB)+.12*(bend-facet),1.,wind*.29));
    vec3 reflected=reflect(-v,normal);
    float shineB=pow(max(0.,dot(normalize(vec3(.52,.7,-.5)),reflected)),55.);
    float lee=smoothstep(.45,.95,low*.74+bend*.32);
    float shelf=riverbed.x+wind*.23+(bend-.7)*.25;
    vec3 sea=mix(vec3(.025,.133,.138),vec3(.005,.031,.056),smoothstep(-.09,.96,shelf));
    sea*=.69+.51*lee;
    sea+=vec3(.014,.032,.04)*wind;
    sea=mix(sea,vec3(.095,.17,.226)*(.6+lee*.45),fresnel*.83);
    float cloudShade=texture2D(chop,across/vec2(1350.,2010.)+wind*.043).r;
    sea*=.56+.58*smoothstep(.25,.92,cloudShade);
    sea+=vec3(.19,.206,.218)*pow(max(0.,dot(reflected,normalize(vec3(.24,.52,-.81)))),6.)*(.18+.36*lee);
    float wash=1.-smoothstep(.025,.36,shelf);
    float foam=(.59+.33*wind)*wash+.16*(1.-smoothstep(.0,.084,abs(shelf-.30)));
    sea+=vec3(.56,.66,.70)*foam*(.83+.17*sin(shelf*16.+uTime*1.8));
    sea+=vec3(.84,.92,1.)*(shineB*.24+.073*smoothstep(.24,.47,wind));
    sea=max(vec3(0.),sea)*riverbed.y;
    float mist=max(1.-exp(-dist*dist*.000000079),smoothstep(3000.,4700.,dist));
    gl_FragColor=vec4(mix(sea,marineHaze,mist),1.);
   }else gl_FragColor=vec4(mix(color*riverbed.y,vec3(.52,.69,.76),smoothstep(345.,2150.,dist)*.75),1.);
   #include <colorspace_fragment>
  }`
 }),waterCenter,0,0)
 water.rotation.x=-PI/2
 return {water,terrain,indices}
}
export function sky(root,overcast=false){
 const sphere=mesh(root,new T.SphereGeometry(4700,48,32),new T.ShaderMaterial({
  side:T.BackSide,depthWrite:false,
  uniforms:{haze:{value:root.fog.color},overcast:{value:+overcast},moisture:{value:surface(512,1,144,true)},wind:{value:0}},
  vertexShader:`varying vec3 p;void main(){p=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(p,1.);}`,
  fragmentShader:`varying vec3 p;uniform vec3 haze;uniform float overcast,wind;
  uniform sampler2D moisture;
  // A low bank and a broken upper layer. Sample across the light as
  // well as into it to give the cloud edge depth at grazing angles.
  float massAt(vec2 uv){
    mat2 r=mat2(.8,-.6,.6,.8);
    float broad=texture2D(moisture,uv).r;
    float layer=texture2D(moisture,r*uv*2.42+.034*broad).r;
    float fine=texture2D(moisture,uv*6.8+.029*layer+.32).r;
    return broad*.58+layer*.28+fine*.14;
  }
  vec3 marineSky(vec3 d,float s){
    float y=max(.0,d.y);
    vec2 uv=d.xz/(y+.21)*.117+vec2(.42,.37)+cameraPosition.xz*.000041;
    uv+=wind*vec2(.00047,.00013);
    vec2 shear=vec2(texture2D(moisture,uv*.59).r,texture2D(moisture,uv*.71+.19).r)-.69;
    uv+=shear*.043;
    float density=massAt(uv);
    float sunward=massAt(uv+vec2(.031,-.036));
    float body=massAt(uv*1.14+vec2(-.013,.002));
    float shaft=pow(max(0.,dot(d,normalize(vec3(.3,.58,-.78)))),4.);
    float thickness=.54*density+.34*body+.12*sunward;
    float cover=smoothstep(.40,.82,thickness);
    float edge=smoothstep(-.17,.26,sunward-density);
    vec3 light=vec3(.46,.539,.622)+vec3(.46,.398,.34)*shaft;
    vec3 base=mix(vec3(.012,.041,.067),vec3(.104,.183,.244),edge);
    base+=vec3(.04,.067,.092)*(1.-body);
    vec3 color=mix(light,base,cover);
    color+=vec3(.73,.68,.64)*shaft*(1.-.89*cover)*(.42+.42*edge);
    color+=vec3(.088,.105,.124)*edge*pow(1.-abs(cover-.45),3.);
    color+=vec3(.115,.103,.095)*pow(s,17.)*(1.-cover);
    float fringe=texture2D(moisture,uv*5.65+vec2(-wind*.00056,.37)).r;
    color=mix(color,vec3(.012,.035,.062),smoothstep(.48,.97,fringe)*cover*.42);
    vec3 far=mix(haze,vec3(.417,.481,.51),shaft*.75);
    return mix(far,color,smoothstep(.0,.19,y));
  }
  float hash(vec2 p){return fract(sin(dot(p,vec2(23.21,71.98)))*4358.42);}
  float n(vec2 p){vec2 f=fract(p);f=f*f*(3.-2.*f);vec2 b=floor(p);
  return mix(mix(hash(b),hash(b+vec2(1,0)),f.x),mix(hash(b+vec2(0,1)),hash(b+1.),f.x),f.y);}
  void main(){
   vec3 d=normalize(p);float f=max(0.,d.y);
   vec3 light=normalize(vec3(.52,.7,-.5));float s=max(0.,dot(d,light));
   vec3 c;
   if(overcast>.5)c=marineSky(d,s);
   else{
   c=mix(vec3(.57,.8,.92),vec3(.016,.121,.302),smoothstep(.0,.87,pow(f,.72)));
   vec2 uv=3.*d.xz/(.13+f);
   float cloud=n(uv)*.6+n(uv*2.1)*.25+n(uv*5.1)*.1+n(uv*12.)*.05;
   float tufts=n(uv*23.)*.044+n(uv*52.)*.016-.024;
   vec3 vapor=mix(vec3(.28,.37,.48),vec3(1.,.97,.91),smoothstep(.48,.7,cloud+tufts));
   c=mix(c,vapor,smoothstep(.39,.59,cloud+tufts)*.96*smoothstep(.025,.19,f));
   c+=vec3(1.,.88,.63)*(.25*pow(s,10.)+.39*pow(s,80.)+pow(s,500.));
   c=mix(haze,c,smoothstep(-.13,.15,d.y));
   }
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
 const mat=new T.MeshBasicMaterial({map:tex,side:T.DoubleSide,alphaTest:.39})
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
 root.fog=new T.FogExp2(0xaac4d6,.00047)
 root.background=new T.Color(0xcde0eb)
 root.add(new T.HemisphereLight(0xcbe5ff,0xb9ad98,1.44))
 const sun=new T.DirectionalLight(0xffedcf,3.35)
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
 // On low settings mix crossed foliage with solid crowns.
 // Each crown replaces two cones, saving 18 triangles per tree.
 const groves=new T.InstancedMesh(trees.geometry,trees.material,pineCount/2)
 const dummy=new T.Object3D(),tint=new T.Color()
 for(let i=0;i<pineCount/2;i++){
  const source=pineCount-2-2*i
  forest.getMatrixAt(source,dummy.matrix)
  dummy.matrix.decompose(dummy.position,dummy.quaternion,dummy.scale)
  dummy.position.y+=dummy.scale.y*.21
  dummy.scale.multiplyScalar(1.18)
  dummy.updateMatrix()
  groves.setMatrixAt(i,dummy.matrix)
  forest.getColorAt(source,tint)
  groves.setColorAt(i,tint.multiplyScalar(.80))
 }
 root.add(groves)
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
 pavementNetwork(root)
 for(const coord of roadZ){
  const x=river(coord)
  for(const side of [-1,1]){
   box(roads,cement,x,4.95,coord+side*10,160,1.61,.57)
   box(roads,rust,x,5.85,coord+side*10,160,.42,.67)
   for(const stop of [-52,-19,19,52])box(roads,ink,x+stop,0,coord+side*8,4,8,2.8)
  }
  box(roads,cement,x,3.2,coord,164,1.46,20)
 }
 // Hangars, warehouses, observation towers and painted landing aprons.
 for(const [x,z,dir,base] of depots){
  deck=base-4
  const floorZ=z-32*dir
  // The apron, pad and painted H share a single filtered surface.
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
  for(const side of [-1,1]){
   box(roads,concrete,mid,y+.6,z+13*side,span,1.6,1)
   box(buildings,signal,mid,y-3.25,z+13.56*side,span,2.4,.5)
   const end=side<0?left:right
   box(roads,asphalt,end+side*20,y-1.6,z,40,3.7,27)
   for(let j=0;j<3;j++)box(roads,yellow,end+side*(8+j*5),y+.3,z,1,.09,23)
  }
  for(let x=left+7;x<right;x+=20){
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
 const {x:rx,z:rz}=runway
 for(const d of [-1,1])for(let i=0;i<=35;i++)box(details,lights,rx+d*35,4.4,rz-612+i*35,1.1,.8,1.1)
 for(const z of [-708,-540,-372]){
  building(white,1050,z,80,20,108)
  const roof=mesh(buildings,new T.CylinderGeometry(1,1,1,14,1,false,0,PI),blue,1050,24,z)
  roof.rotation.z=PI/2;roof.scale.set(11,83,56)
  obstacles.push(new T.Box3(vec(1010,24,z-41),vec(1090,35,z+41)))
  box(buildings,ink,1009.7,13,z,.8,18,84)
  box(buildings,yellow,1009.6,23,z,1,1.6,103)
  for(let i=-3;i<=3;i++)box(details,cement,1009,13,z+i*12,.66,18,.78)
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
  forest.count=2*Math.floor(pineCount/2*(low?.027:high?1:.38))
  groves.count=Math.floor(pineCount/2*(low?.35:high?0:.45))
  groves.visible=groves.count>0
  trees.count=Math.floor(bankCount*(low?.58:high?1:.8))
  stones.visible=!low;stones.count=high?960:320
  details.visible=!low
  forest.castShadow=trees.castShadow=stones.castShadow=high
 }
 setQuality(quality)
 return {
  setQuality,...terrainChecks(obstacles,floorAt),
  tick(camera,s){
   dome.position.copy(camera.position)
   water.material.uniforms.uTime.value=s.time
   sun.target.position.copy(s.pos);sun.position.copy(s.pos).add(vec(400,590,-392))
   turnMills(s.time)
  },terrain
 }
}

// Terrain occlusion and physical obstructions must use the same surface
// selected for this flight, including the diagonal of each terrain cell.
export function terrainChecks(obstacles,floorAt){
 const ray=new T.Ray(),test=vec()
 // Clearance is linear inside each terrain triangle. Its minimum is at
 // an endpoint or where x, z or x+z crosses a mesh edge (see ground).
 function below(cam,dir,t){
  return cam.y+t*dir.y+1e-5<floorAt(cam.x+t*dir.x,cam.z+t*dir.z)
 }
 function crosses(cam,dir,end,origin,velocity){
  if(Math.abs(velocity)<1e-10)return false
  const sign=Math.sign(velocity),start=(Math.floor(sign*origin/cell)+1)*cell
  const delta=cell/Math.abs(velocity)
  for(let t=(start-sign*origin)/Math.abs(velocity);t<end;t+=delta){
   if(below(cam,dir,t))return true
  }
  return false
 }
 return {
  collide(pos){return obstacles.some(b=>b.distanceToPoint(pos)<1.65)},
  blocked(cam,dir,dist,margin=2){
   ray.set(cam,dir)
   for(const b of obstacles)if(ray.intersectBox(b,test)&&test.distanceTo(cam)<dist-margin)return true
   const end=dist-margin
   return end>0&&(below(cam,dir,0)||below(cam,dir,end)||
    crosses(cam,dir,end,cam.x,dir.x)||crosses(cam,dir,end,cam.z,dir.z)||
    crosses(cam,dir,end,cam.x+cam.z,dir.x+dir.z))
  },
 }
}
