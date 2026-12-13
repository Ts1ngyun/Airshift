import {craft} from './tuning.js'
// Side profiles drawn on a shared 76 × 38 grid. Cutouts show through to
// the button surface, so each shape stays legible in all selection states.
const fleet = [
  {
    id:'scout',
    icon:'M2 6h25V4h4v2h25l-1 2H31v4h5l6 5 20-2 5-9h4l-1 10a5 5 0 0 1-1 8l-1 4h-3l-1-5-2-3-20 3-7 5h-3l2 4h6v2H11l-5-3 1-2 5 3h4l1-4H9Q3 26 8 20l7-6 10-1 2-2V8H2z M11 22h9l2-6-6 1z M23 22h6v-6h-4z M20 28l-1 4h12l-2-4z M65 19a2.5 2.5 0 1 0 5 0 2.5 2.5 0 1 0-5 0'
  },
  {
    id:'heavy',
    icon:'M6 3h24V2h4v1h24l1 2H34v3h29l-3 2H34v3h12l4 4 13-2 5-8h5l-2 11 3 2-7 3-17 1-8 5h-7l2 3a3 3 0 1 1-3 1l-2-4H19l-2 2a3 3 0 1 1-3-1l1-1H6l-4-3 6-4 8-1 6-5 6-1 2-2v-3H2l1-2h27V5H6z M17 23h7l1-5h-2z M27 22h5v-5h-3z M35 18h11l-2-2h-9z'
  },
  {
    id:'transport',
    icon:'M6 5h20V3h4v2h12V2h4v3h20v2H46v3h3l3 7-2 2h10l8-10h5l-2 10 4 2-7 3-10 1-14 6H15L5 28l-2-4 7-8 8-1h5l1-5h2V7H6z M30 7v3h3l2 5h3l1-5h3V7z M8 23h7l2-5h-5z M18 23h5v-5h-3z M30 22h4v-3h-4z M37 22h4v-3h-4z M44 22h4v-3h-4z'
  },
  {
    id:'jet',
    icon:'M1 23l16-5 9-6 9 1 7 3h9L61 5h5l-4 12 6-3 4 1-5 5 8 3-5 2H56l6 6h-7l-18-4-24-1z M20 19h16l-4-3-6-1z M32 22l18 5-5-4 10-2z'
  }
]

export function initHangar(selectedId,onSelect){
  const rack=document.querySelector('#hangar')
  rack.innerHTML=fleet.map(({id,icon})=>
    '<button type="button" data-airframe="'+id+'"><svg viewBox="0 0 76 38" aria-hidden="true"><path fill-rule="evenodd" d="'+icon+'"/></svg>'+craft[id].name+'</button>'
  ).join('')
  function render(item){
    for(const b of rack.children)b.setAttribute('aria-pressed',b.dataset.airframe===item.id)
  }
  render(fleet.find(item=>item.id===selectedId)||fleet[0])
  rack.onclick=e=>{
    const button=e.target.closest('[data-airframe]')
    if(!button)return
    const item=fleet.find(item=>item.id===button.dataset.airframe)
    render(item)
    onSelect(item.id)
  }
}
