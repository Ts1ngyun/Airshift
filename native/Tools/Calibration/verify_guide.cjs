// node verify_guide.cjs <handbook.html> [--browser [--shots <directory>]]
// Uses only Node built-ins. Optional offline browser QA uses an ephemeral
// Chromium profile with the debugging pipe, never a real user's profile.
'use strict';
const fs=require('node:fs'),path=require('node:path'),os=require('node:os'),vm=require('node:vm');
const assert=require('node:assert/strict'),{spawn}=require('node:child_process'),{pathToFileURL}=require('node:url');
const argv=process.argv.slice(2),file=path.resolve(argv[0]||'专项训练手册.html');
const html=fs.readFileSync(file,'utf8');
assert(!/(?:https?:|file:|\/Users\/|\/Volumes\/|[A-Z]:\\|__GUIDE_)/i.test(html),'external resource or local path');
assert(!/<(?:iframe|object|link|video|audio)\b|<script\b[^>]*\bsrc=|fetch\s*\(|XMLHttpRequest|WebSocket/i.test(html),'unexpected dependency');
assert(html.includes("default-src 'none'")&&html.includes("img-src data:"));
const record=tag=>html.match(new RegExp('<script id="'+tag+'" type="application/json">([\\s\\S]+?)</script>'))[1];
const data=record('record'),art=JSON.parse(record('art')),d=JSON.parse(data);
for(const n of ['atlas',0,1,2,3,...Array.from({length:9},(_,i)=>12+i)]){
  assert(art[n].startsWith('data:image/png;base64,iVBORw0KGgo'),'embedded image '+n);
  const png=Buffer.from(art[n].split(',')[1],'base64');
  assert.equal(png.subarray(-8).toString('hex'),'49454e44ae426082');
}
assert(html.includes('天空属于哈夫克（辅助瞄准）'));
assert(html.includes('提示：车头朝上坡'));
assert(html.includes("['关闭','德穆兰','德穆兰 Pro']"));
assert(!html.includes('德穆兰'+'普通'));
assert.equal(d.runs.length,20);assert.equal(d.landing,36);
assert.equal(d.iceland.landing,72);assert.equal(d.iceland.runs.length,12);
assert.equal(d.iceland.angles.length,10);
assert(d.iceland.angles.every(b=>b.clear.length===19&&b.clear[17]===360));
assert(d.iceland.runs.every(r=>r.hits>0&&r.hits<=r.shots&&r.time<14.5));
assert(d.iceland.angles[0].clear.slice(0,12).every(x=>x===0));
assert.equal(d.pursuit.cases.length,120);
assert.equal(d.pursuit.rotor.length,8);
assert(d.pursuit.cases.every(c=>c.total.length===4&&c.rows.length<=2));
assert.equal(d.routes.length,6);assert.equal(d.wheel.length,450);
assert.equal(d.havok.trials.length,12);assert.equal(d.havok.paths.length,2);
assert.deepEqual(d.hp,[25,50,75,100,125,150,200,0]);
assert.deepEqual(d.weapons.map(w=>w.limit),[1000,1000,700,1000,1000,1000]);
assert.deepEqual(d.weapons.map(w=>w.lock),[500,380,0,0,500,0]);
assert.deepEqual(d.weapons[0].hits,[37.4,34,37.4,34,61.2,85]);
assert.equal(d.weapons[5].terminal,400);
assert.deepEqual(d.drive.gears,[5,3.5,2.5,2,1.6]);
assert.equal(d.drive.angles.length,9);
assert(d.runs.every(r=>r.hits>0&&r.hits<=r.shots&&(r.mode===8||r.time<14.5)));
assert(d.routes.every(p=>p.flights.length===4&&p.flights.every((f,i)=>f.passed>=p.quota&&f.time<=p.limits[i]&&f.gates.length===p.points.length)));
assert(d.havok.trials.every((r,i)=>r.shots>=r.hits&&r.pro_shots>=r.pro_hits&&r.pro_hits<=r.hits&&(r.pro_shots>0)===(i%3===2)));
const elements={};
const document={getElementById(id){
  return elements[id]??={textContent:id==='record'?data:id==='art'?JSON.stringify(Object.fromEntries(Object.keys(art).map(n=>[n,'data:'+n]))):'',
    setAttribute(){},addEventListener(){},focus(){}};
}};
const scope=vm.createContext({document,window:{scrollTo(){}}});
const js=html.split('<script>')[1].split('</script>')[0];
const evaluated=source=>vm.runInContext(source,scope,{timeout:10000,filename:path.basename(file)});
evaluated(js);
const tests=evaluated(`(()=>{
  let tested=0;
  const check=(yes,msg)=>{if(!yes)throw new Error(msg);tested++};
  const ok=s=>{check(s.length>90&&!/NaN|Infinity|undefined|null/.test(s),'invalid rendered state '+JSON.stringify(S))};
  for(let page=0;page<7;page++){navigate(page,false);ok($('content').innerHTML)}
  for(let i=0;i<6;i++){S.vehicle=i;ok(strike());S.weapon=i;ok(weapons());
    for(let v=0;v<=1000;v+=25){S.metres=v;ok(rangeStatus())}}
  for(S.island of [0,1])for(let i=0;i<3;i++){S.site=i;ok(cargo())}
  for(S.band=0;S.band<10;S.band++)for(S.incline=0;S.incline<19;S.incline++)ok(shaftPlot());
  S.band=0;S.incline=15;
  for(let i=0;i<=230;i++){S.fall=i/20;ok(fallView())}
  check(fallHeight(0)===215&&fallHeight(10)===15&&fallHeight(10.75)===3.75&&fallHeight(11.5)===0,'cargo phases');
  for(let q=0;q<6;q++){S.duel=q;ok(defence())}
  for(let study=0;study<3;study++){
    S.study=study;
    for(S.weave of [0,1])for(S.gun of [0,1])for(S.lead of [0,1,2])for(S.branch of [0,1]){
      S.path=S.lead===2?D.havok.paths[S.weave].length-1:S.lead*54;ok(aaStudy());
    }
  }
  for(S.route of [0,1])for(S.grade of [0,1,2])for(S.craft of [0,1,2,3]){
    const context=routeContext();
    for(let i=1;i<=context.a.length;i++){
      S.gate=i;ok(routeMap());ok(gateInfo());
      check(gateInfo().includes('第 '+i+' 环'),'gate mismatch');
    }
  }
  for(S.shift of [0,1])for(let v=0;v<=70;v++){S.km=v;ok(gears())}
  check(gearFor(25,0)===2&&gearFor(25,1)===3&&gearFor(0,1)===0,'gear hysteresis');
  check(gearFor(18,0)===2&&gearFor(14,1)===2&&gearFor(13,1)===1,'gear boundaries');
  for(let a=-180;a<=180;a++){S.az=a;ok(depression())}
  for(let t=1;t<=450;t++){S.tick=t;ok(wheels())}
  for(S.family=0;S.family<8;S.family++)for(S.height=0;S.height<3;S.height++)for(S.move=0;S.move<5;S.move++){
    S.position=0;ok(pursuit());
    const n=recorded().frames.length;
    if(n){for(S.position of [0,Math.floor(n/2),n-1])ok(scenePlot());}
  }
  return tested;
})()`);
console.log('PASS offline handbook, '+tests+' state checks, '+Object.keys(art).length+' embedded images');
function chromium(){
  const options=[process.env.GUIDE_BROWSER,
    '/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge',
    '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
    '/Applications/Chromium.app/Contents/MacOS/Chromium',
    '/usr/bin/chromium','/usr/bin/chromium-browser','/usr/bin/google-chrome',
    ...[process.env.ProgramFiles,process.env['ProgramFiles(x86)']].filter(Boolean)
      .flatMap(d=>[path.join(d,'Microsoft/Edge/Application/msedge.exe'),path.join(d,'Google/Chrome/Application/chrome.exe')])];
  const found=options.find(p=>p&&fs.existsSync(p));
  assert(found,'Set GUIDE_BROWSER to the Chromium or Edge executable.');
  return found;
}
async function browser(){
  const exe=chromium(),dir=fs.mkdtempSync(path.join(os.tmpdir(),'guide-browser-'));
  const output=argv.includes('--shots')?path.resolve(argv[argv.indexOf('--shots')+1]):null;
  if(output)fs.mkdirSync(output,{recursive:true});
  const proc=spawn(exe,['--user-data-dir='+dir,'--headless','--disable-sync','--no-first-run','--disable-extensions',
    '--no-default-browser-check','--disable-background-networking','--remote-debugging-pipe','about:blank'],
    {stdio:['ignore','ignore','ignore','pipe','pipe']});
  const ended=new Promise(res=>proc.once('exit',res));
  const timer=setTimeout(()=>proc.kill(),120000);
  const responses=new Map(),errors=[];
  let counter=0,sid,buf='';
  const send=(method,params={},sessionId=sid)=>new Promise((resolve,reject)=>{
    const id=++counter;
    responses.set(id,{resolve,reject});
    proc.stdio[3].write(JSON.stringify({method,params,id,sessionId})+'\0');
  });
  proc.once('exit',()=>{for(const h of responses.values())h.reject(new Error('browser exited'))});
  proc.stdio[4].setEncoding('utf8').on('data',chunk=>{
    buf+=chunk;
    while(buf.includes('\0')){
      const n=buf.indexOf('\0'),row=JSON.parse(buf.slice(0,n));buf=buf.slice(n+1);
      if(row.method==='Runtime.exceptionThrown')errors.push(row.params.exceptionDetails.exception?.description||row.params.exceptionDetails.text);
      if(row.method==='Network.requestWillBeSent'&&!/^(?:file:|data:|about:)/.test(row.params.request.url))errors.push('external request');
      if(row.method==='Log.entryAdded'&&row.params.entry.level==='error')errors.push(row.params.entry.text.slice(0,300));
      if(responses.has(row.id)){
        const h=responses.get(row.id);responses.delete(row.id);
        if(row.error)h.reject(new Error(JSON.stringify(row.error)));else h.resolve(row.result);
      }
    }
  });
  const read=async expression=>{
    const x=await send('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});
    if(x.exceptionDetails)throw new Error(x.exceptionDetails.exception?.description||x.exceptionDetails.text);
    return x.result.value;
  };
  const snap=async tag=>{
    if(!output)return;
    const height=await read('document.documentElement.scrollHeight'),width=await read('document.documentElement.clientWidth');
    const {data}=await send('Page.captureScreenshot',{format:'png',captureBeyondViewport:true,clip:{x:0,y:0,width,height,scale:1}});
    fs.writeFileSync(path.join(output,tag+'.png'),Buffer.from(data,'base64'));
  };
  try{
    const {targetId}=await send('Target.createTarget',{url:'about:blank'});
    sid=(await send('Target.attachToTarget',{targetId,flatten:true})).sessionId;
    for(const api of ['Page','Runtime','Network','Log'])await send(api+'.enable');
    await send('Network.emulateNetworkConditions',{offline:true,latency:0,downloadThroughput:0,uploadThroughput:0});
    await send('Page.navigate',{url:pathToFileURL(file).href});
    for(let k=0;k<100;k++){
      if(await read('!!document.querySelector("#content .panel")'))break;
      await new Promise(r=>setTimeout(r,30));
    }
    assert.equal(await read('document.querySelectorAll("[role=tab]").length'),7,JSON.stringify(errors));
    const click=sel=>'document.querySelector('+JSON.stringify(sel)+').click()';
    const key=(k,i)=>click('[data-key="'+k+'"][data-val="'+i+'"]');
    const tab=i=>click('#tab'+i);
    for(const [width,height] of [[1440,900],[390,844],[320,740],[600,840],[881,780],[1024,800]]){
      await send('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:width<=600});
      await read(`Object.assign(S,{page:0,vehicle:5,speed:0,island:1,band:0,incline:15,site:0,fall:8.25,duel:1,branch:0,lead:1,study:0,gun:1,weave:1,path:110,route:0,grade:1,craft:0,gate:1,km:25,shift:0,az:90,tick:120,weapon:0,metres:450});navigate(0);`);
      assert.equal(await read('innerWidth'),width);
      for(let i=0;i<7;i++){
        await read(tab(i));
        const valid=await read('Promise.all([...document.images].map(img=>img.decode())).then(()=>document.documentElement.scrollWidth===document.documentElement.clientWidth)');
        assert(valid,'overflow '+width+' tab '+i);
        if(width===1440||width===390)await snap('p'+i+'-'+width);
      }
      if(width===1440||width===390){
        for(const [id,expr] of [['aapath',tab(2)+';'+key('study',1)],['aarepair',key('study',2)+';'+key('branch',1)],
          ['airport',tab(3)+';'+key('route',1)+';'+key('grade',2)+';'+key('craft',3)+';slide("gate",19)'],
          ['radar',tab(5)+';'+key('weapon',5)]]){
          await read(expr);await snap(id+'-'+width);
        }
      }
      const count=await read('('+inspect.toString()+')()');
      console.log('PASS browser '+width+'×'+height+', '+count+' selections');
    }
    assert.deepEqual(errors,[]);
    console.log('PASS Chromium offline, no network requests or page errors');
  }finally{
    sid=undefined;await send('Browser.close').catch(()=>{});await ended;clearTimeout(timer);
    fs.rmSync(dir,{recursive:true,force:true,maxRetries:5,retryDelay:200});
  }
}
function inspect(){
  const $=s=>document.querySelector(s);
  let count=0;
  const check=(v,why)=>{if(!v)throw new Error(why)};
  const audit=msg=>{
    count++;
    const root=document.documentElement;
    check(root.scrollWidth===root.clientWidth,'overflow '+msg);
    check(!/undefined|NaN|Infinity/.test($('#content').textContent),'bad data '+msg);
    check($('[role=tab][aria-selected=true]').id===$('#content').getAttribute('aria-labelledby'),'tab linkage');
    const control=[...document.querySelectorAll('main button,nav button')].find(b=>b.clientWidth+1<b.scrollWidth);
    check(!control,'clipped button '+control?.textContent+' in '+msg);
  };
  const touch=sel=>{const node=$(sel);check(node,sel);node.click();audit(sel)};
  const tab=n=>touch('#tab'+n);
  const key=(n,v)=>touch('[data-key="'+n+'"][data-val="'+v+'"]');
  const drag=(n,v)=>{
    const el=$('#'+n);check(el,n);el.value=v;el.dispatchEvent(new Event('input',{bubbles:true}));audit(n+'='+v);
  };
  tab(0);for(let i=0;i<6;i++)key('vehicle',i);
  key('speed',1);key('speed',0);touch('[data-go="5"]');key("weapon",0);touch('[data-go="0"]');
  tab(1);for(const q of [0,1]){key('island',q);for(let i=0;i<3;i++)key('site',i)}
  key('site',0);
  for(let h=0;h<10;h++)drag('band',h);
  drag('band',0);for(let z=0;z<19;z++)drag('incline',z);
  check($('#shaftPlot').textContent.includes('360'),'visibility');
  key('island',0);check(!$('#shaftPlot'),'no mountain on custom map');key('island',1);
  for(const t of [0,10,10.75,11.5])drag('fall',t);
  check($('#dropPlot').textContent.includes('已落地'),'landing');
  touch('[data-time="10"]');check($('#dropPlot').textContent.includes('反推减速'),'burn');
  tab(2);for(let i=0;i<6;i++)key('duel',i);
  key('study',0);for(const i of [0,1]){key('weave',i);for(const j of [0,1]){key('gun',j);for(const k of [0,1,2])key('lead',k)}}
  key('study',1);for(const i of [0,1]){key('weave',i);drag('path',0);drag('path',+$('#path').max)}
  key('study',2);key('branch',0);key('branch',1);
  tab(3);
  for(const r of [0,1]){key('route',r);for(const t of [0,1,2]){
    key('grade',t);
    for(let c=0;c<4;c++){
      key('craft',c);const max=+$('#gate').max;drag('gate',1);drag('gate',max);
      check($('#gateInfo').textContent.includes('第 '+max+' 环'),'last gate');
      $('#routeChart [data-gate="2"]').dispatchEvent(new MouseEvent('click',{bubbles:true}));
      check(+$('#gate').value===2,'map click');
      $('#gateInfo [data-gate="3"]').dispatchEvent(new MouseEvent('click',{bubbles:true}));
      check(+$('#gate').value===3,'profile click');
    }
  }}
  tab(4);for(const v of [0,18,25,70])drag('km',v);
  key('shift',1);drag('km',25);check($('#gearPlot').textContent.includes('3 挡'),'downshift');
  for(const v of [-180,-90,0,90,180])drag('az',v);
  for(const v of [1,120,210,240,360,450])drag('tick',v);
  touch('[data-tick="120"]');touch('[data-tick="240"]');touch('[data-tick="360"]');
  tab(5);for(let i=0;i<6;i++){key('weapon',i);for(const v of [0,380,500,700,1000])drag('metres',v)}
  touch('[data-step="metres"][data-delta="-1"]');check(+$('#metres').value===995,'step');
  tab(6);key('height',1);
  for(let i=0;i<8;i++){
    key('family',i);for(let k=0;k<5;k++){
      key('move',k);drag('position',0);drag('position',+$('#position').max);
    }
  }
  key('family',2);key('height',0);key('move',2);key('rate',2);
  touch('#movie');check($('#movie').getAttribute('aria-pressed')==='true','playback');
  touch('#movie');check($('#movie').getAttribute('aria-pressed')==='false','pause');
  drag('position',+$('#position').max);
  check($('#scenePlot').textContent.includes('命中'),'AA impact');
  key('family',0);check($('#scenePlot').textContent.includes('未发射'),'low gate');
  touch('#source');check($('#about').open,'dialog');touch('#close');check(!$('#about').open,'close');
  $('#tab5').dispatchEvent(new KeyboardEvent('keydown',{key:'ArrowRight',bubbles:true}));
  check($('#tab0').getAttribute('aria-selected')==='true','keyboard navigation');
  return count;
}
if(argv.includes('--browser'))browser().catch(e=>{console.error(e);process.exitCode=1});
