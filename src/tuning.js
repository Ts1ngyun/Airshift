import {hitData} from './client212.js'
import {weaponBase,waveProfile} from './client210.js'
import {scoreFor} from './scoring.js'
// AIRSHIFT movement and animation coefficients.
export const craft={
 scout:{model:'MH-33D',name:'侦察直升机',alias:'小鸟',ceiling:600,pitch:1,roll:1,yaw:1,vtol:false,handling:1.16,mass:1.05,lift:15.065,sink:6.15,drag:.18,follow:.16},
 heavy:{model:'AH-1035D',name:'突击直升机',alias:'武直',ceiling:600,pitch:.78,roll:.865,yaw:.72,vtol:false,handling:.69,mass:.88,lift:12.535,sink:7.6,drag:.22,follow:.11},
 jet:{name:'F-45A',alias:'固定翼 / Jet',ceiling:1100,pitch:.79,roll:.8,yaw:.58,vtol:true,handling:.84,mass:.91,lift:13.225,sink:3.2,drag:.21,follow:.25,
   cruise:89,top:350/3.6,extra:100/3.6,min:27,transition:1.55,wing:[1.15,1.06,.39]},
 transport:{name:'运输直升机',model:'CSV-35',alias:'运直',ceiling:800,pitch:.58,roll:.51,yaw:.54,vtol:true,handling:.56,mass:.74,lift:11.27,sink:7.5,drag:.27,follow:.08,
   cruise:57,top:319/3.6,extra:0,min:18,transition:2.35,wing:[.66,.68,.34]}
}
// Only the marked game values came from the player's notes. Remaining
// stats are editable AIRSHIFT practice values, pending in-game footage.
export const racks={
 scout:[['mg762','cannon20'],['infantry','ground']],
 heavy:[['vehicle'],['wire','airMissile']],
 jet:[['cannon25','cannon30'],['rocket70','airMissile','jetRadar']],
 transport:[]
}
export const defaultHeight=id=>id==='jet'?600:400
export const openingSeconds=5
export const flightBand={scout:200,heavy:410,jet:600,transport:450}
export const slotNames=['主炮','副炮']
export const lockSeconds=1.1
export const radarCue=100
// A small forward patch on the game screen, shared by the two sides.
export const inRadarPatch=(offset,axis,cone=30)=>offset.dot(axis)>=offset.length()*Math.cos(Math.min(cone/2,15)*Math.PI/180)
// One exercise card serves both the player's loadout and the rival.
const airCard={lock:350,range:800,speed:390}
const lockAngle=12
export const lockSlope=profile=>Math.tan(profile.lockAngle*Math.PI/180)
const vehicles=['light','armor']
const surface=[...vehicles,'dummy']
const allTargets=[...surface,'air']
export const equipment={
 mg762:{name:'7.62 mm 机枪',targets:['light','air'],range:1000,knownRange:true,damage:10,speed:680,drop:14,interval:.105,spread:.0045},
 cannon20:{name:'20 mm 机炮',targets:allTargets,range:600,knownRange:true,damage:14,speed:570,drop:17,interval:.155,spread:.0037},
 infantry:{name:'反步兵火箭弹',targets:surface,range:400,knownRange:true,damage:20,bonus:{dummy:50},speed:255,drop:26,interval:.33,spread:.005},
 ground:{lockTargets:vehicles,keepLock:true,name:'空对地导弹',targets:vehicles,range:780,lock:250,lockAngle,damage:60,knownDamage:true,speed:165,drop:0,interval:1},
 vehicle:{name:'反载具火箭弹',targets:surface,range:725,knownRange:true,damage:30,speed:500,drop:20,interval:.33,spread:.0045},
 wire:{name:'线控导弹',targets:vehicles,range:1000,knownRange:true,wire:true,damage:55,speed:165,drop:0,interval:2.5},
 cannon25:{name:'25 mm 机炮',targets:allTargets,range:1050,damage:14,speed:715,drop:14,interval:.098,spread:.0033},
 cannon30:{name:'30 mm 机炮',targets:allTargets,range:900,damage:22,speed:590,drop:17,interval:.175,spread:.0038},
 airMissile:{name:'空空导弹',targets:['air'],lockTargets:['air'],keepLock:true,...airCard,lockAngle,knownRange:true,damage:67.5,drop:0,interval:1},
 jetRadar:{name:'雷达制导导弹',targets:['air'],terminal:radarCue,range:1100,damage:45,speed:195,drop:0,interval:1},
 rocket70:{name:'70 mm 火箭弹',targets:surface,range:850,damage:30,speed:320,drop:16,interval:.33,spread:.0048}
}
export const targetLabels={light:'轻型车',runner:'突击车',air:'空中靶',heavy:'武直',transport:'运直',armor:'装甲车',dummy:'步兵靶'}
export function slotsFor(id){
 return Object.hasOwn(racks,id)?racks[id]:racks.scout
}
export function loadoutFor(opt){
 const saved=opt.loadouts?.[opt.airframe]
 return slotsFor(opt.airframe).map((allowed,i)=>allowed.includes(saved?.[i])?saved[i]:allowed[0])
}
export function loadoutsFrom(saved){
 const result={}
 for(const airframe of Object.keys(racks)){
  if(racks[airframe].length&&Array.isArray(saved?.[airframe])){
   result[airframe]=loadoutFor({airframe,loadouts:saved})
  }
 }
 return result
}
export function shotProfile(slot,opt,ids=loadoutFor(opt),duel=false){
 const id=ids[slot],p=weaponBase(opt,id,equipment[id])
 if(!p)return null
 const factor=(opt.rangeScale??100)*.01
 const range=Math.round(p.range*factor)
 const feel=opt.feel?.[opt.airframe]?.[id]
 const lock=p.lock?Math.min(range,feel?.lockDistance??p.lock):0
 const speed=p.speed*(opt.travelScale??100)*.01*((feel?.speed??100)/100)
 const drop=p.drop*(opt.dropScale??100)*.01*((feel?.drop??100)/100)
 const interval=p.interval*100/(feel?.rate??100)
 const viewer=opt.scoring!=='classic'
 // The original classic heavy pair had no eligible targets in a duel.
 const targets=duel&&!viewer&&opt.airframe==='heavy'&&!p.lock?[...p.targets,'air']:p.targets
 return {...p,id,hit:hitData(opt,id),range,lock,...(lock?{lockAngle:feel?.lockAngle??p.lockAngle}:{}),speed,drop,interval,viewer,targets}
}
export function pointsFor(p,t){
 if(!p)return 0
 if(p.viewer)return scoreFor(p.id,t,p.hit)
 return p.targets.includes(t.category)?(p.bonus?.[t.category]??p.damage):0
}
export const supports=(p,t)=>pointsFor(p,t)>0
// A crossing marker can absorb a hit without being eligible for a lock.
export const selectable=(p,t)=>supports(p,t)&&(p.terminal?t.category==='air':!p.lock||p.lockTargets.includes(t.category))
// AIRSHIFT encounter cards. Distances are game limits. The timeline
// and icon names are authored here for the training course.
const red='#ff4248'
export const incoming=[
 null,
 {name:'毒刺',code:'单环',source:'ground',originLabel:'步兵',style:'drift',span:305,seconds:2.05,wait:1.3,lock:450,range:800,color:red},
 {name:'镭射 AT4',code:'双线',source:'ground',originLabel:'步兵',style:'rush',span:335,seconds:1.55,wait:2,lock:500,range:1000,laser:true,color:red},
 {name:'防空导弹',code:'双发',source:'aa',originLabel:'LAV-AA',style:'pair',span:355,seconds:1.46,wait:1.2,gap:.38,lock:500,range:1000,color:red},
 {name:'标枪',code:'高抛',source:'ground',originLabel:'步兵',style:'loft',span:302,seconds:6.38,wait:1.75,lock:350,range:450,laser:true,color:red},
 {name:'AA 雷达导弹',code:'低弧',source:'aa',originLabel:'LAV-AA',style:'low',span:348,seconds:4.4,wait:1.45,lock:0,terminal:radarCue,range:1000,estimate:true,color:red},
 {name:'AT4',code:'静默',source:'ground',originLabel:'步兵',style:'drop',silent:true,span:270,seconds:2.05,wait:.72,lock:0,range:700,estimate:true,color:red},
 {name:'步兵线控',code:'波纹',source:'ground',originLabel:'步兵',style:'float',span:282,seconds:5,wait:.9,lock:0,range:800,estimate:true,color:red},
 {name:'F-45A 雷达导弹',code:'斜弧',source:'jet',originLabel:'F-45A',style:'banked',span:405,seconds:3.55,wait:1.55,lock:0,terminal:radarCue,range:1100,estimate:true,color:red},
 {name:'空空导弹',code:'追环',source:'heavy',originLabel:'武直 / F-45A',style:'chase',span:294,seconds:294/airCard.speed,wait:1.05,...airCard,color:red}
]
export const incomingFor=(opt,type,source)=>waveProfile(opt,+type,incoming[type],source)
export function showsAlert(o){
 // A muted object still exists and can collide until its travel ends.
 if(o.dismissed||o.diverted||o.clearTime>=.35-1e-8)return false
 const spec=incoming[o.type]
 if(spec?.terminal)return !!(o.radarCue||o.wasSignalled)
 return !spec?.silent&&(o.type!==7||o.delay<=0)
}
