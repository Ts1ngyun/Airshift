// Inject on stdin with cwd=an isolated local 2.1.3 Project. Case controls
// and observations are deliberately separate streams. Only the former are
// passed to replay.cpp. No game source or node_modules are redistributed.
import {Euler,Quaternion,Vector3} from 'three'
import {Flight,defaults,aim,arcTarget,prediction} from './src/flight.js'
import {queueWave,touchesHull} from './src/arcade.js'
import {alertList} from './src/alert-state.js'
import {initAirPatrol} from './src/air-patrol.js'
import {incomingFor,shotProfile,pointsFor} from './src/tuning.js'
import {spawnRival} from './src/duel.js'
import {setFeel} from './src/feel.js'
import {weapons as rows210,turnRate} from './src/client210.js'
import {hitData,maps} from './src/client212.js'
import {scoreFor,waveCost,groundCost} from './src/scoring.js'

const dt=1/120
const frames=['jet','scout','heavy','transport']
const weapons=['','mg762','cannon20','cannon25','cannon30','rocket70','wire',
  'airMissile','jetRadar','infantry','ground','vehicle']
const vec=(x=0,y=0,z=0)=>new Vector3(y,z,-x)
const xyz=v=>[-v.z,v.x,v.y]
const origin=vec()
const write=(...parts)=>process.stdout.write(parts.join(' ')+'\n')
const input=(...data)=>write('I',...data)
const obs=(...data)=>write('R',...data)
const plane=()=>1
const filter=new RegExp(process.argv[2]??'.')
const lcg=seed=>()=>((seed=(Math.imul(1664525,seed)+1013904223)>>>0)/4294967296)
let rng=173
// Supply identical draws to the old Math.random call sites and the native
// deterministic replay generator. This is a harness seed, not a tuning value.
Math.random=()=>{
  rng^=rng<<13;rng^=rng>>>17;rng^=rng<<5
  return (rng>>>0)/4294967296
}
function setup(mode,frame,extra={},level=1) {
  rng=173
  const opt={...defaults,airframe:frames[frame],data210:true,data212:true,
    scoring:'viewer',modelDetail:'viewer',duration:0,terrain:'coast',mapRule:0,
    groundPace:0,waveSpeeds:{},exercise:{types:[],aa:false,road:false,laser:false},...extra}
  const s=new Flight(mode,level,0,opt)
  s.floor=plane
  s.field={...s.field,ground:plane,floorAt:plane}
  s.collide=()=>false
  s.blocked=()=>false
  s.next=s.nextMarkAt=Infinity
  s.supplySites=[];s.airPatrol=[];s.aa=[];s.lasers=[];s.groundUnits=[];s.targets=[]
  s.stage=true;s.pilot=true;s.pos.copy(vec(0,0,150));s.vel.set(0,0,0)
  // The test supplies six-axis motion at the weapon boundary. Let Flight
  // itself handle timers, slots, firing, contacts, alert and damage logic.
  s.observe=s.steer=s.fly=()=>{}
  if(mode===2)s.armed=false
  rng=173
  return s
}
function begin(s,name,kind,start,card=0,delay=0,pace=1) {
  const o=s.opt
  write('C',name,+o.data210,+o.data212,+(o.scoring==='classic'),s.difficulty,
    o.rangeScale,o.dropScale,o.travelScale,+o.defense,frames.indexOf(s.airframe),kind,
    card,delay,pace,...xyz(start),s.energy)
}
function piece(o,effect) {
  if(!o)return Array(16).fill(0)
  return [
    ...xyz(effect?o.start:o.pos),...xyz(effect?o.end:o.dir),o.traveled??o.travel??0,o.age??o.time,
    +!!o.radarCue,+!!o.passed,+!!o.slipped,+!!o.outrun,+!!o.diverted,+!!(o.duel||o.onBeat),
    effect?o.duration:0,o.curve??0,
  ]
}
function tick(s,name,k,{fire=false,rear=false,flare=false,repair=false,at=origin,duel=false}={}) {
  if(flare)s.special()
  if(repair)s.repair()
  s.rear=rear
  s.step(dt,{key:action=>Number(fire&&action==='Fire')})
  if(duel&&!s.death)s.duelBeats(dt)
  const look=aim(s),start=s.pos.clone().addScaledVector(look.up,.8)
  const p=name[0]==='P'?s.profile:null
  const w=!p?0:p.id==='airMissile'&&s.airframe==='jet'?19:weapons.indexOf(p.id)
  input(k,w,+fire,+rear,+flare,+repair,+s.boost,...xyz(s.pos),...xyz(s.vel),
    s.yaw,s.pitch,s.bank,...xyz(start),...xyz(look.cam),...xyz(look.dir),...xyz(at))
  const m=p?s.magazines[s.slot]:null
  const cues=s.death?[]:alertList(s)
  const first=cues[0]
  const effects=name[0]==='G'||name[0]==='D'
  const shots=effects?s.effects:p?s.pulses:s.threats.filter(o=>o.started)
  const arc=!p||rear?null:p.lock?s.locked:arcTarget(s,look)
  const pred=!p||rear?null:prediction(s,look)
  obs(name,k,s.energy,s.score,s.shots,s.hits,s.kills,s.dodges,s.shields,s.losses.length,
    s.invulnerable,s.phase,s.cool,s.repairLeft,s.repairCool,s.supplyCool,s.lockTime,p?s.targets[0].hp:0,
    m?.rounds??0,m?.heat??0,+!!m?.hot,m?.reload??0,p?s.recharge[s.slot]:0,
    arc?1:0,pred?.distance??-1,cues.length,first?.rank??0,first?(first.object.type??10):0,first?.progress??0,
    shots.length,...piece(shots[0],effects),...piece(shots.at(-1),effects))
}

