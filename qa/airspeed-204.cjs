// Read the speed tape painted by the offline entry point at the default scale.
const {chromium}=require('playwright')
const {mkdirSync}=require('node:fs')
const {pathToFileURL}=require('node:url')
const path=require('node:path'),assert=require('node:assert/strict')
;(async()=>{
 const browser=await chromium.launch({channel:'msedge',args:['--enable-unsafe-swiftshader']})
 try{
  const page=await browser.newPage({offline:true,viewport:{width:1366,height:768}})
  page.setDefaultTimeout(22000)
  const errors=[]
  page.on('pageerror',e=>errors.push(e.message))
  page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  await page.addInitScript(()=>{
   const proto=CanvasRenderingContext2D.prototype,draw=proto.fillText
   let prev
   window.tape=[]
   proto.fillText=function(...args){
    if(this.canvas.id==='hud'){
     if(String(args[0])==='KM/H'&&Number.isFinite(+prev))window.tape.push(+prev)
     prev=args[0]
    }
    return draw.apply(this,args)
   }
  })
  mkdirSync('.work/204',{recursive:true})
  await page.goto(pathToFileURL(path.resolve('Airshift.html')).href)
  for(const q of ['[data-airframe=jet]','#typeRow','[data-all=no]','#donePicking','#launch'])await page.click(q)
  await page.keyboard.down('w')
  await page.waitForFunction(()=>window.tape.at(-1)===350)
  await page.screenshot({path:'.work/204/normal.jpg',quality:90})
  const base=await page.evaluate(()=>Math.max(...window.tape))
  await page.keyboard.down('Shift')
  await page.waitForFunction(()=>window.tape.at(-1)===450)
  await page.screenshot({path:'.work/204/boosted.jpg',quality:90})
  await page.keyboard.up('Shift')
  await page.waitForFunction(()=>window.tape.at(-1)<=351)
  const peak=await page.evaluate(()=>Math.max(...window.tape))
  assert.deepEqual([base,peak],[350,450])
  assert.deepEqual(errors,[])
  console.log('Standalone level speed tape', {base,peak})
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
