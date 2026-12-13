const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')

const channel=process.env.CHANNEL||'msedge'
const app=pathToFileURL(path.resolve('Airshift.html')).href
const shot=(p,name)=>p.screenshot({path:'.work/'+channel+'-'+name+'.jpg',quality:94})
const select=(p,id,value)=>p.selectOption('#'+id,value)
const options=(p,id)=>p.locator('#'+id+' option').evaluateAll(items=>items.map(item=>item.value))
const tab=(p,name)=>p.click('[data-tab="'+name+'"]')
const close=p=>p.click('[data-action=close]')
const pause=async p=>{
 await p.keyboard.up('Space')
 await p.keyboard.press('KeyP')
 await p.waitForSelector('[data-action=resume]')
}
const hud=(p,...tags)=>p.waitForFunction(tags=>tags.every(t=>flightText.live.some(label=>label.includes(t))),tags)

async function modelSettings(p){
 const {triangle}=await import('./glb-fixture.js')
 const {units}=await import('../src/units.js')
 await p.click('[data-show=settings]')
 await tab(p,'display')
 assert.deepEqual(await options(p,'modelDetail'),['follow','low','high','viewer','local'])
 assert.equal(await p.inputValue('#modelDetail'),'viewer')
 for(const detail of ['low','local','viewer','follow','high']){
  await select(p,'modelDetail',detail)
  assert.equal(await p.inputValue('#quality'),'low')
  for(const quality of ['high','auto','low']){
   await select(p,'quality',quality)
   assert.equal(await p.inputValue('#modelDetail'),detail)
  }
 }
 // Show high-detail models and low scene quality side by side.
 await p.click('#response .tuneTitle')
 await shot(p,'units')
 await p.click('#localModelPanel summary')
 const slots=await options(p,'modelSlot')
 assert.equal(slots.length,10)
 assert.deepEqual([...slots].sort(),Object.keys(units).sort())
 for(const id of ['aa','jet','tank','lightTank'])assert(slots.includes(id))
 const buffer=Buffer.from(await triangle().arrayBuffer())
 const active=slot=>'airshift-'+slot+'.glb'
 const heading=slot=>['-Z','+X','+Z','-X'][slots.indexOf(slot)%4]
 const saved=()=>p.waitForFunction(()=>document.querySelector('#localModelStatus')?.textContent.includes('已在本机保存'))
 const done=()=>p.waitForFunction(()=>document.querySelector('#localModelStatus')?.textContent.startsWith('当前使用'))
 for(const slot of slots){
  await select(p,'modelSlot',slot)
  assert.match(await p.innerText('#localModelStatus'),/内置模型/)
  assert(await p.isDisabled('#rememberModel'))
  await p.setInputFiles('#localModelFile',{name:active(slot),mimeType:'model/gltf-binary',buffer})
  await p.waitForFunction(name=>document.querySelector('#localModelStatus')?.textContent.includes(name),active(slot))
  assert.equal(await p.inputValue('#modelDetail'),'local')
  assert.equal(await p.inputValue('#quality'),'low')
  assert(!await p.isChecked('#rememberModel'))
  if(['aa','scout','tank'].includes(slot)){
   await p.click('#rememberModel')
   await saved()
  }
  await select(p,'localModelHeading',heading(slot))
  if(await p.isChecked('#rememberModel'))await saved()
 }
 for(const slot of slots.slice().reverse()){
  await select(p,'modelSlot',slot)
  assert((await p.innerText('#localModelStatus')).includes(active(slot)))
  assert.equal(await p.inputValue('#localModelHeading'),heading(slot))
 }
 // Exercise the actual scene with the generated local fixtures before clearing them.
 await close(p)
 await launch(p,2,400)
 await hud(p,'综合训练','01:59')
 await pause(p)
 await p.click('[data-action=lobby]')
 await p.click('[data-show=settings]')
 await tab(p,'display')
 assert.equal(await p.inputValue('#modelDetail'),'local')
 await p.click('#localModelPanel summary')
 await select(p,'modelSlot','aa')
 await p.click('[data-tune=clearModel]')
 await done()
 assert.match(await p.innerText('#localModelStatus'),/内置模型/)
 await select(p,'modelSlot','jet')
 assert((await p.innerText('#localModelStatus')).includes(active('jet')))
 await select(p,'modelDetail','high')
 await tab(p,'practice')
 assert.match(await p.innerText('#response'),/LAV-AA · 30 mm 机炮\s*1000 m/)
 await select(p,'startHeight','20')
 await p.fill('[data-value=aaAccuracy]','62')
 await p.press('#aaAccuracy','ArrowRight')
 assert.equal(await p.inputValue('[data-value=aaAccuracy]'),'63')
 await p.click('#response .tuneTitle:first-child')
 await shot(p,'ground-settings')
 await close(p)
 await p.reload()
 await p.click('[data-show=settings]')
 await tab(p,'display')
 assert.equal(await p.inputValue('#modelDetail'),'high')
 assert.equal(await p.inputValue('#quality'),'low')
 await p.click('#localModelPanel summary')
 await select(p,'modelSlot','jet')
 assert.match(await p.innerText('#localModelStatus'),/内置模型/)
 for(const frame of ['tank','scout']){
  await select(p,'modelSlot',frame)
  await saved()
  assert((await p.innerText('#localModelStatus')).includes(active(frame)))
  assert.equal(await p.inputValue('#localModelHeading'),heading(frame))
  assert(await p.isChecked('#rememberModel'))
 }
 // Forget just this file without unloading it during the current session.
 await p.click('#rememberModel')
 await done()
 assert((await p.innerText('#localModelStatus')).includes(active('scout')))
 assert(!await p.isChecked('#rememberModel'))
 await select(p,'modelSlot','aa')
 assert.match(await p.innerText('#localModelStatus'),/内置模型/)
 await p.reload()
 await p.click('[data-show=settings]')
 await tab(p,'display')
 await p.click('#localModelPanel summary')
 await select(p,'modelSlot','tank')
 await saved()
 await p.click('[data-tune=clearModel]')
 await done()
 await select(p,'modelSlot','scout')
 assert.match(await p.innerText('#localModelStatus'),/内置模型/)
 await tab(p,'practice')
 assert.equal(await p.inputValue('#aaAccuracy'),'63')
 assert.equal(await p.inputValue('#startHeight'),'20')
 await close(p)
}

