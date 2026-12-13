import * as T from 'three'
import {ConvexGeometry} from 'three/addons/geometries/ConvexGeometry.js'
import {aircraft,airPart,batch,box,hull,mesh,paint,PI,rail,rod,rotorSweep,sectionsFor,solid} from './models.js'

const sides=[-1,1],tau=2*PI
const canopy=()=>new T.MeshPhongMaterial({color:0x0c3c54,specular:0xb4e5ff,shininess:52})
const glassGlow=color=>new T.MeshBasicMaterial({
 color,transparent:true,opacity:.25,depthWrite:false,blending:T.AdditiveBlending
})

const shell=(group,material,x,sections)=>hull(group,material,sections,x,.72)

// Mirrored faceted plates allow taper, sweep and dihedral in the same panel.
function panel(group,material,side,corners,thickness=.08,axis='y'){
 const vertices=[]
 for(const [x,y,z] of corners)for(const t of sides){
  const v=new T.Vector3(x*side,y,z)
  v[axis]+=t*thickness*.5;vertices.push(v)
 }
 const g=new ConvexGeometry(vertices)
 g.setIndex(Array.from({length:g.attributes.position.count},(_,i)=>i))
 return mesh(group,g,material)
}

function navigation(group,x,y,z){
 for(const d of sides)box(group,solid(d<0?0xff3b2f:0x4effce),x*d,y,z,.135,.11,.32)
}

function rotor(radius,direction,tipColor,quality,blade=false){
 const group=airPart(quality)
 const steel=paint(0x748696),rubber=paint(0x1e262b)
 for(let j=0;j<3;j++){
  const a=j*tau/3,x=Math.sin(a),z=Math.cos(a)
  rod(group,steel,[x*.16,0,z*.16],[x*.98,0,z*.98],.09)
  box(group,rubber,x*.9,0,z*.9,.27,.1,.65).rotation.y=a
  if(quality==='high')box(group,steel,x*.87,.064,z*.87,.11,.035,.52).rotation.y=a
  if(blade){
   // A transparent sweep alone disappears when seen nearly edge-on from
   // the transport's chase camera. Batch solid, slightly pitched vanes too.
   const mid=(radius+.91)*.5
   box(group,rubber,x*mid,0,z*mid,.33,.062,radius-.91).rotation.set(0,a,.17*direction,'YXZ')
   box(group,paint(tipColor),x*(radius-.14),0,z*(radius-.14),.337,.07,.18).rotation.set(0,a,.17*direction,'YXZ')
  }
 }
 batch(group)
 rotorSweep(group,radius,3,tipColor,direction)
 return group
}

