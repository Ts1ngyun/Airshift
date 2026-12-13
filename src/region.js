import {MathUtils} from 'three'

export const region={x:1200,z:1500}
export const river=z=>-206+44*Math.sin(z*.006)+13*Math.sin(.013*z)
export const roadZ=[-645,-300,55,380,710]
export const roadX=[-392,0,280,533]
export const runway={x:876,z:-480,length:1260}
export const island={x:-480,z:-1176}
const smooth=(a,b,t)=>MathUtils.smoothstep(t,a,b)

function elevation(x,z){
 const distance=Math.abs(x-river(z)),edge=Math.abs(z)
 const width=43+27*smooth(790,1170,edge)
 const bank=smooth(width,width+24,distance)
 const slope=Math.max(0,Math.abs(x)-552,edge*.76-585)
 if(!slope)return -3+7*bank
 const n=.52+.21*Math.sin(x*.012+z*.018)+.19*Math.cos(x*.027-z*.008)+.08*Math.cos(x*.065+z*.04)
 let rise=Math.min(slope*.58,380)*n*smooth(0,95,slope)
 // Leave a broad pass along the valley and a level shelf for the east airfield.
 rise*=smooth(width+24,width+166,distance)
 rise*=1-.81*smooth(800,1270,edge)*(1-smooth(110,475,Math.abs(x)))
 rise*=smooth(0,146,Math.max(768-x,x-1128,Math.abs(z-runway.z)-708))
 let h=-3+bank*7+rise
 if(z<-800){
  // The north end of the river opens into a bay around a small rocky island.
  const bay=((x+408)/450)**2+((z+1164)/266)**2
  h=-3+(h+3)*smooth(.82,1.55,bay)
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