const profiles=[
  ['viewer',{}],['row',{data212:false}],['old',{data210:false}],
  ['classic',{scoring:'classic'}],['oldClassic',{data210:false,scoring:'classic'}],
  ['scaled',{rangeScale:70,dropScale:180,travelScale:135,defense:false}],
  ['feel',{rangeScale:90,dropScale:186,travelScale:120}],
  ['feelOld',{rangeScale:92,dropScale:158,travelScale:135,data210:false}],
]
const slots=[
  [1,1,'mg762'],[2,1,'cannon20'],[3,0,'cannon25'],[4,0,'cannon30'],
  [5,0,'cannon30','rocket70'],[6,2,'vehicle','wire'],[7,2,'vehicle','airMissile'],
  [8,0,'cannon30','jetRadar'],[9,1,'cannon20','infantry'],[10,1,'cannon20','ground'],
  [11,2,'vehicle'],[19,0,'cannon30','airMissile'],
]
for(const [variant,opt] of profiles)for(const [id,frame,first,second] of slots) {
  const name='P-'+id+'-'+variant
  if(!filter.test(name))continue
  const air=[7,8,19].includes(id)
  const s=setup(0,frame,{...opt,loadouts:{[frames[frame]]:[first,second]}})
  if(second)s.setSlot(1)
  s.pos.copy(vec(0,0,45))
  const t={id:1,kind:air?'air':'standard',category:air?'air':'light',airframe:air?'heavy':undefined,
           pos:vec(180,0,42),hp:100,full:100,respawn:0,stationary:true}
  s.targets=[t]
  begin(s,name,air?2:5,t.pos)
  const tuneAt=[0,52,127,188,279,391]
  for(let k=0;k<480;k++) {
    if(variant.startsWith('feel')&&tuneAt.includes(k)) {
      const phase=tuneAt.indexOf(k)
      const patch=[
        [150,200,200,300,25,30,500],
        [74,50,52,25,30,3,135],
        [50,0,120,250,300,2,230],
        [150,100,200,80,188,12,180],
        [200,250,210,310,350,35,815], // invalid values revert to the tier
        [100,100,100,100,100,0,0],
      ][phase]
      for(const [i,axis] of ['speed','drop','rate','reload','cooling','lockAngle','lockDistance'].entries())
        setFeel(s.opt,second||first,axis,patch[i])
      s.applyTuning()
      write('L',id,...patch)
    }
    if(id===6) {
      if(k===52)s.setSlot(0)
      if(k===106)s.setSlot(1)
      s.yaw=.16*Math.sin(k*dt*1.7)
    }
    if(air)t.pos.copy(vec(180,8*Math.sin(k*dt*1.2),42+2*Math.sin(k*dt)))
    const rear=k>=60&&k<74
    const fire=id===6?k<3||k===250:true
    if(k===336)s.pitch=-.23 // a non-trivial ground prediction
    tick(s,name,k,{fire,rear,at:t.pos,flare:k===310})
  }
}
for(const use of [true,false])for(const id of [1,2,3,4,5,6,7,8,9,19])for(const pattern of [0,1,2,3]) {
  const type=id===19?9:id
  const frame=[0,2,3,1][pattern]
  const level=[1,2,0,1][pattern]
  const s=setup(2,frame,{data210:use,exercise:{types:[type],aa:false,road:false,laser:true}},level)
  const name='W-'+id+'-'+(use?'row':'old')+'-'+pattern
  if(!filter.test(name))continue
  s.time=s.startTime=6
  s.castAngle=0
  const kind=id===8||id===19?'jet':id===9?'heavy':id===3||id===5?'aa':'ground'
  const actor={kind,airframe:kind==='aa'?undefined:kind,pos:vec(-260,0,150),hp:100,full:100,
               yaw:0,pitch:0,bank:0,respawn:0,secondary:type,flash:0,stationary:true}
  if(kind==='aa')s.aa=[actor]
  if(kind==='jet'||kind==='heavy')s.airPatrol=[actor]
  if(type===2||type===4) {
    const marker={kind:'laser',pos:vec(150,80,105),respawn:0,hp:30,flash:0,stationary:true}
    s.lasers=[marker];s.groundUnits=[marker]
  }
  const delay=incomingFor(s.opt,type).wait
  if(!queueWave(s,type,delay,plane))throw Error(name+' queue rejected')
  const source=s.threats[0].source
  s.airPatrol=[] // hold the injected source fixed while its countdown runs
  const unit=kind==='jet'?0:kind==='heavy'?2:kind==='aa'?4:12
  begin(s,name,unit,source.pos,type,delay,[.85,1,1.16][level])
  for(let k=0;k<1800&&!s.death&&s.threats.length;k++) {
    s.fly=()=>{
      const t=k*dt
      const at=pattern===0?vec(5*t,4*t+4*Math.sin(1.5*t),150+3*Math.sin(t)):
               pattern===1?vec(7*t,3*t,150+4*Math.sin(t)):
               pattern===3?vec(18*t,13*Math.sin(2.1*t),150+12*Math.sin(.9*t)):
               vec(15*t,20*Math.sin(1.4*t),150+12*Math.sin(.7*t))
      s.vel.copy(at).sub(s.pos).divideScalar(dt)
      s.pos.copy(at)
      s.bank=(pattern>=2?1.9:.28)*Math.sin(1.1*t)
      s.pitch=.23*Math.sin(.7*t)
      s.yaw=.34*Math.sin(.9*t)
    }
    const trigger=pattern===1&&(type===5||type===8?s.threats.some(o=>o.radarCue):k===Math.ceil(delay/dt)+55)
    tick(s,name,k,{flare:trigger,at:source.pos})
  }
}

