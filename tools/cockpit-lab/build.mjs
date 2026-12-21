// Standalone flight experiment. The installed game and its settings are untouched.
import {build} from 'esbuild'
import {readFile,writeFile,mkdir} from 'node:fs/promises'
import {fileURLToPath} from 'node:url'
import {resolve} from 'node:path'
const root=fileURLToPath(new URL('../../',import.meta.url))
const lab=resolve(root,'tools/cockpit-lab')
const read=path=>readFile(resolve(root,path),'utf8')
export function experimentalSteering(source){
 function replaceOnce(before,after){
  if(source.split(before).length!==2)throw Error('Review updated flight code near '+before)
  source=source.replace(before,()=>after)
 }
 // Flight now contains the candidate axis. Toggle only that feature.
 replaceOnce('const byMouse=precise&&','const byMouse=(precise||opt.trial==="B")&&')
 // C bounds the queued input, not the accumulated angle of a continuous drag.
 replaceOnce('const next=clamp(u.stroke+delta,-radius,radius)',
  `if(opt.trial==='C'&&axis==='yaw')u.stroke=this[pending]
      const next=clamp(u.stroke+delta,-radius,radius)`)
 replaceOnce('const opposed=precise&&','const opposed=(precise||opt.trial==="D")&&')
 return source
}
export const experiment={name:'isolated-flight-test',setup(build){
 build.onLoad({filter:/[/\\]src[/\\]flight\.js$/},async({path})=>({contents:experimentalSteering(await read(path)),loader:'js'}))
 // The experiment only uses Airshift's lightweight procedural airframes.
 build.onLoad({filter:/[/\\]viewer-fleet\.js$/},()=>({contents:'export const viewerInstance=()=>null',loader:'js'}))
}}
async function main(){
 const [html,code,...notices]=await Promise.all([
  read(lab+'/screen.html'),
  build({entryPoints:[lab+'/lab.js'],bundle:true,write:false,minify:true,legalComments:'inline',plugins:[experiment]}),
  read('LICENSE'),read('assets/THREE-LICENSE.txt'),read('NOTICE.md')
 ])
 const page=html.replace('/*BUNDLE*/',()=>('/*! '+notices.join('\n').replaceAll('*/','* /')+' */\n'+code.outputFiles[0].text).replace(/<\/script/gi,'<\\/script'))
 const out=resolve(root,'releases/座舱试飞.html')
 await mkdir(resolve(root,'releases'),{recursive:true})
 await writeFile(out,page)
 console.log(out, Buffer.byteLength(page))
}
if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url))await main()
