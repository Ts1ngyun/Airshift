// Exercise the release HTML including the embedded mesh and texture payloads.
const {chromium}=require('playwright')
const assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const channel=process.env.CHANNEL||'msedge'
const app=pathToFileURL(path.resolve(process.argv[2]||'Airshift.html')).href
async function check(){
 const browser=await chromium.launch({channel,headless:true,args:['--enable-unsafe-swiftshader']})
 try{
  const p=await browser.newPage({offline:true,viewport:{width:1366,height:768}})
  const errors=[]
  p.setDefaultTimeout(10000)
  p.on('pageerror',e=>errors.push(String(e)))
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  p.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  await p.addInitScript(()=>{
   window.viewerMaps=0
   const load=WebGL2RenderingContext.prototype.texSubImage2D
   WebGL2RenderingContext.prototype.texSubImage2D=function(...args){
    const image=args.at(-1)
    if(image?.src?.startsWith('data:image/webp'))window.viewerMaps++
    return load.apply(this,args)
   }
  })
  const click=q=>p.click(q)
  const shot=id=>p.screenshot({path:'.work/'+channel+'-viewer-'+id+'.jpg',quality:93})
  const enabled=()=>p.getAttribute('#viewerToggle','aria-checked')
  await p.goto(app)
  assert.equal(await enabled(),'true')
  await click('#viewerToggle')
  await p.reload()
  assert.equal(await enabled(),'false')
  await click('#viewerToggle')
  assert.equal(await enabled(),'true')
  await p.reload()
  assert.equal(await enabled(),'true')
  await shot('lobby')
  await click('[data-show=settings]')
  await click('[data-tab=display]')
  assert.equal(await p.inputValue('#modelDetail'),'viewer')
  assert.equal(await p.inputValue('#quality'),'low')
  await p.selectOption('#modelDetail','high')
  await click('[data-action=close]')
  assert.equal(await enabled(),'false')
  await click('#viewerToggle')
  await click('#viewerToggle')
  await click('[data-show=settings]')
  assert.equal(await p.inputValue('#modelDetail'),'high')
  await click('[data-action=close]')
  await click('#viewerToggle')
  for(const [width,height] of [[1440,900],[1024,768],[844,390],[390,844],[320,600],[667,375]]){
   await p.setViewportSize({width,height})
   await click('[data-airframe=jet]')
   const over=await p.evaluate(()=>{
    const row=document.querySelector('.model'),b=document.querySelector('#viewerToggle').getBoundingClientRect()
    return [row.scrollWidth-row.clientWidth,b.right-innerWidth]
   })
   assert.ok(Math.max(...over)<=2,'hangar layout '+width+' '+over)
  }
  await p.setViewportSize({width:1440,height:900})
  for(const [id,mode] of [['scout',2],['heavy',1],['transport',0],['jet',3]]){
   await click('[data-airframe='+id+']')
   await click('[data-mode="'+mode+'"]')
   await click('#launch')
   await p.waitForSelector('#arena')
   await p.waitForTimeout(820)
   await shot(id)
   console.log(id,'textures uploaded',await p.evaluate(()=>window.viewerMaps))
   await p.keyboard.press('Escape')
   await p.waitForSelector('#quickControls')
   await click('[data-action=lobby]')
  }
  assert.ok(await p.evaluate(()=>window.viewerMaps>=11))
  assert.deepEqual(errors,[])
  console.log('Offline fleet, quick switch, all 4 playable aircraft and 4 game modes OK')
 }finally{await browser.close()}
}
check().catch(e=>{console.error(e);process.exitCode=1})
