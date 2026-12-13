import test from 'node:test'
import assert from 'node:assert/strict'
import {makeBindings} from '../src/bindings.js'
import {defaults} from '../src/flight.js'
import {Settings,optionsFrom,selectFrame} from '../src/settings.js'
import {incoming,shotProfile} from '../src/tuning.js'

function panel(opt,lobby){
 const elements={'#response':{},'#saveState':{},'#tuning':{}}
 const settings=new Settings({querySelector:s=>elements[s]},opt,makeBindings(),()=>true)
 settings.tab='missiles'
 const html=()=>settings.html(lobby)
 html()
 function change(id,value,number=false,final=false){
  const linked={},input={
   id:number?'':id,dataset:number?{value:id}:{},value:String(value),valueAsNumber:value,
   closest:()=>({querySelectorAll:()=>[input,linked]})
  }
  settings.change(input,final)
  return linked.value
 }
 const click=dataset=>settings.click({closest:()=>({dataset})})
 return {html,change,click,summary:()=>elements['#response'].innerHTML}
}

test('old saves retain waveScale and local speeds accept only valid non-default integer percentages',()=>{
 const previous=optionsFrom({waveScale:135})
 assert.equal(previous.waveScale,135)
 assert.deepEqual(previous.waveSpeeds,{})
 assert.equal(previous.showTypes,false)
 const raw={0:67,1:50,2:200,3:100,4:49,5:201,6:50.25,7:'150',8:Infinity,9:109,10:115,'01':82}
 const opt=optionsFrom({waveSpeeds:raw,showTypes:true,waveScale:88})
 raw[1]=100
 assert.deepEqual(opt.waveSpeeds,{1:50,2:200,9:109})
 assert.deepEqual(optionsFrom(JSON.parse(JSON.stringify(opt))),opt)
 for(const waveSpeeds of [true,'120',[null,85],null,undefined,Object.create({1:150})]){
  const bad=optionsFrom({waveSpeeds,showTypes:'true'})
  assert.deepEqual(bad.waveSpeeds,{})
  assert.equal(bad.showTypes,false)
 }
})

test('all nine rows expose the configured game data and controls in the lobby and during pause',()=>{
 assert.equal(incoming.length,10)
 for(const lobby of [true,false]){
  const html=panel(optionsFrom({airframe:'transport'}),lobby).html()
  assert.match(html,/data-tab="missiles"/)
  assert.match(html,/id="showTypes"/)
  assert.match(html,/普通 AT4 始终静默/)
  assert.doesNotMatch(html,/id="waveScale"|undefined|NaN/)
  for(let i=1;i<incoming.length;i++){
   const spec=incoming[i]
   const row=html.split('data-wave-row="'+i+'"')[1].split('</section>')[0]
   assert.equal(row.includes('训练暂定'),!!spec.estimate)
   for(const text of [spec.name,spec.code,spec.originLabel,spec.terminal?'100 m':spec.lock?spec.lock+' m':'—',spec.range+' m',
    'id="waveSpeed-'+i+'"','data-value="waveSpeed-'+i+'"','data-reset-wave="'+i+'"']){
    assert(row.includes(text),i+' missing '+text)
   }
   assert.equal(row.match(/min="50" max="200"/g).length,2)
  }
 }
})

test('range and number inputs share a value; item and page resets never affect other pages',()=>{
 const opt=optionsFrom({waveScale:80,travelScale:115,feel:{scout:{mg762:{speed:83}}}})
 const shot=shotProfile(0,opt)
 const {change,click,summary,html}=panel(opt,false)
 assert.equal(change('waveSpeed-1',112),112)
 assert.equal(change('waveSpeed-5',165,true),165)
 assert.equal(change('waveSpeed-9',7,true),undefined)
 assert.equal(change('waveSpeed-9',7,true,true),50)
 assert.equal(change('waveSpeed-9',230,true,true),200)
 assert.equal(change('waveSpeed-9',NaN,true,true),200)
 change('waveSpeed-0',129)
 change('waveSpeed-10',129)
 change('showTypes',true)
 assert.equal(opt.showTypes,true)
 assert.deepEqual(opt.waveSpeeds,{1:112,5:165,9:200})
 assert.match(summary(),/3 \/ 9/)
 assert.match(html(),/data-value="waveSpeed-5" value="165"/)
 click({resetWave:'5'})
 assert.equal(opt.showTypes,true)
 assert.deepEqual(opt.waveSpeeds,{1:112,9:200})
 change('waveSpeed-1',100)
 assert.deepEqual(opt.waveSpeeds,{9:200})
 assert.deepEqual(shotProfile(0,opt),shot)
 selectFrame(opt,{},'jet')
 assert.deepEqual(opt.waveSpeeds,{9:200})
 click({tune:'reset'})
 assert.equal(opt.showTypes,false)
 assert.deepEqual(opt.waveSpeeds,{})
 assert.equal(opt.waveScale,80)
 assert.equal(opt.travelScale,115)
 assert.deepEqual(defaults.waveSpeeds,{})
})
