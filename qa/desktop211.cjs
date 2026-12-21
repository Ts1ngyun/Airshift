// Drive a disposable Mac game session. The standard gamepad is simulated.
// No internal Flight state is exposed to these checks.
const {_electron}=require('playwright')
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict')
const executablePath=process.env.AIRSHIFT_ELECTRON
if(!executablePath)throw Error('Set AIRSHIFT_ELECTRON to the packaged executable')
const dir=path.resolve(process.env.AIRSHIFT_QA||'.work/2011/native')
fs.mkdirSync(dir,{recursive:true})
const profile=fs.mkdtempSync(path.join(dir,'controls-'))
;(async()=>{
 const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio']})
 try{
  const page=await app.firstWindow(),errors=[]
  page.setDefaultTimeout(11500)
  page.on('pageerror',e=>errors.push(e.message))
  page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  const click=q=>page.click(q),select=(q,v)=>page.selectOption(q,v)
  const tap=k=>page.keyboard.press(k),snap=name=>page.screenshot({path:path.join(dir,name+'.jpg'),quality:92})
  const ready=()=>page.waitForFunction(()=>document.pointerLockElement?.id==='view')
  const status=word=>page.waitForFunction(word=>document.querySelector('[data-pad-status]')?.innerText.includes(word),word)
  const hud=word=>page.waitForFunction(word=>window.labels.some(l=>l.includes(word)),word)
  const button=(id,pressed)=>page.evaluate(({id,pressed})=>{device.buttons[id].pressed=pressed},{id,pressed})
  const frames=async(n=5)=>page.evaluate(n=>new Promise(resolve=>{
   const tick=()=>--n?requestAnimationFrame(tick):resolve()
   requestAnimationFrame(tick)
  }),n)
  await page.waitForSelector('#launch');await page.bringToFront()
  assert((await page.title()).includes(require('../package.json').version))
  await click('[data-airframe=heavy]')
  await click('#compareMotion')
  await page.check('.compareLegend input')
  assert.match(await page.innerText('.compareLegend'),/1\.23°/)
  assert.match(await page.innerText('.compareFlight p'),/1\.40°/)
  await snap('tap-comparison')
  await click('[data-done]')
  assert.equal(await page.inputValue('#keyMouse'),'true')
  await select('#keyMouse','false')
  await click('#dismiss');await click('[data-airframe=jet]');await click('[data-show=settings]')
  await click('[data-tab=flight]');assert.equal(await page.inputValue('#keyMouse'),'true')
  await click('[data-tab=pad]')
  assert.equal(await page.inputValue('#padLayout'),'off')
  const support=await page.evaluate(()=>[isSecureContext,typeof navigator.getGamepads,navigator.getGamepads().length])
  console.log('Local standard API available:',support)
  assert.equal(support[1],'function')
  await select('#padLayout','traditional')
  await status('等待')
  await select('#padPitch','pull')
  await click('#dismiss');await page.reload();await page.waitForSelector('#launch')
  await click('[data-airframe=heavy]');await click('[data-show=settings]');await click('[data-tab=flight]')
  assert.equal(await page.inputValue('#keyMouse'),'false')
  await click('#dismiss');await click('[data-airframe=jet]')
  await click('#typeRow');await click('[data-all=no]');await click('#donePicking')
  await click('[data-show=settings]');await click('[data-tab=pad]')
  assert.equal(await page.inputValue('#padLayout'),'traditional')
  assert.equal(await page.inputValue('#padPitch'),'pull')
  await page.evaluate(()=>{
   window.device={id:'Standard QA',mapping:'standard',index:0,connected:true,axes:[.47,-.12,-.56,.72],
    buttons:Array.from({length:17},()=>({value:0,pressed:false}))}
   device.buttons[7].value=.56
   window.polls=0
   Object.defineProperty(navigator,'getGamepads',{configurable:true,value:()=>{window.polls++;return [device]}})
   window.labels=[];window.seats=0
   const c=CanvasRenderingContext2D.prototype,{drawImage,fillText,clearRect}=c
   c.drawImage=function(src,...a){
    if(this.canvas.id==='hud'&&a[0]===-9&&a[1]===-9)seats++
    return drawImage.call(this,src,...a)
   }
   c.clearRect=function(...a){
    if(this.canvas.id==='hud')labels=[]
    return clearRect.apply(this,a)
   }
   c.fillText=function(v,...a){
    if(this.canvas.id==='hud')labels.push(String(v))
    return fillText.call(this,v,...a)
   }
  })
  await status('已连接')
  assert.deepEqual(await page.locator('.padMeter output').allTextContents(),['+50%','-50%','-68%','+40%'])
  await snap('controller-settings')
  await click('[data-tune=reset]');await status('关闭')
  assert.equal(await page.inputValue('#padPitch'),'push')
  await frames()
  const polls=await page.evaluate(()=>polls)
  await frames();assert.equal(await page.evaluate(()=>polls),polls)
  await select('#padLayout','standard')
  await page.evaluate(()=>{device.axes.fill(0);device.buttons[7].value=0})
  await status('已连接');await click('#dismiss');await click('#launch')
  await ready();await hud('平飞');await frames()
  await button(1,true);await hud('垂直   ');await frames(8);await hud('垂直   ')
  await button(1,false)
  await button(11,true);await page.waitForFunction(()=>seats>3)
  await frames()
  const seats=await page.evaluate(()=>seats)
  await frames();assert((await page.evaluate(()=>seats))>seats)
  await button(11,false)
  await tap('Escape');await page.waitForSelector('#quickControls')
  await select('#keyMouse','false');await snap('controls-esc')
  await button(1,true)
  await click('[data-action=resume]');await ready();await frames(10);await hud('垂直   ')
  await button(1,false);await frames()
  await page.evaluate(()=>device.connected=false)
  await frames()
  await tap('c');await frames()
  await page.keyboard.down('q');await page.keyboard.down('a')
  await page.mouse.move(660,470,{steps:5});await frames()
  await page.keyboard.up('q');await page.keyboard.up('a')
  await tap('z');await hud('平飞   ')
  await button(1,true)
  await page.evaluate(()=>device.connected=true)
  await frames(10);await hud('平飞   ')
  await button(1,false);await frames();await button(1,true);await hud('垂直   ')
  await tap('p');assert.equal(await page.inputValue('#keyMouse'),'false')
  await click('[data-action=lobby]')
  assert.deepEqual(errors,[])
  console.log('Mac offline: capture comparison, saved profiles, controller monitor, mode edges, seat, disconnection and keyboard recovery OK')
 }finally{await app.close();fs.rmSync(profile,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1})

