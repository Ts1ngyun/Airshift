const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
async function check(){
 const b=await chromium.launch({channel:process.env.CHANNEL||'chrome',headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const p=await b.newPage({viewport:{width:960,height:540},offline:true})
  const errors=[]
  p.on('pageerror',e=>errors.push(String(e)))
  // Supply 100 ms timestamps to exercise a full timed round in headless mode.
  await p.addInitScript(()=>{
   const raf=window.requestAnimationFrame.bind(window)
   let simulated=0
   window.requestAnimationFrame=cb=>raf(t=>cb(simulated=Math.max(t,simulated+100)))
  })
  await p.goto(pathToFileURL(path.resolve('Airshift.html')).href)
  await p.click('[data-mode="2"]')
  await p.click('#launch')
  let reports=0
  do{
   await p.locator('#panel[open]:is([data-page=death],[data-page=results])').waitFor({timeout:180000})
   if(await p.getAttribute('#panel','data-page')==='results')break
   assert((await p.locator('.lossRows li').count())>=1)
   reports++
   await p.click('[data-action=rejoin]')
  }while(reports<60)
  await p.getByRole('heading',{name:'训练结算'}).waitFor({timeout:2000})
  console.log('Confirmed reports:',reports)
  const summary=await p.innerText('#content')
  assert(summary.includes('02:00')&&summary.includes('成功规避')&&summary.includes('清除靶标'))
  console.log('Auto finish OK',summary.replaceAll('\n',' '))
  assert.deepEqual(errors,[])
 }finally{await b.close()}
}
check().catch(e=>{console.error(e);process.exitCode=1})
