// Executed at the hash-verified local ASUE Project, with no changes to that tree.
import {readFileSync,writeFileSync} from 'node:fs'
import {Vector3} from 'three'
import {ringLayout,drawWarningRing} from './src/warning-ring.js'
import {glintVisible,warning,trails} from './src/client212.js'
import {flightEffect,trailProfile} from './src/flight-fx.js'
import {incoming} from './src/tuning.js'
import {incomingModels,playerModels} from './src/projectile-models.js'
const audio=readFileSync('src/audio.js','utf8')
const panFor=Function('return ('+audio.match(/function panFor\(s,o\)\{[^]*?\n\}/)[0]+')')()
const events=Function('return ('+audio.match(/const clipByEvent=(\{[^]*?\n\})/)[1]+')')()
const baseLife=Number(readFileSync('src/vapour.js','utf8').match(/const lifetime=([\d.]+)/)[1])
const inputs=[],reference=[]
function record(tag,values,results){
  inputs.push([tag,...values.map(Number)].join(' '))
  reference.push([tag,...results.map(Number)].join(','))
}
const phases=['','laser','pending','locked','incoming']
const ctx=new Proxy({},{get:(v,k)=>v[k]??(()=>{})})
const noop=()=>{}
const group=[
 [[4,0]], [[2,.12],[3,.13]], [[1,.1],[1,.11],[4,.08]],
 [[3,.5],[3,.52,1],[4,-2.7],[2,.51],[4,.55]],
 [[4,1.8],[3,1.8,1],[4,1.86],[2,1.89],[4,-2.2],[4,2.6],[1,.3],[1,-.3]],
 [[1,3.13],[3,-3.12],[4,.8],[3,-.67],[2,.783],[4,-.62]]
]
for(const [w,h] of [[800,600],[1280,720],[1920,1080],[2520,1080],[3840,2160]])
for(const [yaw,lookYaw,rear] of [[0,0,0],[1.36,0,0],[-1.61,.92,0],[3.07,-1.11,0],[-.68,0,1]])
for(const enhanced of [false,true])for(const armed of [false,true])for(const time of [6,18])for(const items of group){
  const s={time,yaw,lookYaw,freeLook:!!lookYaw,rear,armed,pos:new Vector3(),opt:{data210:true,data212:enhanced}}
  const values=[w,h,time,enhanced,armed,yaw,lookYaw,rear,items.length]
  const alerts=items.map(([phase,angle,member=0],i)=>{
    const d=20+i,x=Math.cos(angle)*d,y=Math.sin(angle)*d,z=40-5*i
    const pos=new Vector3(y,z,-x),source=44,wave=7,progress=(i+1)/(items.length+1)
    values.push(phase,x,y,z,source,wave,member,progress)
    return {stage:phases[phase],pos,progress,object:{member,source,wave,started:phase===4}}
  })
  let box
  drawWarningRing(s,{ctx,w,h,alerts,touch:false,compact:w<990||h<610,text:noop,circle:noop,
    rect:(x,y,width,height)=>{if(!box)box=[width,height,x,y]}})
  const {slots,radius,size}=ringLayout(s,alerts,w,h)
  const result=[...box,slots.length]
  for(const {cue,angle,bearing} of slots){
    const stage=phases.indexOf(cue.stage)
    const color=enhanced?warning.colors[Math.max(0,stage-2)]:['','#ffdb57','#ffe271','#e63340','#f02636'][stage]
    result.push(alerts.indexOf(cue),angle,bearing,radius,size,parseInt(color.slice(1),16),panFor(s,cue),
      phases.indexOf(events[warning.audio[cue.stage]]??cue.stage))
  }
  record('R',values,result)
}
for(const linked of [0,1])for(const alive of [0,1])for(const shield of [0,1])for(const enhanced of [0,1])
for(const degrees of [0,10,29,29.999,30.001,31,60,90,180]){
  const a=degrees*Math.PI/180,x=Math.cos(a),y=Math.sin(a)
  const s={pos:new Vector3(1,0,0),lockProtected:shield,opt:{data210:1,data212:enhanced}}
  const marker={linked,respawn:alive?0:1,pos:new Vector3()}
  record('G',[linked,alive,shield,enhanced,x,y,0],[glintVisible(s,marker,new Vector3(x,y,0))])
}
for(const jet of [0,1])for(const enhanced of [0,1]){
  // trail-styles.js:104–109 and vapour.js:59–70.
  const kinds=[[0,5,'rocket70'],[0,6,'wire'],[0,jet?19:7,'airMissile'],[0,8,'jetRadar'],[0,9,'infantry'],[0,10,'ground'],[0,11,'vehicle']]
  for(let type=1;type<=9;type++)kinds.push([type,[0,12,13,14,15,16,17,18,8,jet?19:7][type],null])
  for(const [type,weapon,key] of kinds){
    const style=type?incomingModels[incoming[type].style]:playerModels[key]
    const kind=flightEffect(style),id=type===8?'jetRadar':type===9||key==='airMissile'?'jetAir':key
    const bounds=jet&&enhanced&&trails[id],profile=bounds?null:trailProfile(style)
    const life=bounds?(bounds[0]+bounds[1])*.5:baseLife
    record('V',[jet,enhanced,!!type,type,weapon],kind==='fire'?[0,0]:[life*(profile?.[1]??1),kind==='smoke'?1.55:profile?.[2]??1])
  }
}
writeFileSync(process.argv[2]+'/stimuli.txt',inputs.join('\n')+'\n')
writeFileSync(process.argv[2]+'/original.csv',reference.join('\n')+'\n')