function heavy(quality){
 const group=airPart(quality),frame=airPart(quality)
 const base=paint(0x495662),edge=paint(0x87959f),dark=paint(0x26343e),black=paint(0x101920)
 const amber=paint(0xff731c),stripe=solid(0xff9738),ice=solid(0x93eafa),glass=canopy()
 // Raised rear seat and a broad, sloping transmission deck.
 shell(frame,base,0,[[-6,-.4,.13,.13],[-5.55,-.3,.72,.52],[-4.15,-.21,1.07,.94],
  [-2.35,-.1,1.28,1.15],[-.67,.03,1.56,1.45],[1.4,.06,1.53,1.48],[2.65,.24,1.22,1.12],[3.6,.48,.77,.69]])
 shell(frame,glass,0,[[-5.44,-.06,.49,.28],[-4.45,.15,.99,.72],[-3.32,.38,1.07,.81],
  [-2.93,.62,1.01,.82],[-1.43,.78,1.09,.9],[-.77,.76,.88,.71]])
 shell(frame,dark,0,[[-3.34,.39,1.12,.85],[-3.16,.48,1.105,.9]])
 shell(frame,dark,0,[[-1.46,.79,1.145,.94],[-1.32,.79,1.11,.924]])
 shell(frame,dark,0,[[-5.14,-.75,.53,.24],[-3.2,-.93,.95,.4],[1.62,-.8,1.07,.52],[3.2,.05,.48,.25]])
 shell(frame,dark,0,[[1.86,.45,1.09,.91],[3.6,.49,.83,.74],[6.5,.75,.49,.46],[8.15,.83,.36,.37],[8.63,.94,.12,.14]])
 shell(frame,amber,0,[[4.67,.58,.74,.68],[5.38,.64,.66,.61]])
 shell(frame,stripe,0,[[5.54,.66,.65,.59],[5.71,.68,.63,.58]])
 rail(frame,dark,[0,.23,-5.45],[0,.9,-4.45],.093)
 rail(frame,dark,[0,.9,-4.45],[0,1.26,-3.28],.093)
 rail(frame,edge,[0,1.5,1.26],[0,1.22,3.6],.22,.095)
 box(frame,amber,0,.87,8.38,.5,.32,.33)
 box(frame,ice,0,.87,8.59,.27,.092,.12)
 for(const d of sides){
  rod(frame,dark,[.6*d,.12,-5.3],[1.1*d,.45,-3.29],.064)
  rod(frame,dark,[1.1*d,.45,-3.29],[1.2*d,.59,-1.14],.064)
  rod(frame,edge,[1.1*d,.37,-3.32],[1.23*d,.52,-2.55],.029)
  rod(frame,amber,[.92*d,-.48,-4.57],[1.38*d,-.47,-1.65],.079)
  rail(frame,edge,[.85*d,.98,-4.01],[1.05*d,.4,-4.17],.065)
  rail(frame,amber,[.37*d,-.65,-5.65],[.95*d,-.48,-4.56],.12)
  box(frame,ice,.45*d,-.38,-5.65,.24,.078,.12)
  shell(frame,dark,1.28*d,[[-1.43,.67,.33,.34],[-.93,.8,.63,.65],[1.36,.8,.65,.67],[2.55,.76,.56,.53]])
  shell(frame,amber,1.28*d,[[1.04,.8,.68,.7],[1.49,.8,.68,.69]])
  rod(frame,edge,[d*1.28,.76,2.43],[d*1.28,.76,2.9],.51)
  rod(frame,black,[d*1.28,.76,2.9],[d*1.28,.76,2.94],.416)
  rod(frame,edge,[d*1.28,.76,2.94],[d*1.28,.76,2.969],.15)
  rail(frame,edge,[d*1.29,1.47,-.92],[d*1.29,1.47,.89],.12)
  if(quality!=='low'){
   for(let i=0;i<6;i++)box(frame,black,d*1.91,.86,-.61+i*.21,.05,.48,.11,0,-.23)
   for(let i=0;i<3;i++)box(frame,dark,d*1.28,.55+i*.21,2.969,.65,.052,.031,0,-.2)
   rail(frame,edge,[d*1.2,-.48,2.41],[d*.59,.2,3.78],.085)
  }
  if(quality==='high'){
   for(let i=0;i<4;i++)box(frame,edge,d*.35,1.34-.031*i,2.59+.19*i,.25,.058,.082)
   rod(frame,dark,[d*2.18,-1.82,1.28],[d*2.23,-1.82,1.28],.16)
   box(frame,ice,d*1.83,.33,-.11,.051,.056,.63)
  }
  // Short sensor wings with enclosed, rectangular surveying pods.
  panel(frame,base,d,[[1,.08,-.98],[4.9,-.34,.25],[4.83,-.34,1.46],[1,.08,1.39]],.29)
  panel(frame,amber,d,[[3.63,-.2,-.18],[4.22,-.27,.03],[4.22,-.27,1.49],[3.63,-.2,1.47]],.314)
  panel(frame,dark,d,[[1.39,0,1],[3.56,-.21,1.1],[3.56,-.21,1.52],[1.39,0,1.57]],.32)
  shell(frame,dark,d*4.79,[[-.38,-.37,.16,.15],[-.18,-.35,.39,.34],[1.42,-.35,.4,.36],[1.71,-.35,.32,.28]])
  box(frame,amber,4.79*d,-.35,1.69,.67,.58,.11)
  box(frame,black,4.79*d,-.35,1.76,.59,.42,.055)
  box(frame,ice,4.79*d,-.28,1.8,.47,.073,.05)
  if(quality!=='low')for(let i=0;i<3;i++)box(frame,edge,4.79*d,.017,.1+i*.2,.56,.04,.07)
  box(frame,stripe,4.79*d,-.48,1.8,.31,.043,.054)
  // Braced undercarriage and recessed hubs.
  rod(frame,edge,[d*.91,-.71,.72],[d*1.94,-1.81,1.28],.11)
  rod(frame,dark,[d*1.42,-.57,1.95],[d*1.94,-1.81,1.28],.09)
  rod(frame,black,[d*1.78,-1.82,1.28],[d*2.17,-1.82,1.28],.5)
  rod(frame,edge,[d*2.14,-1.82,1.28],[d*2.19,-1.82,1.28],.28)
  panel(frame,base,d,[[0,.77,6.15],[2.43,.82,6.97],[2.43,.82,8.12],[0,.77,7.98]],.19)
  panel(frame,dark,d,[[2.28,.62,6.51],[2.7,2.54,8.23],[2.76,2.77,9.05],[2.29,.65,8.21]],.17,'x')
  panel(frame,amber,d,[[2.57,1.96,7.67],[2.67,2.38,8.03],[2.67,2.38,8.95],[2.57,1.96,8.79]],.195,'x')
  panel(frame,edge,d,[[.39,.8,7.58],[1.95,.81,7.63],[1.95,.81,8.11],[.39,.8,8.02]],.234)
  box(frame,amber,1.12*d,.79,8.052,1.05,.15,.084)
  rail(frame,stripe,[2.32*d,.81,8.26],[2.75*d,2.69,9.05],.104)
  rail(frame,dark,[.77*d,1.32,.08],[.32*d,2.26,.15],.092)
  box(frame,stripe,2.25*d,.79,8.11,.45,.195,.085)
 }
 rod(frame,edge,[0,-.78,-4.29],[0,-1.91,-4.4],.116)
 rod(frame,dark,[0,-.84,-3.65],[0,-1.63,-4.38],.07)
 rod(frame,black,[-.19,-1.91,-4.4],[.19,-1.91,-4.4],.39)
 navigation(frame,5.18,-.26,1.24)
 rod(frame,dark,[0,1.19,0],[0,3.23,0],.23)
 for(const y of quality==='low'?[1.89,2.52,3.08]:[1.59,1.89,2.29,2.52,3.08])rod(frame,edge,[0,y,0],[0,y+.095,0],.46)
 rod(frame,dark,[0,3.18,0],[0,3.4,0],.56)
 rod(frame,amber,[0,3.33,0],[0,3.39,0],.58)
 const top=rotor(8.56,1,0xff972c,quality),bottom=rotor(8.34,-1,0xffb45a,quality)
 top.position.y=3.15;bottom.position.y=2.49
 const beacon=box(group,solid(0xff4c28),0,3.45,0,.19,.1,.19)
 group.add(batch(frame),top,bottom)
 return {group,animate(s){
  top.rotation.y=23*s.time;bottom.rotation.y=-23*s.time+PI/3
  beacon.visible=s.time%1.3<.16
 }}
}

