import assets from '../assets/seats213.json' with {type:'json'}

// Decode only the selected cockpit and HUD elements. Keep the procedural
// instrument underneath until a complete image is available.
const cache=new Map()
export function artwork(key,group='sprites'){
 if(typeof Image==='undefined')return null
 if(!cache.has(key)){
  const image=new Image()
  image.src='data:image/webp;base64,'+assets[group][key]
  cache.set(key,image)
 }
 const img=cache.get(key)
 return img.complete&&img.naturalWidth?img:null
}
export function sprite(ctx,key,x,y,w,h){
 const img=artwork(key)
 if(!img)return false
 ctx.drawImage(img,x-w/2,y-h/2,w,h)
 return true
}

export function jetScreen(c,s,hot){
 const [bg,dial,plane,alarm,cursor]=['BgGreen','DashboardGreen','F35Model','Warning','Cursor'].map(k=>artwork(k,'screens'))
 if(!bg||!dial||!plane||!alarm||!cursor)return false
 c.fillStyle='#040908';c.fillRect(0,0,768,320)
 c.drawImage(bg,0,0,768,320)
 const heading=(s.yaw*180/Math.PI%360+360)%360
 const ink=hot?'#ff7160':'#65e2ae'
 c.save()
 c.globalCompositeOperation='screen'
 // Strip and tile sheets are read one cell at a time, never as posters.
 const col=Math.floor(heading/360*16)
 c.drawImage(dial,col*64,0,64,64,255,54,244,244)
 c.drawImage(plane,0,0,256,256,567,80,146,146)
 const from=cursor.width*((heading+90)%360)/360
 for(const offset of [-cursor.width,0,cursor.width]){
  c.save();c.beginPath();c.rect(275,3,207,20);c.clip()
  c.drawImage(cursor,378-from-offset,3,cursor.width,18);c.restore()
 }
 if(hot)c.drawImage(alarm,0,0,682,102,256,26,249,39)
 c.restore()
 c.fillStyle=ink;c.textAlign='center';c.font='bold 23px monospace'
 c.fillText(String(Math.round(heading)%360).padStart(3,'0'),378,177)
 c.font='bold 19px monospace'
 c.fillText(Math.round(s.vel.length()*3.6)+' KPH',314,303)
 c.fillText(Math.round(s.pos.y-s.floor(s.pos.x,s.pos.z))+' M',452,303)
 c.fillText(Math.round(s.energy)+'%',645,287)
 c.textAlign='left'
 return true
}
