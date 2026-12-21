// A cursor effect only has a position in the scene and a screen ray.
// Never pick a vehicle or remember the player's current distance to it.
export function cursorDirection(look,position,remaining){
 const offset=look.cam.clone().sub(position)
 const axial=offset.dot(look.dir)
 const transverse=Math.max(0,offset.lengthSq()-axial*axial)
 const depth=Math.sqrt(Math.max(remaining*remaining-transverse,remaining*remaining*.25,1e-12))
 // Remove the axial component of the camera arm. The old 300 m
 // convergence sent a stationary mark past the other side of the sight.
 return offset.addScaledVector(look.dir,depth-axial).normalize()
}

// The sight and the simulation use the same 3D segment. A projected
// horizontal distance is inaccurate at high pitch or wide FOV.
export function segmentEntry(offset,path,radius,length){
 const along=offset.dot(path)
 if(along<-radius||along>length+radius)return Infinity
 const inside=radius*radius-Math.max(0,offset.lengthSq()-along*along)
 if(inside<=0)return Infinity
 const reach=Math.sqrt(inside)
 if(along+reach<0||along-reach>length)return Infinity
 return Math.max(0,along-reach)
}

// On a contact tick, find the first blocked part of this one line
// segment. A normal tick needs just the map's existing clearance test.
export function obstruction(s,from,path,distance){
 const at=from.clone()
 const below=d=>{
  at.copy(from).addScaledVector(path,d)
  return at.y<s.floor(at.x,at.z)
 }
 const stops=d=>below(d)||s.blocked?.(from,path,d,0)
 if(!stops(distance))return null
 let a=0,b=distance
 for(let j=0;j<18&&b-a>.0001;j++){
  const d=(a+b)*.5
  if(stops(d))b=d
  else a=d
 }
 const ground=below(b)||Math.abs(at.y-s.floor(at.x,at.z))<.001
 return {distance:b,reason:ground?'地形':'建筑'}
}

export function trackCourse(s,o){
 const row={id:++s.courseId,limit:o.p.range,metres:0,reason:'',until:Infinity,slot:o.slot}
 o.course=row
 s.courses.push(row)
}

// Accumulate only the displacement which really happened, including
// partial ticks after a direction change or at the end of a path.
export function advanceCourse(s,o,travel,reason){
 const row=o.course
 const left=o.p.range-o.travel
 const done=travel>=left-1e-8
 const used=Math.min(travel,left)
 o.travel=done?o.p.range:o.travel+used
 o.time+=used/o.p.speed
 if(row){
  row.metres=o.travel
  if(reason||done){
   row.reason=reason||'到达射程'
   row.until=s.time+2
  }
 }
 return done
}
export function courseRows(s){
 const recent=s.courses?.filter(c=>c.until>s.time)??[]
 return recent.map(c=>{
  const status=c.reason||(s.slot===c.slot?'引导中':'直飞')
  const value=Math.floor(c.metres+1e-8)
  return {id:c.id,status,amount:value+' / '+c.limit+' m',ratio:c.metres/c.limit,ended:!!c.reason}
 })
}
export function drawCourses(s,{text,rect,w,h,compact,touch,deck}){
 if(!s.courses?.length)return
 const rows=courseRows(s)
 const bare=deck&&s.pilot&&s.zoom<.68&&s.opt.cockpit!==false
 const width=compact?176:224,right=w-(compact?12:bare?22:27)
 const top=touch?(h>600?h-228:h*.6):h-(bare?151:deck?110:compact?111:138)
 const height=compact?23:25
 for(const [i,row] of rows.entries()){
  const y=top-height*(rows.length-i)
  const tint=row.ended?'#d2dadd':row.status==='引导中'?'#91ffdb':'#ffda91'
  rect(right-width,y,width,height-2,'#081925d9')
  rect(right-width,y+height-4,width*row.ratio,2,tint)
  text('线控 '+row.id,right-width+6,y+height*.45,compact?11:12,'#eef6f9','left',550,width*.235)
  text(row.amount,right-width*.48,y+height*.45,compact?11:12,'#fff','center',620,width*.46)
  text(row.status,right-5,y+height*.45,compact?11:12,tint,'right',550,width*.23)
 }
}
