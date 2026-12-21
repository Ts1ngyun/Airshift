import * as T from 'three'

// Original AIRSHIFT artwork. All coordinates are fractions of an illustration.
// Only the renderer reads these profiles. Local +Y points to the front.
const ink=0x1c2831,carbon=0x39454c,alloy=0x828d8e,ivory=0xe1e3d9,pearl=0xb9c7ca
const moss=0x686e51,ash=0x9ba2a1,blue=0x586e80
const pi=Math.PI,X=pi/4
const art=(shape,length,draw)=>({shape,length,draw})

export function projectileGeometry(style){
 const vertices=[],colors=[],indices=[],smooth=[]
 const tint=new T.Color(),sides=12
 function vertex(x,y,z,color){
  tint.setHex(color)
  colors.push(tint.r,tint.g,tint.b)
  vertices.push(x,y,z)
 }
 function face(coords,paint){
  const base=vertices.length/3
  for(const p of coords)vertex(...p,paint)
  for(let j=2;j<coords.length;j++)indices.push(base,base+j-1,base+j)
 }

 // Keep paint boundaries sharp but share normals around the curved surface.
 // The last two bands turn back in to give the rear view a recessed centre.
 function body(profile){
  function band(t,r,paint,slope){
   const start=vertices.length/3
   const norm=Math.hypot(1,slope)
   for(let i=0;i<sides;i++){
    const a=i*2*pi/sides,c=Math.cos(a),s=Math.sin(a)
    vertex(c*r,-t,s*r,paint)
    smooth.push(c/norm,slope/norm,s/norm)
   }
   return start
  }
  for(let i=1;i<profile.length;i++){
   const [t,r,paint]=profile[i-1],[u,b]=profile[i]
   const slope=(b-r)/(u-t)
   const start=band(t,r,paint,slope),end=band(u,b,paint,slope)
   for(let j=0;j<sides;j++){
    const k=(j+1)%sides
    indices.push(start+j,start+k,end+k,start+j,end+k,end+j)
   }
  }
  function disc([t,r,paint],front){
   const edge=Array.from({length:sides},(_,i)=>{
    const a=(front?-1:1)*i*2*pi/sides
    return [Math.cos(a)*r,-t,Math.sin(a)*r]
   })
   face(edge,paint)
  }
  disc(profile[0],true)
  const [t,r]=profile.at(-1)
  const ring=f=>Array.from({length:sides},(_,i)=>[r*f*Math.cos(i*pi/6),-t,r*f*Math.sin(i*pi/6)])
  const rim=ring(1),lip=ring(.71),centre=lip.map(([x,y,z])=>[x*.84,y+.012,z*.84])
  for(let i=0;i<sides;i++){
   const j=(i+1)%sides
   face([rim[i],rim[j],lip[j],lip[i]],alloy)
   face([lip[i],lip[j],centre[j],centre[i]],carbon)
  }
  face(centre,0x10181d)
 }

 // The blades are thin wedges. Each has two faces and a contrasting bevel.
 function vanes(count,phase,root,outline,paint,trim=alloy,width=.008){
  const [a,b,r,c,d]=outline
  for(let i=0;i<count;i++){
   const angle=phase+i*2*pi/count,x=Math.cos(angle),z=Math.sin(angle)
   const point=(t,h,w)=>[x*h-z*w,-t,z*h+x*w]
   const side=w=>[point(a,root,w),point(b,r,w*.58),point(c,r,w*.58),point(d,root,w)]
   const left=side(-width),right=side(width)
   face(left,paint);face([...right].reverse(),paint)
   for(let j=0;j<4;j++){
    const k=(j+1)%4
    face([right[j],right[k],left[k],left[j]],j===0?trim:j===1?carbon:alloy)
   }
  }
 }
 style.draw(body,vanes)
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.Float32BufferAttribute(vertices,3))
 g.setAttribute('color',new T.Float32BufferAttribute(colors,3))
 g.setIndex(indices)
 g.computeVertexNormals()
 g.attributes.normal.array.set(smooth)
 g.scale(.74,1,.74)
 g.computeBoundingSphere()
 return g
}

