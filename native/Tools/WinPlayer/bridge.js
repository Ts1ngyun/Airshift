// Local WebView2 transport. The deck request vocabulary is shared with WKWebView.
(() => {
  'use strict';
  if (!window.chrome?.webview || location.href !== 'https://airshift.invalid/index.html') return;
  const bridge = window.chrome.webview, pending = new Map();
  let serial = 1;
  bridge.addEventListener('message', ({data}) => {
    if (!data || typeof data !== 'object') return;
    if (data.event) {
      if (data.event.studioOpen) window.AirshiftStudio?.open(data.event.studioOpen);
      else if (data.event.exitStudio) window.AirshiftStudio?.leave(true);
      else window.receiveAirshift?.(data.event);
      return;
    }
    const waiter = pending.get(data.id);
    if (!waiter) return;
    pending.delete(data.id);
    if (data.error) waiter.reject(new Error(String(data.error)));
    else waiter.resolve(JSON.stringify(data.result));
  });
  const postMessage = payload => new Promise((resolve, reject) => {
    if (typeof payload !== 'string' || payload.length > 1024*1024 || pending.size >= 192 ||
        (payload.length>8192 && JSON.parse(payload).action!=='studio')) {
      reject(new Error('机库请求过多，请稍候再试。')); return;
    }
    const id = serial++;
    pending.set(id, {resolve, reject});
    try { bridge.postMessage(JSON.stringify({id, body:JSON.parse(payload)})); }
    catch (e) { pending.delete(id); reject(e); }
  });
  Object.defineProperty(window, 'webkit', {value:{messageHandlers:{airshift:{postMessage}}}});
  window.addEventListener('keydown',event=>{
    if (event.key!=='Enter'||!event.altKey) return;
    event.preventDefault();event.stopImmediatePropagation();
    if (!event.repeat) postMessage(JSON.stringify({action:'fullscreen'})).catch(()=>{});
  },true);
  for (const name of ['dragover','drop']) window.addEventListener(name, event => event.preventDefault());
})();
