// Small monochrome inventory glyphs, shared by the rack and flight panel.
// Use the same 120 × 36 view box for all sizes and both rendering paths.
const shapes={
 mg762:'M15 18l11-4h12v8H26z M42 14h6l4-2h43v12H52l-4-2h-6z M98 12h4v12h-4z',
 cannon20:'M11 18l14-5h15v10H25z M45 13h6l5-2h43v14H56l-5-2h-6z M102 10h4v16h-4z',
 cannon25:'M9 18l14-6h20v12H23z M47 12h3l8-2h41v16H58l-8-2h-3z M103 10h5v16h-5z',
 cannon30:'M5 18l15-7h22v14H20z M46 11h7l6-2h42v18H59l-6-2h-7z M104 8h5v20h-5z',
 infantry:'M7 18l6-5h35v10H13z M51 13h32l6-8h5v8h10l4-4h3v18h-3l-4-4H94v8h-5l-6-8H51z',
 vehicle:'M5 18l11-6h24v12H16z M43 12h10v12H43z M56 12h27l5-9h6v9h10l4-3h5v18h-5l-4-3H94v9h-6l-5-9H56z',
 rocket70:'M5 18l11-4h35v8H16z M54 14h35l5-7h5v7h8l4-3h3v14h-3l-4-3h-8v7h-5l-5-7H54z',
 ground:'M6 18l10-4h7V9h7l3 4h55l4-6h8v6h5l7 3v4l-7 3h-5v6h-8l-4-6H33l-3 4h-7v-5h-7z',
 wire:'M9 18l10-6h43l10-7h6v7h18l5-4h5v6h6v8h-6v6h-5l-5-4H78v7h-6l-10-7H19z',
 airMissile:'M3 18l17-4h6l4-5h4v5h21L66 4h6v10h24l7-7h6v7h6v8h-6v7h-6l-7-7H72v10h-6L55 22H34v5h-4l-4-5h-6z',
 jetRadar:'M4 18l17-5h32L67 3h6l-2 10h24l8-7h6v8h4v8h-4v8h-6l-8-7H71l2 10h-6L53 23H21z',
 Flare:'M41 5h10l11 11-9 9-12-12z M55 27l9-9 4 4-9 9z M66 4l6 6-6 6-6-6z M49 23l5 5-4 4-6-6z M66 25l7 2 6 7-9-4z M70 16l8 1 6 6-10-2z',
 Repair:'M67 2l-5 7 4 5 8-5q0 11-10 11L52 32q-5 3-8-1t2-8l11-10Q56 3 67 2z M48 26v3h3v-3z',
 KeyR:'M56 5v-5L42 10l14 10v-6q13-2 9 9-5 9-15 1l-5 3q12 13 24 1T56 5z',
 Rear:'M37 18q23-25 46 0-23 25-46 0z M50 18a10 10 0 1 0 20 0 10 10 0 1 0-20 0z M55 18a5 5 0 1 0 10 0 5 5 0 1 0-10 0z'
}
export const pictogram=id=>'<svg class="rackIcon" aria-hidden="true" viewBox="0 0 120 36"><path fill-rule="evenodd" d="'+(shapes[id]||'')+'"/></svg>'
const paths=new Map()
export function paintIcon(ctx,id,x,y,width,tint){
 if(!shapes[id]||typeof Path2D==='undefined')return
 if(!paths.has(id))paths.set(id,new Path2D(shapes[id]))
 ctx.save();ctx.translate(x,y);ctx.scale(width/120,width/120);ctx.translate(-60,-18)
 ctx.fillStyle=tint;ctx.fill(paths.get(id),'evenodd');ctx.restore()
}
