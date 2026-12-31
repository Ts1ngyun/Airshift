// Drive the original module through its public Flight.step. No edited JS and
// no coordinate helper shared with C++. Test inputs are not game parameters.
import {Flight,defaults,presets} from './src/flight.js'
import {writeFileSync,openSync,writeSync,closeSync} from 'node:fs'
import {join} from 'node:path'
const dest=process.argv[2]
const keys=['north','east','height','vn','ve','vu','yaw','pitch','bank','pitch_drive','turn','roll_drive',
  'applied_pitch','heading_rate','applied_roll','throttle','vertical','blend','boost','heat','hot','low_speed',
  'pilot','rear','look_yaw','look_pitch','zoom','returning','grounded','crashed','view_bank','wing_lag','tilt_blade']
const types=['jet','scout','heavy','transport']
const step=1/120
const cases=[]
const model=(name,opts={},n=500,condition='open',preset='kiana')=>{
  for (let frame=0;frame<4;frame++)cases.push({name:types[frame]+'-'+name,frame,n,condition,preset,opts})
}
for(const p of Object.keys(presets))model(p,{},660,'open',p)
model('mixed',{axis:'mixed',mouseResponse:93,flightSpeed:87,liftPower:130,descentPower:80,drift:86,
  pitchSens:128,rollSens:82,yawSens:93,firstSens:122,zoomSens:77,pitchCockpitSens:93,
  rollCockpitSens:126,yawCockpitSens:118,follow:92,aspect04:true,seat04:true,fov:79},870)
model('roll',{axis:'roll',mousePitchRate:50},620)
model('world',{aimControl:'world',reverse:false,cameraReturn:false},620)
model('v214',{cruise16:'v214'},660)
model('off',{rotor64:false,cruise16:false,keyMouse:false},760)
model('no210',{data210:false},360)
model('no212',{data212:false},360)
model('stick',{axis:'mixed'},650,'stick')
model('edge',{},720,'edge')
model('edge-low',{},580,'edge-low')
model('touch',{},210,'touch')
model('wall',{},190,'wall')
model('hard',{},85,'hard')
model('ceiling',{},330,'ceiling')
model('heat',{},1320,'heat')
model('reversal',{},1260,'reversal')
model('pole',{},1640,'pole')
model('reverse',{},740,'reverse')
model('bank-limit',{},70,'bank-limit')
model('shoulder',{},580,'shoulder')
model('ceiling-tilt',{},2000,'ceiling-tilt')
for (let z=2;z<=5;z++)for(let mode=1;mode<=4;mode++)
  model('optical'+z+'_'+mode,{opticalZoom:z,zoomTable:mode,aspect04:true,seat04:true,
    fov:mode%2?57:85,axis:['yaw','roll','mixed','yaw'][mode-1]},165,'lens')
