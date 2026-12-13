// Exercise an actual loss and respawn via UI input only, including the desktop shell.
const {chromium,_electron}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const fs=require('node:fs')
const desktop=process.env.AIRSHIFT_ELECTRON
const channel=desktop?'desktop':process.env.CHANNEL||'msedge'
async function run(){
 const folder=desktop&&fs.mkdtempSync(path.resolve('.work/test-report-'))
 const file=path.resolve(process.argv[2]||'Airshift.html')
 const app=desktop?await _electron.launch({executablePath:path.resolve(desktop),
  args:['--user-data-dir='+folder,path.dirname(file)]}):
  await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const p=desktop?await app.firstWindow():await app.newPage({offline:true,viewport:{width:1440,height:900}})
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  if(!desktop)await p.goto(pathToFileURL(file).href)
  await p.waitForSelector('#launch')
  await p.evaluate(()=>{
   const raf=window.requestAnimationFrame.bind(window)
   let elapsed=0
   window.requestAnimationFrame=cb=>raf(t=>cb(elapsed=Math.max(t,elapsed+92)))
  })
  const click=q=>p.click(q)
  const shot=id=>p.screenshot({path:'.work/'+channel+'-'+id+'.jpg',quality:94})
  await click('[data-show=settings]')
  await click('[data-tab=practice]')
  await p.selectOption('#startHeight','120')
  await click('[data-action=close]')
  await click('[data-mode="1"]')
  await click('[data-type="1"]')
  await click('#launch')
  await p.keyboard.down('Space')
  await p.waitForSelector('#panel[open][data-page=death]',{timeout:26000})
  await p.keyboard.up('Space')
  const loss=await p.innerText('.lossReport')
  assert.match(loss,/毒刺/)
  assert.match(loss,/步兵/)
  assert.match(loss,/100%/)
  assert.match(loss,/致命/)
  assert.equal(await p.locator('.lossRows li').count(),2)
  assert.equal(await p.evaluate(()=>document.pointerLockElement),null)
  await shot('debrief')
  await p.keyboard.press('Escape')
  await p.keyboard.press('Backspace')
  await p.waitForTimeout(460)
  assert(await p.isVisible('#panel[open][data-page=death]'))
  assert.equal(await p.innerText('.lossReport'),loss)
  if(!desktop){
   for(const [width,height] of [[844,390],[390,844],[320,530]]){
    await p.setViewportSize({width,height})
    assert(await p.evaluate(()=>document.querySelector('#panel').scrollWidth<=document.querySelector('#panel').clientWidth+1))
   }
   await shot('debrief-narrow')
   await p.setViewportSize({width:1440,height:900})
  }
  await click('[data-action=rejoin]')
  await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
  await p.keyboard.press('KeyP')
  await click('[data-action=finish]')
  await click('.pastLoss summary')
  assert.equal(await p.innerText('.lossReport'),loss)
  assert.deepEqual(errors,[])
  console.log(channel,'actual hit log, pause, Esc ignored, rejoin and report retained in results OK',loss.replaceAll('\n',' '))
 }finally{
  await app.close()
  if(folder)fs.rmSync(folder,{recursive:true,force:true})
 }
}
run().catch(e=>{console.error(e);process.exitCode=1})
