// Airshift | Mac deck. Input stays here only while the hangar is visible.
(()=>{
  'use strict';
  const {h,ic,btn,st,seg,keycap,modal,close,overlay,pick,back,send,tab,seq,changeCourse,launch,page,toast,buttonBack,wordmark,head}=window.AS;
  const vp=document.getElementById('app-viewport');
  const byId=id=>document.getElementById(id);
  let priorFrame='';
  function framing(){
    if(st.page!=='hangar'||!st.live||st.job||st.launching)return;
    const box=sel=>vp.querySelector(sel)?.getBoundingClientRect();
    const inspect=st.overlay==='inspect';
    const x=innerWidth,y=innerHeight;
    const drawer=st.overlay==='loadoutDrawer';
    const a=inspect?{l:.05,r:.95,top:.09,bottom:.90,inspect:true}:{
      l:(box('.left-rail')?.right||x*.2)/x,r:(box('.right-card')?.left||x*.79)/x,
      top:(box('.aa-assist-card')?.bottom||box('.context-row')?.bottom||y*.14)/y+.023,
      bottom:(box('.bottom-dock')?.top||y*.82)/y-(drawer?.25:st.live.course===10?.07:.078)};
    const stamp=JSON.stringify(a);
    if(stamp!==priorFrame){priorFrame=stamp;send('layout',a);}
  }
  function fit(){
    const w=window.innerWidth,h=window.innerHeight;
    if(!w||!h)return;
    const standard=Math.max(.75,Math.min(1.5,w/1920,h/1080));
    const u=Math.min(standard,w/1460,h/878);
    document.documentElement.style.setProperty('--u',String(u));
    vp.classList.toggle('tier-s',w/u<1799.99);
    vp.classList.toggle('short',h/u<1010);
    vp.classList.toggle('narrow',w/u<1640);
    vp.classList.toggle('reduced-motion',matchMedia('(prefers-reduced-motion: reduce)').matches);
  }
  function workHeader(title,content){
    return h('header',{className:'topbar'},h('div',{className:'shell-inner topbar-flex'},buttonBack(),wordmark(),
      h('strong',{className:'work-title'},title),content));
  }
  function reports(){
    const x=st.live;
    return h('section',{className:'work-page'},workHeader('训练回放'),
      h('div',{className:'shell-inner work-body'},
        h('div',{className:'library-split'},
          h('div',{className:'library-hero'},h('img',{src:'assets/project/Deck09.png',alt:''}),
            h('div',null,h('span',{className:'eyebrow'},'AIRSHIFT   /   FLIGHT RECORDER'),
              h('h1',null,'再看一遍交会'),h('p',null,'狗斗回放里，按 O 进入观察者。按 1 看双机，2 跟本机，3 跟对手，4 自由移动。'))),
          h('div',{className:'library-list'},head('本地记录'),
            btn('view-last',[ic('eye'),'观察上局',keycap('O')],()=>send('observe'),'lg pri',{disabled:!x.last}),
            btn('replay-last',[ic('replay'),'重播上局'],()=>send('last'),'lg',{disabled:!x.last}),
            btn('replay-manual',[ic('file'),'手动存档'],()=>send('manual'),'lg',{disabled:!x.manualFilm}),
            btn('film-open',[ic('import'),'选取 .flight 文件'],()=>send('film'),'lg'),
            h('p',{className:'deck-hint'},'飞行时按 F6 保存。播放外部记录会保留本地存档。若使用过工坊地图，请先启用录制时的地图和部署。')))));
  }
  function guide(){
    const x=st.live;
    const shortcuts=[['1 – 5','训练分类'],['↑ ↓','切换机型'],['← →','对手或子项目'],['V','检视机体'],['G','创意工坊'],['M / L','地图 / 涂装编辑器'],['I','导入作品'],['B / O','回放 / 观察上局']];
    return h('section',{className:'work-page'},workHeader('操作指南',
      h('div',{className:'topbar-right'},btn('guide-settings','修改键位',()=>window.Controls.open(4),'pri sm'))),
      h('div',{className:'shell-inner work-body'},
        h('div',{className:'guide-grid'},
          h('article',{className:'work-panel'},head(x.course===10?'防空车 · 当前绑定':'飞行 · 当前绑定',window.AirshiftDOM.literal(x.schemes[1].current)),
            h('div',{className:'guide-keys'},x.keys.map(row=>h('div',{className:'guide-line'},row.label,
              h('span',null,row.keys.map((k,i)=>row.vk[i]?keycap(k):null),!row.vk[0]&&!row.vk[1]?'未绑定':null))))),
          h('aside',{className:'work-panel'},head('机库快捷键'),shortcuts.map(([key,name])=>h('div',{className:'guide-line'},name,keycap(key))),
            h('p',{className:'deck-hint'},x.course===10?'鼠标控制炮塔。车外视角不能开镜，切入车内再按住开镜键。按瞄具键切换辅助模式，接管时再按可以取回操作。':
             '按住鼠标拖动查看机体，滚轮缩放，右键复位。机库快捷键只在选机时生效。'),
            h('p',{className:'deck-hint'},'独立非官方飞行练习软件。自有代码采用 MIT 许可。原始数值、模型、录音与第三方资源另有权利归属。'),
            h('div',{className:'eyebrow'},'AIRSHIFT  0.2.16   /   @Ts1ngyun')))));
  }
  function msg(){
    if(st.overlay==='quitConfirm')return modal('退出掠空？',
      h('div',{className:'deck-hint'},'退出前会在本机保存本次选择和操作设置。'),
      [btn('quit-no','留在机库',close),btn('quit-yes','保存并退出',()=>send('quit'),'dng')],'sm');
    if(st.overlay==='lessonNotice'){
      const check=h('input',{type:'checkbox',id:'lesson-skip'});
      return modal('开始前请留意',[
        h('div',{className:'rights-box lesson-warning'},window.AirshiftDOM.copy('所有的教学项目暂时均未经过人工核验，仅供参考，可能有相当一部分是错的。',true)),
        h('label',{className:'ack-line'},check,'以后不再提醒')],
        [btn('lesson-back','返回机库',back),btn('lesson-ok',st.live.demonstrate?'观看演示':'进入实操',
          ()=>send('lesson',{continue:true,skip:check.checked}),'pri')],'warn','飞行教学   /   '+st.live.courses[st.live.lesson]);
    }
    if(st.waiting)return modal('正在载入地图',h('div',{className:'deck-hint'},'核对地形、部署和路线…'),[],'sm');
    if(st.page==='settings')return window.Controls.modal();
    if(st.page==='workshop')return window.Market.modal();
  }
  let lastPage='',lastOverlay='';
  function render(){
    if(!st.live)return;
    const old=document.activeElement,wasId=old?.id;
    const selection=old?.type==='text'?[old.selectionStart,old.selectionEnd]:null;
    const restore=[];
    const pageKey=st.page+'/'+st.live.course+(st.editing?'/'+st.editing.tab+'/'+st.editing.gunner:'');
    const scrolls='.left-rail,.right-card,.right-card .panel,.lesson-list,.ws-col,.work-panel,.ws-detail,.settings-scroll,.modal-box';
    if(lastPage===pageKey)vp.querySelectorAll(scrolls).forEach(n=>restore.push(n.scrollTop));
    const content=st.page==='hangar'?window.AirshiftViewsHangar.renderHangarPage(st):
      st.page==='workshop'?window.Market.view():st.page==='settings'?window.Controls.view():
      st.page==='guide'?guide():reports();
    const layer=msg();
    const note=byId('air-note');
    content.inert=!!layer;
    vp.replaceChildren(content);
    if(layer)vp.append(layer);
    if(note)vp.append(note);
    vp.querySelectorAll(scrolls).forEach((n,i)=>{if(restore[i])n.scrollTop=restore[i];});
    let focus=byId(st.focus||'');st.focus='';
    if(!focus&&lastPage===pageKey&&(!layer||lastOverlay===st.overlay))focus=byId(wasId);
    if(!focus||focus.disabled||focus.closest('[inert]'))focus=layer?.querySelector('input:not(:disabled),button:not(:disabled)');
    if(!focus&&st.page==='hangar'&&lastPage!==pageKey)focus=byId('btn-start-primary');
    if(focus){focus.focus({preventScroll:true});if(focus.id===wasId&&selection)focus.setSelectionRange(...selection);}
    if(st.live.course===4&&lastPage!==pageKey)byId('lesson-item-'+st.live.lesson)?.scrollIntoView({block:'nearest'});
    lastPage=pageKey;lastOverlay=st.overlay;
    if(st.job)window.Market.updateProgress();
    framing();
  }
  function key(e){
    if(!st.live||e.isComposing||e.metaKey)return;
    if(st.capture)return window.Controls.capture(e);
    if(e.ctrlKey)return;
    const key=e.key.toLowerCase();
    const modalNode=vp.querySelector('[role=dialog]');
    if(key==='tab'&&modalNode){
      const elements=Array.from(modalNode.querySelectorAll('button:enabled,input:enabled,select:enabled'));
      if(!elements.length||e.shiftKey&&document.activeElement===elements[0]||!e.shiftKey&&document.activeElement===elements.at(-1)){
        (e.shiftKey?elements.at(-1):elements[0])?.focus();e.preventDefault();
      }
      return;
    }

    if(key==='escape'){
      e.preventDefault();
      if(!e.repeat)back();
      return;
    }
    if(st.waiting||st.job||st.launching)return;
    const form=e.target.closest('input,select,textarea,[contenteditable]');
    if(st.overlay==='lessonNotice'&&key==='enter'&&e.target.tagName!=='BUTTON'){
      e.preventDefault();byId('lesson-ok')?.click();return;
    }
    if(form||vp.querySelector('.modal-box'))return;
    if(st.page==='workshop'){window.Market.key(e);return;}
    if(st.page==='replays'&&key==='o'){send('observe');return;}
    if(st.page!=='hangar')return;
    if(st.overlay==='inspect'){if(key==='v')close();return;}
    if(e.repeat&&!key.startsWith('arrow'))return;
    if(key==='enter'&&e.target.tagName==='BUTTON'&&document.body.classList.contains('modality-keyboard')&&e.target.id!=='btn-start-primary')return;
    const x=st.live;
    if(/^[1-5]$/.test(key))tab(seq[+key-1]);
    else if(key==='g')window.Market.open();
    else if(key==='f1'||key==='h')page('guide');
    else if(key==='b')page('replays');
    else if(key==='o')send('observe');
    else if(key==='f5')send('last');
    else if(key==='f7')send('manual');
    else if(key==='f2'&&x.course===4)launch(true);
    else if(key==='l')send('paint');
    else if(key==='m')send('maplab');
    else if(key==='i')window.Market.open('installed','pick');
    else if(key==='v')overlay('inspect');
    else if(key==='enter')launch();
    else if(key==='f'&&[2,3].includes(x.course))pick('fire',1);
    else if(key==='t'&&x.course===5)pick('free',+!x.free);
    else if((key==='q'||key==='e')&&x.course>=5&&x.course<=7)pick('tier',(x.tier+(key==='e'?1:2))%3);
    else if(key==='arrowleft'||key==='arrowright'){
      const d=key==='arrowleft'?-1:1;
      if(x.course===3)pick('opp',(x.opponent+4+d)%4);
      else if(x.course>=5)changeCourse((x.course>=8?8:5)+(x.course-(x.course>=8?8:5)+3+d)%3);
      else if(x.course===4)pick('lesson',(x.lesson+x.courses.length+d)%x.courses.length);
      else if(x.course===2){const ids=x.maps.map(m=>m.id);pick('map',ids[(ids.indexOf(x.map)+ids.length+d)%ids.length]);}
    }else if((key==='arrowdown'||key==='arrowup')&&x.course!==10){
      const ids=x.course===9?[0,2]:x.course===8?[0,1,2]:[0,1,2,3];
      pick('craft',ids[(ids.indexOf(x.craft)+ids.length+(key==='arrowdown'?1:-1))%ids.length]);
    }else return;
    e.preventDefault();
  }
  window.renderAirshift=render;
  window.addEventListener('resize',()=>{fit();requestAnimationFrame(framing);});
  window.addEventListener('contextmenu',e=>e.preventDefault());
  window.addEventListener('keydown',e=>{
    if(e.key==='Tab')document.body.classList.add('modality-keyboard');
    key(e);
  },true);
  window.addEventListener('pointerdown',e=>{
    document.body.classList.remove('modality-keyboard');
    if(st.capture)window.Controls.capture(e);
  },true);
  window.addEventListener('error',e=>toast('界面没有完成更新 · '+e.message,'error'));
  window.AirshiftDOM.mountIconSprite();fit();send('ready');
})();