for(const use of [true,false])for(const [id,kind] of [[4,'aa'],[6,'runner'],[8,'tank'],[9,'lightTank'],[10,'hauler']]) {
  const name='G-'+kind+'-'+(use?'row':'old')
  if(!filter.test(name))continue
  const s=setup(2,0,{data210:use,exercise:{types:[],aa:true,road:true,laser:false}})
  const t={kind,pos:vec(-195,0,150),respawn:0,flash:0,stationary:id===4,hp:100}
  if(id===4){s.aa=[t];s.groundUnits=[t]}
  s.targets=[t]
  s.roadTime=s.aaTime=0
  begin(s,name,id,t.pos)
  for(let k=0;k<1800&&!s.death;k++) {
    s.fly=()=>s.pos.copy(vec(0,10*Math.sin(3*k*dt),150))
    tick(s,name,k,{at:t.pos,repair:k===700})
  }
}
for(const level of [0,1,2]) {
  const name='D-'+level
  if(!filter.test(name))continue
  const s=setup(0,0,{},level)
  s.armed=false
  const t={kind:'air',airframe:'scout',pos:vec(-195,0,150),yaw:0,pitch:0,bank:0,
           respawn:0,flash:0,stationary:true,hp:100}
  s.targets=[t]
  begin(s,name,1,t.pos)
  for(let k=0;k<1800;k++)tick(s,name,k,{at:t.pos,duel:true})
}