const inputs=openSync(join(dest,'steps.bin'),'wx')
const reference=openSync(join(dest,'original.bin'),'wx')
const rows=[]
const write=(file,data)=>{
  for(const v of data)if(!Number.isFinite(v))throw Error('invalid sample '+data)
  const b=Buffer.from(Float64Array.from(data).buffer)
  if(writeSync(file,b)!==b.length)throw Error('short write')
}
for(const {name,frame,n,condition:q,preset,opts} of cases){
  const opt={...defaults,...presets[preset],keyMouse:preset==='kiana',data210:true,data212:true,
    duration:0,shake:true,...opts,airframe:types[frame]}
  const s=new Flight(0,1,0,opt)
  s.floor=()=>0;s.armed=false;s.targets=[];s.loadout=[];s.supplySites=[]
  const edge=q.startsWith('edge'),ground=['touch','hard','wall'].includes(q)
  const globe=q==='edge-low'?[220,-1188,75,15,-43,0,-1.4,.05,-.12]:
    edge?[1432,130,480,95,8,0,.035,-.04,.16]:
    q==='ceiling'?[0,0,s.frame.ceiling-.15,26,0,11,.2,.19,-.16]:
    q==='touch'?[0,0,2.62,5,0,-2,0,0,.04]:
    q==='hard'?[0,0,4,23,0,-17,0,-.06,.17]:
    q==='bank-limit'?[0,0,400,0,0,0,0,0,150.75*Math.PI/180]:
    [0,0,560,frame===0?89:15,2,-1,.25,.06,-.09]
  const [x,y,z,vx,vy,vz,yaw,pitch,bank]=globe
  s.pos.set(y,z,-x);s.vel.set(vy,vz,-vx)
  s.pitch=pitch;s.bank=bank;s.yaw=yaw;s.viewBank=bank
  if(q==='hard')s.invulnerable=0
  let count=0,zooming=false
  for(let i=0;i<n;i++){
    const between=(a,b)=>i>=a&&i<b,active=q==='open'||q==='stick',lens=q==='lens'
    const isAnalogue=q==='stick'
    const ease=secondary=>between(160+secondary,208+secondary)||between(427+secondary,470+secondary)
    const press=(a,b)=>+between(...a)-+between(...b)
    const cycle=period=>i%(period*2)<period?1:-1
    const pitch0=q==='reverse'?cycle(37):active?press([77,153],[238,314]):q==='pole'?+between(0,1230):lens?+between(37,61):0
    const yaw0=q==='reverse'?cycle(62):q==='shoulder'?cycle(108):active?press([0,117],[321,399]):lens?-1:0
    const roll0=q==='reverse'?cycle(54):q==='shoulder'?cycle(137):active?press([85,195],[315,420]):lens?+between(87,137):0
    const p=isAnalogue?pitch0*.72:pitch0,h=isAnalogue?yaw0*.47:yaw0,b=isAnalogue?roll0*.93:roll0
    const lift=active||q==='reversal'?press([0,223],[330,493]):+['heat','ceiling','ceiling-tilt'].includes(q)
    const dx=(lens||active)?Math.sin(i*.176)*6.38:0,dy=(lens||active)?Math.cos(i*.14)*2.5:0
    const toggle=q==='reversal'?[20,32,270,424,511,801].includes(i):q==='heat'||q==='pole'||q==='ceiling-tilt'?frame===3&&i===1:
      active&&[233,336,482,725].includes(i)
    const seat=active?[30,335,453].includes(i):lens&&i===0
    const zoom=q==='shoulder'?[14,98,207,482].includes(i):active?ease(-84):lens&&between(2,150)
    const rear=active&&ease(6),balance=q==='bank-limit'||active&&between(510,590)
    const power=q==='heat'||active&&between(2,107)
    const brake=active&&between(248,269),wall=q==='wall'&&i===156
    const key=k=>+!!({KeyW:lift>0,KeyS:lift<0,KeyD:!isAnalogue&&h>0,KeyA:!isAnalogue&&h<0,
      ArrowDown:!isAnalogue&&p>0,ArrowUp:!isAnalogue&&p<0,KeyE:!isAnalogue&&b>0,KeyQ:!isAnalogue&&b<0,
      ShiftLeft:power,Space:brake,Balance:balance,Rear:rear,Zoom:zoom}[k])
    const u={key,pitch:isAnalogue?-p:0,roll:isAnalogue?b:0,yaw:isAnalogue?h:0,lift:0,dx,dy}
    if(toggle)s.toggleMode()
    if(seat)s.setPilot(!s.pilot)
    if(zoom&&!zooming)s.tapZoom()
    zooming=zoom
    s.collide=()=>wall
    write(inputs,[p,h,b,lift,dx,dy,+power,+toggle,+seat,+zoom,+rear,+balance,+brake,
      +!!u.pitch,+!!u.yaw,+!!u.roll,+wall])
    s.step(step,u)
    write(reference,[-s.pos.z,s.pos.x,s.pos.y,-s.vel.z,s.vel.x,s.vel.y,s.yaw,s.pitch,s.bank,
      s.pitchRate,s.turn,s.rollRate,s.appliedPitch,s.headingRate,s.appliedRoll,s.throttle,
      +s.vertical,s.vtolBlend,+s.boost,s.boostHeat,+s.boostHot,+s.lowSpeed,+s.pilot,+s.rear,
      s.lookYaw,s.lookPitch,s.zoom,+(s.returnHeading!=null),+s.grounded,+!!s.death,s.viewBank,s.wingLag,
      frame===3?(s.rotorMotion?.blade??s.time*31)%(2*Math.PI):0])
    count++
    if(s.death)break
  }
  const config=[+(opt.motionCurve==='recorded'),+opt.rotor64,+opt.data210,+opt.data212,+opt.keyMouse,
    +(opt.axis==='roll'),+(opt.axis==='mixed'),+(opt.aimControl==='body'),+opt.cameraReturn,+(opt.zoomMode==='tap'),
    +opt.aspect04,+opt.seat04,+opt.autoCorrect,+!opt.reverse,opt.cruise16==='v214'?2:+opt.cruise16,
    opt.scoutKeyRoll,opt.opticalZoom,opt.zoomTable,opt.inertia,opt.level,opt.sink,opt.descentPower,opt.flightSpeed,
    opt.liftPower,opt.mouseResponse,opt.firstSens,opt.zoomSens,opt.pitchCockpitSens,opt.rollCockpitSens,
    opt.yawCockpitSens,opt.follow,opt.drift,opt.fov,opt.sensitivity*.01,opt.mousePitchRate,
    opt.pitchSens*.01,opt.yawSens*.01,opt.rollSens*.01]
  rows.push([name,frame,count,+!!(ground&&q==='hard'),...globe,...config].join(' '))
}
closeSync(inputs);closeSync(reference)
writeFileSync(join(dest,'cases.txt'),rows.join('\n')+'\n')
writeFileSync(join(dest,'fields.json'),JSON.stringify(keys))
