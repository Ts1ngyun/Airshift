// Static lesson board. Only the selected step changes the highlighted
// segment. Timestamps and attitudes come from the fixed-step rehearsal.
export const project=(v,scene)=>scene==='top'?[v.x,v.z]:scene==='front'?[v.x,-v.y]:
 scene==='oblique'?[v.x*.84-v.z*.54,(v.x*.54+v.z*.84)*.42-v.y*.91]:[-v.z,-v.y]
export function drawBrief(canvas,guide,k,scene){
 const c=canvas.getContext('2d'),w=canvas.width,h=canvas.height
 c.clearRect(0,0,w,h)
 const {motion,peerTrace,completed}=guide
 const main=motion.map(v=>project(v,scene)),peer=peerTrace?.map(v=>project(v,scene))||[]
 const poses=main.concat(peer),xs=poses.map(p=>p[0]),ys=poses.map(p=>p[1])
 const x=Math.min(...xs),y=Math.min(...ys),dx=Math.max(...xs)-x,dy=Math.max(...ys)-y
 const scale=Math.min((w-270)/Math.max(1,dx),(h-80)/Math.max(1,dy))
 const begin=motion.findIndex(m=>m.t>=(completed[k-1]?.time??0))
 const end=motion.findIndex(m=>m.t>=completed[k].time)
 const row=motion[end],px=p=>[w/2+(p[0]-x-.5*dx)*scale,h/2+(p[1]-y-.5*dy)*scale]
 c.lineCap='round';c.lineJoin='round'
 function path(points,color,line){
  c.beginPath()
  for(const p of points)c.lineTo(...px(p))
  c.strokeStyle=color;c.lineWidth=line;c.stroke()
 }
 function plane(points,color){
  const [a,b]=px(points[end]),[u,v]=px(points[Math.max(0,end-1)])
  c.save();c.translate(a,b)
  c.rotate(Math.atan2(b-v,a-u))
  c.beginPath()
  for(const p of [[22,0],[3,-5],[-6,-19],[-10,-19],[-7,-4],[-17,-7],[-14,0],[-17,7],[-7,4],[-10,19],[-6,19],[3,5]])c.lineTo(...p)
  c.closePath();c.strokeStyle='#071724';c.lineWidth=5;c.stroke();c.fillStyle=color;c.fill()
  c.restore()
 }
 if(dx+dy<2||scene==='front'&&['roll','barrel','heavy','scoutBank','heavyBank'].includes(guide.course.id)){
  const front=scene==='front'
  const a=front?row.bank:row.yaw+(guide.course.id.toLowerCase().includes('seat')?row.gaze*Math.PI/180:0)
  c.save();c.translate(w/2,h/2)
  c.lineWidth=3;c.strokeStyle='#afcdf97a'
  c.beginPath();c.arc(0,0,108,0,2*Math.PI);c.stroke()
  for(let j=0;j<24;j++){
   c.fillStyle='#d2e8ff85';c.fillRect(-1,-108,2,j%6?7:17);c.rotate(Math.PI/12)
  }
  c.strokeStyle='#6de6ff';c.rotate(a);c.lineWidth=7
  c.beginPath()
  if(front){c.moveTo(-114,0);c.lineTo(114,0);c.moveTo(0,-40);c.lineTo(0,12)}
  else{c.moveTo(-19,27);c.lineTo(0,-79);c.lineTo(19,27);c.lineTo(0,9);c.closePath()}
  c.stroke();c.restore()
  c.fillStyle='#dffaff';c.font='bold 26px monospace';c.fillText(Math.round(a*180/Math.PI)+'°',w/2+155,h/2+10)
 }else{
  if(peer.length){path(peer,'#e979789c',4);path(peer.slice(begin,end+1),'#ff8274',8);plane(peer,'#ff8777')}
  path(main,'#76c9ff88',5)
  path(main.slice(begin,end+1),'#6ae0ff',9)
  c.fillStyle='#e6fcff'
  for(const mark of completed){
   const p=main[motion.findIndex(m=>m.t>=mark.time)]
   c.beginPath();c.arc(...px(p),4.5,0,Math.PI*2);c.fill()
  }
  plane(main,'#74ddff')
 }
 c.fillStyle='#c6e5f0';c.font='21px monospace'
 c.fillText(Math.round(row.pace)+' km/h    '+Math.round(completed[k].height)+' m',22,h-17)
}
