// Vehicle names from the game's December roster. All included models
// are procedural AIRSHIFT art. GLB overrides are local to the browser, with optional per-slot storage.
export const units={
 scout:'MH-33D 侦察直升机',heavy:'AH-1035D 突击直升机',transport:'CSV-35 运输直升机',jet:'F-45A',
 standard:'轻型战术车',runner:'突击车',hauler:'LAV-G1 步战车',aa:'LAV-AA 防空车',
 tank:'M1A4 主战坦克',lightTank:'GTQ-35 轻型坦克'
}
export const unitName=t=>t.kind==='laser'?'镭射步兵':units[t.airframe||t.kind]||'步兵靶'
export const modelQuality=opt=>['high','low'].includes(opt.modelDetail)?opt.modelDetail:opt.quality
