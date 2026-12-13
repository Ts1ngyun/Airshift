const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const channel=process.env.CHANNEL||'chrome'
const app=pathToFileURL(path.resolve('Airshift.html')).href
async function run(){
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 const errors=[]
 try{
  const p=await browser.newPage({viewport:{width:1366,height:768},offline:true})
  p.on('pageerror',e=>errors.push(String(e)))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  p.setDefaultTimeout(6000)
  const click=q=>p.click(q)
  const shot=name=>p.screenshot({path:'.work/'+channel+'-'+name+'.jpg',quality:92})
  // The telemetry line reports local ground clearance, independent of
  // target distance, airspeed, ceiling labels or the score.
  await p.addInitScript(()=>{
   const ctx=CanvasRenderingContext2D.prototype,{fillText}=ctx
   window.agl=[]
   document.addEventListener('keydown',e=>{if(e.code==='Backspace')agl=[]},true)
   ctx.fillText=function(...args){
    if(this.canvas.id==='hud'){
     const height=/^离地高度\s+(\d+) M$/.exec(args[0])
     if(height)agl.push(Number(height[1]))
    }
    return fillText.apply(this,args)
   }
  })
  const checkHeight=async(expected,action)=>{
   await p.waitForFunction(()=>agl.length>0)
   assert.equal(await p.evaluate(()=>agl[0]),expected,action)
  }
  const launch=async(expected,action)=>{
   await p.evaluate(()=>agl=[])
   await click('#launch')
   await checkHeight(expected,action)
  }
  const reset=async(expected,action)=>{
   await p.keyboard.press('Backspace')
   await checkHeight(expected,action)
  }
  await p.goto(app)
  await click('[data-show=capture]')
  assert.match(await p.innerText('.baseline'),/17\.31 m/)
  await shot('capture')
  await click('#dismiss')
  const limits={scout:600,heavy:600,transport:800,jet:1100}
  const climb={scout:'18.34',heavy:'11.78',transport:'8.52',jet:'14.14'}
  for(const [id,limit] of Object.entries(limits)){
   await click('[data-airframe='+id+']')
   await click('[data-show=capture]')
   assert.equal(await p.locator('.baseline strong').nth(1).innerText(),climb[id]+' m')
   await click('#dismiss')
   const expected=id==='jet'?600:400
   await click('[data-show=settings]');await click('[data-tab=practice]')
   assert.equal(await p.inputValue('#startHeight'),'0')
   assert.equal(await p.innerText('#startHeight option:checked'),'按机型 · '+expected+' m')
   assert.equal(await p.locator('#startHeight option[value="400"]').count(),1)
   assert.equal(await p.locator('#startHeight option').last().getAttribute('value'),String(limit))
   await p.selectOption('#telemetry','true')
   await click('[data-action=close]')
   const modes=id==='transport'?[0,1]:[0,1,2,3]
   for(const mode of modes){
    const label=id+' mode '+mode
    await click('[data-mode="'+mode+'"]')
    await launch(expected,label+' launch')
    const descent=id==='jet'?'ArrowUp':'KeyS'
    await p.keyboard.down(descent)
    await p.waitForFunction(height=>agl.at(-1)<=height-2,expected)
    await p.keyboard.up(descent)
    await reset(expected,label+' reset')
    if(mode===modes.at(-1)){
     // A selection made during the session must win on the next reset,
     // including in dogfight mode.
     await p.keyboard.press('KeyP');await click('[data-action=settings]')
     await click('[data-tab=practice]');await p.selectOption('#startHeight','120')
     await click('[data-action=close]');await click('[data-action=resume]')
     await reset(120,label+' manual reset')
    }
    await p.keyboard.press('KeyP');await click('[data-action=lobby]')
   }
   await click('[data-show=settings]');await click('[data-tab=practice]')
   assert.equal(await p.inputValue('#startHeight'),'120')
   await p.selectOption('#startHeight',String(limit))
   await click('[data-action=close]')
  }
  await p.reload()
  for(const [id,limit] of Object.entries(limits)){
   await click('[data-airframe='+id+']')
   await click('[data-show=settings]');await click('[data-tab=practice]')
   assert.equal(await p.inputValue('#startHeight'),String(limit))
   await click('[data-action=close]')
   await launch(limit,id+' saved ceiling')
   await p.keyboard.down('KeyW');await p.waitForTimeout(700)
   if(id==='jet')await shot('ceiling')
   await p.keyboard.up('KeyW');await p.keyboard.press('KeyP')
   await click('[data-action=finish]')
   const stats=await p.innerText('#content')
   assert(stats.includes(limit+' m'),stats)
   assert.equal(stats.includes('命中率'),id!=='transport')
   await click('[data-action=lobby]')
  }
  const mobile=await browser.newPage({viewport:{width:844,height:390},offline:true,hasTouch:true,isMobile:true})
  mobile.on('pageerror',e=>errors.push(String(e)))
  await mobile.goto(app)
  mobile.setDefaultTimeout(6000)
  await mobile.tap('[data-airframe=scout]');await mobile.tap('#loadout')
  await mobile.tap('[data-pick=ground]');await mobile.tap('#dismiss')
  assert.match(await mobile.innerText('#loadout'),/空对地导弹/)
  await mobile.tap('#launch')
  await mobile.tap('[data-key=Cycle]')
  await mobile.waitForFunction(()=>document.querySelector('[data-key=Cycle]').textContent==='切主炮')
  await mobile.tap('#hold');await mobile.tap('[data-action=lobby]')
  await mobile.tap('[data-airframe=transport]');await mobile.tap('#launch')
  assert(await mobile.isVisible('#arena'))
  for(const id of ['Fire','Cycle'])assert(await mobile.isHidden('[data-key='+id+']'))
  assert.deepEqual(errors,[])
  console.log(channel,'offline checklist, four lift baselines, default height + reset across 14 combinations, manual overrides, saved ceilings and results, touch switching and unarmed transport OK')
 }finally{await browser.close()}
}
run().catch(e=>{console.error(e);process.exitCode=1})