export function swivel(d,alloy,graphite,quality){
 const group=airPart(quality),casing=airPart(quality)
 group.position.set(d*1.03,.03,4.37)
 rod(casing,graphite,[0,0,-.34],[0,0,.4],.66)
 rod(casing,alloy,[0,0,.36],[0,0,.62],.627)
 rod(casing,graphite,[0,0,.61],[0,0,.92],.589)
 const segments=sectionsFor(casing)
 for(let i=0;i<segments;i++){
  const a=i*tau/segments
  box(casing,alloy,Math.cos(a)*.57,Math.sin(a)*.57,.88,.075,.21,.53,a)
 }
 rod(casing,solid(0x17c9ff),[0,0,.93],[0,0,.99],.521)
 rod(casing,solid(0xe3ffff),[0,0,.99],[0,0,1.02],.359)
 const plume=airPart(quality)
 plume.position.z=1.01
 for(const [r,h,c,a] of [[.54,1,0x149efa,.38],[.37,.68,0x35ebff,.56],[.21,.42,0xd9ffff,.87]]){
  if(quality==='low'&&r===.37)continue
  const material=glassGlow(c)
  material.opacity=a
  mesh(plume,new T.CylinderGeometry(.035,r,h,segments,1,true),material,0,0,h*.5).rotation.x=PI/2
 }
 group.add(batch(casing),plume)
 return {group,plume}
}

