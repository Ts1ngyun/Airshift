const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const channel=process.env.CHANNEL||'chrome'
const app=pathToFileURL(path.resolve('Airshift.html')).href
async function run(){
 const {incoming}=await import('../src/tuning.js')
 const names=incoming.slice(1).map(t=>t.name)
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 const errors=[]
 try{
  async function open(mobile=false){
   const p=await browser.newPage({viewport:mobile?{width:844,height:390}:{width:1366,height:768},offline:true,isMobile:mobile,hasTouch:mobile})
   p.setDefaultTimeout(12000)
   p.on('pageerror',e=>errors.push(String(e)))
   p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
   await p.addInitScript(require('./hud-arcs.cjs'))
   await p.addInitScript(names=>{
    const ctx=CanvasRenderingContext2D.prototype
    const {clearRect,fillText}=ctx
    window.hudFrame=[];window.pans=[];window.leaks=[];window.alertsSeen=[]
    ctx.clearRect=function(...a){
     if(this.canvas.id==='hud')window.hudFrame=[]
     return clearRect.apply(this,a)
    }
    ctx.fillText=function(...a){
     if(this.canvas.id==='hud'){
      const label=String(a[0])
      window.hudFrame.push(label)
      if(names.some(name=>label.includes(name)))window.leaks.push(label)
      if(/^(锁定中|逼近|飞离|热诱保护|正前|左前|右后|挂锁)/.test(label))window.alertsSeen.push(label)
     }
     return fillText.apply(this,a)
    }
    const pan=AudioContext.prototype.createStereoPanner
    AudioContext.prototype.createStereoPanner=function(...args){
     const n=pan.apply(this,args)
     window.pans.push(n)
     return n
    }
   },names)
   await p.goto(app)
   await p.click('[data-show=settings]')
   await p.click('[data-tab=practice]')
   await p.selectOption('#scoring','classic')
   await p.selectOption('#startHeight','120')
   assert.equal(await p.inputValue('#scoring'),'classic')
   await p.click('[data-action=close]')
   return p
  }
  const p=await open()
  const click=q=>p.click(q),key=k=>p.keyboard.press(k)
  const shot=(q,name)=>q.screenshot({path:'.work/'+channel+'-'+name+'.jpg',quality:92})
  const hud=text=>p.waitForFunction(value=>window.hudFrame.some(label=>label.includes(value)),text)
  const pair=q=>q.waitForFunction(()=>ringFrame.length===2&&ringFrame[0].r!==ringFrame[1].r&&ringFrame.every(a=>a.color==='#ffdb51'&&a.width===4)&&hudFrame.includes('导弹锁定中'))
  const next=()=>click('[data-type="1"]')
  await click('[data-mode="1"]');await next();await next()
  assert.equal(await p.innerText('#type'),'镭射 AT4')
  await shot(p,'alerts-menu')
  await click('#launch');await p.keyboard.down('Space')
  await hud('免锁定')
  await hud('01:56')
  assert.deepEqual(await p.evaluate(()=>[ringHistory.length,pans.length]),[0,0])
  await p.waitForFunction(()=>hudFrame.includes('镭射锁定')&&ringFrame.length===1&&ringFrame[0].color==='#ffdb51')
  await shot(p,'alert-laser')
  const original=await p.evaluate(()=>ringFrame[0])
  const center=a=>(a.start+a.end)/2
  assert(Math.cos(center(original))<0&&Math.sin(center(original))<0)
  await p.keyboard.down('KeyB')
  await p.waitForFunction(()=>ringFrame.some(a=>Math.cos((a.start+a.end)/2)>0))
  const flipped=await p.evaluate(()=>ringFrame[0])
  assert(Math.abs(Math.cos(center(original)-center(flipped))+1)<1e-6)
  await p.keyboard.up('KeyB')
  await p.waitForFunction(()=>hudFrame.includes('导弹锁定中')&&ringFrame.length===2&&ringFrame.every(a=>a.color==='#ffdb51'))
  assert(await p.evaluate(()=>pans.some(n=>n.pan.value<0)))
  await shot(p,'alert-pending')
  await p.waitForFunction(()=>hudFrame.includes('导弹锁定')&&ringFrame.some(a=>a.color==='#ffdb51')&&ringFrame.some(a=>a.width===4&&a.color==='#ff4248'))
  await shot(p,'alert-lock')
  await p.waitForFunction(()=>hudFrame.includes('导弹来袭')&&ringFrame.some(a=>a.color==='#ffdb51')&&ringFrame.some(a=>a.width===7&&a.color==='#ff4248'))
  await p.waitForTimeout(760);await shot(p,'alert-live')
  await hud('75%');await hud('镭射锁定');await key('KeyG');await hud('快速修理中');await hud('100%')
  await key('KeyR');await hud('冷却')
  assert(!await p.evaluate(()=>hudFrame.includes('已返回起点')))
  await shot(p,'alert-repair')
  await key('Backspace');await hud('已返回起点')
  await p.keyboard.up('Space');await key('KeyP');await click('[data-action=lobby]')
  await next();await click('#launch');await p.keyboard.down('Space')
  await pair(p)
  await p.waitForFunction(()=>ringFrame.length===2&&ringFrame.every(a=>a.color==='#ff4248'))
  await shot(p,'alert-pair')
  await p.waitForFunction(()=>ringFrame.length===2&&ringFrame.every(a=>a.width===7))
  await p.waitForTimeout(150);await key('KeyX');await hud('生效')
  await p.waitForTimeout(300);await shot(p,'alert-flare')
  assert.equal(await p.evaluate(()=>ringFrame.length),2)
  await hud('500 分')
  assert.equal(await p.evaluate(()=>ringFrame.length),0)
  await hud('冷却');await p.keyboard.up('Space');await key('KeyP')
  await click('[data-action=finish]')
  assert.match(await p.innerText('#content'),/成功规避\s*2/)
  await click('[data-action=lobby]')
  assert.deepEqual(await p.evaluate(()=>[leaks,alertsSeen]),[[],[]])
  // No directional HUD, countdown, or panned sounds during a silent wave.
  await next();await next();await next()
  assert.equal(await p.innerText('#type'),names[5])
  await p.evaluate(()=>{pans.length=0;alertsSeen.length=0;ringHistory.length=0;window.ringFrame=[]})
  await click('#launch');await p.keyboard.down('Space')
  await hud('01:54')
  assert.deepEqual(await p.evaluate(()=>[alertsSeen.length,pans.length,leaks.length,ringHistory.length]),[0,0,0,0])
  await p.keyboard.up('Space');await key('KeyP');await click('[data-action=lobby]')
  await p.close()
  const m=await open(true)
  await m.tap('[data-mode="1"]')
  for(let i=0;i<3;i++)await m.tap('[data-type="1"]')
  await m.tap('#launch')
  await pair(m)
  await m.waitForFunction(()=>hudFrame.includes('100%'))
  await shot(m,'alert-mobile')
  await m.tap('[data-key=Flare]')
  await m.waitForFunction(()=>document.querySelector('[data-key=Flare]').classList.contains('protecting'))
  await m.tap('[data-key=Repair]')
  await m.waitForFunction(()=>hudFrame.includes('机体耐久已满'))
  assert.deepEqual(await m.evaluate(()=>leaks),[])
  await m.tap('#hold');await m.tap('[data-action=lobby]')
  assert.deepEqual(errors,[])
  console.log(channel,'four coloured status plates, persistent laser, central arc, anonymous types, rear flip, opening protection, silent wave, sound panning, dual countdown, X/G/Backspace, pass score and touch buttons OK')
 }catch(err){console.error(errors);throw err}finally{await browser.close()}
}
run().catch(e=>{console.error(e);process.exitCode=1})
