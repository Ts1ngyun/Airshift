// AIRSHIFT's coastal range uses the valley's scale and flight boundary.
// Coordinates are in game metres, with north along -Z. Roads are sampled
// once for the terrain grade, pavement texture, map and moving vehicles.
import {Vector3,CatmullRomCurve3,MathUtils} from 'three'
import {cell,terrainEdge,ground as valleyGround,floorAt as valleyFloor} from './region.js'

const {clamp,lerp}=MathUtils
const smooth=(a,b,x)=>MathUtils.smoothstep(x,a,b)
export const valleyField={id:'valley',name:'云脊峡谷',ground:valleyGround,floorAt:valleyFloor}
export const fieldFor=opt=>opt?.terrain==='coast'?coastField:valleyField
export const coastSites=[['北岬',-280,-1110],['南湾',-82,1110],['东部机场',897,-154],['西岸',-806,105]]
export const coastLabels=[
 ['A','临海前哨',-431,-193],['B','北部泵站',30,-348],['C1','车间',-108,-22],
 ['C2','主矿坑',39,5],['C3','装卸站',155,154],['D','南部岗哨',-203,327],
 ['E','东部罐区',492,-72],['F','输送站',483,351],['港','西岸码头',-754,594]
]
// Shared by the water shading, map tile and collision-aware scenery.
export const port={pier:-755,ship:-799,z:594,arm:-462,length:186}
export const summit={x:216,z:-865,h:315}
export const strip={x:949,z:-328,length:1032}
export const pads=[
 // x, z, half-width, half-depth, grade
 [-432,-193,58,49,36],[30,-348,64,43,86],[-108,-22,46,68,49],
 [40,-2,39,34,69],[153,148,54,56,48],[-203,327,53,46,42],
 [492,-72,68,62,80],[483,351,67,48,55],[261,33,38,144,53],
 [summit.x,summit.z,95,69,summit.h],[-402,558,70,53,27],
 [998,-328,121,531,12],[-364,-619,56,57,43],
 [0,55,22,17,41],[-37,-180,55,19,51],[271,575,38,40,51]
]
export const coastStalls=[
 [99,298,42],[-320,196,28],[-119,472,34],[397,311,53],[-525,-49,22],
 [821,-533,18],[-287,-421,47],[81,-254,61],[526,-419,119],[402,743,59],
 [-294,794,26],[638,61,76],[-488,-719,32],[769,640,55]
]
export const districts=[
 [[-54,279,38],[-43,340,36],[96,266,43]],
 [[-391,-123,31],[-273,-392,52],[-352,-505,46]],
 [[-328,516,31],[-432,414,32],[-248,561,38]],
 [[432,582,58],[370,487,49],[513,542,62]],
 [[131,-396,92],[404,-437,102],[342,-185,64]],
 [[820,-349,23],[837,-544,18],[685,4,72]]
]
// Sites belong to the same winding road network. Junction coordinates
// and elevations are shared so adjacent lanes never drift apart.
const courses=[
 [[-554,-773,18],[-513,-590,24],[-415,-471,36],[-377,-315,42],[-325,-204,40],[-379,-92,31],[-346,50,25],[-264,135,32],[-239,244,36],[-293,396,33],[-361,464,26],[-274,618,28],[-201,742,24],[-152,944,15]],
 [[-325,-204,40],[-214,-205,46],[-118,-169,49],[-37,-180,51],[75,-191,55],[168,-143,55],[196,-74,54],[191,25,49],[126,62,45],[0,55,41],[-82,94,37],[-179,72,34],[-194,-39,38],[-118,-169,49]],
 [[-264,135,32],[-179,72,34],[-82,94,37],[9,155,37],[79,236,40],[196,263,46],[289,273,48],[346,364,47],[279,461,49],[318,597,54],[375,790,60],[465,991,67]],
 [[-293,396,33],[-138,383,37],[-36,413,35],[70,375,38],[196,263,46]],
 [[-415,-471,36],[-229,-483,57],[-129,-433,71],[-31,-417,82],[111,-406,84],[188,-328,76],[168,-237,63],[75,-191,55]],
 [[-118,-169,49],[-140,-269,55],[-96,-332,71],[-31,-417,82]],
 [[111,-406,84],[200,-462,91],[356,-477,101],[394,-357,97],[335,-222,72],[346,-112,63],[366,21,56],[333,161,49],[289,273,48]],
 [[356,-477,101],[468,-569,128],[576,-550,123],[628,-407,103],[601,-221,87],[614,-103,82],[598,25,76],[537,145,63],[472,243,56],[346,364,47]],
 [[366,21,56],[470,57,64],[598,25,76],[725,-44,49],[825,-127,20],[900,-165,12]],
 [[-513,-590,24],[-381,-735,47],[-214,-686,82],[-111,-614,110],[-17,-653,135],[-62,-779,165],[-116,-836,184],[-128,-876,190],[-111,-908,196],[-21,-948,220],[97,-1002,242],[251,-1053,254],[408,-1034,274],[403,-932,293],[309,-864,314]],
 [[-239,244,36],[-91,241,40],[9,155,37]],
 [[614,-103,82],[713,-261,54],[752,-440,39],[860,-606,12],[908,-664,12]],
 [[472,243,56],[610,309,59],[721,436,56],[805,408,37],[883,296,20],[914,189,12]]
]
// Service lanes terminate on the aprons. Keep them out of the through
// routes for moving traffic, but share the grade with the map and mesh.
const lanes=[
 [[-325,-204,40],[-352,-201,40],[-380,-191,36],[-418,-188,36]],
 [[-31,-417,82],[-18,-392,85],[17,-377,86],[47,-375,86]],
 [[-118,-169,49],[-104,-133,49],[-107,-91,49],[-106,-66,49]],
 [[-179,72,34],[-151,52,39],[-136,27,49],[-101,12,49]],
 [[191,25,49],[168,64,48],[132,81,48],[108,112,48],[112,157,48]],
 [[-293,396,33],[-253,371,39],[-235,359,42],[-207,355,42]],
 [[614,-103,82],[584,-77,82],[551,-65,80],[520,-64,80]],
 [[346,364,47],[389,367,51],[425,353,55],[451,353,55]],
 [[366,21,56],[328,15,55],[298,21,53],[283,31,53]],
 [[-274,618,28],[-306,586,28],[-332,570,27],[-385,557,27]],
 [[-381,-735,47],[-362,-698,45],[-361,-656,43],[-377,-637,43]],
 [[279,461,49],[279,494,50],[264,546,51],[257,588,51]]
]
const bins=new Map(),bin=120
const key=(x,z)=>Math.floor(x/bin)+Math.floor(z/bin)*128
function buildRoad(path,id){
 const curve=new CatmullRomCurve3(path.map(([x,z,y])=>new Vector3(x,y,z)))
 const samples=curve.getSpacedPoints(Math.ceil(curve.getLength()/12))
 const width=id>=courses.length?8:id===9?11:id===3||id===10?12:15
 let length=0
 const distances=[0]
 for(let j=1;j<samples.length;j++){
  const a=samples[j-1],b=samples[j],x=b.x-a.x,z=b.z-a.z,span=Math.hypot(x,z)
  const seg={a,b,x,z,inv:1/(span*span),width,start:length,span,id}
  length+=span;distances.push(length)
  for(let i=Math.floor((Math.min(a.x,b.x)-61)/bin);i<=Math.floor((Math.max(a.x,b.x)+61)/bin);i++)
   for(let k=Math.floor((Math.min(a.z,b.z)-61)/bin);k<=Math.floor((Math.max(a.z,b.z)+61)/bin);k++){
    const idx=i+k*128
    if(!bins.has(idx))bins.set(idx,[])
    bins.get(idx).push(seg)
   }
 }
 return {samples,width,length,distances}
}
export const roads=courses.map(buildRoad)
export const streets=roads.concat(lanes.map((c,i)=>buildRoad(c,courses.length+i)))
export function roadAt(id,distance){
 const {samples,distances,length}=roads[id]
 const at=clamp(distance,0,length)
 let lo=0,hi=samples.length-1
 while(lo+1<hi){
  const mid=(lo+hi)>>1
  if(distances[mid]<=at)lo=mid;else hi=mid
 }
 const a=samples[lo],b=samples[hi],t=(at-distances[lo])/(distances[hi]-distances[lo])
 const x=lerp(a.x,b.x,t),z=lerp(a.z,b.z,t)
 return {x,z,y:coastFloor(x,z),angle:Math.atan2(b.x-a.x,b.z-a.z)}
}
export function roadSurface(x,z,limit=60){
 const bin=bins.get(key(x,z))
 if(!bin)return null
 let closest=limit*limit,found,at
 for(const seg of bin){
  const dx=x-seg.a.x,dz=z-seg.a.z
  const t=clamp((dx*seg.x+dz*seg.z)*seg.inv,0,1)
  const d=(dx-t*seg.x)**2+(dz-t*seg.z)**2
  if(d<closest){closest=d;at=t;found=seg}
 }
 if(!found)return null
 return {height:lerp(found.a.y,found.b.y,at),distance:Math.sqrt(closest),width:found.width,
    road:found.id,along:found.start+found.span*at}
}
function random(x,z){
 const n=Math.imul(x,747796405)^Math.imul(z,2891336453)
 const a=Math.imul(n^(n>>>16),2246822519)
 return ((a^(a>>>13))>>>0)/4294967296
}
export function noise2(x,z){
 const a=Math.floor(x),b=Math.floor(z),i=smooth(0,1,x-a),j=smooth(0,1,z-b)
 return lerp(lerp(random(a,b),random(a+1,b),i),lerp(random(a,b+1),random(a+1,b+1),i),j)
}
export const shoreX=z=>-584+50*Math.sin(z*.008)+34*Math.cos(z*.017)+
  55*(noise2(z*.042,-8)-.5)-153*smooth(270,684,-z)+215*smooth(730,1150,z)
