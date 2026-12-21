// Play through the retail app with real keyboard events and no privileged
// state. Only record what the user would see on the HUD.
const {_electron}=require('playwright')
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict')
const executablePath=process.env.AIRSHIFT_ELECTRON
if(!executablePath)throw Error('Set AIRSHIFT_ELECTRON to the packaged executable')
const dir=path.resolve(process.env.AIRSHIFT_QA||'.work/209/native')
fs.mkdirSync(dir,{recursive:true})
const profile=fs.mkdtempSync(path.join(dir,'inputs-'))
;(async()=>{
 const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio']})
 try{
  const p=await app.firstWindow(),errors=[]
  p.setDefaultTimeout(14000)
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  p.on('console',e=>{if(e.type()==='error')errors.push(e.text())})
  const click=q=>p.click(q),tap=k=>p.keyboard.press(k)
  const snap=name=>p.screenshot({path:path.join(dir,'mac-'+name+'.jpg'),quality:94})
  const launch=async()=>{
   await click('#launch')
   await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
  }
  const back=async()=>{await tap('p');await click('[data-action=lobby]')}
  const waitText=value=>p.waitForFunction(v=>window.now.some(t=>t.includes(v)),value)
  const light=k=>p.waitForSelector('#liveKeys [data-code=Key'+k+'].on')
  await p.waitForSelector('#launch')
  await p.bringToFront()
  assert((await p.title()).includes(require('../package.json').version))
  await click('[data-airframe=heavy]')
  await click('[data-show=settings]');await click('[data-tab=display]')
  await p.selectOption('#keyOverlay','true');await click('#dismiss')
  await click('#typeRow');await click('[data-all=no]');await click('#donePicking')
  await p.evaluate(()=>{
   window.now=[];window.readings=[];window.seats=0
   const ctx=CanvasRenderingContext2D.prototype,{fillText,clearRect,drawImage}=ctx
   ctx.drawImage=function(c,...args){
    if(this.canvas.id==='hud'&&args[0]===-9&&args[1]===-9)seats++
    return drawImage.call(this,c,...args)
   }
   ctx.clearRect=function(...args){
    if(this.canvas.id==='hud')now=[]
    return clearRect.apply(this,args)
   }
   ctx.fillText=function(v,...args){
    if(this.canvas.id==='hud'){
     now.push(String(v))
     if(/^\d+ \/ 1000 m$/.test(v))readings.push(parseInt(v))
    }
    return fillText.call(this,v,...args)
   }
  })
  await launch()
  await p.keyboard.down('Space')
  await tap('2');await waitText('线控导弹')
  await p.mouse.click(430,288)
  await waitText('引导中')
  await p.waitForFunction(()=>readings.at(-1)>180)
  await snap('path-live')
  await tap('1');await waitText('直飞');await snap('path-paused')
  await tap('2');await waitText('引导中')
  await tap('c');await p.waitForFunction(()=>seats>2)
  await p.waitForFunction(()=>readings.at(-1)>860)
  await snap('path-seat')
  await waitText('到达射程')
  await snap('path-end')
  const metres=await p.evaluate(()=>readings)
  assert(metres.length>40&&metres[0]<50&&metres.at(-1)===1000)
  assert(metres.every((n,i)=>!i||n>=metres[i-1]))
  await p.waitForFunction(()=>!now.includes('到达射程'))
  console.log('Retail meter',metres.length,'frames',metres[0],'to',metres.at(-1),'m, slot 2/1/2, cockpit, end, fade')
  await p.keyboard.up('Space');await back()
  await click('[data-airframe=jet]');await launch()
  await waitText('平飞')
  await tap('z');await waitText('垂直   ')
  await p.mouse.click(470,335,{button:'right'})
  await p.keyboard.down('ArrowUp')
  await p.waitForTimeout(2250)
  await p.keyboard.up('ArrowUp')
  await p.keyboard.down('q');await light('Q')
  await p.keyboard.down('a');await light('A')
  await p.waitForTimeout(170);await snap('hover-A')
  await p.keyboard.up('a');await p.waitForTimeout(90)
  await p.keyboard.down('d');await light('D')
  await p.waitForTimeout(130);await snap('hover-D')
  const seats=await p.evaluate(()=>seats)
  await tap('c');await p.waitForFunction(n=>seats>n+2,seats)
  await snap('hover-seat')
  await p.keyboard.up('q');await p.keyboard.up('d')
  await back()
  assert.deepEqual(errors,[])
  console.log('Retail F-45A: Z, shoulder, pitch, Q+A/D, seat, return to lobby')
 }finally{await app.close();fs.rmSync(profile,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1})
