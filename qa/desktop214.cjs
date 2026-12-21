// Run against the standalone build, or the packaged Mac app in an isolated profile.
const {chromium,_electron}=require('playwright')
const assert=require('node:assert/strict')
const fs=require('node:fs'),path=require('node:path')
const {pathToFileURL}=require('node:url')
const exe=process.env.AIRSHIFT_ELECTRON
const dir=path.resolve(process.env.AIRSHIFT_QA||'.work/'+require('../package.json').version.replaceAll('.','')+'/'+(exe?'native':'browser'))
fs.mkdirSync(dir,{recursive:true})
const profile=fs.mkdtempSync(path.join(dir,'pilot-'))
;(async()=>{
 const app=exe?await _electron.launch({executablePath:exe,args:['--user-data-dir='+profile,'--mute-audio']}):
  await chromium.launch({channel:'msedge',args:['--enable-unsafe-swiftshader','--mute-audio']})
 try {
  const p=exe?await app.firstWindow():await app.newPage({offline:true,viewport:{width:1390,height:820}})
  const errors=[]
  p.setDefaultTimeout(11000)
  p.on('pageerror',e=>errors.push(String(e)))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  if(!exe)await p.goto(pathToFileURL(path.resolve('Airshift.html')).href)
  await p.bringToFront()
  const click=q=>p.click(q),key=k=>p.keyboard.press(k),tab=id=>click('[data-tab='+id+']')
  const shot=n=>p.screenshot({path:path.join(dir,n+'.jpg'),quality:90})
  await require('./notice.cjs')(p, shot)
  const active=async yes=>assert.equal(await p.inputValue('#cruise16'),String(yes))
  const pick=id=>p.selectOption('.compareTop select',id)
  const frame=id=>click('[data-airframe='+id+']')
  const menu=async()=>{await click('[data-show=settings]');await tab('flight')}
  await frame('jet');await p.waitForTimeout(380);await shot('hangar');await menu();await active(true)
  await tab('practice');assert.equal(await p.inputValue('#data210'),'true')
  await shot('practice');await p.selectOption('#data210','false')
  await tab('ballistics');assert.match(await p.innerText('#response'),/590 m\/s/)
  await tab('practice');await p.selectOption('#data210','true')
  await tab('ballistics');assert.match(await p.innerText('#response'),/750 m\/s/)
  await shot('weapon');await tab('missiles');await shot('missiles');await tab('flight')
  assert.equal(await p.locator('#response svg').first().locator('polyline').count(),3)
  await p.selectOption('#motionCurve','classic')
  assert.equal(await p.locator('#cruise16').count(),0)
  await p.selectOption('#motionCurve','recorded')
  await p.selectOption('#cruise16','v214');await active('v214')
  assert.match(await p.innerText('#response'),/2\.0\.14/)
  await p.selectOption('#cruise16','true');await active(true)
  await tab('practice');await p.selectOption('#telemetry','true')
  await tab('keys');await click('[data-keyset=author]');await tab('flight')
  await shot('flight')
  await click('[data-tune=comparison]')
  assert.equal(await p.locator('.compareTop option').count(),5)
  for (const id of ['jet','jetRoll','reversal','push','pull-release']){
   await pick(id)
   await p.check('.compareLegend input')
   assert.match(await p.innerText('.compareLegend'),/2\.0\.14/)
   if(id==='jetRoll')await shot('roll')
   if(!['jet','jetRoll'].includes(id))assert.match(await p.innerText('.compareLegend'),/px/)
   await click('[data-playback]')
   await p.waitForFunction(()=>+document.querySelector('.compareScrub input').value>0)
   await click('[data-playback]')
   if(id==='reversal'){
    assert.match(await p.innerText('.compareTime'),/鼠标 5/)
    await shot('reversal')
   }
   assert(!/NaN|undefined/.test(await p.innerText('.compareFlight')))
  }
  await click('[data-done]');await click('#dismiss')
  await click('#typeRow');await click('[data-all=no]');await click('#donePicking')
  await p.evaluate(()=>{
   window.rpm=[]
   const draw=CanvasRenderingContext2D.prototype.fillText
   CanvasRenderingContext2D.prototype.fillText=function(text,...args){
    if(this.canvas.id==='hud'&&/^\d+ RPM$/.test(text))window.rpm.push(parseInt(text))
    return draw.call(this,text,...args)
   }
  })
  await click('#launch');await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
  await p.keyboard.down('d');await p.keyboard.down('Shift')
  await p.waitForFunction(()=>window.rpm.includes(10000));await shot('boost')
  await p.keyboard.up('Shift');await p.keyboard.up('d')
  await key('c');await p.waitForTimeout(240);await shot('seat')
  await p.keyboard.down('CapsLock');await p.mouse.move(550,480,{steps:6})
  await p.waitForTimeout(150);await shot('look');await p.keyboard.up('CapsLock')
  await p.waitForTimeout(400)
  await key('c');await p.mouse.click(440,320,{button:'right'});await p.waitForTimeout(400);await shot('aim')
  await key('Escape');await p.waitForSelector('#quickControls')
  await active(true);await p.selectOption('#cruise16','v214');await active('v214')
  await click('[data-action=resume]');await p.waitForSelector('#quickControls',{state:'hidden'})
  await p.waitForTimeout(250)
  const count=await p.evaluate(()=>window.rpm.length)
  await p.waitForTimeout(300);assert.equal(await p.evaluate(()=>window.rpm.length),count)
  await key('Escape');await p.waitForSelector('#quickControls')
  await active('v214');await p.selectOption('#cruise16','false')
  await active(false);await shot('pause')
  await click('[data-action=resume]');await p.waitForSelector('#quickControls',{state:'hidden'})
  await key('z');await p.waitForTimeout(300)
  await key('p');await click('[data-action=lobby]')
  await p.reload();await p.waitForSelector('#launch');await menu();await active(false)
  await p.selectOption('#cruise16','true')
  await click('#dismiss');await frame('heavy');await menu()
  assert.equal(await p.locator('#cruise16').count(),0)
  await click('#dismiss');await frame('jet');await menu();await active(true)
  assert.equal(await p.locator('#rotor64').count(),0)
  await click('#dismiss')
  await p.evaluate(()=>{
   window.rotor=[]
   const draw=CanvasRenderingContext2D.prototype.fillText
   CanvasRenderingContext2D.prototype.fillText=function(text,...args){
    if(this.canvas.id==='hud'&&/^\d+ RPM$/.test(text))window.rotor.push(parseInt(text))
    return draw.call(this,text,...args)
   }
  })
  for(const id of ['scout','heavy','transport']){
   await frame(id);await menu()
   assert.equal(await p.inputValue('#rotor64'),'true')
   await p.selectOption('#motionCurve','classic')
   assert.equal(await p.locator('#rotor64').count(),0)
   await p.selectOption('#motionCurve','recorded')
   assert.equal(await p.inputValue('#rotor64'),'true')
   if(id==='transport'){
    await shot('rotor')
    assert.match(await p.innerText('#response'),/1 秒/)
   }else{
    await click('[data-tune=comparison]')
    await pick(id==='scout'?'roll':'heavy0')
    await p.check('.compareLegend input')
    assert.equal(await p.innerText('[data-baseline]'),'2.0.15')
    await shot('trace-'+id)
    await click('[data-done]')
   }
   await click('#dismiss')
   await p.evaluate(()=>window.rotor.length=0)
   await click('#launch')
   await p.waitForFunction(()=>window.rotor.length>1)
   await p.keyboard.down('w')
   await p.waitForFunction(()=>window.rotor.some(v=>v>=4500))
   if(id==='transport'){
    await key('z')
    await p.waitForFunction(()=>window.rotor.some(v=>v>9500))
   }
   await p.keyboard.up('w')
   await shot('run-'+id)
   await key('Escape');await p.waitForSelector('#quickControls')
   assert.equal(await p.inputValue('#rotor64'),'true')
   await p.selectOption('#rotor64','false')
   await click('[data-action=resume]')
   await p.waitForTimeout(250)
   const n=await p.evaluate(()=>window.rotor.length)
   await p.waitForTimeout(320)
   assert.equal(await p.evaluate(()=>window.rotor.length),n)
   await key('p');await click('[data-action=lobby]')
   console.log('PASS · '+id+' profile, RPM, pause and old response')
  }
  await p.reload();await p.waitForSelector('#launch')
  for(const id of ['scout','heavy','transport']){
   await frame(id);await menu()
   assert.equal(await p.inputValue('#rotor64'),'false')
   await click('#dismiss')
  }
  assert.deepEqual(errors,[])
  console.log('PASS · offline launch, jet inputs, 5 video traces and RPM, C and right click, pause toggle, persistence and profile isolation')
 }finally{
  await app.close()
  fs.rmSync(profile,{recursive:true,force:true})
 }
})().catch(e=>{console.error(e);process.exitCode=1})
