// Test the unpacked Windows player. On macOS only, use the same extracted
// resources/app with the corresponding upstream macOS Electron runtime.
const { _electron } = require('playwright-core')
const path = require('node:path')
const fs = require('node:fs')
const os = require('node:os')
const assert = require('node:assert/strict')
const { pathToFileURL } = require('node:url')
const { version } = require('../package.json')
const root = path.resolve(process.argv[2], 'Airshift-'+version)
const appDir = path.join(root, 'resources', 'app')
const windows = process.platform === 'win32'
const exe = windows ? path.join(root,'Airshift.exe') : process.env.AIRSHIFT_ELECTRON
const profile = fs.mkdtempSync(path.join(os.tmpdir(),'airshift-check-'))
const args = ['--user-data-dir='+profile, '--mute-audio']
if (!windows) args.unshift(appDir)
// Hosted Windows runners have no discrete GPU. This flag is test-only.
const software = windows && !!process.env.CI
if (software) args.push('--use-angle=swiftshader')
;(async () => {
 assert.equal(require(path.join(appDir,'package.json')).version,version)
 for(const name of ['LICENSE','DISCLAIMER.md','NOTICE.md','LICENSES/fflate.txt']) {
  const contents = file => fs.readFileSync(file,'utf8').replaceAll('\r\n','\n')
  assert.equal(contents(path.join(root,'Airshift-Licenses',name)),contents(name))
 }
 assert.match(fs.readFileSync(path.join(root,'游玩须知与免责声明.txt'),'utf8'),/GitHub @Ts1ngyun/)
 const app = await _electron.launch({executablePath:exe,args,timeout:60000})
 const errors = []
 try {
  const p = await app.firstWindow({timeout:60000})
  // A hosted CPU renderer compiles the first terrain and fleet shaders
  // synchronously. Bound its viewport and time that cold start separately.
  p.setDefaultTimeout(software ? 90000 : 35000)
  if (software) await app.evaluate(({BrowserWindow})=>{
   BrowserWindow.getAllWindows()[0].setContentSize(1024,640)
  })
  p.on('crash',()=>console.error('Renderer crashed during flight check'))
  p.on('pageerror', err=>errors.push(err.message))
  p.on('console', msg=>{if(msg.type()==='error')console.error(msg.text().slice(0,320))})
  p.on('request', req=>{if(/^https?:/.test(req.url()))errors.push(req.url())})
  await p.bringToFront()
  await p.waitForURL(pathToFileURL(path.join(appDir,'Airshift.html')).href)
  console.log('Runtime', await app.evaluate(({app})=>[process.platform,process.arch,process.versions.electron,app.getVersion()]))
  await require('./notice.cjs')(p)
  await p.click('[data-airframe=jet]')
  await p.click('#typeRow')
  await p.click('[data-all=no]')
  await p.click('#donePicking')
  console.log('Starting flight',await p.evaluate(()=>[innerWidth,innerHeight,devicePixelRatio]))
  const start = Date.now()
  await p.click('#launch',{timeout:software ? 150000 : 35000})
  await p.waitForSelector('#arena')
  await p.waitForFunction(()=>document.querySelector('#view').width>300 && document.querySelector('#hud').height>200)
  assert(await p.evaluate(()=>!!document.querySelector('#view').getContext('webgl2')))
  console.log('First WebGL scene ready in',Date.now()-start,'ms')
  await p.keyboard.press('c')
  await p.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve(1)))))
  console.log('Two cockpit frames rendered')
  await p.keyboard.press('Escape')
  await p.waitForSelector('#quickControls')
  await p.click('[data-action=resume]')
  await p.waitForSelector('#quickControls',{state:'hidden'})
  await p.keyboard.press('p')
  await p.click('[data-action=lobby]')
  await p.waitForSelector('#launch')
  assert.deepEqual(errors,[])
  console.log('PASS · offline WebGL flight, cockpit key, pause, resume and lobby')
 } finally {
  await app.close()
  fs.rmSync(profile,{recursive:true,force:true,maxRetries:4})
 }
})().catch(err=>{console.error(err);process.exitCode=1})
