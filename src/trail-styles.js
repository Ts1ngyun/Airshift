import {roundFor,roundGeometry} from './rounds.js'
import * as T from 'three'
import {trails,enhanced} from './client212.js'
import {flightEffect,flightEffects,trailProfile} from './flight-fx.js'
import {vapourPool} from './vapour.js'
import {projectileGeometry,playerModels,incomingModels} from './projectile-models.js'
export {incomingModels}

// Head at y=0, tail at y=-1. Faceted light shapes remain readable when
// viewed along the line of travel. Their dimensions are purely decorative.
const outlines={
 pin:   [[0,0],[.09,1],[.32,.62],[1,0]],
 dart:  [[0,0],[.21,1],[.29,.35],[1,0]],
 bead:  [[0,0],[.1,.78],[.22,1],[.34,.65],[.41,.33],[1,0]],
 kite:  [[0,0],[.15,.33],[.32,1],[.36,.26],[1,0]],
 split: [[0,0],[.1,1],[.47,0],[.56,0],[.62,.66],[1,0]],
 steps: [[0,0],[.1,1],[.37,0],[.43,0],[.49,.76],[.68,0],[.75,0],[.8,.54],[1,0]],
}
const light=(shape,colour,radius,length,sides=6,flat=1)=>({shape,colour,radius,length,sides,flat})
export const groundLights={
 tank:light('pin',0xffdc90,.35,21,4),
 hauler:light('split',0xffac44,.33,15,6),
 lightTank:light('bead',0xff712a,.57,11,8),
 runner:light('steps',0xff8139,.44,9,5),
 aa:light('kite',0xffbe48,.55,14,4,.65)
}

export const playerStyles={
 ...playerModels,
 mg762:light('pin',0xffec9e,.18,10),
 cannon20:light('dart',0xffb054,.27,11,5),
 cannon25:light('split',0xffdd8a,.29,14),
 cannon30:light('bead',0xff9439,.36,12,7),
}
// Bake the hot centre, edge colour, and fading tip into one indexed mesh.
// Skip zero-width gaps between sections to keep split and stepped traces crisp.
export function styleGeometry(style){
 if(style.draw)return projectileGeometry(style)
 const {shape,colour,sides,flat}=style
 const points=[],tints=[],triangles=[]
 const edge=new T.Color(colour),white=new T.Color(0xfffdf7)
 const outline=outlines[shape]
 for(let i=0;i<outline.length;i++){
  const [progress,r]=outline[i]
  const tint=edge.clone().lerp(white,Math.max(0,1-4*progress))
  for(let k=0;k<sides;k++){
   const a=2*Math.PI*k/sides
   points.push(r*Math.cos(a),-progress,flat*r*Math.sin(a))
   tints.push(tint.r,tint.g,tint.b,1-progress**1.5)
   if(!i)continue
   const start=i*sides,here=start+k,next=start+(k+1)%sides
   if(outline[i-1][1])triangles.push(here-sides,next-sides,here)
   if(r)triangles.push(here,next-sides,next)
  }
 }
 const geometry=new T.BufferGeometry()
 geometry.setAttribute('position',new T.Float32BufferAttribute(points,3))
 geometry.setAttribute('color',new T.Float32BufferAttribute(tints,4))
 geometry.setIndex(triangles)
 return geometry
}

// Each item is one draw call. A slot can switch between a solid model
// and a tracer without holding on to its previous geometry or material.
export function projectilePool(scene){
 const shapes=new Map(),items=[],vapour=vapourPool(scene),effects=flightEffects(scene),sight=new T.Vector3()
 const matte=new T.MeshLambertMaterial({vertexColors:true})
 const metal=new T.MeshLambertMaterial({vertexColors:true,side:T.DoubleSide})
 const tracer=new T.MeshBasicMaterial({
  vertexColors:true,transparent:true,depthWrite:false,side:T.DoubleSide,forceSinglePass:true
 })
 const axis=new T.Vector3(0,1,0)
 let used=0
 return {
  paint(style,at,direction,distance,travel,cam,object,time,opt){
   if(!style||!(travel>0))return
   const detail=style.draw&&roundFor(style,opt)
   if(!detail&&!shapes.has(style))shapes.set(style,styleGeometry(style))
   const geometry=detail||shapes.get(style),material=detail?metal:style.draw?matte:tracer
   if(used===items.length){
    const model=new T.Mesh(geometry,material)
    scene.add(model);items.push(model)
   }
   const model=items[used++]
   model.visible=true;model.geometry=geometry;model.material=material
   model.position.copy(at)
   if(model.userData.round)model.userData.round.visible=false
   model.quaternion.setFromUnitVectors(axis,direction)
   if(style.draw){
    // Preserve the silhouette at a distance and keep it out of the origin
    // during the first few frames. This only affects the displayed size.
    const size=style.length*T.MathUtils.clamp(distance*.008,.38,4.1)
    // Only a very narrow end view needs help on a low resolution display.
    // Scale all three axes together and ease out before a close pass.
    const dot=cam?sight.subVectors(cam,at).normalize().dot(direction):0
    const face=T.MathUtils.smoothstep(dot,.95,1)*T.MathUtils.smoothstep(distance,30,210)
    // Preserve the two narrowest end views against dark rock at low detail.
    const narrow=style===incomingModels.drop||style===incomingModels.float
    const gain=narrow?.55+.72*T.MathUtils.smoothstep(distance,240,520):.55
    model.scale.setScalar(Math.min(size*(1+gain*face),travel))
    if(object&&cam&&Number.isFinite(time)){
     const kind=flightEffect(style)
     effects.paint(kind,model,cam,time,style===playerStyles.wire,style)
     if(kind!=='fire'){
      const jetShot=object.p?opt?.airframe==='jet':(object.source?.airframe??object.source?.kind)==='jet'
      const id=object.type===8?'jetRadar':object.type===9||object.p?.id==='airMissile'?'jetAir':object.p?.id
      const bounds=jetShot&&enhanced(opt)&&trails[id]
      const life=bounds?(bounds[0]+bounds[1])*.5:undefined
      vapour.paint(object,model,time,cam,kind==='smoke',bounds?null:trailProfile(style),life)
     }
    }
   }else{
    const width=style.radius*T.MathUtils.clamp(distance*.006,1,4)
    model.scale.set(width,Math.min(style.length,travel),width)
    if(distance<135&&enhanced(opt)&&opt.modelDetail==='viewer'&&(style===groundLights.tank||style===groundLights.lightTank)){
     const id=style===groundLights.tank?'shell':'howitzer'
     const body=roundGeometry(id)
     if(!model.userData.round){
      model.userData.round=new T.Mesh(body,metal)
      model.add(model.userData.round)
     }
     const nose=model.userData.round
     nose.visible=true;nose.geometry=body
     nose.scale.set(1/width,1/model.scale.y,1/width).multiplyScalar(Math.min(travel,.72))
    }
   }
   return model
  },
  finish(){
   vapour.finish();effects.finish()
   for(let i=used;i<items.length;i++)items[i].visible=false
   used=0
  }
 }
}