function jet(quality){
 const group=airPart(quality),frame=airPart(quality)
 const light=paint(0xa7c4d2),body=paint(0x517187),steel=paint(0x6c8699)
 const dark=paint(0x1c3549),ink=paint(0x0b1927),cyan=solid(0x17d2ff),glass=canopy()
 const nozzles=[],doors=[]
 shell(frame,body,0,[[-8.55,.03,.03,.04],[-7.1,.01,.41,.34],[-5.16,.02,.85,.65],
  [-2.44,.05,1.04,.86],[.36,.05,1.37,.92],[3.6,.04,1.32,.71],[4.36,.05,.91,.41],[5.86,.04,.13,.17]])
 shell(frame,dark,0,[[-8.6,.03,.02,.04],[-7.49,.01,.35,.27]])
 shell(frame,glass,0,[[-6.39,.4,.24,.12],[-5.1,.61,.67,.57],[-4.16,.65,.74,.72],[-3.3,.65,.64,.57],[-2.16,.74,.42,.16]])
 shell(frame,light,0,[[-2.54,.48,.71,.52],[.7,.49,1.12,.55],[3.22,.53,.74,.46],[4.66,.19,.44,.3]])
 // Slender dorsal spine and a split metallic cap between the moving pods.
 shell(frame,dark,0,[[.51,.86,.28,.22],[2.81,.88,.33,.21],[4.39,.39,.15,.18],[5.77,.11,.074,.1]])
 box(frame,cyan,0,.09,5.86,.19,.086,.067)
 rail(frame,ink,[0,.52,-6.41],[0,1.164,-5.13],.067)
 rail(frame,steel,[0,.54,-6.47],[0,.668,-5.94],.069)
 for(const d of sides){
  rail(frame,dark,[d*.71,.72,-4.71],[d*.44,1.13,-4.83],.09)
  rail(frame,dark,[d*.44,1.13,-4.83],[0,1.22,-4.84],.09)
  rail(frame,steel,[d*.25,.43,-6.36],[d*.68,.76,-5.03],.093)
  rail(frame,steel,[d*.68,.76,-5.03],[d*.77,.74,-4.12],.093)
  rail(frame,steel,[d*.77,.74,-4.12],[d*.56,.87,-2.91],.093)
  rail(frame,cyan,[d*.27,.26,-7.48],[d*.87,.46,-4.86],.078)
  shell(frame,dark,1.03*d,[[-3.48,-.09,.51,.38],[-2.08,.015,.83,.63],[.83,.045,.91,.77],[3.54,.04,.79,.79],[4.28,.03,.68,.68]])
  shell(frame,body,1.03*d,[[-3.56,-.07,.52,.4],[-3.15,-.07,.62,.51]])
  shell(frame,ink,1.03*d,[[-3.59,-.08,.43,.31],[-3.55,-.08,.46,.36]])
  shell(frame,steel,1.03*d,[[1.19,.043,.91,.79],[3.48,.04,.802,.81]])
  shell(frame,cyan,1.03*d,[[3.44,.04,.82,.824],[3.64,.04,.804,.8]])
  // Swept planes and raked winglets, with visible inlaid stripes on both surfaces.
  panel(frame,light,d,[[.66,.04,-4.32],[2,.09,-2.91],[6.7,-.22,1.92],[6.5,-.24,3.33],[1,.03,2.83]],.16)
  panel(frame,body,d,[[1.48,.055,-2.88],[5.98,-.19,1.73],[5.98,-.19,2.67],[1.48,.055,2.01]],.21)
  panel(frame,dark,d,[[1.54,.05,1.69],[5.82,-.2,2.48],[5.82,-.2,3.28],[1.54,.05,2.98]],.249)
  panel(frame,cyan,d,[[1.55,.064,-1.69],[6.04,-.2,2.12],[6.04,-.2,2.48],[1.55,.064,-.88]],.265)
  panel(frame,cyan,d,[[5.85,-.18,1.017],[6.23,-.2,1.43],[6.15,-.21,3.36],[5.84,-.2,3.33]],.2)
  panel(frame,dark,d,[[6.43,-.22,1.72],[7.06,.49,3.43],[7.06,.49,3.94],[6.42,-.24,3.38]],.102,'x')
  rail(frame,cyan,[6.49*d,-.18,3.43],[7.072*d,.5,3.96],.075)
  panel(frame,body,d,[[1,.12,3.23],[2.37,.04,3.47],[4.14,-.26,5.67],[1.93,.07,5.21]],.15)
  panel(frame,cyan,d,[[1.8,.05,4.88],[3.7,-.204,5.13],[4.14,-.26,5.67],[1.93,.07,5.25]],.17)
  panel(frame,dark,d,[[1.23,.42,1.04],[2.87,2.45,4.02],[2.87,2.45,4.81],[1.23,.42,4.46]],.15,'x')
  panel(frame,cyan,d,[[2.44,1.92,3.17],[2.65,2.18,3.58],[2.65,2.18,4.8],[2.44,1.92,4.74]],.168,'x')
  rail(frame,light,[1.3*d,.51,4.49],[2.84*d,2.41,4.83],.104)
  panel(frame,steel,d,[[2.05,.02,2.11],[5.29,-.16,2.68],[5.29,-.16,3.1],[2.05,.02,2.77]],.28)
  rail(frame,cyan,[d*1.99,.07,2.95],[d*3.55,-.02,3.12],.081)
  if(quality!=='low'){
   for(let i=0;i<5;i++)box(frame,ink,d*1.03,.82,1.67+i*.27,.79,.045,.12)
   for(let i=0;i<3;i++)box(frame,steel,d*1.03,.69,-1.03+i*.28,.63,.067,.107,0,-.18)
   rail(frame,light,[d*2.03,.16,2.15],[d*1.9,.17,2.95],.068)
   rail(frame,light,[d*4.08,.059,2.44],[d*3.96,.051,3.17],.071)
   rail(frame,cyan,[d*.21,1.024,.55],[d*.21,1.034,2.66],.07)
  }
  if(quality==='high'){
   for(let i=0;i<3;i++){
    const z=-1.57+.22*i
    panel(frame,dark,d,[[2.63,.062,z],[2.74,.062,z+.088],[2.32,.088,z+.39],[2.21,.088,z+.31]],.148)
   }
   rail(frame,ink,[d*2.28,.08,3.67],[d*3.54,-.094,5.16],.064)
   rail(frame,steel,[d*1.46,.67,2.06],[d*2.3,1.73,3.49],.071)
  }
  const nozzle=swivel(d,steel,ink,quality);group.add(nozzle.group);nozzles.push(nozzle)
  const hinge=airPart(quality)
  hinge.position.set(d*.94,1.105,-.77)
  box(hinge,body,-d*.455,0,0,.92,.082,1.99)
  box(hinge,cyan,-d*.38,.046,0,.07,.015,1.97)
  if(quality!=='low'){
   for(let j=0;j<4;j++)box(hinge,ink,-d*.644,.046,.012+.22*j,.31,.015,.095)
   box(hinge,light,-d*.455,.049,-.878,.92,.018,.15)
  }
  batch(hinge)
  doors.push({hinge,d});group.add(hinge)
 }
 navigation(frame,7.09,.5,3.72)
 // Retractable lift-fan covers follow the same transition as the exhaust pivots.
 box(frame,steel,0,.9,-.77,1.89,.274,2.04)
 rod(frame,ink,[0,.8,-.77],[0,1.051,-.77],.91)
 const fan=airPart(quality)
 const fans=quality==='low'?6:10
 for(let i=0;i<fans;i++){
  const a=i*tau/fans
  box(fan,steel,.48*Math.sin(a),0,.48*Math.cos(a),.138,.026,.73).rotation.y=a+.29
 }
 rod(fan,light,[0,-.025,0],[0,.035,0],.2)
 fan.position.set(0,1.069,-.77);group.add(batch(frame),batch(fan))
 return {group,animate(s){
  const v=T.MathUtils.clamp(s.vtolBlend??0,0,1)
  const thrust=.65+Math.max(0,s.throttle??0)*.75+(s.boost?1.24:0)
  nozzles.forEach(({group:nozzle,plume},i)=>{
   nozzle.rotation.x=PI*.5*v
   plume.scale.z=thrust*(1-.57*v)*(1+.067*Math.sin(s.time*76+i*PI))
  })
  for(const {hinge,d} of doors)hinge.rotation.z=-d*v*1.3
  fan.visible=v>.001;fan.rotation.y=s.time*35
 }}
}

