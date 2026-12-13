// Real standalone round. Inspect the text drawn by the HUD and the exact
// lifetime of Web Audio sources, without injecting any game state.
const assert=require('node:assert/strict')
const {chromium}=require('playwright')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const channel=process.env.CHANNEL||'msedge'
;(async()=>{
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1440,height:900}})
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  await p.addInitScript(()=>{
   window.lines=[];window.seen=[];window.radio=[]
   const ctx=CanvasRenderingContext2D.prototype
   const {fillText,clearRect}=ctx
   ctx.clearRect=function(...args){
    if(this.canvas.id==='hud')window.lines=[]
    return clearRect.apply(this,args)
   }
   ctx.fillText=function(txt,x,y,...args){
    if(this.canvas.id==='hud'){
     lines.push(String(txt))
     if(y<140&&x>innerWidth*.7&&/^00:\d\d$/.test(txt)&&seen.at(-1)!==txt)seen.push(txt)
    }
    return fillText.call(this,txt,x,y,...args)
   }
   const play=AudioBufferSourceNode.prototype.start
   AudioBufferSourceNode.prototype.start=function(...args){
    if(this.buffer?.duration===3.9)radio.push(this.loop)
    return play.apply(this,args)
   }
   const raf=window.requestAnimationFrame.bind(window)
   let elapsed=0
   window.requestAnimationFrame=cb=>raf(t=>cb(elapsed=Math.max(t,elapsed+85)))
  })
  await p.goto(pathToFileURL(path.resolve(process.argv[2]||'Airshift.html')).href)
  await p.click('[data-show=settings]')
  await p.click('[data-tab=practice]')
  assert.equal(await p.inputValue('#markDelay'),'45')
  await p.selectOption('#scoring','classic')
  await p.selectOption('#startHeight','120')
  await p.selectOption('#markDelay','15')
  await p.fill('[data-value=wavePace]','50')
  await p.click('[data-action=close]')
  await p.click('[data-mode="1"]')
  await p.click('[data-change="-1"]')
  for(let i=0;i<2;i++)await p.click('[data-type="1"]')
  await p.click('#launch')
  await p.keyboard.down('Space')
  await p.keyboard.press('KeyC')
  await p.waitForFunction(()=>lines.includes('已被标记为高威胁目标')&&seen.length)
  await p.screenshot({path:'.work/'+channel+'-marked.jpg',quality:95})
  assert.deepEqual(await p.evaluate(()=>radio),[false])
  await p.waitForFunction(()=>lines.includes('高威胁目标')&&lines.includes('导弹来袭'))
  await p.screenshot({path:'.work/'+channel+'-marked-live.jpg',quality:95})
  await p.keyboard.press('KeyG')
  await p.keyboard.down('KeyB')
  await p.waitForFunction(()=>lines.some(t=>t.startsWith('后视'))&&lines.includes('高威胁目标'))
  await p.keyboard.up('KeyB')
  await p.waitForFunction(()=>seen.includes('00:01')&&!lines.includes('高威胁目标'),null,{timeout:60000})
  const times=await p.evaluate(()=>seen)
  assert.deepEqual(times,Array.from({length:30},(_,i)=>'00:'+String(30-i).padStart(2,'0')))
  assert.deepEqual(await p.evaluate(()=>radio),[false])
  assert.deepEqual(errors,[])
  console.log('Default 45 s, accelerated 15 s, 30 countdown steps, one announcement, live warning, rear view and countdown expiry all OK')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
