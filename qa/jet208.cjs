// Native smoke test with a throwaway profile. Observe canvas draws to
// distinguish a shoulder toggle from an accidental cockpit transition.
const {_electron}=require('playwright')
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict')
const executablePath=process.env.AIRSHIFT_ELECTRON
if(!executablePath)throw Error('Set AIRSHIFT_ELECTRON to the packaged executable')
const dir=path.resolve(process.env.AIRSHIFT_QA||'.work/'+require('../package.json').version.replaceAll('.',''))
fs.mkdirSync(dir,{recursive:true})
const profile=fs.mkdtempSync(path.join(dir,'jet-'))
;(async()=>{
 const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio']})
 try{
  const p=await app.firstWindow(),errors=[]
  p.setDefaultTimeout(15000)
  p.on('pageerror',e=>errors.push(e.message))
  p.on('console',e=>{if(e.type()==='error')errors.push(e.text())})
  const click=q=>p.click(q),press=k=>p.keyboard.press(k),wait=n=>p.waitForTimeout(n)
  const snap=label=>p.screenshot({path:path.join(dir,'mac-'+label+'.jpg'),quality:92})
  const active=()=>p.getAttribute('.keysets [aria-pressed=true]','data-keyset')
  const edit=()=>p.locator('[data-bind=ArrowDown]').first()
  const menu=async()=>{await click('[data-show=settings]');await click('[data-tab=keys]')}
  await p.waitForSelector('#launch')
  await click('[data-airframe=jet]')
  await menu()
  assert.equal(await active(),'default')
  assert.equal(await edit().innerText(),'—')
  await snap('keys')
  await click('[data-keyset=author]')
  assert.equal(await active(),'author')
  assert.equal(await edit().innerText(),'鼠标 5')
  await edit().click();await press('j')
  assert.equal(await active(),'custom')
  await click('[data-keyset=default]')
  assert.equal(await active(),'default')
  assert.equal(await edit().innerText(),'—')
  await click('[data-tab=display]')
  await p.selectOption('#groundSkin','sand')
  await click('#dismiss');await p.reload();await menu()
  assert.equal(await active(),'default')
  await click('[data-keyset=custom]');assert.equal(await edit().innerText(),'J')
  await click('[data-keyset=author]');assert.equal(await edit().innerText(),'鼠标 5')
  await click('[data-tab=display]')
  assert.equal(await p.inputValue('#groundSkin'),'sand')
  await p.selectOption('#groundSkin','arctic')
  await p.selectOption('#keyOverlay','true')
  await click('#dismiss')
  await click('#typeRow');await click('[data-all=no]');await click('#donePicking')
  await p.evaluate(()=>{
   window.seats=0;window.steps=[]
   const draw=CanvasRenderingContext2D.prototype.drawImage
   CanvasRenderingContext2D.prototype.drawImage=function(c,...a){
    if(this.canvas.id==='hud'&&a[0]===-9&&a[1]===-9)seats++
    return draw.call(this,c,...a)
   }
   let last
   function count(t){if(last)steps.push(t-last);last=t;requestAnimationFrame(count)}
   requestAnimationFrame(count)
  })
  await click('#launch');await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
  await wait(1900);await p.evaluate(()=>steps.length=0)
  const rmb=async()=>{await p.mouse.click(555,331,{button:'right'});await wait(370)}
  const side=(event,button)=>p.evaluate(({event,button})=>document.querySelector('#view')
   .dispatchEvent(new MouseEvent(event,{button,bubbles:true,cancelable:true})),{event,button})
  await snap('cruise');await rmb();await snap('shoulder')
  assert.equal(await p.evaluate(()=>seats),0)
  await rmb()
  await side('mousedown',4)
  await p.waitForSelector('#liveKeys [data-code=Mouse4].on')
  await wait(780);await snap('pitch')
  await side('mouseup',4)
  await press('c');await p.waitForFunction(()=>seats>2)
  await p.keyboard.down('q');await wait(380);await snap('roll');await p.keyboard.up('q')
  await rmb();await rmb()
  await press('c');await wait(300)
  const before=await p.evaluate(()=>seats)
  await p.keyboard.down('Shift');await wait(470);await snap('power');await p.keyboard.up('Shift')
  assert.equal(await p.evaluate(()=>seats),before)
  await press('p')
  await click('[data-action=lobby]')
  const gaps=await p.evaluate(()=>steps.sort((a,b)=>a-b))
  console.log('rAF intervals, n / median / p95 / max',gaps.length,...[.5,.95,1].map(q=>gaps[Math.floor((gaps.length-1)*q)].toFixed(1)))
  assert.deepEqual(errors,[])
  console.log('OK: profiles, paint persistence, side-button, jet RMB, C, Q and boost.')
 }finally{await app.close();fs.rmSync(profile,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1})