// Each profile starts at the front. The third column colours the section
// ending at the next row. Narrow paint marks keep most of the surface neutral.
export const incomingModels={
 drift:art('tern',4.15,(body,vanes)=>{
  body([[0,.012,ink],[.018,.026,carbon],[.052,.035,ivory],[.094,.039,moss],
   [.16,.039,0xd6a340],[.18,.039,carbon],[.245,.04,moss],[.72,.04,ivory],
   [.746,.04,carbon],[.77,.04,moss],[.93,.04,carbon],[.971,.04,alloy],[1,.032]])
  vanes(3,pi/2,.033,[.70,.88,.177,.974,.949],carbon,ink,.011)
  vanes(3,pi/2,.032,[.193,.257,.075,.277,.285],ash,ivory,.005)
 }),
 rush:art('swift',4.24,(body,vanes)=>{
  body([[0,.008,ink],[.052,.029,carbon],[.125,.048,pearl],[.166,.054,0xac4733],
   [.182,.054,ivory],[.208,.054,0xac4733],[.226,.054,ash],[.335,.054,carbon],
   [.41,.039,moss],[.79,.039,ash],[.812,.039,carbon],[.961,.039,ink],[1,.034]])
  vanes(4,X,.033,[.727,.85,.153,.991,.94],moss,carbon,.0095)
 }),
 pair:art('kestrel',4.1,(body,vanes)=>{
  body([[0,.007,carbon],[.032,.017,pearl],[.105,.036,ivory],[.188,.045,ink],
   [.21,.045,0xad4b37],[.244,.045,ivory],[.42,.045,alloy],[.43,.045,pearl],
   [.702,.045,carbon],[.724,.045,ivory],[.895,.045,carbon],[.966,.045,ash],[1,.034]])
  vanes(4,0,.036,[.34,.57,.151,.62,.675],ash,ink)
  vanes(4,0,.033,[.772,.883,.204,.947,.96],carbon,ink)
 }),
 loft:art('osprey',3.95,(body,vanes)=>{
  body([[0,.024,ink],[.016,.042,carbon],[.046,.056,ash],[.069,.06,moss],
   [.17,.06,0xd0a344],[.2,.06,carbon],[.24,.06,moss],[.55,.06,ivory],
   [.565,.06,moss],[.808,.06,carbon],[.856,.054,moss],[.95,.054,alloy],[1,.04]])
  vanes(6,0,.05,[.364,.49,.153,.581,.665],carbon,alloy,.0075)
  vanes(4,X,.043,[.854,.899,.128,.975,.953],moss,ash)
 }),
 low:art('glider',4.45,(body,vanes)=>{
  body([[0,.009,ink],[.095,.032,carbon],[.19,.047,ivory],[.258,.051,blue],
   [.293,.051,0x539b98],[.316,.051,pearl],[.445,.051,alloy],[.461,.051,pearl],
   [.744,.051,carbon],[.78,.051,blue],[.937,.051,carbon],[1,.042]])
  vanes(2,0,.041,[.323,.7,.246,.756,.748],blue,ink)
  vanes(2,pi/2,.041,[.474,.711,.125,.772,.751],ash,carbon)
  vanes(4,X,.036,[.792,.889,.14,.975,.944],carbon,ash)
 }),
 drop:art('reed',3.83,(body,vanes)=>{
  body([[0,.013,carbon],[.07,.041,moss],[.139,.054,moss],[.252,.054,0xc5bc80],
   [.279,.054,carbon],[.3,.054,moss],[.43,.053,ash],[.53,.033,moss],
   [.728,.033,carbon],[.752,.033,moss],[.953,.033,alloy],[1,.029]])
  vanes(5,-pi/2,.028,[.748,.835,.142,.938,.958],ash,ink,.008)
 }),
 float:art('iris',4.05,(body,vanes)=>{
  body([[0,.025,carbon],[.041,.046,ash],[.084,.05,ivory],[.17,.05,carbon],
   [.19,.05,0x786478],[.228,.05,pearl],[.334,.05,ink],[.348,.05,ash],
   [.724,.05,ivory],[.756,.05,carbon],[.941,.05,ink],[1,.041]])
  vanes(4,X,.042,[.368,.457,.199,.522,.588],carbon,pearl,.009)
  vanes(4,0,.038,[.79,.881,.116,.942,.953],pearl,alloy)
 }),
 banked:art('gannet',4.45,(body,vanes)=>{
  body([[0,.006,ivory],[.088,.024,pearl],[.198,.04,carbon],[.226,.042,blue],
   [.252,.042,pearl],[.287,.042,0x3b6182],[.325,.042,ivory],[.555,.042,alloy],
   [.57,.042,pearl],[.792,.042,blue],[.91,.042,alloy],[.965,.042,carbon],[1,.035]])
  vanes(4,0,.034,[.309,.536,.109,.61,.721],ash,ivory,.006)
  vanes(4,X,.035,[.706,.904,.183,.985,.932],blue,ink)
 }),
 chase:art('alpine',4.35,(body,vanes)=>{
  body([[0,.009,ink],[.026,.022,carbon],[.078,.032,ink],[.114,.037,ash],
   [.183,.037,ivory],[.286,.037,0xd19739],[.31,.037,ink],[.33,.037,ivory],
   [.68,.037,ash],[.716,.037,pearl],[.887,.037,carbon],[.964,.037,alloy],[1,.03]])
  vanes(4,X,.029,[.123,.212,.125,.24,.248],carbon,ash,.007)
  vanes(4,0,.03,[.692,.873,.185,.981,.935],pearl,carbon,.009)
 })
}