// 90-second schedules on a shared level fixture. The simulator consumes
// only player inputs, masks and seeds. Both implementations must independently
// select actors, revalidate releases, time their cues and integrate missiles.
const sets=[
  [1,7], [1,2,3,4,5,6,7,8,9], [3,5], [2,4], [8,9], [6,7], [1,3,7,8,9],
]
for(const tune of [false,true])for(const use of [true,false])for(const [index,types] of sets.entries()) {
  const name='S-'+types.join('')+'-'+(use?'row':'old')+(tune?'-tune':'')
  if(!filter.test(name))continue
  const frame=[0,1,3,2,0,1,2][index],level=index%3
  const marker=types.includes(2)||types.includes(4)
  const exercise={types,road:false,aa:false,laser:marker}
  const s=setup(2,frame,{data210:use,exercise},level)
  s.next=3.2;s.energy=100000
  s.pos.copy(vec(0,0,151))
  const fixture=lcg(4^0x41534654)
  s.castAngle=(lcg(4^0x43554553)()-.5)*.72
  const cards=[fixture(),fixture()].map(x=>types.includes(3)?
    (types.includes(5)?(x<.75?3:5):3):(types.includes(5)?5:0))
  const sites=[vec(230,0,5),vec(-340,0,5)]
  if(fixture()>=.5)sites.reverse()
  fixture()
  s.aa=sites.map((pos,i)=>({kind:'aa',secondary:cards[i],pos,hp:100,full:100,respawn:0,flash:0}))
  if(marker) {
    fixture()
    s.lasers=[{kind:'laser',pos:vec(150,80,105),respawn:0,hp:30,flash:0}]
  }
  s.groundUnits=[...s.aa,...s.lasers]
  const gameRandom=Math.random
  Math.random=fixture
  initAirPatrol(s)
  Math.random=gameRandom
  const ticks=10800
  write('S',name,ticks,+use,level,frame,types.reduce((m,n)=>m|(1<<(n-1)),0))
  for(let k=0;k<ticks;k++) {
    if(tune) {
      const delta=Math.floor(k/93)%4
      s.opt.waveScale=[68,125,150,50][delta]
      s.opt.wavePace=[127,50,95,180][delta]
      s.opt.lockStrength=[50,79,150,112][delta]
      for(let card=1;card<=9;card++)s.opt.waveSpeeds[card]=50+(card*37+delta*71)%151
    }
    const t=k*dt
    const flare=index===6?k===644:k===1536
    const marked=k>=2900&&k<4350
    if(flare)s.special()
    s.markedLeft=marked?2*dt:0
    s.fly=()=>{
      const next=vec(40*Math.sin(.13*t),35*Math.sin(.27*t),k>=6000&&k<6600?20:151+14*Math.sin(.2*t))
      s.vel.copy(next).sub(s.pos).divideScalar(dt)
      s.pos.copy(next);s.yaw=.35*Math.sin(.33*t)
    }
    s.step(dt,{key:()=>0})
    write('T',...xyz(s.pos),s.yaw,+flare,+marked,s.opt.wavePace,s.opt.waveScale,s.opt.lockStrength,
      ...Array.from({length:9},(_,i)=>s.opt.waveSpeeds[i+1]??100))
    const cues=alertList(s),first=cues[0]
    const live=s.threats.filter(o=>o.started),o=live.at(-1)
    obs(name,k,s.energy,s.score,s.dodges,s.shields,s.wave,s.warned?s.pendingType:0,
      s.next,s.phase,s.footmen.length,cues.length,first?.rank??0,first?(first.object.type??10):0,
      first?.progress??0,live.length,o?.type??0,...xyz(o?.pos??origin),o?.traveled??0,o?.age??0)
  }
}

