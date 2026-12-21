// Run the published game with a disposable profile. The checks observe
// the pitch and climb readouts, without injecting a pose into Flight.
const {_electron,chromium}=require('playwright')
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const exe=process.env.AIRSHIFT_ELECTRON
const out=path.resolve(process.env.AIRSHIFT_QA||'.work/'+require('../package.json').version.replaceAll('.',''))
fs.mkdirSync(out,{recursive:true})
const profile=fs.mkdtempSync(path.join(out,'pitch-'))
;(async()=>{
 const app=exe?await _electron.launch({executablePath:exe,args:['--user-data-dir='+profile,'--mute-audio']}):
  await chromium.launch({channel:process.env.CHANNEL||'msedge',args:['--enable-unsafe-swiftshader','--mute-audio']})
 const p=exe?await app.firstWindow():await app.newPage({offline:true,viewport:{width:1366,height:768}})
 const errors=[]
 const snap=name=>p.screenshot({path:path.join(out,(exe?'mac':'edge')+'-lift-'+name+'.jpg'),quality:92})
 try{
  p.setDefaultTimeout(18000)
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  if(!exe)await p.goto(pathToFileURL(path.resolve('Airshift.html')).href)
  await p.waitForSelector('#launch')
  await p.bringToFront()
  assert((await p.title()).includes(require('../package.json').version))
  const click=q=>p.click(q)
  const waitLabel=label=>p.waitForFunction(v=>document.querySelector('.instruction b')?.textContent===v,label)
  const enter=async()=>{
   await click('[data-mode="4"]');await click('#launch');await click('[data-frame=scout]')
   await p.locator('[data-lesson]').filter({hasText:'俯仰与升降'}).click()
   await click('[data-phase="4"]')
  }
  const liftCheck=async(sign,key)=>{
   await p.waitForFunction(({sign,key})=>{
    const line=document.querySelector('.coachLine').textContent
    const m=line.match(/俯仰 ([-.\d]+)°.*升降率 ([-.\d]+) m\/s/)
    return m&&sign*Number(m[1])>=1&&sign*Number(m[1])<=15&&Number(m[2])>=3&&line.includes(key)
   },{sign,key})
   console.log('Observed',await p.innerText('.coachLine'))
  }
  await enter()
  const content=await p.innerText('.briefBody')
  assert(content.includes('低头 15°')&&content.includes('抬头 15°')&&!content.includes('临时使用'))
  assert.equal(await p.innerText('.briefStep kbd'),'W')
  await snap('brief')
  await click('[data-start-lesson=demo]')
  await liftCheck(-1,'W')
  await snap('negative')
  await click('[data-camera=pilot]')
  await liftCheck(1,'W')
  await snap('positive')
  await waitLabel('示范完成')
  await p.keyboard.press('Escape');await p.waitForSelector('#lobby')
  await click('[data-show=settings]');await click('[data-tab=keys]')
  await p.locator('[data-bind=KeyW][data-slot="0"]').first().click()
  await p.keyboard.press('j')
  await click('[data-tab=flight]')
  assert((await p.innerText('#panel')).includes('±15° 内按住 J'))
  await click('#dismiss')
  await enter()
  assert.equal(await p.innerText('.briefStep kbd'),'J')
  await click('[data-start-lesson=demo]');await click('[data-steps]')
  await click('[data-unit="4"]')
  await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
  await p.keyboard.down('j')
  await liftCheck(1,'J')
  await snap('custom')
  await waitLabel('单步通过')
  await p.keyboard.up('j')
  await click('[data-results]')
  assert.equal(await p.inputValue('.motionChart select'),'climb')
  await snap('chart')
  assert.deepEqual(errors,[])
  console.log('Passed: ±15° explanation, both climbs, cockpit, remap, takeover and climb chart',exe?'Mac':'offline')
 }catch(e){
  await snap('failed').catch(()=>{})
  console.log(await p.locator('body').innerText().then(t=>t.slice(-420)))
  throw e
 }finally{await app.close();fs.rmSync(profile,{force:true,recursive:true})}
})().catch(e=>{console.error(e);process.exitCode=1})
