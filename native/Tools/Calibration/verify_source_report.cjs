/* Local-only check for the generated report, with no network resources. */
const {chromium}=require('playwright-core'),assert=require('node:assert/strict')
const fs=require('node:fs'),path=require('node:path'),{pathToFileURL}=require('node:url')
const url=pathToFileURL(path.resolve(process.argv[2])).href,dir=process.argv[3]
const go=async()=>{
 const browser=await chromium.launch({executablePath:process.env.EDGE_PATH||'/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge',headless:true,args:['--disable-background-networking','--mute-audio','--no-first-run']})
 try{
  if(dir)fs.mkdirSync(dir,{recursive:true})
  for(const w of [1360,390,820,320]){
   const page=await browser.newPage({viewport:{width:w,height:924}})
   const errors=[]
   page.on('pageerror',e=>errors.push(e.message))
   await page.route('http*://**',route=>{errors.push('unexpected network request');return route.abort()})
   await page.goto(url,{waitUntil:'domcontentloaded'})
   assert.deepEqual(errors,[])
   const test=async id=>{
    await page.click('button[data-tab="'+id+'"]')
    const dims=await page.evaluate(()=>[document.documentElement.scrollWidth,innerWidth,document.querySelector('section.show').id])
    assert.equal(dims[0],dims[1],JSON.stringify(dims));assert.equal(dims[2],id)
    if(dir&&(w===1360||w===390))await page.screenshot({path:path.join(dir,w+'-'+id+'.png'),fullPage:true})
   }
   await test('video')
   await page.selectOption('#run','reversal')
   assert.match(await page.textContent('#r-metrics'),/2.827/)
   await page.check('#errors')
   assert.match(await page.textContent('#r-key'),/零误差/)
   assert.doesNotMatch(await page.innerHTML('#r-chart'),/NaN|undefined|Infinity/)
   await test('speed')
   await page.selectOption('#test','ground_roll')
   assert.match(await page.textContent('#s-metrics'),/224\.6/)
   await test('ord')
   await page.selectOption('#weapon','AAPair')
   await page.selectOption('#height','22')
   await page.selectOption('#move','flare')
   assert.match(await page.textContent('#m-stats'),/1 \/ 40/)
   if(w===1360){
    const r=await page.evaluate(()=>{
      let counts=[0,0]
      const change=(id,v)=>{el(id).value=v;el(id).dispatchEvent(new Event('change'))}
      for(const name of Object.keys(D.weapons)){
        change('weapon',name)
        if(!D.weapons[name].key){if(document.querySelector('#m-chart svg'))throw Error('stale');continue}
        for(const agl of ['22','55','105'])for(const seq of Object.keys(moves)){
          change('height',agl);change('move',seq)
          for(const side of ['top','side']){
           change('plane',side)
           const slider=document.querySelector('#m-chart input')
           if(slider){slider.value=Math.floor(slider.max/2);slider.dispatchEvent(new Event('input'));counts[1]++}
           if(/NaN|undefined|Infinity/.test(el('ord').innerHTML))throw Error('bad trace '+name)
          }
          counts[0]++
        }
      }
      for(const t of Object.keys(tests))change('test',t)
      for(const key of Object.keys(runs))change('run',key)
      return counts
    })
    assert.equal(r[0],120);console.log('PASS pursuit states',r)
   }
   await test('raw')
   for(const [key,n] of Object.entries({curve:259,all:512,body:341,camera_only:125,unused:1,practice:60,excluded:26})){
     await page.selectOption('#role',key)
     assert.equal(await page.locator('#items button').count(),n,key)
   }
   await page.click('#clear')
   await page.selectOption('#craft','jet')
   await page.fill('#find','OnGroundExtraDampingCurve')
   assert.equal(await page.locator('#items button').count(),1)
   assert.match(await page.textContent('#file-info'),/3400/)
   await page.fill('#find','!missing!')
   assert.match(await page.textContent('#file-info'),/没有匹配项/)
   await page.click('#clear')
   if(w===1360)await page.evaluate(()=>{
    for(let i=0;i<D.fields.length;i++){
     detail(i)
     if(/NaN|undefined|Infinity/.test(el('file-info').textContent))throw Error('invalid row '+i)
    }
   })
   assert.deepEqual(errors,[])
   console.log('PASS',w,'px, all tabs, filters and selected samples, offline')
   await page.close()
  }
 }finally{await browser.close()}
}
go().catch(e=>{console.error(e);process.exitCode=1})
