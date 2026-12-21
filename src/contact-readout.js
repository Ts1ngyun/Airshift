import {concise,clearScore} from './scoring.js'

// The score is earned on a clear. Keep it separate from durability
// removed by hit events (which is capped at what the target had left).
export function accumulateContact(previous,s,name){
 const now=s.time
 const chain=previous?.until>now?previous:{clears:0,hits:0,loss:0}
 const hit=name==='hit',last=s.lastHit
 const clears=chain.clears+Number(!hit)
 const loss=concise(chain.loss+(hit?(last?.loss??last?.value??0):0))
 return {clears,hits:chain.hits+Number(hit),loss,score:clears*clearScore,
  time:now,until:now+(clears?1.66:.95)}
}
const white='#f7fafa'
function badge(ctx,line,circle,x,y,alpha){
 ctx.save()
 ctx.translate(x,y);ctx.scale(alpha,alpha)
 ctx.fillStyle=white
 ctx.beginPath()
 ctx.moveTo(-7,1);ctx.lineTo(-7,-3)
 ctx.quadraticCurveTo(-7,-9,0,-9);ctx.quadraticCurveTo(7,-9,7,-3)
 ctx.lineTo(7,1);ctx.lineTo(5.9,2.4);ctx.lineTo(4,2.6);ctx.lineTo(3,5)
 ctx.lineTo(-3,5);ctx.lineTo(-4,2.6);ctx.lineTo(-5.9,2.4)
 ctx.closePath();ctx.fill()
 ctx.shadowBlur=0
 for(const d of [-1,1]){
  circle(d*3.3,-.75,1.93,'#18252c',1,0,Math.PI*2,true)
  line(d*5.5,-1.95,d*2.7,-.74,'#18252c',1.34)
  line(d*3.7,4.8,d*3.1,7.4,white,1.4)
 }
 line(0,1,0,2.8,'#233440',1.64)
 line(0,4.8,0,7.6,white,1.55)
 ctx.restore()
}
export function drawContact(c,s,{ctx,x,y,h,compact,cues,circle,line,text}){
 if(!c||c.until<=s.time)return
 const age=s.time-c.time
 const kills=c.clears,shown=Math.min(5,kills)
 const short=compact||h<685
 let row=short?y+57:Math.min(h-171,h*(cues.length?.675:.722))
 if(s.supplySite)row=y-123
 if(short&&cues.length)row=y-99
 if(row<62)row=Math.min(h-68,y+73)
 const step=short?13:16
 const pop=Math.max(0,1-age/.17)**2
 row+=pop*3
 ctx.save();ctx.shadowBlur=4;ctx.shadowColor='#05101a'
 ctx.globalAlpha*=Math.min(1,(c.until-s.time)/.26)
 for(let i=0;i<shown;i++)badge(ctx,line,circle,x+(i-(shown-1)/2)*21,row-step*1.5,(short?.83:1)*(i===shown-1?1+.27*pop:1))
 const total=kills?c.score:c.loss
 text(String(total),x,row,(short?20:kills?27:23)+2*pop,white,'center',520)
 const info=kills?(s.duel?'击落对手':'清除目标')+(kills>1?' ×'+kills:'')+'  +'+c.score:
  '命中'+(c.hits>1?' ×'+c.hits:'')
 text(info,x,row+step+3,short?11:13,white,'center',500)
 if(!short&&kills)text('命中'+(c.hits>1?' ×'+c.hits:'')+'    −'+c.loss,x,row+step*2+3,12,'#d5e2e6','center',500)
 ctx.restore()
}
