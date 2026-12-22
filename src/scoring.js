// AIRSHIFT scoring. Only the named practice categories are mapped to the
// public viewer. See 数据与靶标.md for the exact snapshot and assumptions.
// Columns: Default, LightMiddle, Middle, LittleBird, Light, CSV35. The
// last column is a separate, fictional cardboard target in AIRSHIFT.
import {hitData,hitParts,aircraftKey} from './client212.js'
export const clearScore=500
const columns=['light','runner','armor','air','heavy','transport','dummy']
const tanks={
 mg762:[0,0],cannon20:[12,12],infantry:[18,18],ground:[340,340],vehicle:[70,70],wire:[200,230],
 cannon25:[0,0],cannon30:[15,16.5],rocket70:[50,62.5],jetRadar:[300,345],airMissile:[180,180]
}
const rows={
 mg762:     [14.5,7.25,0,18.85,10.15,7.25,10],
 cannon20:  [80,24,16,60,40,28,14],
 infantry:  [180,80,22,240,100,40,50],
 ground:    [850,612,374,680,680,306,60],
 vehicle:   [350,280,105,700,350,175,30],
 wire:      [1200,1000,250,1200,1200,600,55],
 cannon25:  [100,40,0,40,25,14.4,14],
 cannon30:  [63,49.5,18,82.5,49.5,27,22],
 rocket70:  [270,210,65,405,285,80,30],
 jetRadar:  [1500,660,390,450,300,201,45],
 airMissile:[1125,337.5,225,675,450,270,67.5]
}
const byTarget=Object.fromEntries(Object.entries(rows).map(([id,values])=>
 [id,Object.fromEntries(columns.map((key,i)=>[key,key==='dummy'?values[i]:values[i]/10]))]))
export function markerKey(t){
 if(t.category==='armor'&&['tank','lightTank'].includes(t.kind))return t.kind
 if(t.category==='light'&&t.kind==='runner')return 'runner'
 if(t.category==='air'&&['heavy','transport'].includes(t.airframe))return t.airframe
 return t.category
}
export function scoreFor(id,t,hit){
 const key=markerKey(t)
 const total=key==='tank'||key==='lightTank'?(tanks[id]?.[key==='tank'?0:1]??0)/10:
  columns.includes(key)?byTarget[id]?.[key]??0:0
 return hitParts(hit,key,total)?.total??total
}
// Game HP before normalising to a 100-point bar. The laser exercise uses
// the AT4 entry as an estimate. Separate AA and F-45A radar rows.
const waves=[null,[650,650,520],[1001.7,1001.7,432],[680,680,306],[937.5,937.5,312.5],
 [300,250,200],[1001.7,1001.7,432],[1187.2,1187.2,320],[450,300,201],[675,450,270]]
const waveIds=[null,'stinger','at4','aaPair','javelin','aaRadar','at4','footWire','jetRadar','heavyAir']
export function waveCost(s,o){
 if(s.opt.scoring==='classic')return [18,25,34][s.difficulty]
 const id=o.type===9&&(o.source?.airframe??o.source?.kind)==='jet'?'jetAir':waveIds[o.type]
 const parts=hitParts(hitData(s.opt,id),aircraftKey(s.airframe))
 if(parts)return parts.total
 return waves[o.type][s.airframe==='heavy'?1:s.airframe==='transport'?2:0]/10
}
export const concise=n=>Number(n.toFixed(3))

// Viewer exercise rows 44, 35, 62, 7 and 26. Each entry is already in percent.
const patrol={aa:[14,9,3.5],hauler:[32.5,19.5,10.4],runner:[3,2,1.8],tank:[85,68,39.1],lightTank:[107.5,107.5,39.775]}
export function groundCost(s,source){
 const parts=hitParts(hitData(s.opt,source.kind),aircraftKey(s.airframe))
 if(parts&&s.opt?.scoring!=='classic')return parts.total
 return patrol[source.kind][s.airframe==='heavy'?1:s.airframe==='transport'?2:0]
}
