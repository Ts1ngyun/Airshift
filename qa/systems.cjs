const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')

const channel=process.env.CHANNEL||'msedge'
const url=pathToFileURL(path.resolve('Airshift.html')).href
const shot=(page,name)=>page.screenshot({path:'.work/'+channel+'-'+name+'.jpg',quality:94})
const errors=[]

async function open(browser,mobile=false){
 const page=await browser.newPage({offline:true,isMobile:mobile,hasTouch:mobile,
  viewport:mobile?{width:320,height:600}:{width:1440,height:900}})
 page.setDefaultTimeout(20000)
 page.on('pageerror',e=>errors.push(e.message))
 page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
 // Observe only the game's rendered HUD. No access to its simulation state.
 await page.addInitScript(require('./hud-arcs.cjs'))
 await page.addInitScript(()=>{
  const start=AudioBufferSourceNode.prototype.start
  window.oneShots=[]
  AudioBufferSourceNode.prototype.start=function(...args){
   if(this.buffer&&!this.loop)oneShots.push([this.buffer.duration,this.playbackRate.value])
   return start.apply(this,args)
  }
  const ctx=CanvasRenderingContext2D.prototype,{clearRect,fillText}=ctx
  window.hudLog={live:[],history:[]}
  ctx.clearRect=function(...args){
   if(this.canvas.id==='hud'){
    hudLog.history.push(hudLog.live)
    if(hudLog.history.length>400)hudLog.history.shift()
    hudLog.live=[]
   }
   return clearRect.apply(this,args)
  }
  ctx.fillText=function(...args){
   if(this.canvas.id==='hud')hudLog.live.push(String(args[0]))
   return fillText.apply(this,args)
  }
 })
 await page.goto(url)
 return page
}

async function trailGuide(p,mobile=false,standalone=true){
 const press=selector=>mobile?p.tap(selector):p.click(selector)
 const guide=p.locator('#trailGuide'),viewer=p.locator('#trailViewer'),scroll=viewer.locator('.trailScroll')
 assert.equal(await guide.evaluate(el=>el.open),false)
 await press('#trailGuide summary')
 const preview=guide.locator('[data-tune=trailOpen] img')
 await preview.scrollIntoViewIfNeeded()
 const [width,height,embedded]=await preview.evaluate(async img=>{
  await img.decode()
  return [img.naturalWidth,img.naturalHeight,img.src.startsWith('data:image/jpeg;base64,')]
 })
 assert.deepEqual([width,height,embedded],[2160,1346,standalone])
 assert(await guide.evaluate(el=>el.scrollWidth<=el.clientWidth+1))
 await press('[data-tune=trailOpen]')
 assert(await viewer.isVisible())
 await viewer.locator('img').evaluate(img=>img.decode())
 assert(await scroll.evaluate(el=>el.scrollWidth>el.clientWidth))
 assert(await viewer.evaluate(el=>el.scrollWidth<=el.clientWidth+1))
 await press('[data-tune=trailFit]')
 assert(await scroll.evaluate(el=>el.scrollWidth<=el.clientWidth+1&&el.scrollHeight<=el.clientHeight+1))
 await press('[data-tune=trailFit]')
 assert(await scroll.evaluate(el=>el.scrollWidth>el.clientWidth))
 if(mobile)await press('[data-tune=trailClose]')
 else await p.keyboard.press('Escape')
 await viewer.waitFor({state:'hidden'})
 assert(await p.locator('#panel').isVisible())
 await press('#trailGuide summary')
 assert.equal(await guide.evaluate(el=>el.open),false)
}

async function settings(p,incoming){
 const missiles=async()=>{
  await p.click('[data-show=settings]')
  await p.click('[data-tab=missiles]')
  assert.equal(await p.locator('[data-wave-row]').count(),9)
 }
 await p.click('[data-show=settings]')
 await p.click('[data-tab=practice]')
 await p.fill('[data-value=waveScale]','90')
 await p.click('[data-tab=missiles]')
 await trailGuide(p)
 assert.equal(await p.inputValue('#showTypes'),'false')
 assert.equal(await p.locator('[data-wave-row]').count(),9)
 for(let i=1;i<=9;i++){
  const row=p.locator('[data-wave-row="'+i+'"]'),spec=incoming[i]
  const text=await row.innerText()
  for(const label of [spec.code,spec.name,spec.originLabel,spec.range+' m',spec.terminal?'100 m':spec.lock?spec.lock+' m':'—']){
   assert(text.includes(label),'row '+i+' missing '+label)
  }
  assert.equal(text.includes('训练暂定'),!!spec.estimate)
  assert.equal(await row.locator('input[type=range]').inputValue(),'100')
 }
 await p.fill('[data-value=waveSpeed-1]','127')
 await p.fill('[data-value=waveSpeed-8]','85')
 await p.press('#waveSpeed-8','ArrowRight')
 assert.equal(await p.inputValue('[data-value=waveSpeed-8]'),'86')
 assert.equal(await p.inputValue('#waveSpeed-1'),'127')
 await p.click('.waveHeader')
 await shot(p,'missiles')
 await p.click('[data-action=close]')
 await p.reload()
 await missiles()
 assert.equal(await p.inputValue('#waveSpeed-1'),'127')
 assert.equal(await p.inputValue('#waveSpeed-8'),'86')
 await p.click('[data-reset-wave="1"]')
 assert.equal(await p.inputValue('#waveSpeed-1'),'100')
 assert.equal(await p.inputValue('#waveSpeed-8'),'86')
 await p.selectOption('#showTypes','true')
 await p.click('[data-tune=reset]')
 assert.equal(await p.inputValue('#waveSpeed-8'),'100')
 assert.equal(await p.inputValue('#showTypes'),'false')
 await p.click('[data-tab=practice]')
 assert.equal(await p.inputValue('#waveScale'),'90')
 await p.fill('[data-value=waveScale]','100')
 await p.click('[data-action=close]')
 await p.reload()
 await missiles()
 assert.equal(await p.inputValue('#waveSpeed-8'),'100')
 await p.click('[data-action=close]')
}

