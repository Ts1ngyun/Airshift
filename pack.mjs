import {readFileSync,writeFileSync} from 'node:fs'
const read=path=>readFileSync(path,'utf8')
const data=(path,type)=>'data:'+type+';base64,'+readFileSync(path).toString('base64')
const css=read('style.css').replace('assets/valley.png',data('assets/valley.png','image/png'))
 .replaceAll('assets/ridge.jpg',data('assets/ridge.jpg','image/jpeg'))
 .replaceAll('assets/coast.jpg',data('assets/coast.jpg','image/jpeg'))
 .replace('assets/arrival-views.png',data('assets/arrival-views.png','image/png'))
// Keep notices with both the compiled JS and the standalone offline page.
const banner='/*! Airshift | Original code only. See NOTICE.md for asset exclusions.\n'+
 ['LICENSE','DISCLAIMER.md','NOTICE.md','assets/THREE-LICENSE.txt','LICENSES/fflate.txt','LICENSES/Delta-Force-Vehicle-Viewer.txt']
 .map(file=>file+'\n'+read(file).trim()).join('\n\n').replaceAll('*/','* /')+'\n*/\n'
const bundle=banner+read('airshift.js').replace(/^\/\*! Airshift \|[\s\S]*?\*\/\n/,'')
writeFileSync('airshift.js',bundle)
const js=bundle.replace('previews/trail-guide.jpg',data('previews/trail-guide.jpg','image/jpeg'))
 .replaceAll('assets/debrief/aaqu.jpg',data('assets/debrief/aaqu.jpg','image/jpeg'))
 .replaceAll('assets/debrief/ddlx.png',data('assets/debrief/ddlx.png','image/png'))
 .replace(/<\/script/gi,'<\\/script')
const schoolCSS=['jet','scout','heavy','transport'].reduce((s,id)=>{
 const path='assets/school-'+id+'.webp'
 return s.replaceAll(path,data(path,'image/webp'))
},css)
const standalone=read('index.html').replace('<link rel="stylesheet" href="style.css">',()=>'<style>'+schoolCSS+'</style>')
 .replace('<link rel="stylesheet" href="calibrate.css">',()=>'<style>'+read('calibrate.css')+'</style>')
 .replace('<link rel="stylesheet" href="fit.css">',()=>'<style>'+read('fit.css')+'</style>')
 .replaceAll('assets/mark.svg',data('assets/mark.svg','image/svg+xml'))
 .replace('<script src="airshift.js"></script>',()=>'<script>'+js+'</script>')
writeFileSync('Airshift.html',standalone)