const crags=[
 // Bluff centre, radii, crown height, extent of upper bench
 [216,-866,498,379,313,.37],[438,-826,284,330,221,.31],
 [505,-1063,394,292,214,.21],[-176,-1220,445,330,162,.42],
 [-459,-953,394,360,100,.28],[846,-1232,527,360,184,.25],
 [-283,-377,173,195,76,.31],[-291,-83,97,183,67,.26],
 [-72,-317,149,157,90,.26],[-84,-27,143,148,60,.44],
 [34,-4,112,153,84,.39],[-140,171,110,87,60,.19],
 [-361,277,161,206,51,.33],[-263,682,166,192,66,.3],
 [124,476,136,199,54,.21],[248,64,199,265,61,.48],
 [520,-364,231,247,129,.32],[495,-80,136,123,110,.52],
 [570,299,206,177,77,.29],[744,563,236,295,101,.26],
 [526,802,395,329,149,.4],[69,1055,305,354,107,.3],
 [695,1298,564,308,209,.3],[-230,1367,290,335,94,.2]
]
const outcrops=[[-792,208,75,49,21],[-889,449,55,91,30],[-738,-335,64,57,33],
 [-803,180,46,51,31],[-861,209,24,61,11],[-911,418,37,34,44],[-775,-311,34,55,18],
 [-928,525,38,73,11],[-692,-362,30,46,23],[-1041,-815,66,47,26],[-478,1150,34,73,51],
 [-922,-803,142,83,46],[-1053,-881,53,38,17],[-744,844,59,86,25],[-454,1123,82,163,47]]
