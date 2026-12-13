const {chromium}=require("playwright")
const path=require("node:path")
const {pathToFileURL}=require("node:url")
async function main(){
 const browser=await chromium.launch({channel:process.env.CHANNEL||"chrome",headless:true,args:["--enable-unsafe-swiftshader","--autoplay-policy=no-user-gesture-required"]})
 try {
 const page=await browser.newPage({viewport:{width:1440,height:900}})
 page.on("pageerror",e=>console.error("ERROR",e.message,e.stack))
 page.on("console",m=>{if(m.type()!=="log") console.log(m.text().slice(0,300))})
 await page.goto(pathToFileURL(path.resolve('index.html')).href)
 const shot=async(name,delay=150)=>{await page.waitForTimeout(delay);await page.screenshot({path:".work/"+name+".jpg",quality:90})}
 await shot("menu")
 if(process.argv.includes("sizes")){
   for(let [width,height] of [[1280,720],[390,844],[844,390],[1024,768]]){
    await page.setViewportSize({width,height});await shot("menu"+width)
   }
 }
 if(process.argv.includes("play")){
  await page.click("#launch");await shot('flight',1800)
  await page.mouse.move(400,330);await page.keyboard.press("Backspace");await page.mouse.move(400,221,{steps:5})
  await page.waitForTimeout(265);await page.mouse.down();await page.waitForTimeout(570);await page.mouse.up()
  await page.keyboard.down("ArrowUp");await page.waitForTimeout(400);await page.keyboard.up("ArrowUp")
  await shot("forward",900);await page.keyboard.press("KeyV");await shot("pilot",300)
  await page.keyboard.press("KeyP");await shot('pause');await page.click('[data-action=lobby]',{timeout:2000})
  await page.click('[data-mode="1"]');await shot("dodge");await page.click("#launch");await shot("incoming",5600)
 }
 } finally {await browser.close()}
}
main().catch(e=>{console.error(e);process.exitCode=1})
