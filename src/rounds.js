import * as T from 'three'
import models from '../assets/rounds213.json' with {type:'json'}
import {incomingModels as ai,playerModels as pilot} from './projectile-models.js'
import {enhanced} from './client212.js'

const round=new Map([[ai.drift,'stinger'],[ai.loft,'javelin'],[ai.drop,'at4'],
 [ai.float,'wire'],[pilot.wire,'wire'],[pilot.vehicle,'rocket']])
const cache=new Map()
export function roundGeometry(id){
 if(cache.has(id))return cache.get(id)
 const {xyz,indices}=models[id]
 const geo=new T.BufferGeometry()
 geo.setAttribute('position',new T.Float32BufferAttribute(xyz.map(n=>n/16384),3))
 geo.setIndex(indices)
 geo.computeVertexNormals()
 const color=new T.Color(),rgb=[]
 for(let i=0;i<xyz.length;i+=3){
  const d=-xyz[i+1]/16384
  color.setHex(d<.12?0x524f48:d>.89?0x505451:d>.67&&d<.8?0xcba447:
   id==='stinger'?0x84866c:id==='javelin'?0x687262:id==='at4'?0x8c815f:0xc2c9bc)
  rgb.push(color.r,color.g,color.b)
 }
 geo.setAttribute('color',new T.Float32BufferAttribute(rgb,3))
 cache.set(id,geo)
 return geo
}
// Display meshes are normalized nose-to-tail along local +Y.
// Keep physical travel, marker timing and collision entirely in the simulation.
export function roundFor(style,opt){
 if(!enhanced(opt)||opt.modelDetail!=='viewer')return null
 const id=round.get(style)
 return id?roundGeometry(id):null
}