const grading=[...pads,...coastStalls.map(([x,z,h])=>[x,z,10,10,h]),...districts.flat().map(([x,z,h])=>[x,z,4,4,h])]
function elevation(x,z){
 const sand=x-shoreX(z)
 const broad=noise2(x*.006,z*.006),mid=noise2(x*.017,z*.017),small=noise2(x*.059,z*.059)
 if(sand<-64){
  let water=-7
  for(const [cx,cz,w,d,h]of outcrops){
   const a=((x-cx)/w)**2+((z-cz)/d)**2
   if(a<2.2)water=Math.max(water,-7+(h+9+6*(mid-.5))*smooth(.15,.92,1.07-a+(mid-.5)*.61+(small-.47)*.36))
  }
  return water
 }
 const warp=42*(broad-.5)+15*(small-.5)
 const bend=49*(mid-.5)-17*(noise2(z*.027,x*.021)-.5)
 const base=10+26*broad+10*mid+5*small
 let height=base
 for(const [a,b,w,d,r,edge]of crags){
  const u=(x-a+warp)/w,v=(z-b+bend)/d
  if(Math.abs(u)>1.05||Math.abs(v)>1.05)continue
  const distance=Math.sqrt(u*u+v*v)
  const top=1-smooth(edge,edge+.18,distance)
  const rise=1-smooth(edge*.8,1.02,distance)
  const h=base+(.32*top+.68*rise)*(r-base)
  height=Math.max(height,h)
 }
 // Keep the top asymmetrical: two exposed spines west of the working
 // yard, a sunken notch below the pipes, and narrow ledges down to C.
 const high=(ax,az,w,d,v,ledge)=>{
  const u=Math.abs((x-ax+warp*.57)/w),q=Math.abs((z-az+bend*.65)/d)
  if(Math.max(u,q)>1.06)return
  const r=(u**3+q**3)**(1/3)
  const mix=1-smooth(ledge,1.03,r+.09*(small-.45))
  height=Math.max(height,lerp(base,v,mix))
 }
 high(74,-843,137,121,335,.75)
 high(115,-759,116,76,325,.68)
 high(-60,-907,92,83,242,.62)
 high(199,-699,80,54,296,.67)
 high(411,-749,115,119,246,.61)
 high(-297,-24,68,135,83,.68)
 high(-92,197,121,53,68,.67)
 high(-155,148,71,38,72,.51)
 high(33,-13,91,61,79,.62)
 high(-187,-318,75,81,91,.42)
 high(236,-318,56,130,89,.5)
 high(-307,674,90,67,61,.62)
 high(397,174,78,79,80,.47)
 high(596,471,122,51,94,.63)
 high(-453,-737,59,113,79,.49)
 high(-474,218,70,88,52,.59)
 const detail=(mid-.5)*13+(small-.5)*(5+smooth(45,170,height)*12)
 height+=detail
 // Banded rock faces and irregular ledges, with smoother travel on the valley floor.
 const layer=height/22
 height=lerp(height,22*(Math.floor(layer)+smooth(.37,.66,layer%1)),smooth(29,93,height)*.62)
 height=-6+smooth(-42,95,sand)*(height+6)
 const road=roadSurface(x,z)
 if(road)height=lerp(road.height,height,smooth(road.width*.5+11,59,road.distance))
 for(const [px,pz,w,d,h]of grading){
  const gap=Math.max(Math.abs(px-x)-w,Math.abs(pz-z)-d)
  if(gap>41)continue
  const fade=smooth(11,41,gap+smooth(8,31,gap)*(small-.5)*15)
  height=lerp(h,height,fade)
 }
 if(road)height=lerp(road.height,height,smooth(road.width*.5+7,road.width*.5+20,road.distance))
 // Regrade the painted runway after the approach lanes have been
 // blended, including the extra row of vertices used for interpolation.
 const apron=Math.max(Math.abs(x-strip.x)-35,Math.abs(z-strip.z)-strip.length*.5)
 if(apron<34)height=lerp(12,height,smooth(cell,34,apron))
 return height
}
const nx=terrainEdge.x/cell,nz=terrainEdge.z/cell
const grid=new Float32Array((nx*2+1)*(nz*2+1)).fill(NaN)
function point(i,j){
 const k=i+nx+(j+nz)*(nx*2+1)
 if(!Number.isFinite(grid[k]))grid[k]=elevation(i*cell,j*cell)
 return grid[k]
}
export function coastGround(x,z){
 const u=x/cell,v=z/cell
 if(Math.abs(u)>nx||Math.abs(v)>nz)return elevation(x,z)
 const i=Math.min(nx-1,Math.floor(u)),j=Math.min(nz-1,Math.floor(v))
 const a=u-i,b=v-j
 if(a+b<=1){
  const q=point(i,j)
  return q+a*(point(i+1,j)-q)+b*(point(i,j+1)-q)
 }
 const q=point(i+1,j+1)
 return q+(1-a)*(point(i,j+1)-q)+(1-b)*(point(i+1,j)-q)
}
export const coastFloor=(x,z)=>Math.max(0,coastGround(x,z))
export const coastField={id:'coast',name:'海崖矿区',ground:coastGround,floorAt:coastFloor,stalls:coastStalls,districts}
export const coastReserved=(x,z)=>grading.some(([a,b,w,d])=>Math.abs(a-x)<w+11&&Math.abs(b-z)<d+11)||!!roadSurface(x,z,16)
