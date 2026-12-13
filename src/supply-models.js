import * as T from 'three'
import {supplySites} from './supply.js'

// A small medical cross at the centre of each site. Its size is visual
// only, independent of the distance at which service becomes available.
function beaconGeometry(){
 const vertices=[],colours=[]
 function bar(x,y,c){
  for(const [a,b] of [[-1,-1],[1,-1],[1,1],[-1,-1],[1,1],[-1,1]]){
   vertices.push(a*x,b*y,0)
   colours.push(c,c,c)
  }
 }
 bar(.5,.19,.045);bar(.19,.5,.045)
 bar(.43,.115,1);bar(.115,.43,1)
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.Float32BufferAttribute(vertices,3))
 g.setAttribute('color',new T.Float32BufferAttribute(colours,3))
 return g
}
export function makeSupplyModels(scene){
 const material=new T.MeshBasicMaterial({vertexColors:true,side:T.DoubleSide,depthWrite:false,fog:false})
 const beacons=new T.InstancedMesh(beaconGeometry(),material,supplySites.length)
 beacons.name='Airshift supply zones'
 beacons.frustumCulled=false
 beacons.instanceMatrix.setUsage(T.DynamicDrawUsage)
 const matrix=new T.Matrix4(),tint=new T.Color(),scale=new T.Vector3(),facing=new T.Quaternion()
 for(const [i,site] of supplySites.entries()){
  beacons.setMatrixAt(i,matrix.makeTranslation(site.x,site.y,site.z))
  beacons.setColorAt(i,tint.setHex(0x6bffce))
 }
 beacons.instanceColor.setUsage(T.DynamicDrawUsage)
 scene.add(beacons)
 return {tick(s,camera){
  if(camera)facing.copy(camera.quaternion)
  for(const [i,site] of supplySites.entries()){
   const distance=(camera?.position||s.pos).distanceTo(site)
   const size=s.supplySite===site||distance<12?0:Math.min(distance*.029,33)
   beacons.setMatrixAt(i,matrix.compose(site,facing,scale.setScalar(size)))
   beacons.setColorAt(i,tint.setHex(s.supplyCool>0?0xa1b2b6:0x6bffce))
  }
  beacons.instanceMatrix.needsUpdate=beacons.instanceColor.needsUpdate=true
 }}
}
