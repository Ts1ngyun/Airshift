// Run through stdin from an intact local ASUE 2.1.3 Project plus Three 0.187.0.
// Only call the original JS simulation and camera math. No DOM, renderer or network.
import {readFileSync} from 'node:fs'
import {runInNewContext} from 'node:vm'
import {Flight,aim,cameraView,shotLine,defaults,presets} from './src/flight.js'
import {shotProfile} from './src/tuning.js'
import {lensFov} from './src/client212.js'
import {positionEye} from './src/rotor-cabin.js'
import {PerspectiveCamera,Vector3,Euler,Quaternion,REVISION} from 'three'
if(REVISION!=='187')throw Error('Three revision')
const rows=readFileSync('src/f35n.js','utf8').split(/\r?\n/)
const src=[rows[11],...rows.slice(172,182)].join('\n')
if(!src.includes('eye.position.set')||!src.includes('eye.rotation.set')||/\b(import|document|window|require|eval|fetch|renderer)\b/.test(src))throw Error('f35n source moved')
const jetEye=runInNewContext('(eye,s,world)=>{'+src+'}',Object.create(null),{codeGeneration:{strings:false,wasm:false}})
const baseCases=JSON.parse(readFileSync(process.argv[2],'utf8'))
const variants=[
 ['driver',{},[['r',8,116],['l',126,211],['d',22,172],['a',185,300],['p',1,132],['n',174,271],['w',0,92],['s',92,176],['c',125,126],['v',152,194],['mouse',152,194],['zoom',235,262],['zoom',344,363],['c',421,422],['v',483,523],['z',577,578],['d',602,682],['r',573,710],['z',747,748],['boost',0,320],['w',602,680]]],
 ['zoom3',{zoomMode:'hold',opticalZoom:3,follow:73},[['zoom',65,239],['zoom',433,637],['p',0,98],['a',61,122],['d',155,209],['r',10,196],['c',318,319],['l',425,660],['n',398,612],['d',421,500],['boost',25,557]]],
 ['zoom4',{opticalZoom:4},[['zoom',20,60],['zoom',130,170],['zoom',311,340],['zoom',410,441],['p',42,311],['l',53,276],['a',9,106],['s',93,225],['v',520,532]]],
 ['zoom5',{zoomMode:'hold',opticalZoom:5,follow:135},[['c',18,19],['zoom',76,330],['p',20,245],['w',38,170],['d',48,302],['r',130,252],['v',439,480],['mouse',439,480]]],
 ['loop',{zoomMode:'hold'},[['p',24,858],['zoom',295,534],['boost',20,424],['r',600,731],['n',863,900]]],
 ['idle',{cameraReturn:true},[['r',10,117],['d',58,135],['level',495,739],['v',825,849]]],
 ['legacy',{motionCurve:'classic',zoomMode:'hold',aimControl:'world',keyMouse:false},[['p',16,116],['a',69,209],['l',18,114],['zoom',37,196],['c',201,202],['n',250,373],['d',294,432],['zoom',326,452],['v',518,557],['mouse',518,557]]],
 ['no212',{data212:false,zoomMode:'hold'},[['r',15,124],['p',30,109],['d',88,187],['c',149,150],['zoom',183,335],['n',366,435]]],
 ['no210',{data210:false,zoomMode:'hold',follow:0},[['p',10,170],['r',67,260],['a',119,249],['c',229,230],['zoom',285,596],['n',247,343]]],
 ['noTables',{rotor64:false,cruise16:false,cameraReturn:false},[['p',5,152],['r',33,164],['a',92,174],['c',225,226],['v',256,289],['mouse',256,289],['n',230,379]]],
 ['tight',{fov:45,zoomMode:'hold'},[['p',15,143],['r',27,113],['boost',0,202],['d',130,188],['zoom',84,155],['c',207,208],['zoom',259,351],['v',408,486],['mouse',408,486]]],
 ['wide',{fov:110,follow:150,zoomMode:'hold'},[['p',13,147],['a',84,222],['l',97,191],['zoom',103,198],['boost',0,426],['z',249,250],['d',308,555],['c',411,412],['zoom',474,638]]],
 ['surface',{zoomMode:'hold'},[['p',17,177],['l',12,141],['zoom',110,235],['v',297,329],['c',356,357],['zoom',410,591]]],
]
const models=['jet','scout','heavy','transport']
const dt=1/120,r=Math.PI/180
const extras=models.flatMap((airframe,model)=>variants.map(([name,params,keys])=>({
 id:airframe+'-'+name,model,params,keys,opt:'kiana',n:name==='loop'?910:870,
 alt:430,pitch:0,roll:0,yaw:0,vx:model?0:89,vy:0,vz:0
})))
const cases=[...baseCases,...extras]
const asUE=v=>[-v.z,v.x,v.y]
const axes=q=>[...asUE(new Vector3(0,0,-1).applyQuaternion(q)),...asUE(new Vector3(0,1,0).applyQuaternion(q))]
const names=(key)=>[key+'X',key+'Y',key+'Z']
const readEye=(s,world)=>{const e=new PerspectiveCamera(); (s.airframe==='jet'?jetEye:positionEye)(e,s,world);return e}
const header=['id','tick','pilot','rear','zoom','free','boost','vertical','blend','headYaw','headPitch',
 ...names('pos'),...names('vel'),...names('nose'),...names('up'),
 ...names('aim'),...names('dir'),...names('axis'),
 'sightX','sightY',...names('muzzle'),...names('fire'),...names('wire'),...names('headNose'),...names('headUp'),
 ...names('cabin'),...names('cabinNose'),...names('cabinUp'),'vfov','radius','seatFov']