export function tiltPod(quality,d,viewer=false){
  const body=paint(0x697885),edge=paint(0xb5c5c8),dusk=paint(viewer?0x515956:0x263945),rubber=paint(0x101a22)
  const yellow=paint(viewer?0x626b66:0xffc81f),lemon=solid(viewer?0x25292a:0xffdc47)
  // Pivot the complete assembly, with independent counter-rotation around its local shaft.
  const pivot=airPart(quality),pod=airPart(quality),hub=airPart(quality),prop=rotor(4.97,d,viewer?0xdcb46e:0xffde49,quality,true)
  pivot.position.set(d*6.57,1.37,-.21)
  shell(pod,dusk,0,[[-1.79,0,.37,.37],[-1.29,0,.72,.74],[.83,0,.81,.78],[1.64,0,.53,.5]])
  shell(pod,yellow,0,[[-1.18,0,.77,.79],[-.57,0,.79,.8]])
  if(quality!=='low')for(let j=0;j<4;j++)box(pod,edge,d*.791,0,-.27+j*.235,.077,.72,.078,0,-.27)
  box(pod,edge,0,.74,-.03,.85,.095,1.39)
  for(let j=0;j<3;j++)box(pod,dusk,0,.8,-.37+.32*j,.72,.07,.138)
  box(pod,yellow,0,.69,.78,.72,.11,.21)
  rod(pod,edge,[0,0,1.54],[0,0,1.8],.5)
  rod(pod,rubber,[0,0,1.8],[0,0,1.83],.41)
  rod(pod,lemon,[0,0,1.83],[0,0,1.84],.17)
  rod(pod,body,[0,0,-1.66],[0,0,-2.13],.27)
  shell(pod,yellow,0,[[-2.54,0,.11,.11],[-2.21,0,.43,.43],[-2.04,0,.45,.45]])
  box(pod,solid(d<0?0xff4a31:0x56fede),d*.815,.095,.78,.114,.124,.26)
  hub.position.z=-2.045;hub.rotation.x=-PI/2
  hub.add(prop);pivot.add(batch(pod),hub)
  return {pivot,prop}
}

