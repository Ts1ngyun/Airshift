// Check each lobby view without starting a WebGL flight.
const {chromium}=require('playwright')
const {pathToFileURL}=require('node:url')
const path=require('node:path')
const fs=require('node:fs')
const assert=require('node:assert/strict')
const channel=process.env.CHANNEL||'msedge'
;(async()=>{
 fs.mkdirSync('.work',{recursive:true})
 const {incoming}=await import('../src/tuning.js')
 const browser=await chromium.launch({channel,headless:true})
 try{
  const page=await browser.newPage({offline:true})
  const errors=[]
  page.on('pageerror',e=>errors.push(String(e)))
  page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())})
  for(const entry of ['index.html','Airshift.html']){
   await page.goto(pathToFileURL(path.resolve(entry)).href)
   await page.click('[data-mode="1"]')
   const model=page.locator('#typeModel')
   for(const [width,height] of [[1366,768],[844,390],[320,600],[390,844],[1024,768],[568,320]]){
    await page.setViewportSize({width,height})
    assert(!await model.isVisible())
    const views=new Set()
    for(let t=1;t<incoming.length;t++){
     await page.click('[data-type="1"]')
     assert.equal(await page.innerText('#type'),incoming[t].name)
     const info=await model.evaluate(async (el,first)=>{
      const css=getComputedStyle(el),rect=el.getBoundingClientRect()
      let size
      if(first){
       const image=new Image()
       image.src=css.backgroundImage.slice(5,-2)
       await image.decode()
       size=[image.naturalWidth,image.naturalHeight,image.src.startsWith('data:')]
      }
      return {size,row:css.backgroundPositionY,w:rect.width,h:rect.height,
       inBounds:rect.left>=el.previousElementSibling.getBoundingClientRect().right-1&&rect.right<=el.nextElementSibling.getBoundingClientRect().left+1,
       width:el.parentElement.scrollWidth-el.parentElement.clientWidth}
     },t===1)
     if(t===1)assert.deepEqual(info.size,[320,900,entry==='Airshift.html'])
     if(!info.inBounds||info.w<40||info.h<12||info.width>15)errors.push({width,height,t,info})
     views.add(info.row)
     if(entry==='Airshift.html'&&t===8&&[1366,844,320,568].includes(width))await page.screenshot({path:'.work/'+channel+'-menu-'+width+'.jpg',quality:97})
    }
    assert.equal(views.size,9)
    await page.click('[data-type="1"]')
    assert(!await model.isVisible())
   }
  }
  assert.deepEqual(errors,[])
  console.log('Lobby shows nine distinct paired views, hides mixed, 6 sizes on offline and development pages OK')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
