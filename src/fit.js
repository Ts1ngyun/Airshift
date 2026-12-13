import {Flight,floorAt} from './flight.js'
import {craft} from './tuning.js'
import {keyName} from './bindings.js'

const tests=[
  {id:'sink',name:'松键下坠',key:'',frames:360,min:0,max:200,unit:'m',digits:2},
  {id:'liftPower',name:'爬升力度',key:'KeyW',frames:240,min:45,max:170,unit:'m',digits:2},
  {id:'rollSens',name:'横滚灵敏度',key:'KeyQ',frames:7200,min:5,max:250,unit:'s',digits:3}
]

// Each observation starts from the same position, unbanked and at rest.
// The 60 s horizon covers the slowest permitted 90-degree left roll.
function simulate(opt,test){
  const sim=new Flight(1,1,0,opt)
  const start=floorAt(0,0)+260
  sim.pos.set(0,start,0)
  sim.vel.set(0,0,0)
  sim.vertical=true
  sim.vtolBlend=1
  sim.throttle=0
  const dt=1/120
  const input={lift:0,roll:0,yaw:0,pitch:0,dx:0,dy:0,key:code=>Number(code===test.key)}
  for(let i=0;i<test.frames;i++){
    const before=Math.abs(sim.bank)
    sim.steer(dt,input)
    // Measure only attitude for A3, so a very slow roll cannot hit the
    // ground or trigger a reset before reaching 90 degrees.
    if(test.id!=='rollSens')sim.fly(dt,input)
    const after=Math.abs(sim.bank)
    if(test.id==='rollSens'&&after>=Math.PI/2){
      // Interpolate the first 90-degree crossing within this simulation tick.
      return (i+(Math.PI/2-before)/(after-before))*dt
    }
  }
  if(test.id==='rollSens')return Infinity
  return test.id==='sink'?start-sim.pos.y:sim.pos.y-start
}

// Use the same observer as the settings preview for the capture checklist.
export function flightBaseline(opt){
  return tests.map((test,i)=>({
    code:'A'+(i+1),label:['松键 3 秒下降','升力 2 秒上升','左滚至 90°'][i],
    value:simulate(opt,test).toFixed(test.digits)+' '+test.unit
  }))
}

// Search the same integer values that can be entered on the settings page.
// Roll time decreases with sensitivity and can plateau at the speed cap.
function closest(test,goal,current,measure){
  let lo=test.min,hi=test.max
  const first=measure(lo),last=measure(hi)
  const min=Math.min(first,last),max=Math.max(first,last)
  const target=Math.min(max,Math.max(min,goal))
  while(lo<hi){
    const mid=Math.floor((lo+hi)/2),value=measure(mid)
    if(first<last?value<target:value>target)lo=mid+1
    else hi=mid
  }
  let next=current
  for(const value of [lo,Math.max(test.min,lo-1)]){
    if(Math.abs(measure(value)-target)<Math.abs(measure(next)-target))next=value
  }
  const margin=.5*10**-test.digits
  return {next,min,max,limited:goal<min-margin||goal>max+margin}
}