// Flight.step drives both duel.js and the original companion's own flight
// integrator. Only the player's path and a pair of forced despawns are inputs.
for(const opponent of [-1,0,1,2,3])for(const style of [-1,0,1,2])for(const level of [0,1,2]) {
  if((opponent<0||opponent===3)&&style!==1)continue
  const rivalStyle=['cruise','active','expert'][style]
  const kind=opponent===3?'cycle':frames[opponent]
  const name=['U',kind??'orbit',rivalStyle??'unset',level].join('-')
  if(!filter.test(name))continue
  const s=setup(3,0,{opponent:kind,rivalStyle,enemyFire:true},level)
  s.duel=true;s.armed=false;s.next=5;s.duelShot=0;s.energy=100000
  s.pos.copy(vec(-1380,0,601));s.vel.copy(vec(90,0,0))
  const gameRandom=Math.random,fixture=lcg(4^0x41534654)
  Math.random=fixture
  spawnRival(s)
  const companion=s.makeCompanion.bind(s)
  s.makeCompanion=t=>{
    // A different level's decorative actors must not consume the duel seed.
    Math.random=gameRandom
    const p=companion(t)
    Math.random=fixture
    p.floor=plane;p.collide=()=>false;p.field=s.field
    return p
  }
  const ticks=opponent===3||opponent<0?7200:5400
  write('U',name,ticks,opponent,style,level)
  for(let k=0;k<ticks;k++) {
    const kill=(opponent===3||opponent<0)&&(k===1544||k===3973)
    if(kill) {
      const t=s.targets[0]
      t.hp=0;t.respawn=3
      s.threats=s.threats.filter(o=>o.started)
      s.warned=false;s.next=7
    }
    s.fly=()=>{
      const p=vec(-1380+Math.min(2030,k*dt*90),0,601)
      s.vel.copy(p).sub(s.pos).divideScalar(dt)
      s.pos.copy(p)
    }
    s.step(dt,{key:()=>0})
    write('V',...xyz(s.pos),+kill)
    const cues=alertList(s),cue=cues[0],t=s.targets[0],rot=new Euler(t.pitch,-t.yaw,-t.bank,'YXZ')
    obs(name,k,s.energy,s.score,s.dodges,s.shields,s.wave,s.warned?s.pendingType:0,s.next,s.duelShot,
      frames.indexOf(t.airframe),t.hp,...xyz(t.pos),...xyz(vec(1,0,0).applyEuler(rot)),
      ...xyz(vec(0,0,1).applyEuler(rot)),s.effects.length,s.threats.filter(o=>o.started).length,
      cues.length,cue?.rank??0,cue?(cue.object.type??10):0,cue?.progress??0)
  }
  Math.random=gameRandom
}

