import test from 'node:test'
import assert from 'node:assert/strict'
import {Scene,Vector3,Matrix4} from 'three'
import {supplySites,supplyRadius,supplyDelay,supplyHeal,supplyHitPause,updateSupply} from '../src/supply.js'
import {makeSupplyModels} from '../src/supply-models.js'
import {makeMagazine,takeRound} from '../src/magazine.js'
import {floorAt,region} from '../src/region.js'

const state=()=>({
 pos:new Vector3().copy(supplySites[0]),time:0,energy:50,phase:2,repairCool:14,boostHeat:.8,
 magazines:['vehicle','wire','mg762'].map(makeMagazine)
})
const near=(a,b)=>assert(Math.abs(a-b)<1e-7,a+' vs '+b)

test('only four perimeter supply beacons share map coordinates and use one instanced mesh',()=>{
 assert.equal(supplySites.length,4)
 const origin=state()
 origin.pos.set(0,350,0)
 updateSupply(origin,1)
 assert.equal(origin.supplySite,null)
 assert.equal(origin.energy,50)
 const scene=new Scene(),model=makeSupplyModels(scene),s=state()
 assert.equal(scene.children.length,1)
 const rings=scene.children[0]
 assert(rings.isInstancedMesh)
 rings.geometry.computeBoundingSphere()
 assert(rings.geometry.boundingSphere.radius<1)
 assert.equal(rings.count,supplySites.length)
 for(const [i,site] of supplySites.entries()){
  near(site.y-floorAt(site.x,site.z),350)
  assert(Math.abs(site.x)+supplyRadius<region.x)
  assert(Math.abs(site.z)+supplyRadius<region.z)
  const m=new Matrix4()
  rings.getMatrixAt(i,m)
  assert(new Vector3().setFromMatrixPosition(m).distanceTo(site)<1e-4)
  s.pos.copy(site)
  updateSupply(s,.05)
  assert.equal(s.supplySite,site)
  assert(!s.supplyReady)
  model.tick(s)
 }
 assert.equal(scene.children[0],rings)
})

test('a half-second stay fills all ammo slots once and leaves heat and ability clocks intact',()=>{
 const s=state(),[a,b,c]=s.magazines
 for(const m of [a,b,c])takeRound(m)
 const heat={...c}
 for(let i=0;i<59;i++)updateSupply(s,1/120)
 assert(!s.supplyReady)
 assert.equal(b.rounds,b.capacity-1)
 updateSupply(s,1/120)
 assert(s.supplyReady)
 assert.equal(s.supplyTime,.5)
 assert.equal(s.energy,50)
 for(const m of [a,b])assert.deepEqual([m.rounds,m.reload],[m.capacity,0])
 assert.deepEqual(c,heat)
 assert.deepEqual([s.phase,s.repairCool,s.boostHeat],[2,14,.8])
 takeRound(b)
 updateSupply(s,1)
 assert.equal(b.rounds,b.capacity-1)
 near(s.energy,50+supplyHeal)
 s.pos.y+=supplyRadius+.01
 updateSupply(s,.01)
 assert.deepEqual([s.supplySite,s.supplyTime,s.supplyReady],[null,0,false])
 s.pos.y-=.01
 updateSupply(s,.5)
 assert.equal(b.rounds,b.capacity-1)
 assert(!s.supplyReady&&s.supplyCool>28)
 updateSupply(s,s.supplyCool)
 assert.equal(s.supplyTime,0)
 updateSupply(s,.5)
 assert.equal(b.rounds,b.capacity)
})

test('the three-dimensional boundary is inclusive and switching zones restarts dwell time',()=>{
 const s=state()
 s.pos.x+=supplyRadius
 updateSupply(s,.35)
 assert.equal(s.supplySite,supplySites[0])
 s.pos.z+=1
 updateSupply(s,.25)
 assert.equal(s.supplySite,null)
 s.pos.copy(supplySites[1])
 updateSupply(s,.4)
 s.pos.copy(supplySites[2])
 updateSupply(s,.3)
 assert(!s.supplyReady)
 updateSupply(s,.2)
 assert(s.supplyReady)
})

test('damage pauses only healing and concurrent clocks are frame-rate independent',()=>{
 for(const dt of [1/120,.125,4]){
  const s=state()
  s.supplyPause=supplyHitPause
  takeRound(s.magazines[0])
  for(let i=0;i<Math.round(4/dt);i++)updateSupply(s,dt)
  near(s.energy,50+supplyHeal*(4-supplyHitPause))
  assert.equal(s.magazines[0].rounds,s.magazines[0].capacity)
  const hp=s.energy
  s.supplyPause=3
  updateSupply(s,2.5)
  s.supplyPause=3
  updateSupply(s,3)
  near(s.energy,hp)
  assert.equal(s.supplyPause,0)
  updateSupply(s,20)
  assert.equal(s.energy,100)
 }
})

test('unarmed craft can recover, with pause ticking anywhere and no healing outside',()=>{
 const s=state()
 s.magazines=[]
 s.supplyPause=3
 s.pos.y-=200
 updateSupply(s,4)
 assert.equal(s.energy,50)
 assert.equal(s.supplyPause,0)
 s.pos.copy(supplySites[0])
 updateSupply(s,1)
 near(s.energy,50+(1-supplyDelay)*supplyHeal)
 const snapshot=structuredClone(s)
 for(const dt of [Infinity,NaN,-1,0])updateSupply(s,dt)
 assert.deepEqual(structuredClone(s),snapshot)
})

test('the flight loop connects entry, damage interruption and reset to the same site state',async()=>{
 const {Flight,defaults}=await import('../src/flight.js')
 const s=new Flight(0,0,0,{...defaults,airframe:'heavy',sink:0})
 const input={key:k=>Number(k==='Space'),yaw:0,pitch:0,lift:0,roll:0,dx:0,dy:0}
 const run=n=>{for(let i=0;i<n;i++)s.step(1/120,input)}
 s.pos.copy(supplySites[0]);s.energy=30;s.invulnerable=0
 s.fire()
 assert.equal(s.magazines[0].rounds,s.magazines[0].capacity-1)
 run(60)
 assert(s.supplyReady)
 assert.equal(s.magazines[0].rounds,s.magazines[0].capacity)
 run(120)
 near(s.energy,30+supplyHeal)
 s.damagePlayer(5)
 run(supplyHitPause*120)
 near(s.energy,25+supplyHeal)
 run(60)
 near(s.energy,25+supplyHeal*1.5)
 s.reset()
 assert.deepEqual([s.supplySite,s.supplyReady,s.supplyTime,s.supplyPause],[null,false,0,0])
})

test('staying in range continues healing and cannot refill again until the next 30 s boundary',()=>{
 const s=state(),m=s.magazines[1]
 takeRound(m)
 updateSupply(s,.5)
 assert.equal(m.rounds,m.capacity)
 takeRound(m)
 updateSupply(s,29.99)
 near(s.supplyCool,.01)
 assert.equal(m.rounds,m.capacity-1)
 assert.equal(s.energy,100)
 updateSupply(s,.01)
 assert.equal(m.rounds,m.capacity)
 near(s.supplyCool,30)
})
