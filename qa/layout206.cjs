const {chromium}=require('playwright')
const {pathToFileURL}=require('node:url')
const path=require('node:path'),fs=require('node:fs')
const assert=require('node:assert/strict')
const dir='.work/206'
fs.mkdirSync(dir,{recursive:true})
const target=pathToFileURL(path.resolve('Airshift.html')).href
;(async()=>{
 const app=await chromium.launch({channel:process.env.CHANNEL||'msedge',args:['--enable-unsafe-swiftshader','--mute-audio']})
 try{
  const errors=[]
  const p=await app.newPage({offline:true,viewport:{width:1366,height:768}})
  const click=q=>p.click(q),shot=id=>p.screenshot({path:dir+'/layout-'+id+'.jpg',quality:91})
  p.on('pageerror',e=>errors.push(e.message))
  await p.addInitScript(()=>{
   window.readout=[]
   const ctx=CanvasRenderingContext2D.prototype,{fillText,clearRect}=ctx
   ctx.clearRect=function(...args){
    if(this.canvas.id==='hud')readout.length=0
    return clearRect.apply(this,args)
   }
   ctx.fillText=function(t,x,y,...rest){
    if(this.canvas.id==='hud'){
     const {a,d}=this.getTransform()
     const m=this.measureText(t)
     readout.push({name:String(t),x:a*(x-m.actualBoundingBoxLeft),u:a*(x+m.actualBoundingBoxRight),y:y*d})
    }
    return fillText.call(this,t,x,y,...rest)
   }
  })
  await p.goto(target)
  const sizes=[[1440,900],[1366,768],[1280,800],[1024,768],[1024,640],[800,600],[720,450]]
  for(const [width,height] of [...sizes,[844,390],[390,844]]){
   await p.setViewportSize({width,height})
   const columns=await p.evaluate(()=>{
    const group=['.brand','nav','.utility'].map(q=>document.querySelector('#lobby '+q).getBoundingClientRect())
    return group[0].right<=group[1].left+1&&group[1].right<=group[2].left+1&&group[2].right<=innerWidth
   })
   if(!columns)await shot('header-'+width)
   assert(columns,'lobby overlaps at '+width)
   if(width<701)continue
   await click('#compareMotion')
   assert.equal(await p.evaluate(()=>document.querySelector('#panel').scrollWidth-document.querySelector('#panel').clientWidth),0,'compare overflow at '+width)
   await click('[data-done]');await click('#dismiss')
  }
  await p.setViewportSize({width:1440,height:900})
  await click('[data-airframe=transport]');await click('#compareMotion')
  assert.equal(await p.innerText('.fit-head strong'),'飞行校准')
  await click('[data-fit=cancel]');await click('#dismiss')
  await p.evaluate(()=>{
   localStorage.setItem('airshift.controls.v5',JSON.stringify({options:{keyOverlay:true,telemetry:true,duration:0,shake:false,airframe:'jet'}}))
   localStorage.setItem('airshift.arrivals','[]')
  })
  await p.reload();await click('#launch')
  await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
  for(const seat of [false,true]){
   if(seat)await p.keyboard.press('c')
   for(const [width,height] of sizes){
    await p.setViewportSize({width,height})
    await p.waitForTimeout(125)
    const conflicts=await p.evaluate(()=>{
     const box=document.querySelector('#liveKeys').getBoundingClientRect()
     return readout.filter(({name,x,u,y})=>/KM\/H|升力|推力|加力热量|俯仰|横滚/i.test(name)&&
      x<box.right&&u>box.left&&y+6>box.top&&y-6<box.bottom)
    })
    console.log('overlay',seat,width,height,JSON.stringify(conflicts))
    if(conflicts.length||[1440,1024,720].includes(width))await shot([width,height,seat].join('-'))
    assert.deepEqual(conflicts,[])
   }
  }
  await p.keyboard.down('a');await p.waitForSelector('#liveKeys [data-code=KeyA].on')
  await p.evaluate(()=>window.dispatchEvent(new Event('blur')))
  await p.waitForSelector('[data-page=paused][open]')
  await p.keyboard.up('a');await click('[data-action=resume]')
  await p.waitForSelector('#liveKeys')
  assert.equal(await p.locator('#liveKeys .on').count(),0)
  await p.keyboard.press('p');await click('[data-action=lobby]')
  await p.close()
  const t=await app.newPage({offline:true,hasTouch:true,isMobile:true,viewport:{width:844,height:390}})
  t.on('pageerror',e=>errors.push(e.message))
  await t.goto(target)
  await t.click('#typeRow');await t.click('[data-all=no]');await t.click('#donePicking')
  await t.click('#launch');await t.waitForSelector('#collective')
  const stick=t.locator('#collective'),box=await stick.boundingBox()
  await t.mouse.move(box.x+box.width/2,box.y+box.height/2)
  await t.mouse.down()
  await t.mouse.move(box.x+box.width*.72,box.y+box.height*.32)
  await t.waitForFunction(()=>document.querySelector('#collective i').style.transform!=='')
  await t.evaluate(()=>window.dispatchEvent(new Event('blur')))
  await t.waitForSelector('[data-page=paused][open]')
  await t.mouse.up();await t.click('[data-action=resume]')
  assert.equal(await t.locator('#collective i').evaluate(el=>el.style.transform),'')
  await t.tap('[data-key=Space]')
  await t.screenshot({path:dir+'/layout-touch.jpg',quality:91})
  assert(await t.isHidden('#liveKeys'))
  assert.deepEqual(errors,[])
  console.log('OK. Header, comparison, transport, HUD layouts, loss of focus, touch release.')
 }finally{await app.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
