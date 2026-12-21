import test from 'node:test'
import assert from 'node:assert/strict'
import {MotionKeys,stepFlight} from '../src/motion-keys.js'
import {span} from './input-timing.mjs'

const near=(v,n,e=1e-8)=>assert.ok(Math.abs(v-n)<e,v+' vs '+n)
function rig(){
 const active=new Set()
 const motion=new MotionKeys(id=>active.has(id))
 const edge=(id,on,stamp)=>{
  if(on)active.add(id)
  else active.delete(id)
  motion.changed(id,stamp)
 }
 return {motion,edge}
}
test('a short press and release in the same frame use their actual time and conserve mouse travel',()=>{
 const {motion,edge}=rig()
 edge('KeyA',true,510)
 edge('ArrowDown',true,518)
 edge('KeyA',false,522)
 edge('ArrowDown',false,528)
 edge('Map',true,532)
 const input={dx:139,dy:-72,key:motion.key}
 let h=0,a=0,p=0,both=0,x=0,y=0
 stepFlight({step(dt,{key,dx,dy}){
  assert.ok(dt>0&&dt<=1/120+1e-10)
  assert.equal(key('Map'),1)
  h+=dt;a+=key('KeyA')*dt;p+=key('ArrowDown')*dt
  both+=key('KeyA')*key('ArrowDown')*dt;x+=dx;y+=dy
 }},motion,input,540,.04)
 near(h,.04);near(a,.012);near(p,.01);near(both,.004)
 near(x,139);near(y,-72);near(input.dx,0);near(input.dy,0)
 assert.equal(motion.pending.length,0)
})
test('stalls, boundaries, fixed lesson sampling, future edges and a pause cannot replay old input',()=>{
 const {motion,edge}=rig()
 edge('KeyW',true,180);edge('KeyW',false,350)
 edge('KeyS',true,470);edge('KeyS',false,480)
 edge('KeyE',true,490);edge('KeyE',false,510)
 let time=0,a=0,b=0,c=0
 motion.frame(490,.1,dt=>{
  time+=dt;a+=motion.key('KeyW')*dt;b+=motion.key('KeyS')*dt;c+=motion.key('KeyE')*dt
 })
 near(time,.1);near(a,0);near(b,.01);near(c,0)
 assert.equal(motion.key('KeyE'),1)
 motion.sample(505);assert.equal(motion.key('KeyE'),1)
 motion.sample(510);assert.equal(motion.key('KeyE'),0)
 edge('KeyA',true,518);edge('KeyA',false,540)
 edge('KeyD',true,540)
 motion.sample(530);assert.equal(motion.key('KeyA'),1)
 motion.clear();motion.sample(600)
 assert.equal(motion.key('KeyA'),0);assert.equal(motion.key('KeyD'),0)
})
test('combined bindings can overlap, simultaneous changes do not create phantom steps',()=>{
 const {motion,edge}=rig()
 edge('KeyS',true,20)
 edge('KeyS',true,30)
 edge('KeyQ',true,30)
 edge('KeyS',true,40)
 edge('KeyQ',false,55)
 edge('KeyS',false,55)
 let drop=0,roll=0
 motion.frame(60,.06,dt=>{
  assert(dt>0)
  drop+=motion.key('KeyS')*dt;roll+=motion.key('KeyQ')*dt
 })
 near(drop,.035);near(roll,.025)
})
test('flight termination cuts off further steps in the same frame',()=>{
 const {motion,edge}=rig()
 edge('KeyA',true,300.25);edge('KeyD',true,302)
 let steps=0
 const live={step(){steps++;this.death=true}}
 stepFlight(live,motion,{key:motion.key,dx:14,dy:2},330,.03)
 assert.equal(steps,1)
})
test('the same 100 ms scout tap stays within a narrow angle across draw rates',()=>{
 const old=span(24,100,false)
 assert(old[1]-old[0]>8)
 for(const hz of [24,30,60,75,90,144,165]){
  const [a,b]=span(hz,100)
  assert.ok(b-a<.22)
  near(a,11.75,.19);near(b,11.75,.19)
 }
 const [short,long]=span(24,17)
 assert(short>.18&&long<.26)
})
