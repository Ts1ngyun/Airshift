// Capture strokes on the final HUD canvas. No private game state is read.
module.exports=function observeArcs(){
 const p=CanvasRenderingContext2D.prototype
 const {clearRect,arc,stroke,beginPath}=p
 window.ringFrame=[];window.ringHistory=[]
 p.clearRect=function(...args){
  if(this.canvas.id==='hud'){
   if(ringFrame.length)ringHistory.push(ringFrame)
   if(ringHistory.length>320)ringHistory.shift()
   window.ringFrame=[]
  }
  return clearRect.apply(this,args)
 }
 p.beginPath=function(){
  this.lastArc=null
  return beginPath.call(this)
 }
 p.arc=function(x,y,r,start,end,...args){
  if(this.canvas.id==='hud'&&r>=55&&r<200&&end-start<1.3)
   this.lastArc={x,y,r,start,end}
  return arc.call(this,x,y,r,start,end,...args)
 }
 p.stroke=function(...args){
  if(this.lastArc&&['#ffdb51','#ff4248'].includes(this.strokeStyle)&&[4,7].includes(this.lineWidth))
   ringFrame.push({...this.lastArc,color:this.strokeStyle,width:this.lineWidth})
  return stroke.apply(this,args)
 }
}
