// Record draw intervals around the first and subsequent camera changes.
// The observation code never writes game state or modifies a camera.
const {_electron}=require('playwright')
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict')
const executablePath=process.env.AIRSHIFT_ELECTRON
if(!executablePath)throw Error('Set AIRSHIFT_ELECTRON to the packaged executable')
const dir=path.resolve(process.env.AIRSHIFT_QA||'.work/'+require('../package.json').version.replaceAll('.',''))
fs.mkdirSync(dir,{recursive:true})
const folder=fs.mkdtempSync(path.join(dir,'views-'))
;(async()=>{
 const app=await _electron.launch({executablePath,args:['--user-data-dir='+folder,'--mute-audio']})
 try{
  const p=await app.firstWindow()
  const errors=[],readings={}
  p.setDefaultTimeout(18000)
  p.on('pageerror',e=>errors.push(e.message))
  const click=q=>p.click(q),press=k=>p.keyboard.press(k)
  await p.waitForSelector('#launch')
  await click('#typeRow');await click('[data-all=no]');await click('#donePicking')
  await p.evaluate(()=>{
   let previous=0,edge=null
   window.viewLog=[]
   function note(name){
    edge={name,start:performance.now(),gaps:[],ready:null}
    viewLog.push(edge)
   }
   addEventListener('keydown',e=>{
    if(e.code==='KeyC'||e.code==='KeyV')note(e.code)
   },true)
   addEventListener('mousedown',e=>{if(e.button===2)note('Zoom')},true)
   const context=CanvasRenderingContext2D.prototype,draw=context.drawImage
   context.drawImage=function(surface,...args){
    const v=draw.call(this,surface,...args)
    if(edge&&edge.ready==null&&this.canvas.id==='hud'&&args[0]===-9&&args[1]===-9){
     edge.ready=+(performance.now()-edge.start).toFixed(2)
    }
    return v
   }
   function track(stamp){
    if(edge&&previous>0&&stamp-edge.start<270)edge.gaps.push(+(stamp-previous).toFixed(2))
    previous=stamp
    requestAnimationFrame(track)
   }
   requestAnimationFrame(track)
  })
  for(const type of ['scout','heavy','transport','jet']){
   await click('[data-airframe='+type+']');await click('#launch')
   await p.waitForFunction(()=>document.pointerLockElement?.id==='view')
   await p.waitForTimeout(1700)
   await p.evaluate(()=>{viewLog.length=0})
   await p.keyboard.down('d')
   await p.mouse.click(700,360,{button:'right'})
   await p.waitForTimeout(400)
   for(let i=0;i<4;i++){
    await press('c')
    await p.waitForTimeout(405)
   }
   if(type==='jet'||type==='transport'){
    await p.keyboard.down('v');await p.mouse.move(710,383)
    await p.waitForTimeout(420);await p.keyboard.up('v')
   }
   await p.keyboard.up('d')
   const data=await p.evaluate(()=>viewLog)
   readings[type]=data
   console.log(type,data.map(x=>[x.name,x.ready,Math.max(...x.gaps),x.gaps.filter(ms=>ms>32).length]))
   if(type==='jet'){
    // RMB stays external. C enters the seat on the odd changes.
    assert.equal(data[0].ready,null)
    assert(data[1].ready!=null&&data[3].ready!=null)
   }else assert(data[0].ready!=null&&data[2].ready!=null&&data[4].ready!=null)
   assert(data.every(row=>row.gaps.length>0))
   await press('p');await click('[data-action=lobby]')
  }
  assert.deepEqual(errors,[])
  fs.writeFileSync(path.join(dir,'views206.json'),JSON.stringify(readings,null,2))
 }finally{await app.close();fs.rmSync(folder,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exitCode=1})