// A sharp discontinuity distinguishes the original ±32 m/s patrol from
// an extra terrain clamp. Each kind is compared by position and orientation.
const stepped=(_,z)=>-z>=230||-z< -120?301:1
for(const mode of [1,2])for(const variant of [0,8,9]) {
  const name='A-'+mode+'-'+variant
  if(!filter.test(name))continue
  const types=variant?[variant]:[1,2,3,4,5,6,7,8,9]
  const s=setup(mode,0,{exercise:{types,road:false,aa:false,laser:false}})
  s.variant=variant
  s.pos.copy(vec(0,0,61))
  s.floor=stepped
  const gameRandom=Math.random
  Math.random=lcg(4^0x41534654)
  initAirPatrol(s)
  Math.random=gameRandom
  const ticks=5400
  write('A',name,ticks,mode,1,types.reduce((m,n)=>m|(1<<(n-1)),0))
  for(let k=0;k<ticks;k++) {
    const kill=mode===2&&k===715?0:-1
    if(kill>=0) {s.airPatrol[kill].hp=0;s.airPatrol[kill].respawn=7.5}
    s.pos.copy(vec(1410*Math.sin(k*dt*.22),1050*Math.sin(k*dt*.37),61))
    s.step(dt,{key:()=>0})
    write('X',...xyz(s.pos),kill,100)
    const pose=kind=>{
      const t=s.airPatrol.find(a=>a.kind===kind)
      if(!t)return Array(10).fill(0)
      const rot=new Euler(t.pitch,-t.yaw,-t.bank,'YXZ')
      return [t.hp,...xyz(t.pos),...xyz(vec(1,0,0).applyEuler(rot)),...xyz(vec(0,0,1).applyEuler(rot))]
    }
    obs(name,k,...pose('heavy'),...pose('jet'))
  }
}
// Use the old Flight constructor and distribute() to resolve the original
// trajectories. The native side receives neither the routes nor their phases.
for(const level of [0,1,2]) {
  const name='F-'+level
  if(!filter.test(name))continue
  const gameRandom=Math.random
  Math.random=lcg(4^0x41534654)
  const s=new Flight(0,level,0,{...defaults,airframe:'jet',terrain:'coast',duration:0})
  Math.random=gameRandom
  s.targets=s.targets.filter(t=>t.airframe)
  s.floor=stepped;s.supplySites=[];s.armed=false
  s.observe=s.fly=s.steer=()=>{}
  const ticks=6000
  write('F',name,ticks,0,level,0)
  for(let k=0;k<ticks;k++) {
    const kill=k===1385?17:-1
    if(kill>=0) {
      const t=s.targets.find(t=>t.i===kill)
      t.hp=0;t.respawn=7.5
    }
    s.opt.groundPace=[0,100,180,63,0,125][Math.floor(k/1000)]
    s.step(dt,{key:()=>0})
    write('X',...xyz(s.pos),kill,s.opt.groundPace)
    obs(name,k,...s.targets.flatMap(t=>[t.hp,...xyz(t.pos),Math.cos(t.angle),Math.sin(t.angle)]))
  }
}

// Field-by-field checks of all 24 input rows plus all active player,
// incoming and ground damage calls. Keep the shared jet/heavy cards distinct.
const targets=[
  ...frames.map(airframe=>({category:'air',kind:'air',airframe})),
  {category:'armor',kind:'aa'},{category:'light',kind:'standard'},{category:'light',kind:'runner'},
  ...['armor','tank','lightTank','hauler'].map(kind=>({category:'armor',kind})),
  ...['dummy','infantry','laser'].map(kind=>({category:'dummy',kind})),
]
const waveIndex=new Map([[12,1],[13,2],[14,3],[15,4],[16,5],[17,6],[18,7],[8,8],[7,9],[19,9]])
const groundKeys=['aa','runner','tank','lightTank','hauler']
if(filter.test('M-fields')) {
  write('M','M-fields')
  for(let id=1;id<=24;id++) {
    const slot=slots.find(slot=>slot[0]===id)
    const key=id===7?'heavyAir':id===19?'jetAir':id>=20?groundKeys[id-20]:
      id>=12?['stinger','at4','aaPair','javelin','aaRadar','at4','footWire'][id-12]:weapons[id]
    const opt={...defaults,airframe:frames[slot?.[1]??0],data210:true,data212:true}
    const player=slot?shotProfile(0,opt,[slot.at(-1)]):null
    const wave=waveIndex.has(id)?incomingFor(opt,waveIndex.get(id),opt.airframe):null
    const row=rows210[key]
    const motor=wave?.silent?null:row
    const scored=player?.id??key
    const amounts=targets.map(t=>scoreFor(scored,t,hitData(opt,scored)))
    const turn=frame=>row.turn?turnRate(row,frame)*180/Math.PI:0
    obs('M-fields',id-1,row.speed,player?.speed??wave?.speed??row.top??row.speed,row.range,
      player?.drop??(wave&&!wave.silent?0:row.gravity),row.flat,row.interval,player?.spread??0,
      (row.heat??0)/100,(row.cool??0)/100,row.overheat??0,row.capacity??0,row.reload??0,
      wave?.lock??player?.lock??0,player?.lockTime??0,player?.lockAngle??0,row.delay??0,motor?.acc??0,
      row.turn??0,turn('jet'),turn('transport'),row.seekAfter??0,wave?.terminal??player?.terminal??0,
      row.cone??0,wave?.wait??0,row.loft??0,row.ascent??0,row.up??0,row.tilt??0,...amounts)
  }
}
for(const d210 of [false,true])for(const d212 of [false,true])for(const classic of [false,true]) {
  const tag=[+d210,+d212,+classic].join('')
  const opt={...defaults,data210:d210,data212:d212,scoring:classic?'classic':'viewer'}
  for(const level of [0,1,2]) {
    const name='N-'+tag+'-'+level
    if(!filter.test(name))continue
    write('N',name,+d210,+d212,+classic,level)
    const player=slots.flatMap(slot=>{
      const p=shotProfile(0,{...opt,airframe:frames[slot[1]]},[slot.at(-1)])
      return targets.map(t=>pointsFor(p,t))
    })
    const cost=(source,frame,type)=>waveCost({opt,airframe:frame,difficulty:level},{type,source})
    const wave=[1,2,3,4,5,6,7,8,9,19].flatMap(id=>frames.map(frame=>
      cost({airframe:id===19?'jet':'heavy'},frame,id===19?9:id)))
    const ground=groundKeys.flatMap(kind=>frames.map(airframe=>groundCost({opt,airframe},{kind})))
    obs(name,0,...player,...wave,...ground)
  }
  const name='H-'+tag
  if(!filter.test(name))continue
  const ids=[0,...Object.keys(maps).map(Number),999999]
  write('H',name,+d210,+d212,+classic,1,ids.length,...ids)
  for(const [index,mapRule] of ids.entries()) {
    const s=setup(0,0,{...opt,mapRule})
    s.energy=60;s.special();s.repair();s.step(dt,{key:()=>0})
    obs(name,index,mapRule,s.phase,s.cool,s.repairLeft,s.repairCool,s.energy)
  }
}

