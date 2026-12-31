// Exercising numeric methods only: never import or start the browser game.
'use strict';
const path=require('node:path'), fs=require('node:fs'), vm=require('node:vm');
const base=path.resolve(__dirname,'../../../../../../ASUE');
function read(p){return fs.readFileSync(path.join(base,p),'utf8')}
function pure(file,a,b){
  const s=read('Project/src/'+file+'.js').split(/\r?\n/).slice(a-1,b).join('\n').replace(/^export /gm,'');
  if(/\brequire\s*\(|\bimport\b|\beval\s*\(|\bwindow\.|\bfetch\s*\(|=>\s*document/.test(s))throw Error('unexpected dependencies');
  return s
}
const ctx=vm.createContext(Object.create(null),{codeGeneration:{strings:false,wasm:false}});
const step=(code)=>vm.runInContext(code,ctx,{timeout:15000});
ctx.jet=JSON.parse(read('Project/assets/motion/jet-cruise16.json'));
ctx.rotors=JSON.parse(read('Project/assets/motion/rotor64.json'));
ctx.shared=JSON.parse(read('Project/assets/motion/client210.json')).curves;
ctx.cases=JSON.parse(fs.readFileSync(path.join(__dirname,'scenarios.json'),'utf8'));
step("("+(function vectorAdapter(){
 class Euler{constructor(x,y,z,order){Object.assign(this,{x,y,z,order})}}
 class Quaternion{
   constructor(){this.x=this.y=this.z=0;this.w=1}
   setFromEuler(e){this.x=this.y=this.z=0;this.w=1;
     for(const i of e.order){
       const axis=i==='X'?new Vector3(1,0,0):i==='Y'?new Vector3(0,1,0):new Vector3(0,0,1);
       this.multiply(new Quaternion().setFromAxisAngle(axis,e[i.toLowerCase()]))
     }
     return this
   }
   setFromAxisAngle(v,a){let k=Math.sin(a/2);this.x=v.x*k;this.y=v.y*k;this.z=v.z*k;this.w=Math.cos(a/2);return this}
   multiply(q){return this.product(this,q)}
   premultiply(q){return this.product(q,this)}
   product(a,b){
     const {x,y,z,w}=a,{x:i,y:j,z:k,w:l}=b;
     this.x=w*i+x*l+y*k-z*j;this.y=w*j+y*l+z*i-x*k;this.z=w*k+z*l+x*j-y*i;this.w=w*l-x*i-y*j-z*k;
     return this
   }
 }
 class Vector3 {
   constructor(x=0,y=0,z=0){this.set(x,y,z)}
   clone(){return new Vector3(this.x,this.y,this.z)}
   set(x,y,z){Object.assign(this,{x,y,z});return this}
   copy(v){return this.set(v.x,v.y,v.z)}
   dot(v){return v.x*this.x+v.y*this.y+v.z*this.z}
   length(){return Math.sqrt(this.dot(this))}
   multiplyScalar(a){return this.set(a*this.x,a*this.y,a*this.z)}
   addScaledVector(v,k){return this.set(this.x+k*v.x,this.y+k*v.y,this.z+k*v.z)}
   normalize(){return this.multiplyScalar(1/(this.length()||1))}
   setLength(m){return this.normalize().multiplyScalar(m)}
   clampLength(lo,hi){const m=this.length();return this.normalize().multiplyScalar(Math.min(hi,Math.max(lo,m)))}
   cross(v){let {x,y,z}=this;return this.set(y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x)}
   lerp(v,k){return this.set(this.x+k*(v.x-this.x),this.y+k*(v.y-this.y),this.z+k*(v.z-this.z))}
   applyQuaternion(q){const u=new Vector3(q.x,q.y,q.z);const t=u.clone().cross(this).multiplyScalar(2);return this.addScaledVector(t,q.w).addScaledVector(u.cross(t),1)}
   applyEuler(e){return this.applyQuaternion(new Quaternion().setFromEuler(e))}
 }
 Object.assign(globalThis,{Euler,Quaternion,Vector3});
}).toString()+")()");
step("const craft=("+pure("tuning",5,12).replace('const craft=','')+");const padDefaults={}; const region={x:1200,z:1500};\n"+
pure("flight",30,30)+"\n"+pure("flight",35,119)+"\n"+
"const lensGain=()=>1,seatGain=()=>1,pitchGain=()=>1;\n"+
"const {cruise16,fullCruise16,cruiseDrive,cruisePointer,lift16,sample16}=((data)=>{"+pure("jet-cruise",5,110)+"\nreturn {cruise16,fullCruise16,cruiseDrive,cruisePointer,lift16,sample16}})(jet)\n"+
"const {newEngine,flyCruise16}=((data)=>{"+pure("jet-energy",5,75)+"\nreturn {newEngine,flyCruise16}})(jet)\n"+
"const {motion64,rotorLag64,balance64,pointer64,transportDrive64,advanceRotor64,rotorForces64,transportCruise64}=((data,sample)=>{"+pure("rotor64",6,196)+"\nreturn {motion64,rotorLag64,balance64,pointer64,transportDrive64,advanceRotor64,rotorForces64,transportCruise64}})(rotors,sample16)\n"+
pure("jet-motion",11,21)+"\n"+
"class Formula {event(){} crash(){throw Error('collision in free-flight probe '+this.tag+' '+this.time)}\n"+pure("flight",347,352)+"\n"+pure("flight",433,434)+"\n"+
pure("flight",701,936)+"\n}\n"+pure("flight",973,1173)+"\n}\n");
const physics=step("("+(function run(){
  const table=['id,t,x,y,z,vx,vy,vz,nx,ny,nz,ux,uy,uz,blend,throttle,heat,boost,rpm,pitchrate,rollrate,yawrate,cool']
  for(const spec of cases){
    const id=['jet','scout','heavy','transport'][spec.model],dt=1/120;
    const opt={...defaults,...(spec.opt==='classic'?presets.classic:presets.kiana),airframe:id,data210:true,keyMouse:spec.opt!=='classic',cruise16:spec.opt==='v214'?'v214':true}
    let s=Object.assign(new Formula(),{
      tag:spec.id,time:0,airframe:id,frame:craft[id],opt,vertical:!!spec.model,vtolBlend:+!!spec.model,boost:false,boostHeat:0,boostHot:false,throttle:0,
      drives:Array.from({length:3},()=>({keys:0,pointer:0,press:0,stick:0,spool:0})),
      pilot:false,freeLook:false,zoom:0,headReturn:null,viewBank:0,returnHeading:null,rotorMotion:null,lowSpeed:false,
      pitch:spec.pitch*radians,bank:spec.roll*radians,yaw:spec.yaw*radians,pitchRate:0,rollRate:0,turn:0,headingRate:0,
      pos:vec(0,spec.alt,0),vel:vec(spec.vy,spec.vz,-spec.vx),floor:()=>0,peak:spec.alt,invulnerable:0,cameraLift:0
    });
    s.jetEngine=fullCruise16(s)?newEngine():null;s.clearPointer();
    for(let t=0;t<spec.n;t++){
      const pressed=new Set(spec.keys.filter(([k,a,b])=>a<=t&&t<b).map(([k])=>k));
      if(pressed.has('z'))s.toggleMode();
      const control={key:key=>+pressed.has(({KeyW:'w',KeyS:'s',KeyA:'a',KeyD:'d',KeyE:'r',KeyQ:'l',ArrowDown:'p',ArrowUp:'n',ShiftLeft:'boost',Balance:'level',Space:'space'})[key]),
        pitch:0,roll:pressed.has('analog')?.35:0,yaw:0,lift:0,dx:0,dy:0};
      s.time+=dt;
      s.steer(dt,control);s.fly(dt,control);
      if(s.grounded||s.returnHeading!=null||s.pos.y>=s.frame.ceiling)throw Error('outside isolation '+spec.id+' '+t);
      const attitude=new Euler(s.pitch,-s.yaw,-s.bank,'YXZ');
      const u=vec(0,1,0).applyEuler(attitude),n=vec(0,0,-1).applyEuler(attitude);
      const list=[s.pos,s.vel,n,u].flatMap(v=>[-v.z,v.x,v.y]);
      if(list.some(x=>!isFinite(x)))throw Error(spec.id+' invalid');
      table.push([spec.id,t+1,...list,s.vtolBlend,s.throttle,s.boostHeat,+s.boost,s.jetEngine?.rpm??s.rotorMotion?.rpm??'',s.appliedPitch,s.appliedRoll,s.headingRate,0].join(','))
    }
  }
  return table.join('\n')+'\n';
}).toString()+")()");
fs.writeFileSync(path.join(__dirname,'legacy.csv'),physics);
console.log('numeric steps', physics.trim().split('\n').length-1);