const controls=['id','tick','model','alt','yaw','pitch','bank','vx','vy','vz','recorded','cruise16','data210','data212',
 'rotor64','keyMouse','bodyAim','zoomTap','cameraReturn','scoutKeyRoll','opticalZoom','follow','fov',
 'pitchInput','rollInput','yawInput','lift','analog','dx','dy','mode','view','zoom','rear','brake','balance','boost','ground','wireRange']
const output=(stream,a)=>{if(a.slice(1).some(x=>!Number.isFinite(x)))throw Error('NaN: '+a.join(','));stream.write(a.join(',')+'\n')}
process.stdout.write(header.join(',')+'\n')
process.stderr.write(controls.join(',')+'\n')
for(const spec of cases){
 const airframe=models[spec.model]
 const opt={...defaults,...(spec.opt==='classic'?presets.classic:presets.kiana),airframe,keyMouse:spec.opt!=='classic',data210:true,data212:true,
  cruise16:spec.opt==='v214'?'v214':true,...spec.params,shake:false}
 const wireProfile=shotProfile(0,opt,['wire'])
 const s=new Flight(0,1,0,opt)
 s.pos.set(0,spec.alt,0);s.vel.set(spec.vy,spec.vz,-spec.vx)
 s.pitch=spec.pitch*r;s.bank=spec.roll*r;s.yaw=spec.yaw*r;s.viewBank=s.bank
 s.floor=()=>0;s.targets=[];s.armed=false;s.loadout=[];s.supplySites=[]
 for(let t=0;t<spec.n;t++){
  const keys=new Set(spec.keys.filter(([,a,b])=>a<=t&&t<b).map(([k])=>k))
  const pressed=k=>+keys.has(k)
  const k=key=>pressed(({KeyW:'w',KeyS:'s',KeyA:'a',KeyD:'d',KeyE:'r',KeyQ:'l',ArrowDown:'p',ArrowUp:'n',ShiftLeft:'boost',
      Balance:'level',Space:'space',Rear:'v',Zoom:'zoom'})[key])
  if(pressed('z'))s.toggleMode()
  if(pressed('c'))s.setPilot(!s.pilot)
  if(pressed('zoom')&&!spec.keys.some(([name,a,b])=>name==='zoom'&&a<=t-1&&t-1<b))s.tapZoom()
  const dx=pressed('mouse')?3.4:0,dy=pressed('mouse')?-1.02:0
  const input={key:k,roll:pressed('analog')?.35:0,yaw:0,pitch:0,lift:0,dx,dy}
  s.step(dt,input)
  if(s.death||s.grounded||s.returnHeading!=null)throw Error('fixture outside free flight '+spec.id+' '+t)
  const ground=spec.id.endsWith('-surface')?s.pos.y-.2:0
  s.floor=()=>ground
  const look=aim(s),view=cameraView(s),shot=shotLine(s,look),vfov=view.fov??lensFov(s)
  const wire=shotLine({pos:s.pos,profile:wireProfile,loadout:['wire'],slot:0},look)
  s.floor=()=>0
  const body=new Quaternion().setFromEuler(new Euler(s.pitch,-s.yaw,-s.bank,'YXZ'))
  const relative=look.rot.clone().invert().multiply(view.rot)
  const delta=new Quaternion(),shift=new Vector3()
  let seatFov=0
  if(s.pilot&&!s.rear&&opt.data210&&(spec.model===0||opt.data212)){
   const world={aspect:16/9,fov:vfov},neutral=readEye({...s,jetMotion:null,seatMotion:null},world),e=readEye(s,world)
   delta.copy(neutral.quaternion).multiply(e.quaternion.clone().invert())
   shift.copy(neutral.position).sub(e.position).applyQuaternion(delta)
   seatFov=e.fov
  }
  output(process.stdout,[spec.id,t+1,+s.pilot,+s.rear,s.zoom,+s.freeLook,+s.boost,+s.vertical,s.vtolBlend,s.lookYaw,s.lookPitch,
   ...asUE(s.pos),...asUE(s.vel),...axes(body),...asUE(look.cam),...asUE(look.dir),...asUE(look.up),
   look.offsetX,look.offset,...asUE(shot.start),...asUE(shot.dir),...asUE(wire.dir),...axes(relative),
   ...asUE(shift),...axes(delta),vfov,view.cam.distanceTo(s.pos),seatFov])
  output(process.stderr,[spec.id,t+1,spec.model,spec.alt,spec.yaw,spec.pitch,spec.roll,spec.vx,spec.vy,spec.vz,
   +(opt.motionCurve==='recorded'),opt.cruise16==='v214'?2:+opt.cruise16,+opt.data210,+opt.data212,+opt.rotor64,+opt.keyMouse,
   +(opt.aimControl==='body'),+(opt.zoomMode==='tap'),+opt.cameraReturn,opt.scoutKeyRoll,opt.opticalZoom,opt.follow,opt.fov,
   pressed('p')-pressed('n'),pressed('r')-pressed('l')+input.roll,pressed('d')-pressed('a'),pressed('w')-pressed('s'),
   pressed('analog'),dx,dy,pressed('z'),pressed('c'),pressed('zoom'),pressed('v'),pressed('space'),pressed('level'),pressed('boost'),ground,wireProfile.range])
 }
}