// Station transitions include the exact legacy radius / enhanced box
// boundaries, linger through the shared cooldown, and a second centre.
for(const [d210,d212] of [[true,true],[true,false],[false,true]]) {
  const name='P-supply-'+(+d210)+(+d212)
  if(!filter.test(name))continue
  const s=setup(0,0,{data210:d210,data212:d212,loadouts:{jet:['cannon30','rocket70']}})
  s.energy=25
  s.setSlot(1)
  s.supplySites=[vec(0,0,45),vec(400,0,45)]
  const t={id:1,kind:'standard',category:'light',hp:100,full:100,respawn:0,
    stationary:true,pos:vec(-480,0,45)}
  s.targets=[t]
  begin(s,name,5,t.pos)
  for(let k=0;k<5400;k++) {
    const x=k<115?105.01:k<235?105:k<310?40.01:k<380?40:k<450?0:
      k<1050?400:k<1310?240:k<4980?0:400
    s.pos.copy(vec(x,0,45))
    tick(s,name,k,{fire:true,at:t.pos})
  }
}

// Isolate swept hull contacts from weapon speeds. Native controls describe
// the same segment and previous/current poses. No expected hit reaches C++.
for(const [frame,d210] of [[0,true],[0,false],[1,true],[2,true],[3,true]]) {
  const name='K-'+frames[frame]+'-'+(+d210)
  if(!filter.test(name))continue
  const rand=lcg(399),signed=()=>2*rand()-1
  const ticks=7200
  write('K',name,ticks,frame,+d210)
  for(let k=0;k<ticks;k++) {
    const center=vec(0,0,150)
    const last=vec(signed(),signed(),150+signed())
    const angles=[signed()*Math.PI,signed()*1.56,signed()*Math.PI]
    const before=angles.map(v=>v+.15*signed())
    const start=vec(9*signed(),7*signed(),150+4*signed())
    const end=start.clone().add(vec(8*signed(),5*signed(),3*signed()))
    const previousPose={centre:last,
      inverse:new Quaternion().setFromEuler(new Euler(before[1],-before[0],-before[2],'YXZ')).invert()}
    const t={pos:center,yaw:angles[0],pitch:angles[1],bank:angles[2],previousPose,
      airframe:frames[frame],opt:{data210:d210,modelDetail:'viewer'}}
    write('Z',...xyz(start),...xyz(end),...xyz(last),...before,...xyz(center),...angles)
    obs(name,k,+touchesHull(t,start,end))
  }
}
