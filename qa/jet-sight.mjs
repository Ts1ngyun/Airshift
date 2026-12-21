// Inverted spring-arm and right-click transitions. Geometry only, no HUD.
import {Raycaster} from 'three'
import {Flight,aim} from '../src/flight.js'
import {pilotOptions} from '../src/settings.js'
import {instanceFor} from '../src/local-model.js'
import {makeAirframe} from '../src/airframes.js'
import assert from 'node:assert/strict'

const blocked=[]
let count=0
const optics=[[65,100],[45,150],[110,150],[65,0]]
for(const modelDetail of ['viewer','low','high']){
 const {group}=instanceFor('jet',pilotOptions({airframe:'jet',modelDetail}))||makeAirframe('jet',modelDetail)
 for(const [fov,follow] of optics){
  const s=new Flight(0,1,0,pilotOptions({airframe:'jet',modelDetail,duration:0,fov,follow}))
  s.targets=[]
  for(const keys of [['ArrowDown'],['ArrowUp'],['KeyQ'],['KeyD','ArrowDown','KeyQ']]){
   s.spawn()
   const ctl={dx:0,dy:0,lift:0,pitch:0,yaw:0,roll:0,key:k=>+keys.includes(k)}
   for(let i=0;i<1050;i++){
    s.step(1/120,ctl)
    assert(!s.death)
    if(i%12)continue
    group.position.copy(s.pos)
    group.rotation.set(s.pitch,-s.yaw,-s.bank,'YXZ')
    group.updateMatrixWorld(true)
    for(const zoom of [0,.15,.33,.5,.67,.8,.95,1]){
     const {cam,dir}=aim({...s,zoom})
     if(new Raycaster(cam,dir,.21,60).intersectObject(group).length)
      blocked.push({modelDetail,fov,follow,keys,zoom,t:i/120})
     count++
    }
   }
  }
 }
}
console.log('Sampled',count,'camera poses. Blocked:',blocked.length)
assert.equal(blocked.length,0,JSON.stringify(blocked.slice(0,5)))
