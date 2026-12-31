/* AIRSHIFT 掠空 · 纯文本安全 DOM 工具与内联矢量图标库（解决 file:// SVG use 跨域限制） */
(function () {
  'use strict';

  const ICON_PATHS = {
    'check': '<path d="M5 12.5L10 17.5L19 7"/>',
    'chev-r': '<path d="M9 5L16 12L9 19"/>',
    'chev-l': '<path d="M15 5L8 12L15 19"/>',
    'chev-d': '<path d="M5 9L12 16L19 9"/>',
    'close': '<path d="M6 6L18 18M18 6L6 18"/>',
    'gear': '<circle cx="12" cy="12" r="3"/><path d="M12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1M5.3 18.7l2.1-2.1M16.6 7.4l2.1-2.1"/><circle cx="12" cy="12" r="6.5"/>',
    'book': '<path d="M3 5h6.5L12 7.5V20L9.5 18H3zM21 5h-6.5L12 7.5V20l2.5-2H21z"/>',
    'replay': '<path d="M4 12a8 8 0 1 0 2.4-5.7M4 4v5h5"/><path d="M10 9l5 3-5 3z"/>',
    'eye': '<path d="M2 12s3.6-6.5 10-6.5S22 12 22 12s-3.6 6.5-10 6.5S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>',
    'brush': '<path d="M14 4l6 6-8 8H6v-6zM3 21h8"/>',
    'map': '<path d="M3 6l6-2 6 2 6-2v14l-6 2-6-2-6 2zM9 4v14M15 6v14"/>',
    'import': '<path d="M12 3v11M7 9l5 5 5-5M4 15v5h16v-5"/>',
    'cube': '<path d="M12 2.5l8.5 4.75v9.5L12 21.5l-8.5-4.75v-9.5zM3.5 7.25L12 12l8.5-4.75M12 12v9.5"/>',
    'lock': '<rect x="5" y="11" width="14" height="10"/><path d="M8 11V7.5a4 4 0 0 1 8 0V11"/>',
    'warn': '<path d="M12 3l10 18H2zM12 10v5M12 17.5v1"/>',
    'cloud-off': '<path d="M3 3l18 18M8 18h9a4 4 0 0 0 1.5-7.7M6.6 9.2A4.5 4.5 0 0 0 8 18M10 6.3A6 6 0 0 1 17.3 8.6"/>',
    'download': '<path d="M12 3v12M7 10l5 5 5-5M5 20h14"/>',
    'upload': '<path d="M12 21V9M7 14l5-5 5 5M5 4h14"/>',
    'shield': '<path d="M12 2.5l8 3v6c0 5-3.4 8.6-8 10.5-4.6-1.9-8-5.5-8-10.5v-6z"/><path d="M8.5 12l2.5 2.5 4.5-5"/>',
    'trash': '<path d="M4 7h16M9 7V4h6v3M6 7l1 14h10l1-14"/>',
    'ext': '<path d="M14 4h6v6M20 4l-9 9M18 14v6H4V6h6"/>',
    'fire': '<path d="M12 2.5c1 4 6 6 6 11.5a6 6 0 0 1-12 0c0-3 1.8-5 3-7 0 2 1 3.2 2 3.2 0-3-0.2-5 1-7.7z"/>',
    'nofire': '<path d="M12 2.5c1 4 6 6 6 11.5a6 6 0 0 1-12 0c0-3 1.8-5 3-7 0 2 1 3.2 2 3.2 0-3-0.2-5 1-7.7z"/><path d="M3 3l18 18"/>',
    'flag': '<path d="M5 21V3.5M5 4h12l-2.5 4L17 12H5"/>',
    'file': '<path d="M6 2.5h8l5 5V21.5H6zM14 2.5v5h5"/>',
    'search': '<circle cx="10.5" cy="10.5" r="6"/><path d="M15 15l5.5 5.5"/>',
    'info': '<circle cx="12" cy="12" r="9"/><path d="M12 11v6M12 7v1.5"/>',
    'retry': '<path d="M20 12a8 8 0 1 1-2.4-5.7M20 4v5h-5"/>',
    'rotate': '<path d="M4 12a8 8 0 0 1 14-5.3M20 12a8 8 0 0 1-14 5.3M18 3v4h-4M6 21v-4h4"/>',
    'user': '<circle cx="12" cy="8" r="4"/><path d="M4 21c1-4.5 4.5-6.5 8-6.5s7 2 8 6.5"/>',
    'heading': '<path d="M4 6l6 6-6 6M12 6l6 6-6 6"/>'
  };

  function mountIconSprite() {
    if (document.getElementById('airshift-icon-sprite')) return;
    const ns = 'http://www.w3.org/2000/svg';
    const svg = document.createElementNS(ns, 'svg');
    svg.id = 'airshift-icon-sprite';
    svg.setAttribute('style', 'position:absolute;width:0;height:0;overflow:hidden');
    svg.setAttribute('aria-hidden', 'true');
    let html = '';
    for (const [k, v] of Object.entries(ICON_PATHS)) {
      html += `<symbol id="i-${k}" viewBox="0 0 24 24"><g fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="square" stroke-linejoin="miter">${v}</g></symbol>`;
    }
    svg.innerHTML = html;
    document.body.insertBefore(svg, document.body.firstChild);
  }

  function ic(name, cls, color) {
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    svg.setAttribute('class', 'ic ' + (cls || ''));
    if (color) svg.style.color = color;
    const use = document.createElementNS('http://www.w3.org/2000/svg', 'use');
    use.setAttribute('href', '#i-' + name);
    svg.appendChild(use);
    return svg;
  }

  function keycap(label, ink) {
    const s = document.createElement('span');
    s.className = 'keycap' + (ink ? ' ink' : '');
    s.textContent = label;
    return s;
  }

  // Local text is display-only. State, keys, filenames and user titles always
  // use the original values. A longest-first pass handles composed hints.
  let words=null,parts=null,cat=false;
  function language(table,selected){
    if(table){
      words=new Map(Object.entries(table.messages));
      parts=new Map();
      for(const key of table.parts){
        const prefix=key.slice(0,2);
        if(!parts.has(prefix))parts.set(prefix,[]);
        parts.get(prefix).push(key);
      }
      for(const list of parts.values())list.sort((a,b)=>b.length-a.length);
    }
    cat=!!(selected&&words);
    document.documentElement.dataset.copy=cat?'zh-Cat':'zh-CN';
  }
  function copy(value,joined=false){
    if(!cat||typeof value!=='string')return value;
    if(words.has(value))return words.get(value);
    if(!joined||value.length<4)return value;
    let result='',old=0;
    for(let i=0;i<value.length;){
      const a=parts.get(value.slice(i,i+2))?.find(k=>value.startsWith(k,i));
      if(!a){++i;continue;}
      result+=value.slice(old,i)+words.get(a);i+=a.length;old=i;
    }
    return result+value.slice(old);
  }
  const literal=value=>document.createTextNode(String(value));
  /** 安全元素构造器：字符串一律走 textContent，杜绝来自文件的 HTML/脚本注入 */
  function h(tag, props, ...children) {
    const node = document.createElement(tag);
    if (props) {
      for (const [k, v] of Object.entries(props)) {
        if (v === null || v === undefined || v === false) continue;
        if (k === 'className') node.className = v;
        else if (k === 'style' && typeof v === 'object') Object.assign(node.style, v);
        else if (k.startsWith('on') && typeof v === 'function') node.addEventListener(k.slice(2).toLowerCase(), v);
        else if (k === 'dataset' && typeof v === 'object') Object.assign(node.dataset, v);
        else if (k === 'checked' || k === 'disabled' || k === 'value' || k === 'readOnly' || k === 'selected') node[k] = v;
        else node.setAttribute(k, String(k==='placeholder'||k==='aria-label'?copy(v):v));
      }
    }
    for (const c of children.flat(Infinity)) {
      if (c === null || c === undefined || c === false) continue;
      if (typeof c === 'string' || typeof c === 'number') node.appendChild(literal(copy(c)));
      else node.appendChild(c);
    }
    return node;
  }

  function fmtHp(v) { return v === 0 ? '无限' : String(v); }
  function fmtRespawn(v) {
    const t = window.AIRSHIFT_DATA.RESPAWN_TEXT[String(v)];
    return t || (v + ' 秒');
  }

  window.AirshiftDOM = { mountIconSprite, ic, keycap, h, fmtHp, fmtRespawn, language, copy, literal };
})();
