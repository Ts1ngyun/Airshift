import {pitchGain} from './flight04.js'
import {craft} from './tuning.js'
import {mouseTravel,pointerRange} from './flight.js'

const axisName={pitch:'俯仰',roll:'横滚',yaw:'偏航'}
const pixel=n=>Number(n.toFixed(1))+' px'
const degrees=n=>n.toFixed(2)+'°'

// A single displacement on this pad estimates the unzoomed third-person
// response. Store neither a movement history nor any global input handlers.
export function mountCalibration(root,opt,onDone){
  const frame=craft[opt.airframe]
  const horizontal=opt.axis==='roll'?'roll':'yaw'
  const continuous=opt.axis==='yaw'&&opt.aimControl==='body'
  const controller=new AbortController()
  const view=document.createElement('section')
  view.className='calibration'
  view.setAttribute('aria-label','鼠标校准')
  view.innerHTML=`
    <div class="cal-head"><strong>鼠标校准</strong><span>${frame.name}　/　总灵敏度 ${opt.sensitivity}%</span></div>
    <div class="cal-grid">
      <div>
        <div class="cal-step"><b>01</b>按习惯拖动一次<button type="button" data-cal="retry">重新测量</button></div>
        <div data-cal="pad" class="cal-pad" aria-label="按下鼠标，沿水平或垂直方向拖动后松开">
          <div class="cal-idle">
            <svg viewBox="0 0 84 84" aria-hidden="true">
              <circle cx="42" cy="42" r="21"/><circle cx="42" cy="42" r="3" fill="currentColor"/>
              <path d="M42 6v24m0 24v24M6 42h24m24 0h24M36 12l6-6 6 6M36 72l6 6 6-6M12 36l-6 6 6 6M72 36l6 6-6 6"/>
            </svg>
            <span>左右测${opt.axis==='mixed'?'偏滚中的偏航':axisName[horizontal]}　·　上下测俯仰</span>
          </div>
          <svg class="cal-trace" aria-hidden="true">
            <path class="cal-guide"/><line/><circle r="4"/><circle r="6"/>
          </svg>
        </div>
        <div class="cal-motion">
          <span>水平 <b data-cal="dx"></b></span><span>垂直 <b data-cal="dy"></b></span>
          <strong data-cal="axis"></strong>
        </div>
      </div>
      <div>
        <div class="cal-step">
          <b>02</b><label for="calAngle">期望转角</label>
          <span class="cal-number"><input id="calAngle" data-cal="angle" type="number" inputmode="decimal" min="0.1" max="10" step="any" value="5">°</span>
        </div>
        <div class="cal-presets">${[1,3,5,8].map(angle=>
          '<button type="button" data-degrees="'+angle+'">'+angle+'°</button>').join('')}</div>
        <div class="cal-results">
          <div><span data-cal="current"></span><b data-cal="measured"></b></div>
          <div class="cal-highlight"><span data-cal="label"></span><b data-cal="suggestion"></b></div>
          <div><span>应用后预计转角</span><b data-cal="predicted"></b></div>
          <div class="cal-status" data-cal="status" role="status"></div>
        </div>
      </div>
    </div>
    <div class="cal-foot">
      <span>按第三人称垂直模式、未放大、无回正估算。${continuous?'俯仰和偏航都可以持续输入，快速拖动会触发限速。':'上下连续俯仰受速度限制，左右每次最多 10°。'}</span>
      <div><button type="button" data-cal="cancel">取消</button><button type="button" class="primary" data-cal="apply">应用建议</button></div>
    </div>`
  root.replaceChildren(view)
  const ui=Object.fromEntries([...view.querySelectorAll('[data-cal]')].map(el=>[el.dataset.cal,el]))
  const {pad,angle}=ui
  const presets=view.querySelectorAll('[data-degrees]')
  const [guide,line,start,end]=pad.querySelector('.cal-trace').children
  const listen=(el,type,callback)=>el.addEventListener(type,callback,{signal:controller.signal})
  let drag=null,dx=0,dy=0,proposal=null

  function render(){
    const distance=Math.max(Math.abs(dx),Math.abs(dy))
    const axis=Math.abs(dx)>=Math.abs(dy)?horizontal:'pitch'
    const name=axisName[axis],key=axis+'Sens'
    const goal=angle.valueAsNumber
    const limit=continuous&&axis==='yaw'?Infinity:Math.round(pointerRange[axis]*180/Math.PI)
    if(Number.isFinite(limit))angle.max=String(limit)
    else angle.removeAttribute('max')
    const valid=Number.isFinite(goal)&&goal>=.1&&goal<=limit
    const ready=distance>=4
    // Linear response before the game's velocity cap and auto-level correction.
    const gain=frame[axis]*(axis==='pitch'?pitchGain(opt):1)*(opt.axis==='mixed'&&axis==='yaw'?.82:1)
    const base=distance*opt.sensitivity*.01*mouseTravel*gain*180/Math.PI
    const raw=valid&&ready?goal/base*100:0
    const next=Math.max(5,Math.min(250,Math.round(raw)))
    const bounded=raw>250||raw<5
    proposal=ready&&valid&&!drag?{key,next}:null
    ui.apply.disabled=!proposal
    ui.apply.textContent=ready?'应用'+name+'设置':'应用建议'
    ui.retry.disabled=!distance||!!drag
    ui.dx.textContent=pixel(dx)
    ui.dy.textContent=pixel(dy)
    ui.axis.textContent=ready?name+' ×'+gain.toFixed(2):'等待测量'
    ui.current.textContent=ready?'当前转角 · '+opt[key]+'%':'当前转角'
    ui.measured.textContent=ready?degrees(Math.min(limit,base*opt[key]*.01)):'—'
    ui.label.textContent=ready?'建议'+name+'灵敏度':'建议灵敏度'
    ui.suggestion.textContent=ready&&valid?next+'%':'—'
    ui.predicted.textContent=ready&&valid?degrees(Math.min(limit,base*next*.01)):'—'
    angle.setAttribute('aria-invalid',String(!valid))
    for(const button of presets)button.setAttribute('aria-pressed',+button.dataset.degrees===goal)
    ui.status.classList.toggle('cal-warning',!valid||(ready&&bounded))
    const status=!valid?(Number.isFinite(limit)?'请输入 0.1° 到 '+limit+'° 的转角。':'请输入至少 0.1° 的转角。'):
      !ready?'沿一个方向拖动至少 4 px，按位移较大的轴计算。':
      bounded?(raw>250?'已达 250% 上限，试着拖远一些。':'已达 5% 下限，试着拖近一些。'):
      drag?'松开鼠标后可确认建议值。':'此轴每像素转动约 '+(base/distance*opt[key]*.01).toFixed(4)+'°，可调范围为 5%–250%。'
    if(ui.status.textContent!==status)ui.status.textContent=status
  }
  function reset(){
    drag=null
    dx=dy=0
    pad.classList.remove('has-trace')
    render()
  }
  function sample(e){
    if(!drag||e.pointerId!==drag.id)return
    dx=e.clientX-drag.clientX
    dy=e.clientY-drag.clientY
    const {x,y}=drag,tx=x+dx,ty=y+dy
    guide.setAttribute('d',`M${x} ${y}H${tx}V${ty}`)
    line.setAttribute('x2',tx);line.setAttribute('y2',ty)
    end.setAttribute('cx',tx);end.setAttribute('cy',ty)
    render()
  }
  listen(pad,'pointerdown',e=>{
    if(drag||e.button!==0||!e.isPrimary)return
    const bounds=pad.getBoundingClientRect()
    const x=e.clientX-bounds.left-pad.clientLeft,y=e.clientY-bounds.top-pad.clientTop
    pad.setPointerCapture(e.pointerId)
    drag={id:e.pointerId,clientX:e.clientX,clientY:e.clientY,x,y}
    pad.classList.add('has-trace')
    line.setAttribute('x1',x);line.setAttribute('y1',y)
    start.setAttribute('cx',x);start.setAttribute('cy',y)
    sample(e)
  })
  listen(pad,'pointermove',sample)
  listen(pad,'pointerup',e=>{
    if(drag?.id!==e.pointerId)return
    sample(e)
    drag=null
    if(!dx&&!dy)reset()
    else render()
  })
  for(const event of ['pointercancel','lostpointercapture']){
    listen(pad,event,e=>{if(drag?.id===e.pointerId)reset()})
  }
  listen(ui.retry,'click',reset)
  listen(angle,'input',render)
  for(const b of presets)listen(b,'click',()=>{angle.value=b.dataset.degrees;render()})

  function cleanup(){
    controller.abort()
    if(drag&&pad.hasPointerCapture(drag.id))pad.releasePointerCapture(drag.id)
    drag=null
    view.remove()
  }
  listen(ui.cancel,'click',()=>{cleanup();onDone(false)})
  listen(ui.apply,'click',()=>{
    if(!proposal)return
    opt[proposal.key]=proposal.next
    cleanup()
    onDone(true)
  })
  reset()
  return cleanup
}