async function launch(p,mode,expectedHeight){
 await p.click('[data-mode="'+mode+'"]')
 await p.evaluate(()=>{flightText.live=[];flightText.seen.clear();flightText.openingHeight=null})
 await p.click('#launch')
 await p.keyboard.down('Space')
 await p.waitForFunction(()=>flightText.openingHeight!==null)
 assert.equal(await p.evaluate(()=>flightText.openingHeight),expectedHeight)
}
async function lowFlight(p){
 await launch(p,2,20)
 await hud(p,'综合训练','近地隐匿')
 await shot(p,'low-flight')
 const width=await p.locator('#view').evaluate(el=>el.width)
 await pause(p)
 await p.click('[data-action=settings]')
 await tab(p,'display')
 assert.equal(await p.inputValue('#modelDetail'),'high')
 await select(p,'modelDetail','low')
 assert.equal(await p.inputValue('#quality'),'low')
 await close(p)
 const before=await p.evaluate(()=>flightText.frames)
 await p.click('[data-action=resume]')
 await p.keyboard.down('Space')
 await p.waitForFunction(count=>flightText.frames>count,before)
 await hud(p,'综合训练','近地隐匿')
 assert.equal(await p.locator('#view').evaluate(el=>el.width),width)
 await pause(p)
 await p.click('[data-action=lobby]')
 await p.click('[data-airframe=transport]')
 await p.click('[data-show=settings]')
 await tab(p,'practice')
 assert.equal(await p.inputValue('#aaAccuracy'),'63')
 await select(p,'startHeight','20')
 await close(p)
 await launch(p,1,20)
 await hud(p,'导弹规避','运输直升机','01:58')
 const hidden=await p.evaluate(()=>[...flightText.seen].filter(label=>label.includes('近地隐匿')))
 assert.deepEqual(hidden,[])
 await pause(p)
 await p.click('[data-action=lobby]')
}

async function aaPrimary(p){
 // Choose each secondary preset in an ordinary offline round. Fix only
 // the chance roll after the scene has been built, then read the real HUD.
 for(const variant of [3,5]){
  await p.reload()
  await p.click('[data-mode="2"]')
  for(let n=0;n<variant;n++)await p.click('[data-type="1"]')
  await p.click('[data-show=settings]')
  await tab(p,'practice')
  await p.fill('[data-value=aaAccuracy]','100')
  await close(p)
  await launch(p,2,400)
  await hud(p,'01:59')
  await p.evaluate(()=>{Math.random=()=>.1})
  await hud(p,'LAV-AA · 30 mm 机炮','−14%')
  await shot(p,'aa-hit-'+variant)
  await p.keyboard.up('Space')
 }
 await p.reload()
}

async function verify(){
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 const p=await browser.newPage({viewport:{width:1440,height:900},offline:true})
 const errors=[]
 p.setDefaultTimeout(18000)
 p.on('pageerror',e=>errors.push(e.message))
 p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
 try{
  // Capture only text actually rendered on the HUD, including the first frame.
  await p.addInitScript(()=>{
   const ctx=CanvasRenderingContext2D.prototype,{clearRect,fillText}=ctx
   window.flightText={live:[],seen:new Set(),frames:0,openingHeight:null}
   ctx.clearRect=function(...args){
    if(this.canvas.id==='hud'){flightText.live=[];flightText.frames++}
    return clearRect.apply(this,args)
   }
   ctx.fillText=function(...args){
    if(this.canvas.id==='hud'){
     const label=String(args[0])
     // The map and compass also show numbers. Only sample the altitude dial.
     if(flightText.openingHeight===null&&/^\d+$/.test(label)&&flightText.live.includes('高度  M')){
      flightText.openingHeight=Number(label)
     }
     flightText.live.push(label)
     flightText.seen.add(label)
    }
    return fillText.apply(this,args)
   }
  })
  await p.goto(app)
  await aaPrimary(p)
  await modelSettings(p)
  await lowFlight(p)
  assert.deepEqual(errors,[])
  console.log(channel,'offline model detail, 10 GLB slots, opt-in persistence, headings, removal, saved practice options and opening HUD states OK')
 }catch(e){
  console.error(errors,await p.evaluate(()=>({hud:window.flightText?.live,page:document.querySelector('#panel')?.dataset.page,
   model:document.querySelector('#localModelStatus')?.textContent})))
  throw e
 }finally{await browser.close()}
}
verify().catch(e=>{console.error(e);process.exitCode=1})
