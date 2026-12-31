const idle=async(ms=20000)=>until(()=>!st.job&&!st.overlay,'workshop idle',ms);
const confirm=async()=>{
  if(get('ws-agree')){
    check(!get('ws-agree').checked&&get('ws-confirm').disabled,'rights must not be preset');
    await click('ws-agree');
  }
  await click('ws-confirm');await idle();await wait(120);
};
const sample=async(file)=>{
  await qa('sample',{file});
  await until(()=>get('ws-confirm')&&st.overlay==='wsImport','import '+file);
  await confirm();
};
await changeCourse(2);await click('nav-workshop');
if(get('ws-accept'))await click('ws-accept');
await until(()=>st.market&&!st.job,'catalog');
check(!st.market.local.length,'dirty workspace');
await log(['mine',st.market.mine.map(i=>[i.id,i.title,i.base]),st.live.maps.map(m=>m.id)]);
check(st.market.mine.length===2,'personal works absent');
await click('ws-tab-myWorks');await snap('mine');
await click('work-export');await confirm();
await click('work-plan');await confirm();
await click('ws-row-vehicle-jet');await click('work-export');await confirm();
await click('work-submit');
for(const [key,value] of Object.entries({author:'DeckTester',slug:'qa-green',title:'飞行涂装样本'})){
 const el=get('entry-'+key);el.value=value;el.dispatchEvent(new Event('input',{bubbles:true}));
}
await click('submit-next');await snap('terms');
for(const key of ['original','public','assets']){
 check(!get('decl-'+key).checked,'pre checked '+key);await click('decl-'+key);
}
await click('submit-next');await snap('confirm');await click('submit-next');
await until(()=>get('submit-end')&&!st.job,'prepared',6000);await snap('prepared');
const repoField=get('upload-repo');
check(repoField&&get('upload-site')&&get('upload-draft'),'creator options');
repoField.value='mock-works';repoField.dispatchEvent(new Event('input',{bubbles:true}));
check(document.body.textContent.includes('DeckTester'),'isolated submission');
const hash=[...document.querySelectorAll('.fact-v')].map(n=>n.textContent).find(v=>/^[a-f0-9]{64}$/.test(v));
check(hash,'no submission hash');
const fail=async (fields,pattern)=>{
  get('air-note')?.remove();
  await send('workshop',{op:'draft',repository:'mock-works',network:true,rights:true,confirmed:true,hash,...fields});
  await idle();
  const v=get('air-note')?.textContent;await log(['rejected',fields,v]);
  check(v&&pattern.test(v)&&!get('publish-now'),'did not reject upload');
};
await fail({network:false},/连接 GitHub/);
await fail({confirmed:false},/核对/);
await fail({repository:'../wrong'},/仓库名称/);
await fail({simulate:'wrongUser'},/不一致/);
await fail({simulate:'private'},/公开仓库/);
await fail({simulate:'badHash'},/文件摘要/);
await fail({simulate:'extra'},/文件数量/);
await click('upload-draft');await snap('draft');await confirm();
check(get('publish-now')&&!get('upload-draft'),'missing draft result');
await snap('pending');
await click('publish-now');await snap('public');await confirm();
check(!get('publish-now')&&get('open-contribute')&&document.body.textContent.includes('已在作者仓库公开'),'mock public failed');
get('air-note')?.remove();await snap('sent');await click('submit-end');
await sample('bad.airpaint');check(!st.market.local.length,'accepted a broken paint');
await sample('bad.zip');check(!st.market.local.length,'accepted a malicious zip');
await sample('new.airpaint');check(st.market.local.length===1&&st.market.local[0].type==='paint','paint import');
await click('ws-activate');await confirm();
check(st.market.local[0].active&&st.market.mine.length===1,'active skin not tracked');
await snap('skin');
await click('ws-remove');await confirm();
check(!st.market.local.length&&st.market.mine.some(i=>i.id==='vehicle-jet'),'previous paint not restored');
await sample('airport.airmap');check(st.market.local.length===1,'map import');
await sample('solo.zip');check(st.market.local.length===1,'duplicate ZIP');
await click('ws-activate');await confirm();
await log(['map',st.live.map,st.live.mapName,st.live.routes,st.market.local.map(v=>[v.id,v.title,v.active])]);
check(st.live.map===4&&st.live.routes>0&&st.live.maps.some(m=>m.id===4),'active map missing');
await click('ws-check');await idle();await snap('verified');
await click('ws-remove');await confirm();
check(!st.market.local.length&&st.live.map===0&&!st.live.maps.some(m=>m.id===4),'map removal did not fall back');
check(st.market.mine.length===2&&st.live.maps.length===2,'old work removed');
await click('ws-back');
await qa('done',{value:'library end to end, rights, export, submit, local ZIP, skin restore, fallback'});
