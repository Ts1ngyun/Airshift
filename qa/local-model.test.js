import test from 'node:test'
import assert from 'node:assert/strict'
import {Box3,Group,Vector3} from 'three'
import {localModel,localStatus,importLocalModel,orientLocalModel,clearLocalModel} from '../src/local-model.js'
import {Settings,optionsFrom} from '../src/settings.js'
import {makeBindings} from '../src/bindings.js'

import {triangle} from './glb-fixture.js'

test('no browser storage keeps imported GLBs temporary and usable',async()=>{
 const skins=await import('../src/local-model.js?unavailable')
 await skins.restoreLocalModels()
 assert(skins.storageUnavailable())
 const model=await skins.importLocalModel('jet',triangle())
 await skins.rememberLocalModel('jet',true)
 assert.equal(skins.modelRemembered('jet'),false)
 assert.match(skins.localStatus('jet'),/无法保存模型/)
 assert.equal(skins.localModel('jet'),model)
 assert(skins.instanceFor('jet',{modelDetail:'local'}))
 await skins.clearLocalModel('jet')
 assert.equal(skins.localStatus('jet'),'')
 assert.equal(skins.localModel('jet'),null)
})

test('the local skin is centred, scaled and oriented independently of the player pose',async()=>{
 const model=await importLocalModel('jet',triangle(),'+X')
 try{
  assert.equal(localModel('jet'),model)
  assert.equal(localModel('scout'),null)
  const box=new Box3().setFromObject(model.group,true)
  assert(box.getCenter(new Vector3()).length()<1e-6)
  assert(Math.abs(box.getSize(new Vector3()).z-15)<1e-6)
  for(const [heading,vec] of [['+X',[1,0,0]],['-X',[-1,0,0]],['+Z',[0,0,1]],['-Z',[0,0,-1]]]){
   orientLocalModel('jet',heading)
   assert(new Vector3(...vec).applyQuaternion(model.facing.quaternion).z<-.999)
  }
  model.group.rotation.y=.23
  model.animate({time:1})
  assert.equal(model.group.rotation.y,.23)
 }finally{clearLocalModel('jet')}
 assert.equal(localModel('jet'),null)
})

test('rejects URI resources, oversized and invalid geometry before replacing a good model',async()=>{
 const good=await importLocalModel('scout',triangle())
 try{
  const examples=[
   [triangle(j=>{j.buffers[0].uri='external.bin'}),/外链/],
   [triangle(j=>{j.images=[{uri:'https:\/\/example.invalid/image.png'}]}),/外链/],
   [triangle(j=>{j.meshes[0].primitives[0].extensions={EXT_mesh_gpu_instancing:{}}}),/实例/],
   [triangle(j=>{j.accessors[0].count=600003}),/20 万/],
   [triangle(j=>{j.nodes[0].children=[0]}),/GLB/],
   [triangle(j=>{j.nodes[0].scale=[0,0,0]}),/尺寸/],
   [triangle(undefined,'file.gltf'),/\.glb/],
   [new File(['not a model'],'broken.glb'),/GLB/],
   [{name:'large.glb',size:20*1024*1024+1},/20 MB/]
  ]
  for(const [file,reason] of examples){
   await assert.rejects(importLocalModel('scout',file),reason)
   assert.equal(localModel('scout'),good)
   assert.match(localStatus('scout'),reason)
  }
 }finally{clearLocalModel('scout')}
})

test('replacing and clearing dispose prior geometry and ignore stale asynchronous reads',async()=>{
 const model=await importLocalModel('heavy',triangle())
 const parent=new Group()
 parent.add(model.group)
 let disposed=0
 model.group.traverse(o=>o.geometry?.addEventListener('dispose',()=>disposed++))
 const next=await importLocalModel('heavy',triangle())
 assert.equal(parent.children.length,0)
 assert.equal(disposed,1)
 assert.equal(localModel('heavy'),next)
 const pending=importLocalModel('heavy',triangle())
 clearLocalModel('heavy')
 assert.equal(await pending,null)
 assert.equal(localModel('heavy'),null)
 assert.equal(localStatus('heavy'),'')
})

test('the optional display panel escapes file names, resets without changing saved options',async()=>{
 const opt=optionsFrom({airframe:'transport'}),before=JSON.stringify(opt)
 const view=new Settings({querySelector:()=>null},opt,makeBindings(),()=>assert.fail('local model persisted'))
 view.tab='display'
 const html=view.html(false)
 assert.match(html,/<details id="localModelPanel">/)
 assert.match(html,/id="localModelFile"/)
 assert.match(html,/刷新后清除/)
 await importLocalModel('transport',triangle(undefined,'<triangle>.glb'))
 assert.match(view.html(true),/&lt;triangle&gt;\.glb/)
 view.change({id:'localModelHeading',value:'+Z',dataset:{}})
 assert.equal(localModel('transport').heading,'+Z')
 view.click({closest:()=>({dataset:{tune:'clearModel'}})})
 assert.equal(localModel('transport'),null)
 assert.equal(before,JSON.stringify(opt))
})
