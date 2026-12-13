const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const channel=process.env.CHANNEL||'chrome'
const app=pathToFileURL(path.resolve(process.argv[2]||'Airshift.html')).href
async function check(){
 const b=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 const errors=[]
 try{
  const p=await b.newPage({viewport:{width:1366,height:768},offline:true})
  p.on('pageerror',e=>errors.push(String(e)))
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  p.setDefaultTimeout(8000)
  // Read only the currently visible text on the HUD layer, not simulation state.
  await p.addInitScript(()=>{
   const ctx=CanvasRenderingContext2D.prototype
   const {clearRect,fillText}=ctx
   window.hudFrame=[]
   ctx.clearRect=function(...args){
    if(this.canvas.id==='hud')window.hudFrame=[]
    return clearRect.apply(this,args)
   }
   ctx.fillText=function(...args){
    if(this.canvas.id==='hud')window.hudFrame.push(String(args[0]))
    return fillText.apply(this,args)
   }
  })
  const shot=name=>p.screenshot({path:'.work/'+channel+'-'+name+'.jpg',quality:92})
  const click=q=>p.click(q),press=k=>p.keyboard.press(k),down=k=>p.keyboard.down(k),up=k=>p.keyboard.up(k)
  const settings=()=>click('[data-show=settings]'),done=()=>click('[data-action=close]')
  const hud=text=>p.waitForFunction(value=>window.hudFrame.some(label=>label.includes(value)),text)
  const absent=async text=>assert(!(await p.evaluate(value=>window.hudFrame.some(label=>label.includes(value)),text)),text)
  const hangar=async()=>{await press('KeyP');await click('[data-action=lobby]')}
  const glance=async(id,from,to)=>{
   // Establish a known mouse origin before taking a measured side view.
   await down('KeyV');await hud('自由观察')
   await p.mouse.move(from,384)
   await up('KeyV');await hud('地速')
   await down('KeyV');await hud('自由观察')
   await absent('后视   /');await absent('地速')
   await p.mouse.move(to,450,{steps:8})
   await p.waitForTimeout(160)
   await shot(id+'-glance')
   await up('KeyV');await hud('地速');await hud('PITCH')
   await absent('自由观察')
  }
  await p.goto(app);await settings()
  await p.selectOption('#preset','tutorial')
  assert.equal(await p.inputValue('#axis'),'yaw')
  assert.equal(await p.inputValue('#reverse'),'false')
  assert.equal(await p.inputValue('#level'),'0')
  assert.equal(await p.inputValue('#scoutKeyRoll'),'145')
  await shot('tutorial')
  await click('[data-tab=sensitivity]')
  const axes=['roll','pitch','yaw']
  for(const [i,axis] of axes.entries())await p.fill('[data-value='+axis+'CockpitSens]',String(100-i*20))
  await shot('cockpit-sensitivity')
  await done();await p.reload();await settings()
  assert.equal(await p.inputValue('#preset'),'tutorial')
  assert.equal(await p.inputValue('#scoutKeyRoll'),'145')
  await click('[data-tab=sensitivity]')
  for(const [i,axis] of axes.entries())assert.equal(await p.inputValue('#'+axis+'CockpitSens'),String(100-i*20))
  await done();await click('#launch');await hud('高度')
  await down('KeyE');await p.waitForTimeout(300);await up('KeyE')
  await down('AltLeft');await down('KeyW');await hud('平衡辅助');await hud('↑')
  await p.waitForFunction(()=>hudFrame.includes('平衡辅助')&&hudFrame.some(v=>v.startsWith('升力 +'))&&
   hudFrame.some(v=>/^↑ [\d.]+ M\/S$/.test(v)))
  await shot('balance');await up('KeyW');await up('AltLeft')
  await press('KeyC');await hud('PITCH');await absent('平衡辅助')
  await down('KeyV');await hud('松开 V 返回');await absent('高度');await absent('PITCH');await absent('射程')
  await shot('rear');await up('KeyV');await hud('PITCH')
  await down('KeyV');await hud('后视   /');await press('KeyP');await up('KeyV')
  await click('[data-action=resume]');await hud('PITCH');await absent('后视   /')
  await hangar()
  await click('[data-airframe=jet]');await settings()
  await click('[data-tab=flight]');assert.equal(await p.locator('#scoutKeyRoll').count(),0)
  await click('[data-tab=sensitivity]');assert.equal(await p.inputValue('#yawCockpitSens'),'100')
  await done();await click('#launch');await hud('平飞');await shot('jet-cruise')
  await press('KeyC');await hud('PITCH');await hud('-15');await shot('jet-panel')
  await glance('jet',670,1160)
  await hangar()
  await click('[data-airframe=transport]')
  assert.match(await p.innerText('.model'),/CSV-35/)
  await click('#launch');await hud('悬停');await press('KeyZ')
  await down('KeyW');await down('ShiftLeft');await down('Space')
  await hud('/   平飞');await absent('加力');await hud('垂直模式')
  await shot('transport-cruise')
  await up('Space');await up('ShiftLeft');await up('KeyW')
  await press('KeyC');await hud('PITCH');await glance('transport',720,180)
  await hangar()
  assert.deepEqual(errors,[])
  console.log(channel,'tutorial preset, view sensitivity, Option+W, cockpit + rear, pause, jet and CSV-35 HUD OK')
 }catch(e){console.error(errors);throw e}finally{await b.close()}
}
check().catch(e=>{console.error(e);process.exitCode=1})
