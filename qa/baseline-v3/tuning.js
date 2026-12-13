// AIRSHIFT game coefficients. None are data from a game client.
export const craft={
 scout:{name:'侦察直升机',pitch:1,roll:1,yaw:1,vtol:false,handling:1.16,mass:1.05,lift:13.1,sink:6.15,drag:.18,follow:.16},
 heavy:{name:'突击直升机',pitch:.78,roll:.89,yaw:.72,vtol:false,handling:.72,mass:.88,lift:10.9,sink:7.6,drag:.22,follow:.11},
 jet:{name:'战斗机',pitch:.79,roll:.8,yaw:.58,vtol:true,handling:.84,mass:.91,lift:11.5,sink:7.1,drag:.21,follow:.25,
   cruise:89,top:128,extra:36,min:27,transition:1.55,wing:[1.15,1.06,.39]},
 transport:{name:'倾转运输机',pitch:.58,roll:.51,yaw:.54,vtol:true,handling:.56,mass:.74,lift:9.8,sink:7.5,drag:.27,follow:.08,
   cruise:57,top:78,extra:14,min:18,transition:2.35,wing:[.66,.68,.34]}
}
// Each trainer keeps the same three practice actions. Only the geometry,
 // responsiveness and target-distance budgets vary across airframes.
const limits={
 scout:[900,720,780,500],heavy:[650,700,840,500],
 jet:[1050,850,730,350],transport:[600,640,720,420]
}
const shots=[
 {name:'速射脉冲',speed:680,drop:14,interval:.105,damage:1},
 {name:'弧线火箭',speed:255,drop:26,interval:.33,damage:2},
 {name:'空地追踪',speed:165,drop:0,interval:2.3,damage:4}
]
export function shotProfile(slot,opt){
 const p=shots[slot],factor=(opt.rangeScale??100)*.01
 const sizes=limits[opt.airframe]||limits.scout
 const range=Math.round(sizes[slot]*factor)
 const lock=slot===2?Math.min(range,opt.lockLimit||Math.round(sizes[3]*factor)):0
 return {...p,speed:p.speed*(opt.travelScale??100)*.01,drop:p.drop*(opt.dropScale??100)*.01,
  range,lock}
}
// Pursuit games share an arena and score. Each entry supplies a distinct path and time budget.
export const incoming=[
 null,
 {name:'地空追踪',span:310,range:472,speed:101,turn:3.35,wait:1.05,color:'#ff7047'},
 {name:'空空追踪',span:390,range:544,speed:149,turn:2.4,wait:.8,color:'#ffc336'},
 {name:'雷达双发',span:360,range:506,speed:132,turn:2.85,wait:.46,color:'#ff78d2'},
 {name:'线控挑战',span:330,range:445,speed:122,turn:1.37,wait:.32,color:'#72e7ff'}
]
