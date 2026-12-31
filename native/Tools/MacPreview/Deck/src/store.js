// Airshift · UI-only navigation. Every live value comes from the host.
(() => {
  'use strict';
  const COURSE_IDS = {
    custom: 2,
    dogfight: 3,
    lesson: 4,
    stingers: 5,
    rings: 6,
    aaScenic: 7,
    groundStrike: 8,
    pickVehicle: 9,
    aaPractice: 10
  };

  const AIRCRAFT = [
    {
      id: 0, name: 'F-45A', role: '固定翼', thumb: 'assets/project/Deck00.png',
      main: ['25 mm 机炮', '30 mm 机炮'],
      secondary: ['70 mm 火箭弹', '空空导弹', '雷达导弹', '空对地导弹']
    },
    {
      id: 1, name: 'MH-33D', role: '侦察直升机', thumb: 'assets/project/Deck01.png',
      main: ['7.62 机枪', '20 mm 机炮'],
      secondary: ['反步兵火箭弹', '空对地导弹']
    },
    {
      id: 2, name: 'AH-1035D', role: '突击直升机', thumb: 'assets/project/Deck02.png',
      main: ['反载具火箭弹'],
      secondary: ['线控导弹', '空空导弹', '空对地导弹']
    },
    {
      id: 3, name: 'CSV-35', role: '运输直升机', thumb: 'assets/project/Deck03.png',
      main: [],
      secondary: []
    }
  ];

  const OPPONENTS = [
    { id: 0, name: 'F-45A', role: '固定翼', banner: 'assets/project/Deck09.png', isJet: true },
    { id: 1, name: 'MH-33D', role: '侦察直升机', banner: 'assets/project/Deck10.png', isJet: false },
    { id: 2, name: 'AH-1035D', role: '突击直升机', banner: 'assets/project/Deck11.png', isJet: false },
    { id: 3, name: '轮换机型', role: '每轮换一架', banner: 'assets/project/Deck09.png', isJet: true }
  ];

  const DOGFIGHT_DEFAULTS = {
    styles: ['巡航', '机动', '专家'],
    aiJetStores: ['70 mm 火箭弹', '雷达导弹', '空空导弹'],
    aiJetStoresShort: ['70 mm', '雷达', '空空'],
  };

  const AA_CONFIG = {
    vehicle: 'LAV-AA',
    vehicleRole: '防空车',
    thumb: 'assets/project/Deck15.png',
    oppBanner: 'assets/project/Deck14.png',
    weapons: ['20 mm', '30 mm'],
    stores: ['防空导弹', '雷达导弹'],
    patterns: ['直线进近', 'M 字进近', '挂远打击练习'],
    assist: ['关闭', '德穆兰', '德穆兰 Pro', '接管'],
    assistDesc: {
      '关闭': '不提供辅助。',
      '德穆兰': '德穆兰：估算画面，帮你看提前量。',
      '德穆兰 Pro': '德穆兰 Pro：使用训练器 AI 路线。',
      '接管': '接管：替你选位、开车和交战。局内随时可交回。'
    }
  };

  const CHALLENGES = [
    {
      id: 'stingers', courseId: 5, name: '全都是毒刺', banner: 'assets/project/Deck04.png',
      hasDifficulty: false,
      rule: '满地都是毒刺防空兵，练极限扭弹与热诱节奏。支持本体或已装航天基地。',
      allowedMapIds: ['FrostBay', 'SpaceCenter']
    },
    {
      id: 'rings', courseId: 6, name: '潮汐穿环', banner: 'assets/project/Deck05.png',
      hasDifficulty: true, difficulties: ['轻松', '标准', '困难'],
      rule: '贴海穿过一连串浮标环，控速和压坡度别掉海里。',
      allowedMapIds: ['FrostBay']
    },
    {
      id: 'aaScenic', courseId: 7, name: 'AA 级景区', banner: 'assets/project/Deck06.png',
      hasDifficulty: true, difficulties: ['轻松', '标准', '困难'],
      rule: '防空车只打 30 mm 机炮，不发导弹，专练规避弹幕。',
      badge: '只打 30 mm 机炮',
      allowedMapIds: ['FrostBay']
    }
  ];

  const D=window.AIRSHIFT_DATA={
    AIRCRAFT,OPPONENTS,AA_CONFIG,DOGFIGHT_DEFAULTS,CHALLENGES,COURSE_IDS,
    RESPAWN_TEXT:{'-2':'按地图','-1':'不重生','0':'秒重生'},
    THREAT_ITEMS:['毒刺','镭射 AT4','防空双发','标枪','AA 雷达','直射 AT4','步兵线控','机载雷达','空空导弹','单独镭射','AA 30 mm 机炮','地载哈气'].map((label,id)=>({id,label}))
  };
  const {h,ic,keycap}=window.AirshiftDOM;
  const seq=['custom','dogfight','lesson','challenge','special'];
  const special=['ground','pick','aa'];
  const st={page:'hangar',overlay:null,challengeSub:'stingers',specialSub:'ground',focus:'',job:null,editing:null,
    custom:{},lesson:{},dogfight:{},special:{},challenge:{},aa:{},market:null,legal:null,files:[],waiting:false};
  const render=()=>window.renderAirshift?.();
  const btn=(id,label,run,cls='',props={})=>h('button',{id:id||null,className:'btn kb-focus '+cls,onClick:run,...props},label);
  const buttonBack=()=>btn('return-hangar',[keycap('Esc'),'机库'],back,'sm');
  const wordmark=()=>h('img',{className:'wordmark-img',src:'assets/wordmark.svg',alt:'AIRSHIFT 掠空'});
  const head=(label,sub,opp=false)=>h('div',{className:'sec-head'},h('div',{className:'sec-title'+(opp?' opp':'')},label),
    sub?h('span',{className:'sec-hint'},sub):null);
  const seg=(id,options,choice,run,opp=false)=>h('div',{className:'seg'+(opp?' opp':'')},
    options.map((name,i)=>h('button',{id:id+'-'+i,className:'kb-focus'+(i===choice?' on':''),
      'aria-pressed':String(i===choice),onClick:()=>run(i)},name)));
  function overlay(id,opts={}){
    if(id&&!st.overlay)st.opener=document.activeElement?.id;
    st.overlay=id;st.payload=opts;render();
  }
  function close(){
    if(!st.overlay)return;
    st.focus=st.opener||'';st.opener='';st.overlay=null;st.payload={};render();
  }
  function page(name){
    st.page=name;st.overlay=null;st.focus='';st.payload={};render();
  }
  function modal(title,body,buttons,tone='',kicker='AIRSHIFT   /   掠空'){
    return h('div',{className:'modal-backdrop'},
      h('section',{className:'modal-box '+tone,role:'dialog','aria-modal':'true','aria-label':title?.textContent??title},
        h('div',null,h('span',{className:'modal-kicker'},kicker),h('h2',{className:'modal-title'},title)),
        body,h('div',{className:'modal-foot'},buttons)));
  }
  let hide;
  function toast(message,type='info'){
    if(!message)return;
    clearTimeout(hide);document.getElementById('air-note')?.remove();
    const node=h('div',{id:'air-note',className:'top-banner '+type,role:'status'},
      ic(type==='error'||type==='warn'?'warn':type==='ok'?'check':'info','ic-18'),h('span',{className:'top-banner-text'},window.AirshiftDOM.literal(window.AirshiftDOM.copy(message,true))),
      btn('dismiss-note',ic('close','ic-18'),()=>node.remove(),'ghost sm',{'aria-label':'关闭'}));
    document.getElementById('app-viewport').append(node);
    hide=setTimeout(()=>node.remove(),type==='error'?6400:3400);
  }
  function acceptState(x){
    const ac=x.craft,df=DOGFIGHT_DEFAULTS,t=x.aa,aa=AA_CONFIG;
    D.HEALTH_VALUES=x.hpValues;D.RESPAWN_SECONDS=x.delays;D.THREAT_PRESETS=Object.fromEntries(x.presets.map((s,i)=>[s,i]));
    st.live=x;st.waiting=false;st.hangarTab=seq[Math.min(4,x.course<5?x.course-2:x.course<8?3:4)];
    if(x.course>=8)st.specialSub=special[x.course-8];
    else if(x.course>=5)st.challengeSub=CHALLENGES[x.course-5].id;
    st.dogfight={player:ac,opponent:x.opponent,primaryByAircraft:x.primary,secondaryByAircraft:x.secondary,
      style:df.styles[x.style],aiJetStore:x.store,enemyFire:x.firing,durationSeconds:x.duration};
    st.aa={gun:aa.weapons[t.gun],store:aa.stores[t.store],pattern:aa.patterns[t.pattern],assist:aa.assist[t.sight],
      hpSelf:t.self,hpOpp:t.opp,gunAutoTip:t.pattern===2?(t.gun===1?'30 mm 能打到挂远的武直。':'20 mm 射程有限，等对面靠近再打。'):''};
    st.custom={aircraft:ac,mapId:x.map,threats:x.threats,preset:x.presets[x.preset]||'自选',hpSelf:x.hp,respawn:x.delay};
    st.lesson={aircraft:ac,selectedIdx:x.lesson};
    st.challenge={aircraft:ac,stingerMapId:x.swarm?2:0};
    st.special={groundAircraft:ac,pickAircraft:ac,groundHpSelf:x.hp,groundRespawn:x.delay,pickMapId:x.drop?1:0};
    st.lastSession=x.last;
    if(x.lessonNotice)st.overlay='lessonNotice';
    else if(st.overlay==='lessonNotice')st.overlay=null;
  }
  function packet(p){
    let redraw=false;
    if(p.language)window.AirshiftDOM.language(p.language,(st.editing||st.live)?.catChinese);
    if(p.exitDraft&&st.editing){
      st.capture=null;overlay('leaveSettings',{quit:true});return;
    }
    if(p.enter){st.capture=null;st.page='hangar';st.overlay=null;st.editing=null;st.waiting=false;st.job=null;st.files=[];st.launching=null;}
    if(p.busyMap){st.waiting=true;redraw=true;}
    if(p.state){acceptState(p.state);redraw=true;}
    if(p.closed){st.editing=null;st.page='hangar';st.overlay=null;st.capture=null;}
    if(p.editor){st.editing=p.editor;st.page='settings';redraw=true;}
    if(p.editor||p.state||p.closed){
      const cat=(st.editing||st.live)?.catChinese;
      if(document.documentElement.dataset.copy!==(cat?'zh-Cat':'zh-CN'))document.getElementById('air-note')?.remove();
      window.AirshiftDOM.language(null,cat);
    }
    if(p.legal){st.legal=p.legal;st.accepted=p.accepted;}
    if(p.files){st.files=p.files;window.Market.open('installed',true);return;}
    if(p.flight){st.launching=null;st.overlay=null;return;}
    if(p.finished||p.market){st.job=null;redraw=true;}
    if(p.market){st.market=p.market;window.Market.received(p);}
    if(p.job){
      st.job=p.job;
      if(!window.Market.updateProgress())redraw=true;
    }
    if(redraw)render();
    if(p.error)toast(p.error,'error');
    else if(p.state?.toast)toast(p.state.toast,'warn');
    else if(p.message)toast(p.message,p.market?.warning?'warn':'ok');
    if(p.afterSheet&&st.page==='workshop'&&!st.job&&!st.overlay)window.Market.list();
  }
  async function send(action,fields={}){
    try{
      const json=await window.webkit.messageHandlers.airshift.postMessage(JSON.stringify({action,...fields}));
      const result=JSON.parse(json);packet(result);return result;
    }catch(error){
      st.waiting=false;
      if(st.overlay==='launchTransition'){st.overlay=null;st.launching=null;render();}
      toast(error.message||String(error),'error');return null;
    }
  }
  const pick=(field,value)=>send('pick',{field,value});
  const duration=()=>st.live.duration?st.live.duration/60+' 分钟':'不限时';
  function changeCourse(course){
    if(st.job||st.waiting)return;
    st.overlay=null;
    return pick('course',course);
  }
  function tab(name){
    const i=seq.indexOf(name);
    if(i<0)return;
    return changeCourse(i===3?CHALLENGES.find(c=>c.id===st.challengeSub).courseId:i===4?8+special.indexOf(st.specialSub):2+i);
  }
  function step(field,values,current,delta){
    const index=values.indexOf(current)+delta;
    if(values[index]!==undefined)return pick(field,values[index]);
  }
  let launchTimer;
  function launch(demo=false){
    if(st.waiting||st.job||st.page!=='hangar'||st.launching||st.live.lessonNotice)return;
    st.launching={phase:'sweep'};overlay('launchTransition');
    launchTimer=setTimeout(async()=>{
      st.launching=null;st.overlay=null;
      const result=await send('launch',{demo});
      if(!result?.flight)render();
    },matchMedia('(prefers-reduced-motion: reduce)').matches?50:440);
  }
  function back(){
    if(st.job||st.waiting)return;
    if(st.launching){clearTimeout(launchTimer);st.launching=null;close();return;}
    if(st.overlay==='lessonNotice')return send('lesson',{continue:false});
    if(st.page==='workshop')return window.Market.back();
    if(st.page==='settings')return window.Controls.back();
    if(st.overlay)return close();
    if(st.page!=='hangar')return page('hangar');
    overlay('quitConfirm');
  }
  function dispatch(a){
    const x=st.live;
    switch(a.type){
      case 'SET_HANGAR_TAB':return tab(a.tab);
      case 'SET_SPECIAL_SUB':return changeCourse(8+special.indexOf(a.sub));
      case 'SET_CHALLENGE_SUB':return changeCourse(CHALLENGES.find(c=>c.id===a.sub).courseId);
      case 'DF_SET_PLAYER':case 'CUSTOM_SET_AIRCRAFT':case 'LESSON_SET_AIRCRAFT':case 'CHAL_SET_AIRCRAFT':return pick('craft',a.id);
      case 'DF_SET_OPPONENT':st.overlay=null;return pick('opp',a.id);
      case 'DF_SET_STYLE':return pick('style',DOGFIGHT_DEFAULTS.styles.indexOf(a.style));
      case 'DF_SET_AI_STORE':return pick('store',a.idx);
      case 'DF_SET_PRIMARY':return pick('main',a.idx);
      case 'DF_SET_SECONDARY':return pick('alt',a.idx);
      case 'DF_TOGGLE_FIRE':return pick('fire',1);
      case 'LAUNCH':return launch(!!a.demo);
      case 'OPEN_OVERLAY':return overlay(a.overlay);
      case 'CLOSE_OVERLAY':return close();
      case 'OPEN_WORKSHOP':return window.Market.open(a.tab);
      case 'OPEN_PAGE':
        if(a.page==='debrief')return send('observe');
        if(a.page==='settings')return window.Controls.open(0);
        return page(a.page);
      case 'OPEN_CONTROLS':return window.Controls.open(4);
      case 'AA_SET_GUN':return pick('gun',AA_CONFIG.weapons.indexOf(a.gun));
      case 'AA_SET_STORE':return pick('missile',AA_CONFIG.stores.indexOf(a.store));
      case 'AA_SET_ASSIST':return pick('sight',AA_CONFIG.assist.indexOf(a.assist));
      case 'AA_SET_PATTERN':return pick('pattern',AA_CONFIG.patterns.indexOf(a.pattern));
      case 'AA_STEP_HP':return step(a.who==='self'?'aaHP':'heliHP',x.hpValues,x.aa[a.who],a.delta);
      case 'CUSTOM_SET_MAP':return pick('map',a.mapId);
      case 'CUSTOM_SET_PRESET':return pick('preset',x.presets.indexOf(a.preset));
      case 'CUSTOM_TOGGLE_THREAT':return pick('threat',a.id);
      case 'CUSTOM_STEP_HP':return step('hp',x.hpValues,x.hp,a.delta);
      case 'CUSTOM_STEP_RESPAWN':return step('respawn',x.delays,x.delay,a.delta);
      case 'LESSON_SELECT':return pick('lesson',a.idx);
      default:toast('当前选项不可用','warn');
    }
  }
  const getMapName=id=>id===st.live.map?st.live.mapName:st.live.maps.find(m=>m.id===id)?.name||'霜湾群岛';
  window.AirshiftStore={dispatch,getMapName,getInstalledMapsForCourse:()=>st.live.maps,getActiveKeyBinding:()=>st.live.modeKey};
  window.AS={st,h,ic,keycap,btn,buttonBack,wordmark,head,seg,overlay,close,modal,page,toast,send,pick,duration,changeCourse,tab,
    step,launch,back,dispatch,render,D,seq,special,getMapName};
  window.receiveAirshift=packet;
})();
