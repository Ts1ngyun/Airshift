import test from 'node:test'
import assert from 'node:assert/strict'
import {optionsFrom,selectFrame,Settings} from '../src/settings.js'
import {defaults} from '../src/flight.js'
import {equipment,shotProfile} from '../src/tuning.js'
import {makeBindings} from '../src/bindings.js'

// Exercise the same delegated events as the settings dialog.
function panel(opt,tab='ballistics',lobby=true){
 const elements={'#response':{},'#saveState':{},'#tuning':{}}
 const view=new Settings({querySelector:key=>elements[key]},opt,makeBindings(),()=>true)
 view.tab=tab
 const html=()=>view.html(lobby)
 html()
 const click=dataset=>view.click({closest:()=>({dataset})})
 const set=(id,value,final=false)=>{
  const range={},a={id,dataset:{},value:String(value),valueAsNumber:Number(value),
   closest:()=>({querySelectorAll:()=>[a,range]})}
  view.change(a,final)
  return range.value
 }
 return {html,set,click,preview:()=>elements['#response'].innerHTML}
}

test('stored feel records validate both axes, strip unused items and preserve zero drop',()=>{
 const saved={scout:{
  mg762:{speed:49,drop:0,unused:1},cannon20:{speed:150,drop:201},infantry:{speed:'95',drop:NaN},
  ground:{speed:75,drop:75},wire:{speed:90},unknown:{speed:80}},
  heavy:{vehicle:null,wire:{speed:50,drop:0}},jet:{cannon25:{speed:100.1,drop:200}},
  transport:{mg762:{speed:92}},unknown:{mg762:{speed:90}}}
 const opt=optionsFrom({feel:saved})
 assert.deepEqual(opt.feel,{
  scout:{mg762:{speed:100,drop:0},cannon20:{speed:150,drop:100},ground:{speed:75,drop:100}},
  heavy:{wire:{speed:50,drop:100}},jet:{cannon25:{speed:100,drop:200}}})
 saved.scout.mg762.drop=100
 assert.equal(opt.feel.scout.mg762.drop,0)
 assert.deepEqual(optionsFrom(JSON.parse(JSON.stringify(opt))).feel,opt.feel)
 for(const feel of [null,[],12,'95',undefined,{scout:[]},{scout:{mg762:{speed:Infinity}}}]){
  assert.deepEqual(optionsFrom({feel}).feel,{})
 }
})

test('active controls work when paused, keep global settings, and hide unused drop sliders',()=>{
 for(const [airframe,ids] of [['scout',['cannon20','ground']],['heavy',['vehicle','wire']],['jet',['cannon30','airMissile']]]){
  const opt=optionsFrom({airframe,loadouts:{[airframe]:ids}})
  const html=panel(opt,'ballistics',false).html()
  for(const id of ['dropScale','travelScale','feel-'+ids[0]+'-speed','feel-'+ids[0]+'-drop','feel-'+ids[1]+'-speed']){
   assert(html.includes('id="'+id+'"'),id)
   assert(html.includes('data-value="'+id+'"'),id)
  }
  assert(!html.includes('feel-'+ids[1]+'-drop'))
  assert(!/NaN|undefined|Infinity/.test(html))
 }
 const transport=panel(optionsFrom({airframe:'transport'}))
 assert(!transport.html().includes('data-reset-feel'))
})

test('preview and game apply per-item and global percentages multiplicatively',()=>{
 const opt=optionsFrom({travelScale:80,dropScale:150})
 const {set,preview}=panel(opt,'ballistics',false)
 const other=shotProfile(1,opt)
 assert.equal(set('feel-mg762-speed',125),125)
 assert.equal(set('feel-mg762-drop',50),50)
 assert.match(preview(),/速度 100%　下坠 75%/)
 const profile=shotProfile(0,opt)
 assert.equal(profile.speed,equipment.mg762.speed)
 assert.equal(profile.drop,equipment.mg762.drop*.75)
 assert.deepEqual(shotProfile(1,opt),other)
 assert.equal(set('feel-mg762-speed',10),undefined)
 assert.equal(opt.feel.scout.mg762.speed,125)
 assert.equal(set('feel-mg762-speed',10,true),50)
 assert.equal(set('feel-mg762-drop',0,true),0)
 assert.equal(shotProfile(0,opt).drop,0)
 assert.match(preview(),/速度 40%　下坠 0%/)
})

test('item and page resets keep other loadouts and other aircraft intact',()=>{
 const opt=optionsFrom({travelScale:90,dropScale:120})
 const {set,click}=panel(opt)
 set('feel-mg762-speed',77)
 set('feel-infantry-drop',66)
 opt.loadouts.scout=['cannon20','ground']
 set('feel-cannon20-drop',36)
 set('feel-ground-speed',80)
 click({resetFeel:'cannon20'})
 assert.equal(opt.feel.scout.cannon20,undefined)
 assert.equal(opt.feel.scout.ground.speed,80)
 assert.equal(opt.travelScale,90)
 assert.equal(opt.dropScale,120)
 click({tune:'reset'})
 assert.equal(opt.travelScale,100)
 assert.equal(opt.dropScale,100)
 assert.deepEqual(Object.keys(opt.feel.scout).sort(),['infantry','mg762'])
 opt.loadouts.scout=['mg762','infantry']
 assert.equal(shotProfile(0,opt).speed,equipment.mg762.speed*.77)
 assert.deepEqual(defaults.feel,{})
})

test('shared item retains separate values for each aircraft',()=>{
 const profiles={},opt=optionsFrom({airframe:'heavy',loadouts:{heavy:['vehicle','airMissile'],jet:['cannon30','airMissile']}})
 const {set,click}=panel(opt)
 set('feel-airMissile-speed',68)
 selectFrame(opt,profiles,'jet')
 assert.equal(shotProfile(1,opt).speed,equipment.airMissile.speed)
 set('feel-airMissile-speed',121)
 selectFrame(opt,profiles,'heavy')
 assert.equal(opt.feel.heavy.airMissile.speed,68)
 assert.equal(opt.feel.jet.airMissile.speed,121)
 click({tune:'reset'})
 assert.equal(opt.feel.heavy,undefined)
 assert.equal(opt.feel.jet.airMissile.speed,121)
})

test('scoring switches in the lobby only, even on page reset; explicit quality is preserved',()=>{
 const opt=optionsFrom({scoring:'invalid',quality:'unsupported'})
 assert.equal(opt.scoring,'viewer')
 assert.equal(opt.quality,'low')
 const lobby=panel(opt,'practice')
 assert.match(lobby.html(),/id="scoring"/)
 lobby.set('scoring','classic')
 assert.equal(opt.scoring,'classic')
 const paused=panel(opt,'practice',false)
 assert.doesNotMatch(paused.html(),/id="scoring"/)
 assert.match(paused.html(),/返回大厅/)
 paused.set('scoring','viewer')
 paused.click({tune:'reset'})
 assert.equal(opt.scoring,'classic')
 lobby.click({tune:'reset'})
 assert.equal(opt.scoring,'viewer')
 for(const quality of ['low','auto','high']){
  const loaded=optionsFrom({quality})
  assert.equal(loaded.quality,quality)
  assert.match(panel(loaded,'display').html(),/地形.*阴影.*载具模型/)
 }
})
