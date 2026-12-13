const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const channel=process.env.CHANNEL||'msedge'
const app=pathToFileURL(path.resolve('Airshift.html')).href
// Small WAV generated in memory. No recordings, network or device input.
function sample(seconds){
 const n=Math.floor(16000*seconds),data=Buffer.alloc(44+2*n)
 data.write('RIFF');data.writeUInt32LE(36+2*n,4);data.write('WAVEfmt ',8)
 for(const [at,value] of [[16,16],[24,16000],[28,32000],[40,n*2]])data.writeUInt32LE(value,at)
 for(const [at,value] of [[20,1],[22,1],[32,2],[34,16]])data.writeUInt16LE(value,at)
 data.write('data',36)
 for(let i=0;i<n;i++)data.writeInt16LE(Math.round(1700*Math.sin(i*.18)),44+i*2)
 return data
}
;(async()=>{
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1366,height:820}})
  p.setDefaultTimeout(15000)
  const errors=[]
  p.on('pageerror',e=>errors.push(e.message))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  await p.addInitScript(()=>{
   window.buffers=[];window.loops=[];window.notes=[]
   const start=AudioBufferSourceNode.prototype.start
   AudioBufferSourceNode.prototype.start=function(...args){
    if(this.buffer)(this.loop?loops:buffers).push(this.buffer.duration)
    return start.apply(this,args)
   }
   const note=OscillatorNode.prototype.start
   OscillatorNode.prototype.start=function(...args){
    notes.push(this.frequency.value)
    return note.apply(this,args)
   }
  })
  const panel=async()=>{
   await p.click('[data-show=settings]')
   await p.click('[data-tab=display]')
   await p.click('#alertClips summary')
  }
  await p.goto(app)
  await panel()
  const rows=p.locator('#alertClips [data-clip]')
  assert.equal(await rows.count(),12)
  const slot=id=>p.locator('#alertClips [data-clip="'+id+'"]')
  const sequence=['laser','pending','locked','incoming']
  const preview=slot('incoming').locator('button').nth(1)
  await preview.click()
  await p.waitForFunction(()=>buffers.length===1)
  await preview.click()
  assert.equal(await preview.innerText(),'预听')
  assert.deepEqual(await p.evaluate(()=>buffers),[1.38])
  assert.equal(await p.evaluate(()=>notes.length),2,'only motor and rotor oscillators')
  for(let i=0;i<12;i++)await rows.nth(i).locator('button').nth(1).click()
  assert.equal(await p.evaluate(()=>buffers.length),13)
  assert.deepEqual(await p.evaluate(()=>buffers.slice(-3)),[3.9,1.99,.224])
  assert.match(await slot('marked').innerText(),/我方被标记/)
  assert.match(await slot('highThreat').innerText(),/敌方高威胁/)
  assert.equal(await p.evaluate(()=>notes.length),2)
  await p.selectOption('#lockSound','laser')
  assert.equal(await p.inputValue('#lockSound'),'laser')
  for(let i=0;i<4;i++){
   const row=slot(sequence[i])
   await row.locator('input').setInputFiles({name:'test-'+i+'.wav',mimeType:'audio/wav',buffer:sample(.5+.125*i)})
   await row.getByText('test-'+i+'.wav',{exact:false}).waitFor()
  }
  await preview.click()
  assert((await p.evaluate(()=>buffers)).includes(.875))
  await p.click('[data-tab=practice]')
  await p.selectOption('#startHeight','120')
  // In Viewer scoring the first direct hit resets the survival clock.
  await p.selectOption('#scoring','classic')
  await p.selectOption('#markDelay','15')
  await p.click('[data-action=close]')
  await p.evaluate(()=>{buffers.length=loops.length=0})
  await p.click('[data-mode="1"]')
  await p.click('[data-type="1"]');await p.click('[data-type="1"]')
  await p.click('#launch');await p.keyboard.down('Space')
  await p.waitForFunction(()=>loops.includes(.875))
  const starts=await p.evaluate(()=>loops.filter(d=>[.5,.625,.75,.875].includes(d)))
  assert.deepEqual(starts,[.5,.625,.75,.875])
  await p.waitForFunction(()=>buffers.includes(3.9),undefined,{timeout:30000})
  assert.deepEqual(await p.evaluate(()=>buffers),[3.9],'survival triggers one own designation and no enemy clear message')
  assert(!await p.evaluate(()=>loops.includes(3.9)))
  await p.keyboard.up('Space');await p.keyboard.press('KeyP');await p.click('[data-action=lobby]')
  await panel()
  for(const id of sequence)await slot(id).getByText('恢复').click()
  await p.locator('#alertClips summary').evaluate(node=>node.scrollIntoView({block:'start'}))
  await p.screenshot({path:'.work/'+channel+'-alert-clips.jpg',quality:95})
  await p.reload()
  await panel()
  assert.equal(await rows.locator('[role=status]').filter({hasText:'内置原声'}).count(),12)
  assert.equal(await p.inputValue('#lockSound'),'laser')
  for(const [width,height] of [[320,600],[390,844],[844,390]]){
   await p.setViewportSize({width,height})
   assert(await p.evaluate(()=>document.querySelector('#panel').scrollWidth<=document.querySelector('#panel').clientWidth+1))
  }
  assert.deepEqual(errors,[])
  console.log('Offline 12 samples, no synthesized alert, stop, lock sound set, four custom loops in order, survival call once, restore, reload and small windows OK')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
