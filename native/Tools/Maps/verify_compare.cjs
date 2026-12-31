// node verify_compare.cjs <page.html> [screenshots-directory]
// Uses only Node built-ins. Optional offline browser QA uses an ephemeral
// Chromium profile with the debugging pipe, never a real user's profile.
'use strict';
const fs=require('node:fs'),path=require('node:path'),os=require('node:os'),vm=require('node:vm');
const assert=require('node:assert/strict'),{spawn}=require('node:child_process'),{pathToFileURL}=require('node:url');
const argv=process.argv.slice(2),file=path.resolve(argv[0]||'两图画质对比.html');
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
  const output=argv[1]?path.resolve(argv[1]):null;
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
    async function ready(){
     for(let k=0;k<200;k++){
       if(await read('document.getElementById("stage")?.getAttribute("aria-busy")==="false"'))return;
       await new Promise(r=>setTimeout(r,25));
     }
     throw Error("image decode failed "+JSON.stringify(errors));
    }
    await ready();
    assert.equal(await read('document.querySelectorAll("script[type]").length'),23);
    const change=async expr=>{await read(expr);await ready();};
    for(const [width,height] of [[1440,900],[390,844],[320,740],[600,840],[881,780],[1024,800]]){
      await send('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:width<=600});
      await read('scrollTo(0,0);slide(50);zoom(1)');
      assert.equal(await read('innerWidth'),width);
      for(let region=0;region<2;region++){
        await change('$("regions").children['+region+'].click()');
        if(width===1440||width===390||width===320)await snap('map'+region+'-'+width);
        const n=await read('$("shots").children.length');assert.equal(n,region?5:6);
        for(let i=0;i<n;i++){
          await change('$("shots").children['+i+'].click()');
          const state=await read('({ix:index,selected:document.querySelectorAll("#shots [aria-pressed=true]").length,valid:[...document.images].every(x=>x.naturalWidth===1920&&x.naturalHeight===1080),bounds:document.documentElement.scrollWidth===document.documentElement.clientWidth})');
          assert.deepEqual(state,{ix:i,selected:1,valid:true,bounds:true});
          for(let pos of [0,100,50]){
            const x=await read('document.querySelector(\'[data-value="'+pos+'"]\').click(); [position,Number(stage.getAttribute("aria-valuenow"))]');
            assert.deepEqual(x,[pos,pos]);
          }
        }
      }
      await change('$("next").click()');assert.deepEqual(await read('[region,index]'),[0,0]);
      await change('$("prev").click()');assert.deepEqual(await read('[region,index]'),[1,4]);
      await read('$("zoom").click()');assert.equal(await read('factor'),2);
      await read('$("zoom").click()');assert.equal(await read('factor'),3);
      await read('$("zoom").click()');assert.equal(await read('factor'),1);
      const mouse=async(type,value)=>{
       const xy=await read('(()=>{const b=stage.getBoundingClientRect();return {x:b.left+b.width*'+value+',y:b.top+b.height*.5}})()');
       await send('Input.dispatchMouseEvent',{type,button:'left',buttons:type==='mouseReleased'?0:1,clickCount:1,...xy});
      };
      await mouse('mousePressed',.15);await mouse('mouseMoved',.76);await mouse('mouseReleased',.76);
      assert.equal(await read('position'),76);
      await send('Input.dispatchKeyEvent',{type:'keyDown',key:'ArrowLeft',code:'ArrowLeft',windowsVirtualKeyCode:37});
      assert.equal(await read('position'),75);
      if(width>570){
        assert(await read('$("expand").click();document.body.classList.contains("wide")'));
        await send('Input.dispatchKeyEvent',{type:'keyDown',key:'Escape',code:'Escape',windowsVirtualKeyCode:27});
        assert(!await read('document.body.classList.contains("wide")'));
      }
      console.log('PASS',width,height,'both maps / 11 views / 22 PNG files / pointer, keyboard and scale');
    }
    assert.deepEqual(errors,[]);
    console.log('PASS offline, no external requests or script errors');
  }finally{
    sid=undefined;
    try{await send('Browser.close')}catch{}
    await ended;clearTimeout(timer);
    fs.rmSync(dir,{recursive:true,force:true,maxRetries:4});
  }
}
browser().catch(e=>{console.error(e);process.exitCode=1});
