import {MathUtils} from 'three'

export const region={x:1200,z:1500}
export const river=z=>-206+44*Math.sin(z*.006)+13*Math.sin(.013*z)
export const roadZ=[-645,-300,55,380,710]
export const roadX=[-392,0,280,533]
export const runway={x:876,z:-480,length:1260}
export const island={x:-480,z:-1176}
export const stalls=[[-252,105],[367,637],[435,-492],[900,118],[-500,-730],[155,-730],[-455,-136],[505,405],[-100,-492],[-87,104],[224,652],[248,166]]
export const glintSite=[-65,225]
// Each district rolls one glint. Keep the locations clear of road paths.
export const glintDistricts=[
 [glintSite,[-38,285],[-80,325]],
 [[-480,-312],[-380,-580],[-524,-290]],
 [[-480,731],[-540,729],[-512,696]],
 [[513,730],[473,696],[499,724]],
 [[396,-658],[110,-659],[318,-312]],
 [[942,-450],[961,-590],[991,-110]]
]
export const glintSites=glintDistricts.flat()
const smooth=(a,b,t)=>MathUtils.smoothstep(t,a,b)

// Each work yard is graded into the hillside. The same heights position
// structures, contact surfaces and the tree exclusion footprints.
export const depots=[
 [113,208,1,4],[-60,-116,-1,4],[407,-172,-1,85],[155,-511,-1,141],
 [-482,568,1,4],[404,559,1,4],[-474,-502,-1,4]
]
export const tanks=[[-331,0,4],[390,217,32],[-328,540,4],[166,-175,72]]
export const crossing={left:-730,right:246,z:-856,y:128,towers:[-488,78]}
export const conveyor={x:158,z0:-394,z1:-200,y0:149,y1:80}
export const yards=[
 ...depots.map(([x,z,d,y])=>[x,z-32*d,68,82,y]),
 ...tanks.map(([x,z,y])=>[x,z+16,40,28,y]),
 [crossing.left-22,crossing.z,34,27,crossing.y-1],
 [crossing.right+22,crossing.z,34,27,crossing.y-1]
]

