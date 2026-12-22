import * as T from 'three'
import {instanceFor,modelRevision} from './local-model.js'
import {makeAirframe} from './airframes.js'

export function showroom(host,lobby,opt){
 const canvas=host.querySelector('canvas')
 let renderer
 try{
  renderer=new T.WebGLRenderer({canvas,alpha:true,antialias:true,powerPreference:'low-power'})
 }catch{
  host.hidden=true
  lobby.classList.add('flatHangar')
  return ()=>{}
 }
 const scene=new T.Scene(),camera=new T.PerspectiveCamera(28,1,.1,260)
 const deck=new T.Group()
 scene.add(deck,new T.HemisphereLight(0xd7f4ff,0xc5bfb5,2.85))
 for(const [color,power,x,y,z] of [[0xffe5bb,4.3,-3,5,-4],[0xccecff,3.7,3,1,4],[0xc9e3ff,1.25,5,3,-5]]){
  const light=new T.DirectionalLight(color,power)
  light.position.set(x,y,z);scene.add(light)
 }
 const fleet=new Map()
 let model,last=0,id='',angle=-.87,pitch=.17,zoom=1,drag,dirty=true,w=0,h=0
 const size=new T.Vector3()
 function home(){
  angle=opt.airframe==='jet'?-.89:-.91
  pitch=opt.airframe==='jet'?-.32:-.14;zoom=1;dirty=true
 }
 function refresh(){
  const frame=opt.airframe,revision=frame+opt.modelDetail+opt.data210+opt.data212+modelRevision()
  if(revision===id)return
  id=revision
  if(model)deck.remove(model.group)
  if(!fleet.has(id)){
   const a=instanceFor(frame,opt)??makeAirframe(frame,opt.modelDetail==='low'?'low':'high')
   const box=new T.Box3().setFromObject(a.group),centre=box.getCenter(new T.Vector3())
   box.getSize(size)
   a.group.position.sub(centre)
   a.span=Math.max(size.x,size.z)
   a.height=size.y
   fleet.set(id,a)
  }
  model=fleet.get(id);deck.add(model.group);home()
 }
 const reduced=matchMedia('(prefers-reduced-motion: reduce)')
 function draw(now){
  requestAnimationFrame(draw)
  if(lobby.hidden||document.hidden||!model||(!dirty&&now-last<(drag?15:50)))return
  if(!dirty&&document.querySelector('dialog[open]'))return
  if(!canvas.clientWidth||!canvas.clientHeight)return
  if(w!==canvas.clientWidth||h!==canvas.clientHeight){
   w=canvas.clientWidth;h=canvas.clientHeight
   renderer.setPixelRatio(Math.min(1.55,devicePixelRatio));renderer.setSize(w,h,false)
   camera.aspect=w/h;camera.updateProjectionMatrix()
  }
  last=now;dirty=false
  const t=reduced.matches?0:now*.001,frame=opt.airframe
  const length=model.span,viewHeight=Math.max(length/Math.min(2.05,camera.aspect*.86),model.height*1.4)
  camera.position.set(0,0,viewHeight*.5/Math.tan(camera.fov*Math.PI/360)*zoom)
  deck.rotation.set(pitch,Math.PI+angle+.055*Math.sin(t*.38),-.07+.026*Math.cos(.62*t),'YXZ')
  deck.position.y=length*(.011*Math.sin(t*1.25)-.025)
  model.animate({time:t*.23,throttle:.31,vtolBlend:frame==='jet'?0:1,boost:false})
  renderer.render(scene,camera)
 }
 canvas.onpointerdown=e=>{canvas.setPointerCapture(e.pointerId);drag=[e.clientX,e.clientY]}
 canvas.onpointermove=e=>{
  if(!drag)return
  angle+=(e.clientX-drag[0])*.009;pitch=T.MathUtils.clamp(pitch+(e.clientY-drag[1])*.007,-1.18,1.18)
  drag=[e.clientX,e.clientY];dirty=true
 }
 canvas.onlostpointercapture=()=>drag=null
 canvas.onwheel=e=>{e.preventDefault();zoom=T.MathUtils.clamp(zoom*Math.exp(.001*e.deltaY),.6,1.8);dirty=true}
 canvas.ondblclick=home
 host.querySelector('button').onclick=home
 window.addEventListener('airshift:model',refresh)
 requestAnimationFrame(draw)
 return refresh
}
