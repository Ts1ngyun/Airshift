import {globSync,readFileSync,writeFileSync} from 'node:fs'
import {join} from 'node:path'
import assert from 'node:assert/strict'
// Positions and first index stream in the supplied cooked layouts.
// The AT4 is skeletal. Use its resting projectile only.
const layouts={
 stinger:['props_tactical_StingerMissile678_LAY',1723,5223,1],
 javelin:['BF_Javelin_001_3P_Static',1813,6193,1],
 wire:['TOWATMissile_01_3P',2466,3318,0],
 rocket:['AH_64E_Rocket_3P',2466,3206,0],
 at4:['AT4_01_1P',29048,21636,1],
 shell:['Tankshell_3P',5850,6542,2],
 howitzer:['Howitzer_Shell_01_3P',5668,6120,2]
}
const root=process.argv[2],rounds={}
for(const [key,[name,p,ix,axis]] of Object.entries(layouts)){
 const list=globSync('**/'+name+'.uexp',{cwd:root})
 assert.equal(list.length,1)
 const b=readFileSync(join(root,list[0])),u=i=>b.readUInt32LE(i)
 const n=u(p+4)
 assert.deepEqual([u(p),u(p+8),u(p+12)],[12,12,n])
 const unit=key==='at4'?2:1
 assert.equal(u(ix),unit)
 const indices=Array.from({length:u(ix+4)*unit/2},(_,i)=>b.readUInt16LE(ix+8+i*2))
 assert.ok(indices.length%3===0&&Math.max(...indices)<n)
 const coords=Array.from({length:n},(_,i)=>[0,1,2].map(k=>b.readFloatLE(p+16+i*12+4*k)))
 const dirs=[(axis+1)%3,axis,(axis+2)%3]
 const bounds=dirs.map(k=>{
  const v=coords.map(pt=>pt[k])
  return [Math.min(...v),Math.max(...v)]
 })
 const size=bounds[1][1]-bounds[1][0]
 assert.ok(size>1&&size<500)
 const xyz=coords.flatMap(pt=>dirs.map((k,d)=>{
  const [lo,hi]=bounds[d]
  return Math.round((pt[k]-(d===1?hi:(lo+hi)/2))*16384/size)
 }))
 rounds[key]={xyz,indices}
 console.log(key,indices.length/3)
}
const dest=new URL('../assets/rounds213.json',import.meta.url)
const result=JSON.stringify(rounds)+'\n'
if(process.argv.includes('--check'))assert.ok(result===readFileSync(dest,'utf8'))
else writeFileSync(dest,result)
