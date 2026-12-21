// Two native starts against the same private test profile. No user save
// is read, staged, or overwritten. Pass the packaged desktop executable.
const {_electron}=require('playwright')
const fs=require('node:fs'),path=require('node:path')
const assert=require('node:assert/strict')
const executablePath=process.env.AIRSHIFT_ELECTRON
if(!executablePath)throw Error('Set AIRSHIFT_ELECTRON to the packaged executable')
const dir=path.resolve(process.env.AIRSHIFT_QA||'.work/'+require('../package.json').version.replaceAll('.',''))
fs.mkdirSync(dir,{recursive:true})
const profile=fs.mkdtempSync(path.join(dir,'restart-'))
async function session(first){
 const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio']})
 try{
  const p=await app.firstWindow()
  const errors=[]
  p.setDefaultTimeout(16000)
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  const context=await app.evaluate(({app,BrowserWindow})=>{
   const [win]=BrowserWindow.getAllWindows()
   const {sandbox,contextIsolation,nodeIntegration}=win.webContents.getLastWebPreferences()
   return {dir:app.getPath('userData'),version:app.getVersion(),sandbox,contextIsolation,nodeIntegration}
  })
  assert.equal(fs.realpathSync(context.dir),fs.realpathSync(profile))
  assert.equal(context.version,require('../package.json').version)
  assert(context.sandbox&&context.contextIsolation&&!context.nodeIntegration)
  await p.waitForSelector('#launch')
  assert(p.url().startsWith('file:')&&p.url().endsWith('/Airshift.html'))
  assert.equal(await p.evaluate(()=>typeof window.require),'undefined')
  const click=q=>p.click(q)
  const choice=()=>p.inputValue('#terrain')
  if(first){
   assert.equal(await choice(),'coast')
   await click('[data-airframe=heavy]')
   await p.selectOption('#terrain','valley')
   await click('[data-show=settings]');await click('[data-tab=flight]')
   assert.equal(await p.inputValue('#preset'),'kiana')
   await p.selectOption('#preset','classic')
   await click('[data-tab=keys]')
   await p.locator('[data-bind=ArrowDown]').first().click()
   await p.keyboard.press('j')
   await click('#dismiss')
   assert.equal(await choice(),'valley')
  }else{
   assert.equal(await choice(),'valley')
   assert.equal(await p.getAttribute('[data-airframe=heavy]','aria-pressed'),'true')
   await click('[data-show=settings]');await click('[data-tab=flight]')
   assert.equal(await p.inputValue('#preset'),'classic')
   await click('[data-tab=keys]')
   assert.equal(await p.locator('[data-bind=ArrowDown]').first().innerText(),'J')
   await click('#dismiss')
   await click('[data-airframe=scout]')
   await click('[data-show=settings]');await click('[data-tab=flight]')
   assert.equal(await p.inputValue('#preset'),'kiana')
   await click('#dismiss')
   await click('#typeRow');await click('[data-all=no]');await click('#donePicking')
   await click('#launch')
   await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
   await p.keyboard.press('p');await click('[data-action=lobby]')
  }
  assert.deepEqual(errors,[])
  console.log('OK',first?'Clean start and save':'Cold restart, independent profiles, custom key and flight',context.version)
 }finally{await app.close()}
}
;(async()=>{
 await session(true);await session(false)
 fs.rmSync(profile,{recursive:true,force:true})
})().catch(e=>{console.error(e);process.exitCode=1})
