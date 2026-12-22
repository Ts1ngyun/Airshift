import {repaint} from './paintwork.js'
import {instanceFor,modelRevision} from './local-model.js'
import {modelQuality} from './units.js'
import {makeAirframe} from './airframes.js'
import {airPart,batch,box,hull,paint,rail,rod,solid} from './models.js'

// All props face -Z. The label anchor stays four units above the ground.
const charcoal=paint(0x152433),steel=paint(0x536877),glass=paint(0x0b384d,48)
const chalk=paint(0xf4f2d9),red=paint(0xe5363f),coral=solid(0xff4547)
const rubber=paint(0x101923),alloy=paint(0xa4bcc4)
const sides=[-1,1]

// Four axles and a high-contrast roof sign, readable from above the cab.
function carrier(quality){
 const m=airPart(quality)
 box(m,charcoal,0,-2.74,0,3.85,1.09,8.53)
 hull(m,steel,[
  [-4.58,-2.29,1.7,.32],[-3.6,-2.05,2.08,.67],
  [3.54,-2.05,2.08,.67],[4.34,-2.2,1.89,.44]
 ],0,.46)
 hull(m,glass,[
  [-3.97,-1.69,1.51,.24],[-3.13,-1.26,1.76,.69],
  [-2.11,-1.26,1.77,.69],[-1.46,-1.65,1.49,.36]
 ],0,.56)
 box(m,chalk,0,-.55,-2.66,3.22,.18,1.32)
 box(m,red,0,-.44,-2.66,1.16,.08,1.34)
 box(m,charcoal,0,-1.08,3.29,3.78,.78,1.45)
 box(m,red,0,-.67,3.32,3.82,.18,1.46)
 hull(m,charcoal,[[-1.54,-1.06,1.61,.51],[-.98,-.84,2,.78],[2.63,-.84,2,.78],[3,-1.13,1.7,.47]],0,.31)
 box(m,red,0,-.14,.82,3.95,.16,3.45)
 for(const d of sides){
  // Two block A's, baked into the mesh with the rest of the paint.
  const cx=d*.92
  for(const k of sides){
   box(m,chalk,cx+k*.34,-.03,.82,.36,.06,2.6).rotation.y=-k*.45/1.7
  }
  box(m,chalk,cx,-.03,.54,.85,.06,.37)
  box(m,red,d*2.15,-1.76,.08,1.04,.44,7.94)
  box(m,chalk,d*2.16,-1.52,.24,1.07,.12,1.05)
  for(const z of [-3.12,-1.05,1.05,3.12]){
   const wheel=(mat,from,to,r)=>rod(m,mat,[d*from,-3.08,z],[d*to,-3.08,z],r).rotateY(Math.PI/2)
   wheel(rubber,1.65,2.6,.92)
   wheel(steel,2.57,2.64,.59)
   if(quality!=='low')wheel(red,2.63,2.68,.34)
   if(quality==='high'){
    wheel(alloy,2.67,2.71,.17)
    for(let i=0;i<6;i++){
     const a=i*Math.PI/3
     box(m,alloy,d*2.65,-3.08+.45*Math.cos(a),z+.45*Math.sin(a),.06,.14,.095,0,a)
    }
   }
  }
  box(m,chalk,d*1.22,-2.23,-4.58,.72,.18,.115)
  box(m,coral,d*1.31,-2.18,4.36,.55,.21,.09)
  if(quality!=='low'){
   rail(m,steel,[d*.77,-1.42,-4],[d*.77,-.55,-3.24],.087)
   for(let j=0;j<4;j++)box(m,charcoal,d*1.14,-.55,2.99+j*.26,.97,.075,.14)
   box(m,chalk,d*2.01,-.9,.82,.095,.33,2.59)
  }
  if(quality==='high'){
   for(const z of [-3.1,-2.51])rail(m,steel,[d*1.77,-1.69,z],[d*1.57,-.55,z],.085)
   for(const z of [-2,0,2])box(m,alloy,d*2.48,-1.37,z,.13,.27,.14)
   rail(m,alloy,[d*2.48,-1.25,-2.2],[d*2.48,-1.25,2.2],.092)
   box(m,coral,d*2.5,-1.71,-3.93,.19,.18,.16)
   for(let j=0;j<6;j++)box(m,charcoal,d*(.13+j*.11),-2.21,-4.59,.057,.42,.1)
  }
 }
 return batch(m)
}