async function jetRack(p){
 await p.click('[data-airframe=jet]')
 await p.click('#loadout')
 const choices=p.locator('[data-index="1"][data-pick]')
 assert.equal(await choices.count(),3)
 assert.match(await p.innerText('#content'),/三选一/)
 for(const id of ['cannon25','cannon30']){
  const card=await p.innerText('[data-pick="'+id+'"]')
  assert.match(card,/弹药无限.*过热冷却/)
  assert(card.includes(id==='cannon25'?'0.098 s':'0.175 s'))
  assert.doesNotMatch(card,/弹仓|装填/)
 }
 for(const [id,rounds] of [['rocket70',16],['airMissile',2],['jetRadar',2]]){
  assert((await p.innerText('[data-pick='+id+']')).includes('弹仓 '+rounds+' 发'))
 }
 assert.match(await p.innerText('[data-pick=rocket70]'),/装填 1\.5 s \/ 发/)
 assert.match(await p.innerText('[data-pick=airMissile]'),/装填 30 s \/ 发[\s\S]*锁定 1\.1 s.*同目标连发间隔 1 s/)
 assert.match(await p.innerText('[data-pick=jetRadar]'),/末段制导[\s\S]*装填 30 s \/ 发[\s\S]*发射间隔 1 s.*无需锁定/)
 for(const id of ['airMissile','rocket70','jetRadar']){
  const choice=p.locator('[data-pick="'+id+'"]')
  await choice.click()
  assert.equal(await p.locator('[data-index="1"][aria-pressed=true]').count(),1)
  assert.equal(await choice.getAttribute('aria-pressed'),'true')
  assert.equal(await p.innerText('#comparison tbody tr:last-child th'),await choice.locator('strong').innerText())
 }
 await shot(p,'jet-rack')
 await p.click('[data-action=close]')
 await p.reload()
 assert.match(await p.innerText('#loadout'),/雷达制导导弹/)
 await p.click('[data-mode="0"]')
 await p.click('#launch')
 await p.keyboard.press('Digit2')
 await hud(p,'末段制导 100 M','2 / 2','已装满')
 await p.mouse.down()
 await p.waitForFunction(()=>hudLog.live.includes('0 / 2')&&hudLog.live.some(t=>/^自动装填 28\.\d s$/.test(t)))
 const rates=await p.evaluate(()=>oneShots.filter(([d])=>d===.97).map(([,rate])=>rate))
 assert.equal(rates.length,2)
 assert.notEqual(rates[0],rates[1])
 assert(!await p.evaluate(()=>hudLog.history.some(row=>row.some(t=>/^(已锁定|锁定中)/.test(t)))))
 await p.mouse.up()
 await pause(p)
 await p.click('[data-action=lobby]')
 await p.click('[data-airframe=scout]')
}

const hud=(p,...labels)=>p.waitForFunction(tags=>tags.every(t=>hudLog.live.includes(t)),labels)
async function pause(p){
 await p.keyboard.up('Space')
 await p.keyboard.press('KeyP')
 await p.waitForSelector('[data-action=resume]')
}
async function showNames(p,value){
 await pause(p)
 await p.click('[data-action=settings]')
 await p.click('[data-tab=missiles]')
 await p.selectOption('#showTypes',String(value))
 await p.click('[data-action=close]')
}
async function sources(p,incoming){
 await p.click('[data-mode="1"]')
 let current=0
 for(const type of [5,8]){
  while(current<type){await p.click('[data-type="1"]');current++}
  const {name,code,originLabel}=incoming[type]
  assert.equal(await p.innerText('#type'),name)
  await p.click('#launch')
  await p.keyboard.down('Space')
  await hud(p,'01:56')
  assert(!await p.evaluate(code=>hudLog.live.includes(code)||hudLog.live.includes('已锁定')||hudLog.live.some(v=>v.startsWith('锁定中')),code))
  await p.waitForFunction(()=>ringFrame.some(a=>a.color==='#ff4248'&&a.width===7))
  assert(!await p.evaluate(code=>hudLog.live.includes(code)||hudLog.live.includes('已锁定'),code))
  assert(!await p.evaluate(name=>hudLog.live.includes(name),name))
  await showNames(p,true)
  await p.click('[data-action=resume]')
  await p.keyboard.down('Space')
  await hud(p,originLabel,name)
  assert(!await p.evaluate(code=>hudLog.live.includes(code),code))
  if(type===8){
   await p.waitForTimeout(80)
   await hud(p,originLabel,name)
   await shot(p,'source')
  }
  await showNames(p,false)
  await p.click('[data-action=lobby]')
 }
}