function transport(quality){
 const group=airPart(quality),frame=airPart(quality),pods=[]
 const body=paint(0x697885),edge=paint(0xb5c5c8),dusk=paint(0x263945),rubber=paint(0x101a22)
 const yellow=paint(0xffc81f),lemon=solid(0xffdc47),glass=canopy()
 // Wide cargo hold with a sloping tail ramp beneath a high T-tail.
 shell(frame,body,0,[[-7.12,-.47,.35,.35],[-6.63,-.33,1.12,.78],[-5.04,-.17,1.62,1.34],
  [-3,.01,1.79,1.65],[3.37,.01,1.79,1.65],[4.45,.23,1.53,1.43],[6.65,1.1,.56,.56],[7.61,1.23,.24,.32]])
 shell(frame,glass,0,[[-7.01,-.04,.85,.52],[-5.66,.36,1.58,.94],[-4.91,.58,1.68,.97],[-4.47,.62,1.66,.91]])
 shell(frame,dusk,0,[[-4.8,.54,1.71,1.057],[-4.52,.55,1.73,1.028]])
 rail(frame,dusk,[0,.49,-7.06],[0,1.34,-5.66],.097)
 rail(frame,dusk,[0,1.34,-5.66],[0,1.59,-4.91],.097)
 shell(frame,dusk,0,[[-5.93,-1.03,1.17,.23],[-3.02,-1.32,1.53,.38],[3.42,-1.32,1.53,.38],[4.64,-.94,1.24,.27]])
 shell(frame,yellow,0,[[2.61,.01,1.816,1.676],[3.27,.01,1.816,1.676]])
 shell(frame,dusk,0,[[2.28,.01,1.813,1.671],[2.47,.01,1.813,1.671]])
 shell(frame,dusk,0,[[-2.83,1.38,.92,.28],[-1.48,1.49,1.54,.52],[1.1,1.51,1.54,.49],[2.53,1.48,.86,.25]])
 // A framed cargo gate, inset steps and two rails visible under the T-tail.
 box(frame,dusk,0,-.39,5.46,2.18,.19,3.04,0,-.765)
 for(let j=0;j<5;j++)box(frame,body,0,-1.18+j*.395,4.89+j*.41,1.88,.09,.25,0,-.765)
 box(frame,lemon,0,-1.44,4.67,2.26,.093,.155,0,-.765)
 box(frame,dusk,0,1.06,7.3,.68,.46,.57)
 box(frame,yellow,0,1.06,7.59,.66,.22,.087)
 panel(frame,dusk,1,[[0,1.28,4.96],[0,3.22,7.31],[0,3.22,8.72],[0,.97,7.32]],.4,'x')
 panel(frame,yellow,1,[[0,2.53,6.41],[0,2.94,6.91],[0,2.94,8.59],[0,2.53,8.32]],.427,'x')
 rod(frame,edge,[0,-1.07,-5.23],[0,-2,-5.23],.134)
 rod(frame,rubber,[-.23,-2,-5.23],[.23,-2,-5.23],.417)
 for(const d of sides){
  rail(frame,dusk,[1.37*d,-.01,-6.17],[1.23*d,1.31,-5.12],.124)
  rail(frame,dusk,[1.23*d,1.31,-5.12],[.74*d,1.55,-4.92],.124)
  rail(frame,yellow,[.47*d,-.42,-7.02],[1.58*d,-.33,-5.34],.149)
  rail(frame,yellow,[1.58*d,-.33,-5.34],[1.77*d,-.08,-3.08],.149)
  box(frame,dusk,.72*d,-.58,-6.83,.411,.21,.38)
  box(frame,lemon,.72*d,-.58,-7.03,.31,.098,.065)
  for(let j=0;j<6;j++)box(frame,glass,d*1.759,.43,-2.85+j*.893,.075,.48,.54)
  box(frame,yellow,d*1.77,-.077,-.58,.055,.16,4.98)
  shell(frame,dusk,d*1.69,[[-2.48,-.91,.13,.24],[-1.69,-.99,.56,.51],[2.76,-.99,.56,.51],[3.9,-.83,.13,.18]])
  for(const z of [.63,1.54]){
   rod(frame,edge,[d*1.86,-1.37,z],[d*1.86,-1.98,z],.12)
   rod(frame,rubber,[d*1.71,-1.98,z],[d*2.13,-1.98,z],.435)
   rod(frame,edge,[d*2.12,-1.98,z],[d*2.16,-1.98,z],.248)
  }
  rail(frame,lemon,[1.13*d,-1.41,4.52],[1.13*d,.59,6.61],.104)
  box(frame,dusk,d*1.48,-.39,4.59,.36,.5,.12)
  box(frame,solid(0xff5737),d*1.48,-.32,4.68,.26,.13,.086)
  box(frame,lemon,d*1.48,-.49,4.68,.26,.07,.086)
  if(quality!=='low'){
   rail(frame,edge,[1.23*d,-1.44,4.53],[1.28*d,.23,6.26],.073)
   box(frame,edge,1.8*d,-.21,-1.7,.064,1.96,.076)
   box(frame,edge,1.8*d,-.21,1.19,.064,1.96,.076)
   box(frame,edge,1.8*d,.85,-.26,.064,.087,2.96)
   box(frame,dusk,1.82*d,-.29,-1.34,.071,.11,.47)
   box(frame,yellow,1.87*d,-.29,-1.34,.036,.064,.29)
   for(let i=0;i<4;i++)box(frame,edge,1.99*d,-.46,-1.92+.19*i,.078,.25,.095,0,.3)
  }
  if(quality==='high'){
   for(let j=0;j<7;j++)box(frame,yellow,d*(.16+j*.125),-1.432,4.73,.058,.126,.091,-.41)
   rod(frame,rubber,[1.27*d,-1.16,4.51],[1.27*d,-.24,5.52],.083)
   box(frame,lemon,d*1.77,.83,-2.83,.103,.071,.44)
  }
  panel(frame,body,d,[[0,3.19,6.86],[3.24,3.17,7.65],[3.16,3.16,8.7],[0,3.19,8.62]],.168)
  panel(frame,lemon,d,[[2.63,3.18,7.46],[3.25,3.17,7.64],[3.18,3.16,8.73],[2.63,3.19,8.72]],.185)
  box(frame,dusk,1.57*d,3.17,8.56,1.94,.191,.36)
  box(frame,lemon,1.49*d,3.18,8.75,1.45,.081,.054)
  panel(frame,body,d,[[.87,1.62,-1.97],[6.25,1.37,-1.37],[6.25,1.37,.82],[.87,1.62,1.56]],.42)
  panel(frame,yellow,d,[[4.49,1.45,-1.6],[5.31,1.42,-1.51],[5.31,1.42,.99],[4.49,1.45,1.11]],.46)
  panel(frame,dusk,d,[[1.73,1.57,.78],[4.35,1.45,.61],[4.35,1.45,1.18],[1.78,1.57,1.51]],.457)
  rail(frame,edge,[1.75*d,1.57,1.54],[4.39*d,1.45,1.19],.137)
  if(quality!=='low')for(const x of [2.11,3.52])box(frame,dusk,x*d,1.44,1.28,.18,.28,1.22,0,-.12)
  rod(frame,dusk,[d*5.67,1.37,-.21],[d*6.38,1.37,-.21],.61)
  const {pivot,prop}=tiltPod(quality,d)
  group.add(pivot)
  pods.push({pivot,prop,d})
 }
 const beacon=box(group,solid(0xff5b37),0,3.33,8,.16,.132,.23)
 group.add(batch(frame))
 return {group,animate(s){
  const tilt=T.MathUtils.clamp(s.vtolBlend??1,0,1)
  for(const {pivot,prop,d} of pods){
   pivot.rotation.x=tilt*PI*.5
   prop.rotation.y=d*s.time*31
  }
  beacon.visible=s.time%1.2<.19
 }}
}

export function makeAirframe(id,quality='auto'){
 if(id==='heavy')return heavy(quality)
 if(id==='jet')return jet(quality)
 if(id==='transport'){
  const model=transport(quality)
  model.group.scale.setScalar(1.5)
  return model
 }
 const {group,rotor,tail,beacon}=aircraft(quality)
 group.scale.setScalar(.76)
 return {group,animate(s){
  rotor.rotation.y=s.time*28;tail.rotation.x=s.time*41
  beacon.visible=s.time%1<.28
 }}
}
