import test from 'node:test'
import assert from 'node:assert/strict'
import {padDefaults,padValues,readPad,FlightPad,combinePad} from '../src/flight-pad.js'
import {pilotOptions,Settings,selectFrame} from '../src/settings.js'
import {MotionKeys,stepFlight} from '../src/motion-keys.js'
import {Flight} from '../src/flight.js'
import {authorBindings} from '../src/bindings.js'
const config={...padDefaults,padLayout:'standard'}
const device=()=>({mapping:'standard',connected:true,index:0,id:'fixture',axes:[0,0,0,0],
 buttons:Array.from({length:17},()=>({value:0,pressed:false}))})
const near=(a,b)=>assert(Math.abs(a-b)<1e-7,a+' vs '+b)
test('controllers are optional, failure is silent, unknown layouts remain disabled',()=>{
 const d=device(),bad={...d,mapping:''}
 assert.equal(readPad({getGamepads:()=>[null,bad,d]}),d)
 assert.equal(readPad({getGamepads(){throw Error()}}),null)
 assert.equal(readPad({getGamepads:()=>[bad,{...d,connected:false}]}),null)
 const pad=new FlightPad()
 assert.equal(pad.sample(d,pilotOptions(),'jet'),null)
 assert.equal(pad.armed,false)
 assert.equal(pad.sample(bad,config,'jet'),null)
 const o=pilotOptions({padLayout:'__proto__',padPitch:'no',padDeadzone:70})
 for(const [key,v] of Object.entries(padDefaults))assert.equal(o[key],v)
})
test('settings save globally across all four aircraft, including the transport fallback',()=>{
 const o=pilotOptions({...config,padDeadzone:23,padLayout:'traditional',padPitch:'pull'}),profiles={}
 const panel=new Settings(null,o,authorBindings(),()=>true)
 panel.tab='pad'
 for(const id of ['scout','heavy','jet','transport']){
  selectFrame(o,profiles,id)
  assert.equal(o.padLayout,'traditional');assert.equal(o.padDeadzone,23);assert.equal(o.padPitch,'pull')
  const markup=panel.html(true)
  assert(markup.includes('RT 加 / LT 减')&&!/undefined|NaN/.test(markup))
  assert.equal(markup.includes('切换飞行模式'),['jet','transport'].includes(id))
 }
})
test('standard/left-handed/thumbstick roles, invert, neutral zone and analog triggers',()=>{
 const d=device()
 d.axes=[.12,-.56,1,-1]
 d.buttons[10].pressed=true
 const a=padValues(d,config,'heavy')
 near(a.yaw,0);near(a.lift,.5);near(a.roll,1);near(a.pitch,1);assert(a.assist&&!a.seat)
 const b=padValues(d,{...config,padLayout:'left',padPitch:'pull'},'jet')
 near(b.roll,0);near(b.pitch,-.5);near(b.yaw,1);near(b.lift,1);assert(!b.assist&&b.seat)
 d.buttons[7].value=.8;d.buttons[6].value=.24
 const o={...config,padLayout:'traditional'}
 const c=padValues(d,o,'jet'),e=padValues(d,o,'heavy')
 near(c.lift,.5);near(c.roll,0);near(c.yaw,1);near(e.yaw,0);near(e.roll,1)
 d.buttons[7].value=0;d.buttons[6].value=1
 near(padValues(d,o,'jet').lift,-1)
})
test('re-centre after connecting, resuming or changing layout, no repeated button or phantom seat on reconnect',()=>{
 const d=device(),p=new FlightPad(),sample=()=>p.sample(d,config,'jet')
 d.buttons[11].pressed=true
 assert.equal(sample(),null);assert.equal(sample(),null)
 d.buttons[11].pressed=false;d.axes[1]=.6
 assert.equal(sample(),null)
 d.axes[1]=0;assert.equal(sample(),null)
 d.buttons[11].pressed=d.buttons[1].pressed=true
 const one=sample(),two=sample()
 assert(one.seat&&one.mode&&!two.seat&&!two.mode)
 assert.equal(p.sample(null,config,'jet'),null);assert.equal(sample(),null)
 d.buttons[11].pressed=d.buttons[1].pressed=false
 sample();assert(!sample().mode)
 d.buttons[1].pressed=true;p.reset();assert.equal(sample(),null)
 d.buttons[1].pressed=false;sample()
 d.axes[1]=1
 assert.equal(p.sample(d,{...config,padLayout:'left'},'jet'),null)
})
test('keys take priority by axis at each timestamp, with independent mouse movement and no retained stick',()=>{
 const motion=new MotionKeys(()=>true)
 motion.changed('KeyA',116)
 motion.move(2,5,107);motion.move(4,8,119)
 const input={key:motion.key,dx:6,dy:13,lift:0,yaw:0,roll:0,pitch:0}
 const pad={yaw:1,roll:.4,lift:.5,pitch:.2,assist:true}
 let time=0,x=0,y=0
 stepFlight({airframe:'jet',step(dt,c){
  assert.equal(c.yaw,c.key('KeyA')?0:1)
  assert(c.key('ShiftLeft'));assert.equal(c.lift,.5);assert.equal(c.roll,.4)
  time+=c.yaw*dt;x+=c.dx;y+=c.dy
 }},motion,input,132,.032,pad)
 near(time,.016);near(x,6);near(y,13)
 for(const axis of ['yaw','pitch','lift','roll','dx','dy'])near(input[axis],0)
 assert.equal(input.key('ShiftLeft'),0)
 assert.equal(combinePad(input,null,'scout'),input)
})
test('game steering consumes the stick axes with the same signs in each plane',()=>{
 for(const airframe of ['scout','heavy','jet','transport']){
  const s=new Flight(0,1,0,pilotOptions({airframe,...config}))
  const d=device();d.axes=[.7,-.8,-.65,-.7]
  const c=combinePad({key:()=>0,dx:0,dy:0},padValues(d,config,airframe),airframe)
  for(let i=0;i<24;i++){s.steer(1/120,c);s.fly(1/120,c)}
  assert(s.turn>0&&s.pitchRate<0&&s.rollRate<0&&s.throttle>0)
 }
})
