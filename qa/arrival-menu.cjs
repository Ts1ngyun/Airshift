const {chromium}=require('playwright')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const assert=require('node:assert/strict')
;(async()=>{
 const browser=await chromium.launch({channel:process.env.CHANNEL||'msedge',headless:true})
 try{
  const p=await browser.newPage({offline:true}),errors=[]
  p.setDefaultTimeout(5000)
  p.on('pageerror',e=>errors.push(String(e)))
  for(const entry of ['index.html','Airshift.html']){
   await p.goto(pathToFileURL(path.resolve(entry)).href)
   for(const [width,height] of [[1366,768],[844,390],[320,600],[390,844],[1024,768],[568,320]]){
    await p.setViewportSize({width,height})
    await p.click('#typeRow')
    const data=await p.evaluate(async()=>{
     const panel=document.querySelector('#panel')
     const rows=[...panel.querySelectorAll('.typeModel')].map(el=>getComputedStyle(el))
     const img=new Image()
     img.src=rows[0].backgroundImage.slice(5,-2)
     await img.decode()
     return [panel.scrollWidth-panel.clientWidth,new Set(rows.map(r=>r.backgroundPositionY)).size,img.src.startsWith('data:'),panel.querySelectorAll('input').length]
    })
    assert.deepEqual(data,[0,9,entry==='Airshift.html',12],width+' '+data)
    await p.click('[data-all=no]')
    await p.click('.pickGrid input[value="2"]')
    await p.click('#donePicking')
    assert.equal(await p.innerText('#typeCount'),'已选 2 / 12')
    await p.click('#typeRow')
    await p.click('[data-all=yes]')
    await p.click('#donePicking')
    assert.equal(await p.innerText('#typeCount'),'已选 12 / 12')
   }
  }
  assert.deepEqual(errors,[])
  console.log('Both pages, six sizes, 12 choices and nine portraits OK')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