export const playerModels={
 infantry:art('siskin',2.75,(body,vanes)=>{
  body([[0,.014,ash],[.065,.048,moss],[.142,.057,moss],[.264,.057,0xc38540],
   [.301,.057,moss],[.362,.057,ink],[.421,.045,ash],[.81,.045,carbon],[.961,.045,ink],[1,.037]])
  vanes(4,X,.038,[.797,.902,.124,.986,.969],moss,alloy)
 }),
 vehicle:art('dunlin',3.05,(body,vanes)=>{
  body([[0,.012,carbon],[.071,.037,moss],[.18,.063,0xd2ad61],[.208,.063,carbon],
   [.241,.063,moss],[.37,.063,ash],[.451,.042,carbon],[.507,.042,pearl],
   [.763,.042,alloy],[.795,.042,carbon],[.963,.042,ink],[1,.034]])
  vanes(3,-pi/2,.036,[.691,.869,.149,.956,.957],ash,ivory)
 }),
 rocket70:art('skimmer',3.2,(body,vanes)=>{
  body([[0,.009,ink],[.1,.031,carbon],[.182,.042,ivory],[.224,.042,0xb15942],
   [.25,.042,ash],[.39,.042,alloy],[.414,.042,ivory],[.85,.042,ash],[.96,.042,ink],[1,.035]])
  vanes(5,pi/2,.035,[.819,.917,.126,.989,.956],alloy,carbon,.006)
 }),
 wire:art('wren',3.57,(body,vanes)=>{
  body([[0,.019,carbon],[.04,.038,alloy],[.089,.05,moss],[.189,.05,ash],
   [.22,.05,carbon],[.249,.05,moss],[.538,.05,0xb7b08a],[.582,.05,moss],
   [.75,.05,carbon],[.86,.05,ash],[.965,.05,ink],[1,.041]])
  vanes(4,0,.039,[.436,.514,.172,.605,.654],carbon,ash)
  vanes(4,X,.04,[.758,.896,.12,.982,.938],moss,alloy)
 }),
 ground:art('owl',3.78,(body,vanes)=>{
  body([[0,.021,ink],[.032,.044,carbon],[.084,.055,ash],[.126,.057,moss],
   [.29,.057,0xcba35c],[.321,.057,carbon],[.362,.057,moss],[.681,.057,alloy],
   [.703,.057,moss],[.861,.057,ink],[.95,.057,alloy],[1,.044]])
  vanes(4,X,.049,[.333,.52,.12,.588,.573],moss,carbon)
  vanes(4,X,.048,[.752,.863,.192,.964,.946],carbon,ash)
 }),
 airMissile:art('lark',3.96,(body,vanes)=>{
  body([[0,.009,carbon],[.056,.023,ash],[.158,.036,ivory],[.211,.036,carbon],
   [.241,.036,0xb79453],[.265,.036,ivory],[.647,.036,alloy],[.66,.036,pearl],
   [.805,.036,ash],[.939,.036,carbon],[1,.029]])
  vanes(4,0,.027,[.165,.242,.103,.265,.263],carbon,ash,.006)
  vanes(4,X,.029,[.68,.875,.154,.983,.935],ash,carbon)
 }),
 jetRadar:art('merlin',4.2,(body,vanes)=>{
  body([[0,.007,ivory],[.073,.026,pearl],[.181,.041,carbon],[.207,.043,blue],
   [.249,.043,alloy],[.266,.043,pearl],[.55,.043,ash],[.571,.043,ivory],
   [.782,.043,carbon],[.811,.043,blue],[.956,.043,carbon],[1,.034]])
  vanes(4,X,.035,[.321,.522,.134,.596,.661],ash,ivory)
  vanes(4,0,.034,[.76,.906,.161,.978,.945],blue,alloy)
 })
}
