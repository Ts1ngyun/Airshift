const qa=async(op,fields={})=>JSON.parse(await window.webkit.messageHandlers.airshift.postMessage(JSON.stringify({action:"test",op,...fields})));
const wait=ms=>new Promise(resolve=>setTimeout(resolve,ms));
const log=value=>qa('print',{value});
const check=(ok,msg)=>{if(!ok)throw new Error(msg)};
const until=async(f,why,ms=4000)=>{let end=Date.now()+ms;while(!await f()){if(Date.now()>end)throw new Error("timeout "+why+" "+(document.querySelector("#air-note")?.textContent||""));await wait(35);}};
const get=id=>document.getElementById(id);
const click=async(id,ms=100)=>{check(get(id)&&!get(id).disabled,'no active #'+id);get(id).click();await wait(ms)};
const snap=async(name,ms=380)=>{await wait(ms);await qa('shot',{name});};
const resize=async(width,height)=>{await qa("resize",{width,height});await wait(260)};
const press=async(key)=>{document.body.dispatchEvent(new KeyboardEvent('keydown',{key,bubbles:true,cancelable:true}));await wait(90)};
window.addEventListener('error',e=>log("JS error "+e.message+" at "+e.filename+':'+e.lineno));
window.addEventListener('unhandledrejection',e=>log('Promise '+e.reason));
async function testGame(){
await until(()=>window.AS?.st?.live,'boot',14000);
const {st,send,pick,changeCourse}=window.AS;
await log("ready "+innerWidth+'x'+innerHeight);

// AIRSHIFT_TEST_CASE
}
testGame().catch(e=>qa('fail',{value:e.message+' @'+e.stack}));