// Broad, overlapping spurs form three irregular routes: the river cut,
// a western gorge and an elevated saddle west of the runway.
const spurs=[
 [-1180,-890,350,570,342],[-1110,340,260,705,304],[-953,1190,468,462,338],
 [-640,-403,249,610,281],[-722,346,298,468,273],[-487,930,300,384,227],
 [-353,-185,149,186,91],[-316,224,130,143,77],[-96,-523,128,184,96],
 [151,-580,181,307,184],[175,-149,126,197,121],[227,245,116,136,69],
 [431,-460,210,360,161],[427,-177,171,235,131],[420,525,184,247,92],
 [651,-593,191,627,299],[652,252,220,491,235],
 [396,-1162,432,550,363],[893,-1470,537,357,286],
 [955,996,651,591,337],[279,1171,293,451,256],
 [-90,581,95,214,53],[414,219,161,164,70]
]
const nearest=(roads,value)=>Math.min(...roads.map(p=>Math.abs(p-value)))
// Precompute each parking pad's short access cut to its closest street.
const access=stalls.map(([x,z])=>{
 const nx=nearest(roadX,x),nz=nearest(roadZ,z)
 const otherX=nx<nz?roadX.find(a=>Math.abs(a-x)===nx):x
 const otherZ=nx>=nz?roadZ.find(b=>Math.abs(b-z)===nz):z
 return [Math.min(x,otherX),Math.max(x,otherX),Math.min(z,otherZ),Math.max(z,otherZ)]
})
function elevation(x,z){
 const distance=Math.abs(x-river(z)),edge=Math.abs(z)
 const width=43+27*smooth(790,1170,edge)
 const bank=smooth(width,width+24,distance)
 const warp=19*Math.sin(.022*z+.011*x)+6*Math.sin(.051*x-.031*z)
 const bend=24*Math.sin(.012*x+.015*z)-9*Math.cos(.036*x+.033*z)
 let rise=0
 for(const [cx,cz,w,d,h] of spurs){
  const u=(x-cx+warp)/w,v=(z-cz+bend)/d
  if(Math.abs(u)>=1||Math.abs(v)>=1)continue
  const shape=Math.max(0,1-u*u-v*v)
  rise=Math.max(rise,h*shape*shape*(3-2*shape))
 }
 const noise=.51*Math.sin(.017*x-.022*z)+.31*Math.cos(.043*x+.031*z)+.18*Math.sin(.093*x-.035*z)
 rise*=1+.22*noise
 // Open the west gorge into two side passes and cut through the east rim.
 const west=Math.abs(x+878-95*Math.sin(z*.0044))
 rise*=.095+.905*smooth(21,178,west)
 if(x<-444)rise*=.13+.87*smooth(23,193,Math.abs(z-66-71*Math.sin(.013*x)))
 if(x>534)rise*=.18+.82*smooth(21,144,Math.abs(z+258+32*Math.sin(.011*x)))
 // Wind-eroded ledges, softened just enough to take forest and buildings.
 if(rise>0)rise=.58*rise+.42*(Math.floor(rise/44)+smooth(.31,.68,(rise%44)/44))*44
 rise*=smooth(width+52,width+107,distance)
 // Blend the perimeters of elevated pads before cutting the road channels.
 for(const [px,pz,w,d,y] of yards){
  const edge=Math.max(Math.abs(px-x)-w,Math.abs(pz-z)-d)
  if(edge<75)rise=MathUtils.lerp(y-4,rise,smooth(12,75,edge+noise*Math.max(0,edge-12)*.32))
 }
 const road=Math.min(Math.max(nearest(roadX,x),edge-775),Math.max(nearest(roadZ,z),Math.abs(x)-570))
 rise*=smooth(22,52,road)
 // The two paved approaches and the central longitudinal flight corridor
 // are intentionally broad enough to read at low altitude.
 rise*=smooth(0,86,Math.max(779-x,x-1128,Math.abs(z-runway.z)-700))
 rise*=smooth(24,71,Math.abs(x))
 // The grade at a parked vehicle continues to the closest access road.
 for(const [x0,x1,z0,z1] of access){
  const dx=Math.max(0,x0-x,x-x1),dz=Math.max(0,z0-z,z-z1)
  if(dx<71&&dz<71)rise*=smooth(25,71,Math.hypot(dx,dz))
 }
 // Cut a shallow trough under the conveyor, without displacing the
 // terminal pads. Clearance uses the same slope as the rendered truss.
 const {x:cx,z0,z1,y0,y1}=conveyor
 const trough=Math.max(Math.abs(x-cx),z0-z,z-z1)
 if(trough<55){
  const rail=MathUtils.lerp(y0,y1,MathUtils.clamp((z-z0)/(z1-z0),0,1))
  rise=Math.min(rise,rail-10+170*smooth(21,55,trough))
 }
 // A graded cutting on the high side of the north bridge keeps the
 // deck approaches free, even along the sloping lip of the eastern shelf.
 const {left,right,y,z:bridgeZ}=crossing
 const cut=Math.max(left-x,x-right,Math.abs(bridgeZ-z))
 rise=Math.min(rise,y-5+260*smooth(32,100,cut))
 let h=-3+bank*(7+rise)
 if(z<-800){
  const bay=((x+408)/450)**2+((z+1164)/266)**2
  h=-3+(h+3)*smooth(.82,1.48,bay)
  const radius=((x-island.x)/98)**2+((z-island.z)/72)**2
  h+=34*(1-smooth(.1,1,radius))
 }
 return h
}
// Sample the same two triangles as PlaneGeometry, including its diagonal.
// The extra four cells let the chase camera cross the playable boundary.
export const cell=12
export const terrainEdge={x:region.x+cell*4,z:region.z+cell*4}
const rows=terrainEdge.z/cell,cols=terrainEdge.x/cell
const samples=new Float32Array((cols*2+1)*(rows*2+1)).fill(NaN)
function height(i,j){
 const k=i+cols+(j+rows)*(cols*2+1)
 if(Number.isNaN(samples[k]))samples[k]=elevation(i*cell,j*cell)
 return samples[k]
}
export function ground(x,z){
 const u=x/cell,v=z/cell
 if(Math.abs(u)>cols||Math.abs(v)>rows)return elevation(x,z)
 const i=Math.min(cols-1,Math.floor(u)),j=Math.min(rows-1,Math.floor(v))
 const a=u-i,b=v-j
 if(a+b<=1){
  const h=height(i,j)
  return h+a*(height(i+1,j)-h)+b*(height(i,j+1)-h)
 }
 const h=height(i+1,j+1)
 return h+(1-a)*(height(i,j+1)-h)+(1-b)*(height(i+1,j)-h)
}
export function floorAt(x,z){
 if(Math.abs(x-river(z))<69&&roadZ.some(r=>Math.abs(z-r)<11))return 4.6
 return Math.max(0,ground(x,z))
}
