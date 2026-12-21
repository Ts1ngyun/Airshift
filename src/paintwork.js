// Keep the shared Viewer material and its map intact. Repaint in local
// model coordinates so sunlight, terrain occlusion and fog still apply.
const meshes=new WeakMap(),variants=new WeakMap()
const vehicles=new Set(['aa','runner','standard','hauler','tank','lightTank'])
function finish(original,id,scheme,viewer){
 if(!original||original.transparent||!original.isMeshPhongMaterial&&!original.isMeshStandardMaterial)return original
 const aa=id==='aa',polar=scheme==='arctic'
 const key=[aa,scheme,viewer].join('-')
 if(!variants.has(original))variants.set(original,new Map())
 const choices=variants.get(original)
 if(choices.has(key))return choices.get(key)
 const m=original.clone()
 m.customProgramCacheKey=()=>key
 m.onBeforeCompile=shader=>{
  const vary='varying vec3 panelXYZ;\n'
  shader.vertexShader=vary+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n panelXYZ=position;')
  shader.fragmentShader=vary+shader.fragmentShader.replace('#include <color_fragment>',`
   #include <color_fragment>
   float gray=dot(diffuseColor.rgb,vec3(.213,.715,.072));
   vec3 paintTint=${polar?'vec3(.78,.858,.86)':'vec3(.86,.574,.285)'};
   float alloy=smoothstep(.007,.068,gray);
   float shell=clamp(.46+1.9*gray,.18,1.);
   vec3 pigment=paintTint*shell;
   ${aa?`
   float across=panelXYZ.${viewer?'x':'z'};
   float stripe=1.-smoothstep(.55,.64,abs(abs(across)-1.48));
   vec3 band=${polar?'vec3(1.,.146,.017)':'vec3(.92,.944,.834)'};
   pigment=mix(pigment,band*(.81+.5*gray),stripe);
   `:''}
   diffuseColor.rgb=mix(diffuseColor.rgb,pigment,alloy*${aa?'.91':'.56'});
  `)
 }
 choices.set(key,m)
 return m
}
export function repaint(root,id,scheme){
 if(!vehicles.has(id))return
 let state=meshes.get(root)
 if(!state){
  const parts=[]
  root.traverse(o=>{if(o.isMesh)parts.push([o,o.material])})
  state={parts,viewer:root.name.startsWith('viewer:')}
  meshes.set(root,state)
 }
 const next=scheme==='arctic'||scheme==='sand'?scheme:'original'
 if(state.scheme===next)return
 const tint=m=>finish(m,id,next,state.viewer)
 for(const [mesh,original] of state.parts){
  mesh.material=next==='original'?original:Array.isArray(original)?original.map(tint):tint(original)
 }
 state.scheme=next
}

// A broad reflected sky along grazed panels, with a duller underside.
// Use a separate shader cache entry without changing the original albedo.
const coated=new WeakMap()
export function airframeFinish(material,jet=false){
 if(!material.isMeshPhongMaterial)return material
 if(!coated.has(material))coated.set(material,new Map())
 const finishes=coated.get(material)
 if(finishes.has(jet))return finishes.get(jet)
 const metal=material.clone()
 metal.shininess=material.transparent?85:33
 metal.specular.set(material.transparent?0xc2dbe4:0x475357)
 metal.customProgramCacheKey=()=>material.transparent?'canopy-v1':jet?'wing-finish-v1':'airframe-v1'
 metal.onBeforeCompile=shader=>{
  if(jet&&!material.transparent){
   const vary='varying vec3 hullXYZ;\n'
   shader.vertexShader=vary+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n hullXYZ=position;')
   shader.fragmentShader=vary+shader.fragmentShader.replace('#include <color_fragment>',`
    #include <color_fragment>
    float a=hullXYZ.x,b=abs(hullXYZ.z),height=hullXYZ.y;
    float lum=dot(diffuseColor.rgb,vec3(.21,.72,.07));
    float coat=smoothstep(.018,.06,lum)*(1.-smoothstep(.11,.31,lum));
    float border=1.-smoothstep(.007,.024+fwidth(a)*.6,abs(b-.68+.085*sin(1.3*a)));
    float spine=1.-smoothstep(.58,.64,b+.11*sin(a*1.23));
    float sweep=smoothstep(.0,.035,abs(a+.46*b+2.3)-.12);
    float panel=smoothstep(.0,.018,abs(fract((a+.59*b)*.89+.5)-.5));
    float fastener=length(vec2(fract(a*6.)-.5,7.*(b-.55)));
    float detail=(1.-smoothstep(.032,.11,fastener))*(1.-smoothstep(.014,.06,fwidth(a)));
    float wing=smoothstep(.9,1.6,b);
    float leading=smoothstep(.89,1.,fract((a+.61*b)*.81));
    float upper=smoothstep(1.6,2.2,height);
    float finish=1.+upper*(.39*spine-.36*border-.32*detail+.27*leading*wing-.20*(1.-panel));
    vec3 skin=vec3(.585,.77,.886)*(lum*2.8-.034)*finish;
    skin=mix(skin,vec3(.43,.344,.205),upper*wing*(1.-sweep)*.76);
    diffuseColor.rgb=mix(diffuseColor.rgb,max(skin,vec3(.008)),coat);
   `)
  }
  shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',`
   vec3 viewRay=normalize(vViewPosition);
   float rim=1.-clamp(dot(normal,viewRay),0.,1.);
   vec3 reflection=transformDirectionByInverseViewMatrix(reflect(-viewRay,normal),viewMatrix);
   float horizon=smoothstep(-.19,.5,reflection.y);
   float facet=pow(max(0.,dot(reflection,normalize(vec3(.41,.57,-.72)))),9.);
   vec3 sky=mix(vec3(.013,.019,.021),vec3(.162,.239,.312),horizon)+facet*vec3(.41,.38,.35);
   ${material.transparent?'outgoingLight=mix(outgoingLight,sky,.77);':'outgoingLight=outgoingLight*1.20+sky*(.055+.39*rim*rim);'}
   #include <opaque_fragment>`)
 }
 finishes.set(jet,metal)
 return metal
}
