// From the project directory run node qa/motion-reference.mjs or add --json.
// Public gameplay demonstration https://www.taptap.cn/moment/569884016820359104
// https://img2-tc.tapimg.com/moment/etag/ltEK-5qF-pvIBNKnwn55Ix3AmhK7.gif/_tap_ugc.gif
// Original samples are ../Airshift-v3/.work/sample2-{frame}.png. No images are
// loaded at runtime. Their GIF delay is 100 ms per frame, including frame 0.
import {pathToFileURL} from 'node:url'
import {PerspectiveCamera,Euler,Vector3} from 'three'
import {Flight,aim,defaults} from '../src/flight.js'

const width=720,height=405,hz=120,fps=10
// Pixel coordinates from the upper left, x rightward and y downward.
// [frame, left tailplane x/y, right tailplane x/y, sight cross x/y].
// Manually read the centre of two transverse sections about 44 px either
// side of the tailplane midpoint. Check their edges on the green channel.
// These are the same physical sides of the airframe even when inverted.
// The sight is the small + between the HUD brackets, NOT the fixed icon
// near the bottom. Its centre is rounded to the nearest screen pixel.
// Frame 20 has partial overlap on both the cross and one tailplane edge.
// Allow roughly 1–2 px picking uncertainty, a few degrees for that frame.
const samples=[
 [ 0,317,300,405,300,360,158],
 [ 5,363,312,435,261,338,164],
 [10,397,294,402,207,312,206],
 [15,406,306,339,249,303,265],
 [20,491,261,408,291,361,278],
 [25,444,175,426,262,412,220],
 [28,379,166,409,249,427,184]
]
// Separately read intermediate frames after tuning. These points were
// excluded from the original calibration. Same source, not a second flight.
const holdout=[
 [3,336,310,421,287,351,157],
 [7,382,304,431,230,326,177],
 [12,399,300,372,213,304,232],
 [17,437,303,352,278,319,282],
 // Horizontal surface from upper right to lower left, not the upright fin.
 [22,492,215,429,277,383,260],
 [27,406,166,419,254,423,197]
]
const bearing=(ax,ay,bx,by)=>(360+Math.atan2(ay-by,bx-ax)*180/Math.PI)%360
const diff=(a,b)=>(a-b+540)%360-180
const round=n=>Number(n.toFixed(2))

function rendered(s){
 const look=aim(s)
 const cam=new PerspectiveCamera(s.opt.fov,width/height,.35,5200)
 cam.position.copy(look.cam);cam.quaternion.copy(look.rot)
 cam.setViewOffset(cam.aspect,1,-look.offsetX,look.offset,cam.aspect,1)
 cam.updateMatrixWorld()
 const body=new Euler(s.pitch,-s.yaw,-s.bank,'YXZ')
 // Project two symmetric points on the heavy stabilizer in src/airframes.js
 // through the chase camera. Body bank alone includes the camera's roll.
 const endpoint=side=>{
  const p=new Vector3(side*2.2,.82,7.7).applyEuler(body).add(s.pos)
  p.y+=Math.sin(s.time*2.6)*.06
  p.project(cam)
  return [(1+p.x)*width/2,(1-p.y)*height/2]
 }
 // src/hud.js scales both deltas by height, including the horizontal one.
 return {
  angle:bearing(...endpoint(-1),...endpoint(1)),
  x:width/2+height*look.offsetX,
  y:height/2-height*look.offset
 }
}

export function compare(overrides={},check=false){
 const s=new Flight(0,1,0,{...defaults,...overrides,airframe:'heavy'})
 const input={key:k=>Number(k==='KeyQ'),dx:0,dy:0,pitch:0,yaw:0,roll:0,lift:0}
 let tick=0,angleSq=0,sightSq=0
 const rows=(check?holdout:samples).map(([frame,ax,ay,bx,by,x,y])=>{
  while(tick<frame*hz/fps){
   s.step(1/hz,input)
   tick++
  }
  if(s.crashes)throw Error('Aircraft reset before sample '+frame)
  const ref=bearing(ax,ay,bx,by),sim=rendered(s)
  const da=diff(sim.angle,ref),dx=sim.x-x,dy=sim.y-y
  angleSq+=da**2
  sightSq+=dx**2+dy**2
  return {
   frame,sec:frame/fps,refDeg:round(ref),simDeg:round(sim.angle),errorDeg:round(da),
   refX:x,refY:y,simX:round(sim.x),simY:round(sim.y),
   errorX:round(dx),errorY:round(dy),errorPx:round(Math.hypot(dx,dy))
  }
 })
 return {rows,rmseDeg:round(Math.sqrt(angleSq/rows.length)),rmsePx:round(Math.sqrt(sightSq/rows.length))}
}

if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
 const result=compare({},process.argv.includes('--holdout'))
 if(process.argv.includes('--json'))console.log(JSON.stringify(result,null,2))
 else{
  console.log('突击直升机  ·  720 × 405  ·  首帧起按住 Q  ·  120 Hz')
  console.log('画面左滚为正。偏差以网页读数减去样片读数，右、下为正。')
  console.table(result.rows)
  console.log('横滚角均方根误差',result.rmseDeg+'°','  准星位置均方根误差',result.rmsePx+' px')
  console.log('样片未显示准确按键起点和其他输入。此处仅比较侧倾观感与屏幕位置。')
 }
}
