// Measure the interval between observable animation frames in a live,
// packaged window. Exclude shader startup and screenshot capture.
// This only describes this run, not device latency or a promised FPS.
const {_electron}=require('playwright')
const fs=require('node:fs'),path=require('node:path')
const assert=require('node:assert/strict')
const executablePath=process.env.AIRSHIFT_ELECTRON
if(!executablePath)throw Error('Set AIRSHIFT_ELECTRON to the packaged executable')
const dir=path.resolve('.work/206')
fs.mkdirSync(dir,{recursive:true})
const folder=fs.mkdtempSync(path.join(dir,'render-'))
;(async()=>{
 const app=await _electron.launch({executablePath,args:['--user-data-dir='+folder,'--mute-audio']})
 try{
  const p=await app.firstWindow()
  const errors=[],samples=[]
  p.setDefaultTimeout(15000)
  p.on('pageerror',e=>errors.push(e.message))
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text().slice(0,160))})
  const click=q=>p.click(q),press=k=>p.keyboard.press(k)
  await p.waitForSelector('#launch')
  assert.equal(await p.inputValue('#terrain'),'coast')
  const fly=async()=>{
   await click('#typeRow');await click('[data-all=no]');await click('#donePicking')
   await click('#launch')
   await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
   await p.waitForTimeout(1600)
  }
  async function record(name,seconds){
   const row=await p.evaluate(async({name,seconds})=>{
    const view=document.querySelector('#view'),gl=view.getContext('webgl2')
    const next=()=>new Promise(resolve=>requestAnimationFrame(resolve))
    const first=await next(),frames=[],stalls=[]
    let now=first
    while(now-first<seconds*1000){
     const last=now
     now=await next()
     if(document.hidden||document.querySelector('dialog')?.open)throw Error('Interrupted during '+name)
     frames.push(now-last)
     if(now-last>50)stalls.push({at:+(last-first).toFixed(1),gap:+(now-last).toFixed(1)})
    }
    const mean=(now-first)/frames.length
    frames.sort((a,b)=>a-b)
    const percentile=p=>+frames[Math.floor(p*(frames.length-1))].toFixed(2)
    return {name,buffer:[view.width,view.height],duration:+((now-first)/1000).toFixed(2),count:frames.length,
     mean:+mean.toFixed(2),median:percentile(.5),p95:percentile(.95),p99:percentile(.99),
     max:percentile(1),over50:stalls.length,stalls,lost:gl.isContextLost()}
   },{name,seconds})
   samples.push(row)
   console.log(JSON.stringify(row))
   assert(!row.lost&&row.count>0)
  }
  await fly()
  await p.keyboard.down('d')
  await record('scout-tail',12)
  await press('c')
  await record('scout-seat',12)
  await p.keyboard.up('d')
  await p.keyboard.down('m')
  await record('chart',5)
  await p.keyboard.up('m')
  await press('p');await click('[data-action=lobby]')
  await click('[data-airframe=heavy]')
  await fly()
  await press('c')
  await p.keyboard.down('a')
  await record('heavy-seat',12)
  await p.keyboard.up('a');await press('p')
  await click('[data-action=lobby]')
  assert.deepEqual(errors,[])
  fs.writeFileSync(path.join(dir,'render206.json'),JSON.stringify(samples,null,2))
 }finally{await app.close();fs.rmSync(folder,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1})
