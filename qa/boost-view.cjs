// Exercise only the offline build, through the same controls as a player.
const {chromium}=require('playwright')
const {mkdirSync}=require('node:fs')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const assert=require('node:assert/strict')
const channel=process.env.CHANNEL||'msedge'

;(async()=>{
 mkdirSync('.work',{recursive:true})
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const p=await browser.newPage({viewport:{width:1440,height:900},offline:true})
  const errors=[]
  p.setDefaultTimeout(15000)
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  await p.addInitScript(()=>{
   // Each presented frame represents 1/16 s. Observe the actual canvas
   // labels, including the ground speed, without reaching into Flight.
   const raf=window.requestAnimationFrame.bind(window)
   let now=0,last=-1
   window.requestAnimationFrame=cb=>raf(t=>{
    if(t!==last){last=t;now=now?now+62.5:t}
    cb(now)
   })
   const proto=CanvasRenderingContext2D.prototype
   const {clearRect,fillText}=proto
   window.hudFrame=[]
   window.samples=[]
   proto.clearRect=function(...args){
    if(this.canvas.id==='hud'){
     const row=window.hudFrame
     const i=row.indexOf('地速  KM/H')
     const heat=row.find(v=>v.startsWith('加力热量 ')||v.startsWith('加力过热 '))
     if(i>=0&&heat)window.samples.push({heat,speed:Number(row[i+1]),boost:row.some(v=>v.includes('/   加力'))})
     window.hudFrame=[]
    }
    return clearRect.apply(this,args)
   }
   proto.fillText=function(...args){
    if(this.canvas.id==='hud')window.hudFrame.push(String(args[0]))
    return fillText.apply(this,args)
   }
  })
  const click=q=>p.click(q),close=()=>click('[data-action=close]')
  const settings=async frame=>{
   await click('[data-airframe='+frame+']')
   await click('[data-show=settings]')
   await click('[data-tab=flight]')
  }
  const read=()=>Promise.all(['liftPower','descentPower','sink'].map(id=>p.inputValue('#'+id)))
  const set=async (id,value)=>p.fill('[data-value='+id+']',String(value))
  const descent=()=>p.locator('#response .measure').filter({hasText:'两秒下降'}).locator('b').innerText()
  await p.goto(pathToFileURL(path.resolve('Airshift.html')).href)
  await settings('jet')
  assert.deepEqual(await read(),['100','100','100'])
  assert.match(await p.innerText('#response'),/左 Shift/)
  const original=await descent(),idle=await p.innerText('.neutral b')
  await set('descentPower',72)
  assert.notEqual(await descent(),original)
  assert.equal(await p.innerText('.neutral b'),idle)
  await set('liftPower',119)
  await set('sink',81)
  await close()
  await settings('heavy')
  assert.deepEqual(await read(),['100','100','100'])
  await set('descentPower',142)
  await close()
  await p.reload()
  await settings('heavy')
  assert.deepEqual(await read(),['100','142','100'])
  await close()
  await settings('jet')
  assert.deepEqual(await read(),['119','72','81'])
  await close()
  await click('[data-mode="0"]')
  await click('#launch')
  await p.waitForFunction(()=>samples.some(t=>t.heat==='加力热量 0%')&&hudFrame.some(t=>t.includes('左 Shift 加力')))
  await p.keyboard.down('ShiftLeft')
  await p.waitForFunction(()=>hudFrame.some(t=>t.startsWith('加力过热 3.6')))
  await p.screenshot({path:'.work/'+channel+'-boost.jpg',quality:95})
  // Keeping Shift pressed throughout must produce a complete cooldown
  // followed by a new acceleration without needing another key event.
  await p.waitForFunction(()=>samples.some(t=>t.heat.startsWith('加力过热 '))&&samples.at(-1)?.boost)
  await p.keyboard.up('ShiftLeft')
  const data=await p.evaluate(()=>samples)
  const start=data.findIndex(t=>t.boost)
  const hot=data.findIndex(t=>t.heat.startsWith('加力过热 '))
  const resume=data.findIndex((t,i)=>i>hot&&t.boost)
  assert(start>0&&hot>start&&resume>hot)
  const elapsed=(hot-start+1)/16,cooled=(resume-hot-1)/16
  assert(Math.abs(elapsed-5)<.13,'boost duration '+elapsed)
  assert(Math.abs(cooled-4)<.13,'cooling duration '+cooled)
  const max=Math.max(...data.slice(start,hot).map(t=>t.speed))
  assert(max>data[start-1].speed+100)
  assert(data.slice(hot,resume).every(t=>!t.boost))
  assert(data[resume-1].speed<max-100)
  assert(data.slice(hot,resume).some(t=>t.heat==='加力热量 0%'))
  // Verify the launch instructions against the actual offline build. Follow
  // the default course from 350 m, without editing simulation state.
  await p.keyboard.press('KeyP')
  await click('[data-action=lobby]')
  await settings('jet')
  await click('[data-tab=practice]')
  await p.selectOption('#startHeight','350')
  await close()
  await p.reload()
  await click('#launch')
  await p.keyboard.press('Digit2')
  await p.waitForFunction(()=>hudFrame.includes('16 / 16')&&hudFrame.includes('350'))
  await p.mouse.down()
  await p.waitForFunction(()=>hudFrame.includes('01:51'))
  const after=await p.evaluate(()=>hudFrame.find(t=>/^\d+ \/ 16$/.test(t)))
  assert(after&&parseInt(after)<12)
  await p.waitForFunction(()=>hudFrame.some(t=>t.includes('北湾补给')&&t.includes('正在补给')),{},{timeout:30000})
  await p.mouse.up()
  await p.waitForFunction(()=>hudFrame.includes('16 / 16')&&hudFrame.some(t=>t.includes('北湾补给')&&t.includes('耐久已满')))
  console.log(channel,'central crossing without refill, then North Bay',after,'-> 16 / 16')
  assert.deepEqual(errors,[])
  console.log(channel,'standalone jet Shift, overheat, automatic recovery and per-frame settings OK',
   {peak:max,boostSeconds:elapsed,coolingSeconds:cooled})
 }finally{await browser.close()}
})()
