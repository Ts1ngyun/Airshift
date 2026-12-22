// Offline player UI checks. Run with Playwright on NODE_PATH after npm run build.
const {chromium}=require('playwright')
const {pathToFileURL}=require('node:url')
const path=require('node:path'),fs=require('node:fs'),assert=require('node:assert/strict')
;(async()=>{
 const dir=path.resolve('.work/213/cabins')
 fs.mkdirSync(dir,{recursive:true})
 const browser=await chromium.launch({channel:'msedge',args:['--enable-unsafe-swiftshader','--mute-audio']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1280,height:720}})
  p.setDefaultTimeout(18000)
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  p.on('console',msg=>{if(msg.type()==='error')errors.push(msg.text().slice(0,160))})
  await p.goto(pathToFileURL(path.resolve('Airshift.html')).href)
  await require('./notice.cjs')(p)
  const click=q=>p.click(q),pick=(id,val)=>p.selectOption('#'+id,String(val))
  const shot=id=>p.screenshot({path:path.join(dir,id+'.jpg'),quality:92})
  await click('[data-show=settings]');await click('[data-tab=keys]')
  assert.equal(await p.getAttribute('[data-keyset=pc213]','aria-pressed'),'true')
  await shot('keys')
  await click('[data-tab=display]');await click('#alertClips summary')
  assert.equal(await p.inputValue('#alertBank'),'client')
  await p.selectOption('#alertBank','alternate')
  await p.selectOption('#alertBank','recorded')
  await p.selectOption('#alertBank','client')
  await click('[data-clip=pending] button:nth-of-type(2)')
  await p.waitForFunction(()=>document.querySelector('[data-clip=pending] button:nth-of-type(2)').innerText==='停止')
  await click('[data-clip=pending] button:nth-of-type(2)')
  await click('#dismiss')
  await click('#typeRow');await click('[data-all=no]');await click('#donePicking')
  for(const id of ['scout','heavy','jet','transport']){
   await click('[data-airframe='+id+']')
   await click('#launch');await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
   await p.keyboard.press('c')
   await p.waitForTimeout(750);await shot(id)
   await p.keyboard.press('Escape');await p.waitForSelector('#quickControls');await click('[data-action=lobby]')
  }
  await click('[data-show=settings]');await click('[data-tab=practice]')
  assert.equal(await p.inputValue('#data212'),'true')
  await pick('data212',false);assert.equal(await p.locator('#mapRule').count(),0)
  await pick('data212',true);await pick('mapRule',601);await pick('markDelay',-1);await pick('startHeight',180)
  assert.match(await p.innerText('#response'),/热诱 10 秒，冷却 40 秒/)
  assert.match(await p.innerText('#response'),/8000/)
  await shot('practice')
  await click('[data-tab=sensitivity]');await pick('opticalZoom',4)
  await click('#dismiss');await p.reload()
  await click('[data-show=settings]');await click('[data-tab=sensitivity]')
  assert.equal(await p.inputValue('#opticalZoom'),'4')
  await click('[data-tab=practice]');assert.equal(await p.inputValue('#mapRule'),'601')
  await click('#dismiss')
  await click('#typeRow');await click('.pickGrid input[value="1"] + span');await click('#donePicking')
  await p.evaluate(()=>{
   window.cues=[]
   window.incomingVoices=[]
   const start=AudioBufferSourceNode.prototype.start
   AudioBufferSourceNode.prototype.start=function(...args){
    if(this.loop&&this.buffer?.length===4678)window.incomingVoices.push(this)
    return start.apply(this,args)
   }
   const original=CanvasRenderingContext2D.prototype.fillText
   CanvasRenderingContext2D.prototype.fillText=function(label,...a){
    if(this.canvas.id==='hud'&&/^(导弹锁定中|导弹锁定|导弹来袭)$/.test(label))window.cues.push(label)
    return original.call(this,label,...a)
   }
  })
  await click('#launch');await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
  await p.keyboard.press('c');await p.keyboard.down('Space')
  await p.waitForFunction(()=>window.cues.includes('导弹来袭'),null,{timeout:35000})
  await p.waitForFunction(()=>window.incomingVoices.length>0)
  await p.evaluate(()=>window.incomingVoices.at(-1).addEventListener('ended',()=>window.voiceEnded=true))
  await shot('incoming');await p.keyboard.press('x');await p.waitForTimeout(250)
  await p.evaluate(()=>{window.cues.length=0});await p.waitForTimeout(550)
  assert.equal(await p.evaluate(()=>window.cues.length),0)
  await shot('clear')
  assert(await p.evaluate(()=>window.voiceEnded))
  assert.deepEqual(errors,[])
  console.log('PASS · four cockpits, profile switch, map skill and zoom persistence, incoming alert and flare clearance')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
