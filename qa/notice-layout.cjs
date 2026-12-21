// Exercise the standalone build, including short windows and unavailable storage.
const {chromium} = require('playwright')
const assert = require('node:assert/strict')
const {pathToFileURL} = require('node:url')
const path = require('node:path')
const fs = require('node:fs')
const out = path.resolve('.work/notice')
fs.mkdirSync(out, {recursive:true})
;(async () => {
 const browser = await chromium.launch({channel:process.env.CHANNEL || 'msedge'})
 try {
  const p = await browser.newPage({offline:true})
  const errors = []
  p.on('pageerror', e=>errors.push(e.message))
  p.setDefaultTimeout(10000)
  await p.goto(pathToFileURL(path.resolve('Airshift.html')).href)
  for (const [width,height] of [[1536,926],[1280,720],[1024,600],[720,390],[390,844],[320,540]]) {
   await p.setViewportSize({width,height})
   await p.waitForSelector('#pilotNotice')
   await p.screenshot({path:path.join(out,width+'.jpg')})
   for(const selector of ['#pilotNotice','#noticeBody','.noticeActions','#noticeTitle','#enterLobby']){
    const fits = await p.locator(selector).evaluate(el=>{
     const r = el.getBoundingClientRect()
     return r.top>=0 && r.bottom<=innerHeight+1 && r.left>=0 && r.right<=innerWidth+1 && el.scrollWidth<=el.clientWidth+1
    })
    assert(fits, width+' '+selector)
   }
   const sources = p.locator('#noticeBody summary').last()
   await sources.click()
   assert.match(await p.innerText('#noticeSources'),/fflate 0.8.3/)
   assert(await p.locator('#noticeBody').evaluate(el=>el.scrollWidth<=el.clientWidth+1))
   await sources.click()
   await p.locator('#noticeBody').evaluate(el=>el.scrollTop=0)
  }
  await p.reload()
  await p.waitForSelector('#pilotNotice')
  assert(await p.isDisabled('#readNotice'))
  await p.locator('#noticeBody').press('End')
  await p.waitForSelector('#readNotice:enabled')
  await p.setViewportSize({width:1280,height:720})
  await p.evaluate(()=>localStorage.setItem('airshift.notice','old version'))
  await p.reload()
  await p.waitForSelector('#pilotNotice')
  await p.addInitScript(()=>Object.defineProperty(window,'localStorage',{get(){throw new Error('storage unavailable')}}))
  await p.reload()
  await p.locator('#noticeBody').press('End')
  await p.check('#readNotice')
  await p.click('#enterLobby')
  await p.waitForSelector('[data-airframe=jet]')
  await p.reload()
  await p.waitForSelector('#pilotNotice')
  assert(await p.isDisabled('#enterLobby'))
  assert.deepEqual(errors,[])
  console.log('PASS · six notice layouts, terms changed, storage unavailable')
 } finally {await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
