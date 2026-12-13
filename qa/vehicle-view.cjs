// Use the same unmodified offline game in both the portable shell and Edge.
const {chromium,_electron}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const fs=require('node:fs')
const desktop=process.env.AIRSHIFT_ELECTRON
const channel=desktop?'desktop':process.env.CHANNEL||'msedge'
const shoot=name=>'.work/'+channel+'-'+name+'.jpg'
async function run(){
 const folder=desktop&&fs.mkdtempSync(path.resolve('.work/test-desktop-'))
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
  assert.equal(p.url(),pathToFileURL(file).href)
  p.setDefaultTimeout(10000)
  await p.evaluate(()=>{
   window.lines=[];window.pct=[];window.events=[]
   const ctx=CanvasRenderingContext2D.prototype,{clearRect,fillText}=ctx
   ctx.clearRect=function(...args){
    if(this.canvas.id==='hud')window.lines=[]
    return clearRect.apply(this,args)
   }
   ctx.fillText=function(t,...args){
    if(this.canvas.id==='hud'){
     if(lines.at(-2)==='轻型战术车'&&/^\d+ m$/.test(lines.at(-1)))pct.push(t)
     lines.push(String(t))
    }
    return fillText.call(this,t,...args)
   }
   for(const name of ['contextmenu','auxclick','mousedown']){
    window.addEventListener(name,e=>events.push([name,e.button,e.defaultPrevented]))
   }
  })
  const click=q=>p.click(q),press=k=>p.keyboard.press(k)
  const screen=id=>p.screenshot({path:shoot(id),quality:94})
  const middle=async()=>{await p.mouse.down({button:'middle'});await p.mouse.up({button:'middle'})}
  const shown=()=>p.waitForFunction(()=>lines.includes('轻型战术车'))
  const hidden=()=>p.waitForFunction(()=>!lines.includes('轻型战术车'))
  const controls=()=>p.evaluate(()=>[document.pointerLockElement?.id,document.querySelector('#panel').open])
  try{
   await click('[data-show=settings]')
   await click('[data-tab=keys]')
   for(const [action,label,alt] of [['Spot','中键','T'],['Zoom','右键','L']]){
    for(const [slot,value] of [label,alt].entries()){
     assert.equal(await p.innerText('[data-bind='+action+'][data-slot="'+slot+'"]'),value)
    }
   }
   await click('[data-tab=flight]')
   await p.fill('[data-value=sink]','0')
   await click('[data-tab=practice]')
   await p.selectOption('#startHeight','20')
   await click('[data-tab=ballistics]')
   await p.selectOption('#startRange','700')
   await click('[data-action=close]')
   await click('#launch')
   await p.waitForFunction(()=>document.pointerLockElement?.id==='view'&&lines.includes('机体耐久'))
   assert.deepEqual(await p.evaluate(()=>pct),[])
   const size=await p.evaluate(()=>[innerWidth,innerHeight])
   const x=Math.round(size[0]/2),y=Math.round(size[1]/2)
   await p.mouse.move(x,y)
   await press('Backspace')
   await p.waitForFunction(()=>!lines.includes('已返回起点')&&lines.includes('01:58'))
   await middle();await shown()
   assert.equal(await p.evaluate(()=>pct.at(-1)),'100%')
   await screen('pin')
   await middle();await hidden()
   await press('KeyT');await shown()
   await press('KeyT');await hidden()
   await p.mouse.down();await p.mouse.up()
   await p.waitForFunction(()=>pct.some(p=>p!=='100%'))
   const health=await p.evaluate(()=>pct.at(-1))
   assert.ok(parseFloat(health)<100&&parseFloat(health)>0)
   await screen('hit-tag')
   await p.mouse.down({button:'right'})
   await p.waitForTimeout(250)
   await p.mouse.move(x+92,y+30,{steps:7})
   await p.mouse.move(x-90,y-28,{steps:8})
   await p.mouse.up({button:'right'})
   await p.waitForTimeout(180)
   assert.deepEqual(await controls(),['view',false])
   assert.equal(p.url(),pathToFileURL(file).href)
   const events=await p.evaluate(()=>window.events)
   for(const button of [1,2])assert(events.some(([name,b,stop])=>name==='mousedown'&&b===button&&stop))
   assert(!events.some(([name,b,stop])=>name!=='mousedown'&&b>0&&!stop))
   await press('Backspace')
   await hidden()
   await p.keyboard.down('KeyL');await p.waitForTimeout(350)
   await middle();await shown()
   await p.waitForFunction(()=>!lines.includes('已返回起点'))
   await screen('zoom-pin')
   await p.keyboard.up('KeyL')
   await press('KeyP')
   await p.waitForSelector('#quickControls')
   await click('[data-action=resume]')
   await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
   await shown()
   await p.keyboard.down('KeyB');await hidden()
   await p.keyboard.up('KeyB');await shown()
   await press('Escape')
   await p.waitForSelector('#quickControls')
   assert.deepEqual(errors,[])
   console.log(channel,health,'middle/T toggle, damage bar, right-drag, keyboard zoom, pointer lock, reset, rear and pause passed',events)
  }catch(e){
   console.log(await p.evaluate(()=>[lines,events,pct.slice(-5)]),errors)
   await screen('failed')
   throw e
  }
 }finally{
  await app.close()
  if(folder)fs.rmSync(folder,{recursive:true,force:true})
 }
}
run().catch(e=>{console.error(e);process.exitCode=1})
