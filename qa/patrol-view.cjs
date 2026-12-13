// Exercise the round as a player. The screen is the only source of observations.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const path=require('node:path')
const {pathToFileURL}=require('node:url')
const channel=process.env.CHANNEL||'msedge'
;(async()=>{
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1440,height:900}})
  p.setDefaultTimeout(18000)
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  await p.addInitScript(require('./hud-arcs.cjs'))
  await p.addInitScript(()=>{
   const proto=CanvasRenderingContext2D.prototype,{fillText,clearRect}=proto
   window.hud=[];window.frames=[]
   proto.fillText=function(text,...args){
    if(this.canvas.id==='hud')hud.push(String(text))
    return fillText.call(this,text,...args)
   }
   proto.clearRect=function(...args){
    if(this.canvas.id==='hud'){
     if(hud.length)frames.push(hud)
     window.hud=[]
    }
    return clearRect.apply(this,args)
   }
  })
  const shot=name=>p.screenshot({path:'.work/'+channel+'-'+name+'.jpg',quality:94})
  await p.goto(pathToFileURL(path.resolve('Airshift.html')).href)
  await p.click('[data-mode="1"]')
  await p.click('#launch')
  await p.keyboard.down('Space')
  await p.waitForFunction(()=>hud.some(t=>t.startsWith('免锁定'))&&hud.some(t=>/^武直  \d+ M$/.test(t)))
  assert(await p.evaluate(()=>hud.includes('400')&&hud.some(t=>/^F-45A  \d+ M$/.test(t))))
  await shot('air-patrol')
  await p.waitForFunction(()=>ringFrame.some(c=>c.width===4))
  await p.keyboard.press('KeyX')
  await p.waitForFunction(()=>!ringFrame.length&&hud.includes('热诱启动'))
  await p.keyboard.down('KeyB')
  await p.waitForFunction(()=>hud.some(t=>t.startsWith('后视')))
  await p.keyboard.up('KeyB')
  await p.waitForFunction(()=>!hud.some(t=>t.startsWith('后视')))
  await p.waitForFunction(()=>hud.includes('01:51'))
  const lines=await p.evaluate(()=>frames.filter(f=>f.includes('导弹规避   /   标准')||f.some(t=>t.startsWith('后视'))))
  assert(lines.length>15)
  assert(lines.every(f=>f.some(t=>/^F-45A  \d+ M$/.test(t))&&f.some(t=>/^武直  \d+ M$/.test(t))))
  assert(!await p.evaluate(()=>ringFrame.length))
  await p.keyboard.up('Space')
  await p.keyboard.press('KeyP')
  await p.click('[data-action=lobby]')
  await p.click('[data-mode="3"]')
  await p.click('#launch')
  await p.keyboard.down('Space')
  await p.waitForFunction(()=>hud.includes('400')&&hud.some(t=>t.startsWith('对手')&&t.includes('高 200 M')))
  await shot('duel-height')
  assert.deepEqual(errors,[])
  console.log(channel,'both patrol labels before, through and after a cancelled cue, rear view and 400 / 600 duel OK',lines.length)
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
