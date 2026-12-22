import {inflateRawSync} from 'node:zlib'

// Bake window light for the untextured cockpit using orthographic depth
// samples. Only the solid cabin casts shadows. No per-frame shadow maps.
export function windowLight({faces,count,data}){
 const raw=inflateRawSync(Buffer.from(data,'base64'))
 const index=new Uint16Array(raw.buffer,raw.byteOffset,faces*3)
 const pos=new Int16Array(raw.buffer,raw.byteOffset+index.byteLength,count*3)
 const normal=new Int8Array(raw.buffer,pos.byteOffset+count*10,count*3)
 const size=512,k=size/5
 const depth=new Float32Array(size*size)
 const arr=()=>new Float32Array(count)
 const x=arr(),y=arr(),z=arr(),light=arr(),weight=arr()
 const samples=64
 for(let pass=0;pass<samples;pass++){
  const a=pass*2.39996323,b=1-(pass+.5)*2/samples,t=Math.sqrt(1-b*b)
  const c=Math.cos(a),s=Math.sin(a)
  for(let i=0;i<count;i++){
   const u=pos[3*i]/2048,v=pos[3*i+1]/2048-.7,w=pos[3*i+2]/2048+.3
   const h=c*u+s*w
   x[i]=size*.5+k*(s*u-c*w)
   y[i]=size*.5+k*(t*v-b*h)
   z[i]=t*h+b*v
  }
  depth.fill(-10)
  for(let j=0;j<index.length;j+=3){
   const l=index[j],m=index[j+1],n=index[j+2]
   const u=x[l],v=y[l],u1=x[m]-u,v1=y[m]-v,u2=x[n]-u,v2=y[n]-v
   const area=u1*v2-u2*v1
   if(Math.abs(area)<.0001)continue
   const x0=Math.ceil(Math.min(u,x[m],x[n])),x1=Math.max(u,x[m],x[n])
   const y0=Math.ceil(Math.min(v,y[m],y[n])),y1=Math.max(v,y[m],y[n])
   for(let r=y0;r<=y1;r++)for(let col=x0;col<=x1;col++){
    const f=((col-u)*v2-(r-v)*u2)/area,g=((r-v)*u1-(col-u)*v1)/area
    if(f<0||g<0||f+g>1)continue
    const at=r*size+col
    depth[at]=Math.max(depth[at],z[l]*(1-f-g)+z[m]*f+z[n]*g)
   }
  }
  for(let i=0;i<count;i++){
   const dot=((normal[3*i]*c+normal[3*i+2]*s)*t+normal[3*i+1]*b)/127
   if(dot<=0)continue
   weight[i]+=dot
   const gap=depth[Math.round(y[i])*size+Math.round(x[i])]-z[i]
   if(gap<.012/Math.max(.18,dot))light[i]+=dot
  }
 }
 return Buffer.from(light.map((v,i)=>Math.round(68+187*Math.sqrt(v/Math.max(.01,weight[i]))))).toString('base64')
}
