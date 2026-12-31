const status=()=>qa('status');
const back=async()=>{
  await qa('return');
  await until(async()=>{const v=await status();return v.overlay&&v.hangar&&st.page==='hangar'&&!st.overlay;},'returned',7000);
  await wait(280);
};
const flying=async(course,demo=false)=>{
  await until(async()=>{const v=await status();return v.flying&&!v.overlay;},'live flight '+course,20000);
  const v=await status();
  await log(['in game',v.course,v.craft,v.lesson,v.demo,v.takeover,v.aa,v.playing]);
  check(v.course===course&&v.demo===demo,'wrong training');
};
const launch=async course=>{
  await click('btn-start-primary');await flying(course);
};
await resize(1360,765);
await changeCourse(3);await click('veh-row-0');await click('df-style-专家');await pick('opp',0);
await click('df-aistore-1');check(st.live.store===1&&st.live.style===2,'dogfight');
await press('v');check(st.overlay==='inspect','inspect');
const mover=get('metal-orbit');
mover.dispatchEvent(new WheelEvent('wheel',{deltaY:-2,bubbles:true,cancelable:true}));
await wait(180);let z=await status();
check(z.zoom!==1,'orbit zoom');
await send('orbit',{x:-230,y:8,wheel:0});z=await status();check(z.yaw!==0,'orbit drag');
await snap('inspect');await send('orbit',{reset:true});await press('Escape');
await snap('hangar');await launch(3);await snap('dogfight',1250);await back();
check(st.live.last,'missing last flight');await click('btn-replays');await snap('reports');
await click('view-last');await flying(3);check((await status()).playing,'no playback');await snap('observer',250);await back();
await changeCourse(4);await click('veh-row-0');check(st.live.courses.length===17,'wrong number of jet lessons');
await click('lesson-item-15');await snap('lesson');
await click('lesson-demo');await until(()=>get('lesson-ok'),'lesson dialog');
check(!get('lesson-skip').checked,'lesson skip preset');await snap('notice');await click('lesson-back');
check(!st.overlay,'cancel dialog');await click('lesson-demo');await until(()=>get('lesson-ok'),'lesson dialog');
await click('lesson-ok');await flying(4,true);await snap('demo',800);await back();
await click('veh-row-2');check(st.live.courses.length===9&&st.live.lesson<9,'rotor');
await click('lesson-item-8');await click('btn-start-primary');await until(()=>get('lesson-ok'),'lesson manual');
await click('lesson-skip');await click('lesson-ok');await flying(4,false);await snap('manual');await back();
await launch(4);await back();
await changeCourse(10);await click('aa-gun-30mm');await click('aa-assist-接管');await pick('pattern',2);
check(st.live.aa.sight===3&&st.live.aa.gun===1&&st.live.aa.pattern===2,'AA takeover');
await snap('aa');await launch(10);check((await status()).aa&&(await status()).takeover,'AI takeover not running');
await snap('gunnery',800);
const mode=st.live.keys.find(k=>k.label.includes('接管'));
await qa("sendKey",{key:mode.vk[0]});await wait(400);check(!(await status()).takeover,'manual');
await qa("sendKey",{key:mode.vk[0]});await wait(400);check((await status()).takeover,'restore autopilot');
await back();await log('AA takeover and handback');
for (const n of [8,9,5,6,7,2]){
 await changeCourse(n);await pick('craft',n===9?2:0);
 if(n===8||n===9)await pick('target',1);
 if(n>=5&&n<=7){await pick('tier',2);check(st.live.arcade.quota>0&&get('btn-start-primary'),'arcade '+n);}
 await snap('mode'+n,200);await launch(n);await snap('round'+n,260);await back();
}
await qa('done',{value:'all training, observe, lesson notice and takeover control'});