// Two-metre practice mannequin. Work upwards from the soles before moving
// the assembled parts into the same anchor space as the vehicle.
function mannequin(quality,kind){
 const m=airPart(quality)
 box(m,steel,0,1.01,0,.43,.22,.29)
 box(m,charcoal,0,1.12,0,.46,.105,.32)
 box(m,red,0,1.395,0,.475,.46,.32)
 box(m,chalk,0,1.265,0,.485,.077,.33)
 rod(m,charcoal,[0,1.6,0],[0,1.75,0],.102)
 rod(m,chalk,[0,1.69,0],[0,1.93,0],.16)
 rod(m,red,[0,1.91,0],[0,1.99,0],.186)
 box(m,chalk,0,1.993,0,.072,.014,.31)
 box(m,glass,0,1.823,-.114,.292,.129,.139)
 for(const d of sides){
  const foot=d*.19,step=d*.063
  box(m,rubber,foot,.081,step-.051,.204,.162,.327)
  rail(m,steel,[foot,.121,step],[d*.162,.565,step-.033],.16,.18)
  rail(m,charcoal,[d*.162,.526,step-.033],[d*.105,.983,0],.191,.21)
  box(m,red,d*.162,.547,step-.098,.177,.172,.107)
  rail(m,steel,[d*.285,1.516,0],[d*.375,1.218,-.021],.164,.162)
  rail(m,charcoal,[d*.375,1.24,-.021],[d*.35,1,-.121],.132,.14)
  box(m,rubber,d*.35,.967,-.128,.141,.152,.162)
  box(m,red,d*.288,1.546,0,.178,.164,.267,d*-.18)
  if(quality!=='low'){
   box(m,chalk,d*.288,1.556,0,.067,.17,.272,d*-.18)
   box(m,alloy,d*.154,1.816,.012,.049,.137,.115)
   box(m,chalk,foot,.216,step,.177,.05,.188)
   box(m,steel,d*.162,.548,step-.159,.128,.094,.029)
   box(m,chalk,d*.057,1.452,-.164,.056,.198,.015,d*.62)
  }
  if(quality==='high'){
   box(m,alloy,foot,.111,step-.202,.172,.06,.047)
   box(m,red,d*.357,1.063,-.101,.155,.063,.155,0,-.39)
   box(m,charcoal,d*.146,1.496,.172,.049,.262,.038,d*.12)
   box(m,kind==='laser'?glass:coral,d*.078,1.83,-.186,.058,.018,.011)
  }
 }
 if(quality==='high'){
  box(m,alloy,0,1.122,-.164,.129,.084,.025)
  box(m,steel,0,1.416,.19,.205,.269,.09)
  box(m,chalk,0,1.414,.236,.168,.035,.013)
 }
 for(const part of m.children)part.position.y-=4
 return batch(m)
}

function makeSource(kind,quality){
 if(kind==='jet'||kind==='heavy')return makeAirframe(kind,quality)
 return {group:kind==='aa'?carrier(quality):mannequin(quality,kind)}
}

// Model instances are local to this layer. Sharing a player or duel model
// here would move it whenever an overlapping wave used the same airframe.
export class SourceModels{
 constructor(scene){
  this.scene=scene
  this.pools=new Map()
  this.seen=new Set()
 }
 reset(){
  this.seen.clear()
  for(const pool of this.pools.values()){
   for(let i=0;i<pool.used;i++)pool.items[i].group.visible=false
   pool.used=0
  }
 }
 draw(s){
  this.reset()
  const quality=modelQuality(s.opt)
  if(this.revision!==modelRevision()){
   for(const [key,pool] of this.pools)if(key.startsWith('local:')){
    for(const m of pool.items)m.group.removeFromParent()
    this.pools.delete(key)
   }
   this.revision=modelRevision()
  }
  const actors=[...s.groundUnits||[],...s.footmen||[],...s.airPatrol||[]]
  for(const {source} of s.threats)if(source&&(!source.leaveAt||source.leaveAt>s.time))actors.push(source)
  for(const source of actors){
   if(source.respawn>0||source.kind==='rival'||this.seen.has(source))continue
   this.seen.add(source)
   const {kind,pos,yaw=0,pitch=0,bank=0}=source
   const key=(['local','viewer'].includes(s.opt.modelDetail)?s.opt.modelDetail+':':'')+kind+':'+quality+':'+!!s.opt.data210+':'+!!s.opt.data212
   if(!this.pools.has(key))this.pools.set(key,{used:0,items:[]})
   const pool=this.pools.get(key)
   if(pool.used===pool.items.length){
    const model=instanceFor(kind,s.opt)??makeSource(kind,quality)
    this.scene.add(model.group)
    pool.items.push(model)
   }
   const model=pool.items[pool.used++]
   repaint(model.group,kind,s.opt.groundSkin)
   model.group.visible=true
   model.group.position.copy(pos)
   if(kind==='laser')model.group.position.y+=2.45
   model.group.rotation.set(pitch,-yaw,-bank,'YXZ')
   model.animate?.({time:s.time,throttle:.62,vtolBlend:kind==='jet'?0:1})
  }
 }
}