async function supplies(p){
 await p.click('[data-mode="0"]')
 await p.click('#launch')
 await p.keyboard.down('Space')
 await hud(p,'热量 0%','弹药 ∞')
 await p.mouse.down()
 await p.waitForFunction(()=>hudLog.live.some(s=>/^热量 [4-7]\d%$/.test(s)))
 await p.waitForFunction(()=>hudLog.live.some(s=>s.startsWith('过热 ')))
 assert.equal(await p.evaluate(()=>oneShots.filter(([d])=>d===.23).length),34)
 await shot(p,'heat')
 await p.waitForFunction(()=>hudLog.live.some(t=>/^过热 1\.\d s$/.test(t)))
 assert(!await p.evaluate(()=>hudLog.live.some(t=>/^(自动装填|已装满|备弹|[0-9]+ \/ [0-9]+$)/.test(t))))
 await p.mouse.up()
 await p.keyboard.press('Digit2')
 await hud(p,'10 / 10','备弹 ∞','已装满')
 await p.mouse.down()
 await hud(p,'9 / 10')
 await p.mouse.up()
 await p.keyboard.press('KeyR')
 await p.waitForFunction(()=>hudLog.live.includes('9 / 10')&&hudLog.live.some(t=>/^自动装填 0\.[4-7] s$/.test(t)))
 assert(!await p.evaluate(()=>hudLog.live.some(t=>/^(热量|过热|弹药 ∞)/.test(t))))
 await shot(p,'refill')
 assert(!await p.evaluate(()=>[...hudLog.history,hudLog.live].some(row=>row.includes('已返回起点'))))
 await p.keyboard.press('Digit1')
 await hud(p,'热量 0%','弹药 ∞')
 await p.keyboard.press('Digit3')
 await hud(p,'10 / 10','已装满')
 await p.keyboard.press('Backspace')
 await hud(p,'已返回起点','10 / 10')
 await pause(p)
 await p.click('[data-action=lobby]')
 console.log('heat and ammo use separate meters, with countdowns and off-slot recovery')
}

async function narrow(p){
 await p.tap('[data-airframe=jet]')
 for(const [width,height] of [[320,600],[390,844],[844,390]]){
  await p.setViewportSize({width,height})
  const check=async name=>{
   const overflow=await p.evaluate(()=>[...document.querySelectorAll('#panel,.waveRow,.waveIntro')].map(el=>el.scrollWidth-el.clientWidth))
   assert(Math.max(...overflow)<=1,name+' overflows at '+width+' by '+Math.max(...overflow))
  }
  await p.tap('[data-show=settings]')
  await p.tap('[data-tab=missiles]')
  await check('missiles')
  await trailGuide(p,true)
  assert.equal(await p.locator('[data-wave-row]').count(),9)
  await p.fill('[data-value=waveSpeed-9]','160')
  assert.equal(await p.inputValue('#waveSpeed-9'),'160')
  await p.tap('[data-reset-wave="9"]')
  assert.equal(await p.inputValue('#waveSpeed-9'),'100')
  await p.tap('[data-action=close]')
  await p.tap('#loadout')
  await check('jet rack')
  await p.tap('[data-pick=jetRadar]')
  await p.tap('[data-action=close]')
 }
}

async function verify(){
 const {incoming}=await import('../src/tuning.js')
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 let p
 try{
  p=await open(browser)
  await settings(p,incoming)
  await jetRack(p)
  await sources(p,incoming)
  await supplies(p)
  await p.close()
  p=await open(browser,true)
  await narrow(p)
  await p.goto(pathToFileURL(path.resolve('index.html')).href)
  await p.tap('[data-show=settings]')
  await p.tap('[data-tab=missiles]')
  await trailGuide(p,true,false)
  assert.deepEqual(errors,[])
  console.log(channel,'offline settings, trail viewer, saved speeds, AA and jet sources, HUD names, slot heat, refill, R and touch layouts OK')
 }catch(e){
  if(p&&!p.isClosed())console.error(errors,await p.evaluate(()=>({hud:hudLog.live,panel:document.querySelector('#panel')?.dataset.page})))
  throw e
 }finally{await browser.close()}
}
verify().catch(e=>{console.error(e);process.exitCode=1})
