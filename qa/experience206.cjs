// Inspect only the controls and rendered feedback of a fresh offline player.
// Run with NODE_PATH pointing to Playwright. AIRSHIFT_ELECTRON optionally
// selects the packaged Mac executable. The app profile is disposable.
const {chromium,_electron}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs'),path=require('node:path')
const {pathToFileURL}=require('node:url')
const desk=process.env.AIRSHIFT_ELECTRON
const output=process.env.AIRSHIFT_QA||'.work/'+require('../package.json').version.replaceAll('.','')
fs.mkdirSync(output,{recursive:true})
;(async()=>{
 const profile=fs.mkdtempSync(path.resolve(output+'/verify-'))
 const app=desk?await _electron.launch({executablePath:desk,args:['--user-data-dir='+profile,'--mute-audio']}):
  await chromium.launch({channel:process.env.CHANNEL||'msedge',args:['--enable-unsafe-swiftshader','--mute-audio']})
 const p=desk?await app.firstWindow():await app.newPage({offline:true,viewport:{width:1366,height:768}})
 const errors=[]
 const shot=name=>p.screenshot({path:output+'/'+(desk?'desktop-':'browser-')+name+'.jpg',quality:92})
 const click=q=>p.click(q),key=k=>p.keyboard.press(k)
 const text=part=>p.waitForFunction(value=>labels.some(t=>t.includes(value)),part)
 const health=()=>p.evaluate(()=>labels[labels.indexOf('机体耐久')+1])
 const set=async(types,extra={})=>{
  await p.evaluate(({types,extra})=>{
   localStorage.setItem('airshift.controls.v5',JSON.stringify({options:{
    airframe:'scout',wavePace:180,duration:0,markDelay:0,aaAccuracy:100,startHeight:120,volume:0,shake:false,...extra
   }}))
   localStorage.setItem('airshift.arrivals',JSON.stringify(types))
  },{types,extra})
  await p.reload()
  await click('#launch')
  await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
  await p.keyboard.down('Space')
 }
 try{
  p.setDefaultTimeout(20000)
  p.on('pageerror',e=>{console.error(e.message);errors.push(e.message)})
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  p.on('console',msg=>{if(msg.type()==='error'&&/shader|WebGL/i.test(msg.text()))errors.push(msg.text().slice(0,200))})
  await p.addInitScript(()=>{
   window.labels=[];window.seen=new Set();window.plays=[];window.loops=new Set()
   const ctx=CanvasRenderingContext2D.prototype,{clearRect,fillText}=ctx
   ctx.clearRect=function(...args){
    if(this.canvas.id==='hud')window.labels=[]
    return clearRect.apply(this,args)
   }
   ctx.fillText=function(value,...args){
    if(this.canvas.id==='hud'){labels.push(String(value));seen.add(String(value))}
    return fillText.call(this,value,...args)
   }
   const start=AudioBufferSourceNode.prototype.start
   AudioBufferSourceNode.prototype.start=function(...args){
    if(this.buffer)plays.push([this.buffer.duration,this.loop])
    if(this.loop&&this.buffer?.duration<1.99){loops.add(this);this.addEventListener('ended',()=>loops.delete(this))}
    return start.apply(this,args)
   }
  })
  if(desk){
   // The desktop shell has already started loading the game. The next
   // navigation installs our HUD observers after the real first launch.
   await p.waitForSelector('#launch')
   await p.waitForLoadState('load')
  }else{
   // Move just the standalone file into an otherwise empty folder. Every
   // menu, image, model and sound must still work with the network off.
   const single=path.join(profile,'掠空 独立入口.html')
   fs.copyFileSync('Airshift.html',single)
   const url=pathToFileURL(single).href
   p.on('request',r=>{if(r.url().startsWith('file:')&&r.url()!==url)errors.push(r.url())})
   await p.goto(url)
  }
  assert.equal(await p.inputValue('#terrain'),'coast')
  await p.waitForTimeout(300);await shot('lobby')
  await p.selectOption('#terrain','valley');await p.reload()
  assert.equal(await p.inputValue('#terrain'),'valley')
  assert.equal(await p.innerText('#rangeWeather'),'晴朗')
  await p.selectOption('#terrain','coast')
  await click('#loadout')
  assert.equal(await p.locator('button.choice[aria-pressed=true]').count(),2)
  assert.equal(await p.getAttribute('[data-pick=cannon20]','aria-pressed'),'true')
  assert.equal(await p.locator('.rackTools svg').count(),3)
  await shot('loadout')
  await click('[data-pick=ground]');await click('[data-action=close]');await p.reload()
  assert.match(await p.innerText('#loadout'),/空对地/)
  await click('[data-airframe=jet]');await click('#loadout')
  assert.equal(await p.getAttribute('[data-pick=cannon30]','aria-pressed'),'true')
  assert.equal(await p.locator('.choice .rackIcon').count(),5)
  await click('[data-pick=jetRadar]');await shot('jetRack');await click('#dismiss')
  for(const frame of ['scout','jet','heavy','transport']){
   await click('[data-airframe='+frame+']');await click('[data-show=settings]');await click('[data-tab=flight]')
   if(frame==='transport'){
    assert.equal(await p.locator('[data-tune=comparison]').count(),0)
    await click('#dismiss');continue
   }
   await click('[data-tune=comparison]')
   const options=await p.locator('.compareTop option').evaluateAll(list=>list.map(e=>e.value))
   assert.equal(options.length,frame==='scout'?5:frame==='heavy'?7:5)
   const bounds=await p.evaluate(()=>[document.querySelector('.panelHead').getBoundingClientRect().bottom,
    document.querySelector('.compareTop').getBoundingClientRect().top])
   assert(bounds[0]<bounds[1])
   for(const id of options){
    await p.selectOption('.compareTop select',id)
    await p.check('.compareLegend [type=checkbox]')
    const startIndex=frame==='jet'?0:15
    await p.fill('.compareFlight [type=range]',String(startIndex))
    await click('[data-playback]')
    await p.waitForFunction(i=>+document.querySelector('.compareScrub input').value>i,startIndex)
    await click('[data-playback]')
    const legend=await p.innerText('.compareLegend')
    assert(!legend.includes('NaN'));assert(legend.includes('平均偏差'))
    if(id==='seat')assert(legend.includes('2.10°'))
    if(id==='heavy1')assert(legend.includes('1.33°'))
    if(['seat','drift0','jet','heavy0','heavy1'].includes(id))await shot('compare-'+id)
   }
   await click('[data-done]');await click('[data-tune=comparison]');await click('[data-playback]');await key('Escape')
   await p.waitForSelector('[data-tune=comparison]');await click('#dismiss')
  }
  console.log('Configuration and comparison passed')
  await set([],{keyOverlay:true,startHeight:400,telemetry:true,volume:38})
  await p.keyboard.up('Space')
  await text('热量')
  await p.mouse.click(534,283)
  await p.waitForFunction(()=>plays.some(([t])=>t===.158))
  await key('2');await p.waitForTimeout(180)
  await p.mouse.click(534,283)
  await p.waitForFunction(()=>plays.some(([t])=>t===.279))
  await key('1')
  await p.mouse.click(530,283,{button:'right'})
  // A moving aircraft should have a direction distinct from the nose.
  await p.keyboard.down('ArrowUp');await p.keyboard.down('w')
  await p.waitForTimeout(300);await p.keyboard.up('ArrowUp')
  await p.waitForTimeout(1200);await p.keyboard.down('d')
  await p.waitForTimeout(720);await p.keyboard.up('d');await p.keyboard.up('w')
  await p.waitForTimeout(900)
  await p.keyboard.down('m')
  await text('6 秒航迹')
  await p.waitForSelector('#liveKeys',{state:'hidden'});await shot('map')
  await p.keyboard.up('m')
  await text('机体耐久')
  await p.waitForSelector('#liveKeys')
  for(const button of [3,4]){
   const send=(event,button)=>p.evaluate(({event,button})=>document.querySelector('#view').dispatchEvent(
    new MouseEvent(event,{button,bubbles:true,cancelable:true})),{event,button})
   assert.equal(await send('mousedown',button),false)
   await p.waitForSelector('#liveKeys [data-code="Mouse'+button+'"].on')
   await send('mouseup',button)
   await p.waitForSelector('#liveKeys [data-code="Mouse'+button+'"].on',{state:'hidden'})
  }
  await p.keyboard.down('a');await p.keyboard.down('q')
  await p.waitForSelector('#liveKeys [data-code=KeyQ].on')
  await shot('cockpit');await p.keyboard.up('a');await p.keyboard.up('q')
  await p.keyboard.down('v');await text('后视');await p.keyboard.up('v')
  await key('c');await key('p')
  await p.waitForSelector('#panel[data-page=paused]');await click('[data-action=lobby]')
  console.log('Overlay, map, view and mouse side-button events passed')
  await set([1],{startHeight:180,volume:38})
  await text('即将锁定');await shot('warning')
  await text('导弹来袭');await shot('inbound');await key('x')
  await text('热诱启动')
  assert(await p.evaluate(()=>!labels.some(t=>/导弹来袭|即将锁定|锁定警告|镭射锁定/.test(t))))
  await shot('quiet')
  assert(await p.evaluate(()=>seen.has('锁定警告')))
  await p.waitForFunction(()=>loops.size===0)
  const audible=await p.evaluate(()=>plays.filter(v=>v[1]&&v[0]<1.99).map(v=>v[0]))
  assert.deepEqual(audible.slice(0,3),[.92,.92,1.38])
  console.log('Alert cycle and quiet period passed, looping clips',audible)
  await p.keyboard.up('Space');await key('p');await click('[data-action=lobby]')
  const fatal=async(type,expect,name)=>{
   await set(type,{startHeight:180})
   await p.waitForSelector('#panel[data-page=death][open]',{timeout:47000})
   await p.keyboard.up('Space')
   if(expect){
    const info=await p.locator('.lossPicture').evaluate(async img=>{await img.decode();return [img.src.slice(0,30),img.naturalWidth]})
    assert.ok(info[0].startsWith('data:image/'+expect)&&info[1]>32)
   }else assert.equal(await p.locator('.lossPicture').count(),0)
   assert.match(await p.innerText('.lossRows li:first-child'),/致命/)
   await shot(name)
   await key('Escape')
   assert(await p.isVisible('[data-action=rejoin]'))
   console.log(name,await p.innerText('.lossCause'))
   await click('[data-action=rejoin]')
   await p.waitForFunction(()=>!document.querySelector('dialog').open&&labels[labels.indexOf('机体耐久')+1]==='100%')
   assert.equal(await health(),'100%')
   await key('p');await click('[data-action=lobby]')
  }
  await fatal(['aa'],'jpeg','aaqu')
  await fatal([1],'png','ddlx')
  assert.deepEqual(errors,[])
  console.log('Offline experience pass',await p.title(),desk?'Electron':'Edge')
 }catch(e){
  await shot('failure').catch(()=>{})
  console.log(await p.evaluate(()=>[document.title,window.labels?.slice(-25),document.querySelector('dialog')?.innerText.slice(0,180)]).catch(()=>[]))
  throw e
 }finally{await app.close();fs.rmSync(profile,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1})