export function mountFit(root,opt,onDone,bindings){
  const view=document.createElement('section')
  view.className='flight-fit'
  view.setAttribute('aria-label','飞行校准')
  const controller=new AbortController()
  const listen=(el,type,fn)=>el.addEventListener(type,fn,{signal:controller.signal})
  const key=id=>keyName(bindings?.[id]?.[0]||id)
  const actions={
    sink:'松键 3 秒的下降量',
    liftPower:'按住 '+key('KeyW')+' 2 秒的上升量',
    rollSens:'按住 '+key('KeyQ')+' 到左倾 90° 的用时'
  }
  view.innerHTML=`
    <div class="fit-head"><strong>飞行校准</strong><span>${craft[opt.airframe].name}　/　120 Hz</span></div>
    <div class="fit-intro">先进入垂直模式，让机身保持水平静止，再分别测量。可填入你观察到的一项或多项数据。</div>
    <div class="fit-columns" aria-hidden="true"><span>测试动作</span><span>目标值</span><span>调整前</span><span>调整后预计</span><span>参数变化</span></div>
    ${tests.map(({id,name,unit})=>`
      <div class="fit-row" data-test-id="${id}">
        <label for="fit-${id}">${name}<small>${actions[id]}</small></label>
        <div class="fit-entry"><input id="fit-${id}" type="number" step="any" inputmode="decimal" placeholder="留空"
          aria-label="${actions[id]}（${unit==='m'?'米':'秒'}）" data-fit="${id}"><span>${unit}</span></div>
        <div class="fit-stat"><small>调整前</small><span data-before="${id}"></span></div>
        <div class="fit-stat"><small>调整后预计</small><strong data-after="${id}"></strong></div>
        <div class="fit-stat fit-change"><small>参数变化</small><span data-next="${id}"></span></div>
        <small class="fit-issue" hidden></small>
      </div>`).join('')}
    <div class="fit-note" data-fit="status" role="status"></div>
    <div class="fit-foot">
      <button type="button" data-fit="clear">清空输入</button>
      <button type="button" data-fit="cancel">取消</button>
      <button type="button" class="primary" data-fit="apply">应用建议</button>
    </div>`
  root.replaceChildren(view)
  const control=id=>view.querySelector('[data-fit="'+id+'"]')
  const status=control('status'),apply=control('apply'),clear=control('clear')
  const original={...opt}
  const rows=tests.map(test=>{
    const {id,digits,unit}=test
    const row=view.querySelector('[data-test-id="'+id+'"]')
    const display=value=>value.toFixed(digits)+' '+unit
    const samples=new Map()
    function read(config,value){
      // Lift starts at trim power, so changing sink changes the two-second result.
      const key=id==='liftPower'?config.sink+'/'+value:value
      if(!samples.has(key))samples.set(key,simulate({...config,[id]:value},test))
      return samples.get(key)
    }
    row.querySelector('[data-before]').textContent=display(read(original,original[id]))
    return {test,row,read,display,input:control(id),after:row.querySelector('[data-after]'),
      change:row.querySelector('[data-next]'),issue:row.querySelector('.fit-issue')}
  })
  let proposed=null
  function update(){
    const config={...original},patch={}
    let invalid=false,limited=false,filled=0
    // Order matters. Fit sink first, then solve lift using that new trim.
    for(const {test,row,read,display,input,after,change,issue} of rows){
      const {id}=test
      const goal=input.valueAsNumber
      const supplied=input.value!==''||input.validity.badInput
      const bad=supplied&&(!Number.isFinite(goal)||(id==='rollSens'&&goal<=0)||(id==='sink'&&goal<0))
      const measure=value=>read(config,value)
      let warning=''
      if(supplied)filled++
      if(bad){
        invalid=true
        warning=id==='rollSens'?'请输入大于 0 的秒数。':id==='sink'?'请输入非负的下降量。':'请输入有效的米数。'
      }else if(supplied){
        const result=closest(test,goal,original[id],measure)
        config[id]=result.next
        patch[id]=result.next
        if(result.limited){
          limited=true
          warning='超出范围，本次可达 '+display(result.min)+' 至 '+display(result.max)+'。'
          if(id==='rollSens'&&goal<result.min&&result.next<test.max)warning+='横滚速度已达上限。'
        }
      }
      input.setAttribute('aria-invalid',String(bad))
      issue.textContent=warning
      issue.hidden=!warning
      row.classList.toggle('fit-active',supplied&&!bad)
      row.classList.toggle('fit-limited',!!warning)
      after.textContent=display(measure(config[id]))
      change.textContent=original[id]+'%'+(original[id]===config[id]?'':' → '+config[id]+'%')
    }
    proposed=!invalid&&filled?patch:null
    apply.disabled=!proposed
    clear.disabled=!filled
    apply.textContent=limited?'应用可达值':'应用建议'
    status.classList.toggle('fit-warning',invalid||limited)
    status.textContent=invalid?'请修正标出的输入，再应用校准。':
      limited?'已选最接近目标的可调参数。确认预计值后再应用。':
      !filled?'每次从高度 260 m 起算。留空保留原参数。如果按住升力键仍在下降，请填负值。':
      '先校准下坠，再估算爬升。留空保留原参数，横滚灵敏度同时影响键盘和鼠标。'
  }
  function cleanup(){
    controller.abort()
    view.remove()
  }
  for(const {input} of rows)listen(input,'input',update)
  listen(clear,'click',()=>{
    for(const {input} of rows)input.value=''
    update()
    rows[0].input.focus()
  })
  listen(control('cancel'),'click',()=>{cleanup();onDone(false)})
  listen(apply,'click',()=>{
    if(!proposed)return
    Object.assign(opt,proposed)
    cleanup()
    onDone(true)
  })
  update()
  return cleanup
}
