// Additional reference for TestMotion's two historical Win64 control scripts.
// Compare physics-tick outputs to source JS, not to the divergent 0.1.0 binary.
import {Flight,defaults,presets,aim} from './src/flight.js'
import {Euler,Quaternion,Vector3} from 'three'
const toUE=v=>[-v.z,v.x,v.y]
process.stdout.write('loop,tick,px,py,pz,vx,vy,vz,nx,ny,nz,ux,uy,uz,ax,ay,az,dx,dy,dz,sx,sy\n')
for(const loop of [0,1]){
 const opt={...defaults,...presets.kiana,airframe:'jet',keyMouse:true,data210:true,data212:true,zoomMode:'hold',shake:false}
 const s=new Flight(0,1,0,opt)
 s.pos.set(0,627.5851806005,698);s.vel.set(0,0,-89)
 s.floor=()=>0;s.targets=[];s.armed=false;s.loadout=[];s.supplySites=[]
 for(let tick=0;tick<(loop?1050:960);tick++){
  const t=tick*(1/120),during=(lo,hi)=>lo<=t&&t<hi
  const pitch=loop?+during(.5,7.4):during(1.06,1.75)?.58:during(1.85,2.45)?-.64:0
  const roll=loop?0:during(.3,1.06)?.69:during(2.48,3.6)?-.69:0
  const look=!loop&&during(5.55,6.35)
  const held={ShiftLeft:loop?t<6.5:during(3.8,5.6),Rear:look,Balance:loop?t>7.5:t>6.42,Zoom:!loop&&during(3.76,4.96),
   ArrowDown:Math.max(0,pitch),ArrowUp:Math.max(0,-pitch),KeyE:Math.max(0,roll),KeyQ:Math.max(0,-roll)}
  if(loop?tick===250||tick===592:tick===139||tick===373)s.setPilot(!s.pilot)
  s.step(1/120,{key:key=>+(held[key]??0),roll:0,pitch:0,yaw:0,lift:0,dx:look?2.7:0,dy:look?-.68:0})
  if(s.death||s.grounded||s.returnHeading!=null)throw Error('history outside flight range')
  const a=aim(s),q=new Quaternion().setFromEuler(new Euler(s.pitch,-s.yaw,-s.bank,'YXZ'))
  const row=[loop,tick+1,...[s.pos,s.vel,new Vector3(0,0,-1).applyQuaternion(q),new Vector3(0,1,0).applyQuaternion(q),
                  a.cam,a.dir].flatMap(toUE),a.offsetX,a.offset]
  if(!row.every(Number.isFinite))throw Error('invalid history probe')
  process.stdout.write(row.join(',')+'\n')
 }
}
