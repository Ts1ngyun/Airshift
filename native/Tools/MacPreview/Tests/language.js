const has=t=>document.body.textContent.includes(t);
const labelCat=()=>document.documentElement.dataset.copy==='zh-Cat';
const clickAndCheck=async(i)=>{
  await click('language-'+i);
  check(st.editing.catChinese===!!i&&labelCat()===!!i,'draft wrong');
  check(get('language-'+i).getAttribute('aria-pressed')==='true','not selected');
};
const layout=async()=>{
  const bar=document.querySelector('.topbar .shell-inner');
  const controls=['language-0','language-1','settings-save'];
  check(controls.every(id=>get(id)&&get(id).getBoundingClientRect().right<=innerWidth+1),'truncated controls');
  check(bar.scrollWidth<=bar.clientWidth+1,'overflow in '+innerWidth+' / '+bar.scrollWidth+' vs '+bar.clientWidth);
  check(document.querySelector('.option-rows').scrollWidth<=document.querySelector('.option-rows').clientWidth+3,'row overflow');
};
if(st.live.catChinese){
 check(labelCat(),'cat language not restored');
 await changeCourse(7);
 check(has('热诱白交'),'cat challenge not restored');
 await click('nav-settings');check(get('language-1').getAttribute('aria-pressed')==='true','lost cat in settings');
 await clickAndCheck(0);await click('settings-save');
 check(!st.live.catChinese&&!labelCat()&&!has('热诱白交'),'restore default');
 await qa('done',{value:'second launch: 极其猫中文 restored, 简体中文 restored on save'});return;
}
await changeCourse(7);await pick('craft',0);
check(!labelCat()&&has('防空车只打 30 mm 机炮，不发导弹，专练规避弹幕。'),'default loss');
await click('nav-settings');
await log(['settings',st.editing?.languageMenu,st.editing?.catChinese,st.editing?.tab]);
check(st.editing.languageMenu&&get('language-0').textContent==='简体中文'&&get('language-1').textContent==='极其猫中文','missing language picker');
await click('edit-tab-5');
await layout();
check(get('language-sample').textContent==='两辆 AA 只打 30 mm 机炮，全程无导弹。','plain example');
await snap('default');
await clickAndCheck(1);await clickAndCheck(0);
check(!st.editing.dirty,'language round trip should be clean');
await clickAndCheck(1);
check(get('language-sample').textContent==='两辆 AA 只打 30 mm 机炮，没导弹，热诱白交。','cat example');
check(has('四架飞机能存到一套里。')&&!st.live.catChinese,'preview and live mixed');
await snap('cat');
await resize(1024,576);await layout();await snap('small');
await click('edit-tab-6');check(has('不管手抖'),'assist not translated');
await press('Escape');await click('settings-discard');
check(!st.live.catChinese&&!labelCat()&&has('防空车只打 30 mm'),'draft leaked');
await resize(1512,900);
await click('foot-controls');await clickAndCheck(1);await click('edit-tab-5');
await snap('large');
for(const tab of [0,1,2,3,4,5,6,7]){
 await click('edit-tab-'+tab);
 await layout();
 check(st.editing.catChinese,'tab switch reset');
}
await click('edit-tab-4');await click('plan-1-2');get('plan-name').value='制动';await click('plan-ok');
check(get('plan-1-2').textContent.includes('制动'),'translated user name');
await click('settings-save');
check(st.live.catChinese&&has('热诱白交')&&labelCat(),'save failed');
get('air-note')?.remove();
await snap('scenic');
await changeCourse(5);check(has('锁到头皮发麻'),'swarm');
const tier=st.live.tier;await press('e');check(st.live.tier!==tier,'next tier');await press('q');check(st.live.tier===tier,'previous tier');
await changeCourse(9);await pick('target',0);await snap('drop');
await changeCourse(10);await pick('sight',3);check(has('车头怼上坡'),'AA tip');
await snap('aa');
await changeCourse(4);

await snap('lesson');
await click('btn-start-primary');await until(()=>get('lesson-ok'),'teaching dialog');
check(has('目前所有教学项目都还没经过人工核验'),'teaching warning');await click('lesson-ok');
await until(async()=>(await qa('status')).flying,'native launch',14000);
await snap('incourse',900);
await qa('sendKey',{key:27});await snap('native-settings',350);
await qa('return');await until(()=>st.overlay===null&&(st.page==='hangar'),'back');await wait(350);
check(labelCat(),'lost on flight');
await changeCourse(7);
await qa('done',{value:'语言预览、取消、应用、8页、名称保护、AA、教学、试飞与回机库'});
