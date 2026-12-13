// Public gameplay sample BV1PmyEBuE13 near 05:02. Coordinates are
// approximate, at 852x480. No media file or network request is required.
// Start after the motion begins: the key-down frame is not visible.
import {pathToFileURL} from 'node:url'
import {Euler,PerspectiveCamera,Vector3} from 'three'
import {Flight,aim,defaults,presets} from '../src/flight.js'

// Frame index in an 8 Hz sample starting at 04:58, left and right
// silhouette landmarks. Track the same side as the airframe turns over.
const points=[
 [31,382,297,467,264],
 [32,399,303,467,243],
 [33,410,306,456,227],
 [34,412,300,420,211],
 [35,411,300,390,213]
]
const observations=points.map(([frame,x1,y1,x2,y2])=>({
 time:(frame-points[0][0])/8,angle:Math.atan2(y1-y2,x2-x1)*180/Math.PI
}))
function times(opt){
 const s=new Flight(0,1,0,{...defaults,...opt,airframe:'scout',startHeight:260})
 const input={key:k=>Number(k==='KeyQ'),dx:0,dy:0,yaw:0,pitch:0,roll:0,lift:0}
 const camera=new PerspectiveCamera(s.opt.fov,852/480,.35,5200)
 const crossing=[]
 let prev=0
 for(let n=1;n<=360&&crossing.length<observations.length;n++){
  s.step(1/120,input)
  const view=aim(s)
  camera.position.copy(view.cam)
  camera.quaternion.copy(view.rot)
  camera.setViewOffset(camera.aspect,1,-view.offsetX,view.offset,camera.aspect,1)
  camera.updateMatrixWorld()
  // Project the two coloured tips of the scout's horizontal tail through
  // the actual chase camera. This includes both airframe and camera roll.
  const body=new Euler(s.pitch,-s.yaw,-s.bank,'YXZ')
  const tip=side=>{
   const v=new Vector3(1.84*side,.85,6.68).applyEuler(body).add(s.pos)
   v.y+=Math.sin(s.time*2.6)*.06
   return v.project(camera)
  }
  const v=tip(1).sub(tip(-1))
  const angle=Math.atan2(v.y,v.x*camera.aspect)*180/Math.PI
  const goal=observations[crossing.length].angle
  if(prev<goal&&angle>=goal)crossing.push((n-1+(goal-prev)/(angle-prev))/120)
  prev=angle
 }
 if(crossing.length!==observations.length)throw Error('Roll did not cross all sample angles')
 return crossing.map(t=>t-crossing[0])
}
export function compareScout(opt=presets.tutorial){
 const simulated=times(opt)
 return observations.map(({angle,time},i)=>({angle,video:time,sim:simulated[i]}))
}
if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
 const classic=compareScout(presets.classic),tuned=compareScout()
 console.log('小鸟 · 8 Hz 样本 · 从首个倾斜角度开始，比较投影方向的相对用时')
 console.table(tuned.map(({angle,video,sim},i)=>({
  '屏幕角度 °':angle.toFixed(1),'视频 s':video.toFixed(3),'经典 s':classic[i].sim.toFixed(3),'教学 s':sim.toFixed(3)
 })))
 console.log('画面读点和帧间隔均存在误差，不能由此推断按键延迟。')
}
