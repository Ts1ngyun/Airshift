const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert');
const page=fs.readFileSync(process.argv[2],'utf8'),src=page.split('<script>')[1].split('</script>')[0];
let idset=new Set([...page.matchAll(/id="([^"]+)"/g)].map(k=>k[1]));
const els={};
for(const id of idset){
 els[id]={selectedIndex:0,innerHTML:'',value:'',hidden:false,fs:{},setAttribute(k,v){this[k]=v},querySelector(k){return this[k]??={}},add(){},addEventListener(k,f){this.fs[k]=f},getBoundingClientRect(){return {width:Math.random()*730+200}}};
}
let n=0;
els.wireCursor.value=27;els.liftCursor.value=10;els.gain.selectedIndex=1;els.opponent.value='MH33D';els.motion.value='break';els.moment.value=12;
const env={window:{addEventListener(){}},document:{getElementById:id=>els[id]},Option:class{}};
vm.runInNewContext(src,env);
const choice=(id,n)=>{let e=els[id];if(typeof n==='number')e.selectedIndex=n;else e.value=n};
function ok(a,b){for(const x of [a,b]){const txt=els[x].innerHTML;assert(txt.length>50&&!/NaN|undefined|null|Infinity/.test(txt),txt.substring(0,120))}++n}
assert(!els.distances.hidden&&els.distanceNote.textContent.includes('800 米'));
for(let a=0;a<27;++a){
 choice('distanceKind',a);els.distanceKind.fs.change();ok('distanceGraph','distanceRows');
 assert(els.distanceProof.textContent.includes('累计'));
 assert(els.distanceFoot.textContent.includes('弹体编号'));
}
for(let a=0;a<6;++a){
 choice('distanceSide',a);els.distanceSide.fs.change();ok('distanceGraph','distanceRows');
 assert((els.distanceRows.innerHTML.match(/<tr class=/g)||[]).length===[27,14,10,5,3,4][a]);
}
els.sens.fs.click();
for(let i=0;i<4;++i)for(let j=0;j<5;++j)for(let k=0;k<2;++k)for(let l=0;l<4;++l){
 choice('air',i);choice('act',j);choice('scheme',k);choice('gain',l);els.gain.fs.change();ok('senseGraph','senseValues')
}
els.missile.fs.click();
for(let craft of ['MH33D','F45A'])for(let m of ['still','cross','break','flare'])for(let k of ['Jet_air','Heavy_air','Stinger','LaserAT4','Javelin','AA_pair','FootWire','AT4','Jet_radar','AA_radar'])for(let d=0;d<3;++d){
 choice('opponent',craft);choice('motion',m);choice('kind',k);choice('dimension',d);els.kind.fs.change();
 for(let tick of [0,Math.floor(els.moment.max/2),els.moment.max]){
  els.moment.value=tick;els.moment.fs.input();ok('ordGraph','ordValues')
 }
}
els.shots.fs.click();
for(const k of ['mg762','cannon20','cannon25','cannon30','infantry','vehicle','rocket70','wire','ground','jetRadar','jetAir','heavyAir'])for(const i of [0,1,2]){
 choice('launchType',k);choice('pair',i);els.pair.fs.change();ok('oldPlate','newPlate');
 if(k=='wire'||k=='vehicle')assert(els.newNumbers.textContent.includes('128'));
}
els.tow.fs.click();
for(const k of [0,1,2])for(let t=0;t<101;t++){
 choice('wireView',k);els.wireCursor.value=t;els.wireCursor.fs.input();ok('transferGraph','transferValues');
 assert(els.transferValues.innerHTML.includes('7.44 m'));assert(els.transferValues.innerHTML.includes('&lt;0.01 m'));
}
els.sink.fs.click();
for(const k of [0,1])for(const mode of [0,1])for(const z of [15,0,-15,-20,-30,-40,-45,-50,-55,-60,-65,-75,-85])for(let t=1;t<=10;t++){
 choice('liftType',k);choice('liftView',mode);choice('tilt',String(z));els.liftCursor.value=t;els.liftCursor.fs.input();ok('liftGraph','liftValues');
}
els.sens.fs.click();assert(!els.controls.hidden&&els.ord.hidden);
console.log('PASS offline report, '+n+' control/trajectory/shot/rotor combinations. No network.');
