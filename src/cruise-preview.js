import {Flight} from './flight.js'
import {keyName} from './bindings.js'

// Isolate speed from the motion of an actual climb. Project velocity onto
// the current nose at each tick, then use the player's real steering path.
export function pitchSweep(opt,kmh){
 const sim=new Flight(1,1,0,opt),points=[0]
 let i=0
 const controls={dx:0,dy:0,pitch:0,roll:0,lift:0,yaw:0,
  key:key=>+(key==='ArrowDown'&&i<120||key==='ArrowUp'&&i>=150&&i<240)}
 const speed=kmh/3.6*sim.speedFactor
 for(;i<360;i++){
  sim.vel.set(0,Math.sin(sim.pitch)*speed,-Math.cos(sim.pitch)*speed)
  sim.steer(1/120,controls)
  if(i%6===5)points.push(sim.appliedPitch*180/Math.PI)
 }
 return points
}

export function cruisePreview(opt,bindings){
 const lines=[[220,'#ffbf79'],[320,'#82f4d2'],[420,'#9bbbff']]
  .map(([speed,color])=>({speed,color,values:pitchSweep(opt,speed)}))
 const max=Math.max(1,...lines.flatMap(line=>line.values.map(Math.abs)))
 const path=values=>values.map((v,j)=>(12+j*232/60).toFixed(1)+','+(78-49*v/max).toFixed(1)).join(' ')
 const key=act=>keyName(bindings[act][1]||bindings[act][0])
 return '<div class="tuneTitle">巡航俯仰 <small>'+(opt.cruise16===true?'Flight 16':opt.cruise16?'2.0.14':'2.0.13')+'</small></div>'+
  '<svg class="trace" viewBox="0 0 256 158" role="img" aria-label="三种速度下抬头、松键和反打的俯仰角速度">'+
  '<path fill="#82f4d212" d="M12 20H89V134H12Z"/><path fill="#ffbf7910" d="M109 20H167V134H109Z"/>'+
  '<path stroke="#91b2be60" fill="none" d="M12 78H244M89 20V134M109 20V134M167 20V134"/>'+
  '<g font-size="10" fill="#b2cbd5"><text x="12" y="14">抬头</text><text x="109" y="14">反打</text><text x="188" y="14">松键</text>'+
  '<text x="12" y="149">0</text><text x="82" y="149">1 s</text><text x="160" y="149">2 s</text><text x="228" y="149">3 s</text></g>'+
  lines.map(({color,values})=>'<polyline fill="none" stroke-width="1.9" stroke="'+color+'" points="'+path(values)+'"/>').join('')+
  '</svg>'+
  lines.map(({color,speed,values})=>'<div class="measure" style="color:'+color+'"><span>'+Math.round(speed*opt.flightSpeed*.01)+' km/h</span><b>'+values[20].toFixed(1)+'°/s</b></div>').join('')+
  '<p>定速模拟。按 '+key('ArrowDown')+' 抬头一秒，松开 0.25 秒，再按 '+key('ArrowUp')+' 压头。数值为第一秒末的俯仰速度。</p>'+
  (opt.cruise16===true?'<p>巡航动力随转速、空速和机身姿态变化。飞行数据可显示发动机转速。按 Esc 可切换旧版。</p>':opt.cruise16?'<p>低速拉杆和横滚会变缓。机外、座舱和越肩分别计算鼠标微调。按 Esc 可切回旧版巡航。</p>':'<p>沿用 2.0.13 的起转与松键惯性。三条线重叠表示对应速度下的响应相同。</p>')
}
