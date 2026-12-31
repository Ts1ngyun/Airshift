// Airshift | MIT. Host owns the only editable draft. No browser storage.
(()=>{
  'use strict';
  const {st,h,ic,btn,buttonBack,keycap,head,seg,overlay,close,modal,send,toast,render,D}=window.AS;
  const {literal,copy}=window.AirshiftDOM;
  const localTabs=[2,3,4,7],labels=['灵敏度','键位','机能'],topic=[7,4,2];
  const counts=[60,120,360];
  const keys={
    Space:32,Backspace:8,CapsLock:20,ArrowLeft:37,ArrowUp:38,ArrowRight:39,ArrowDown:40,
    ShiftLeft:160,ShiftRight:161,ControlLeft:162,ControlRight:163,AltLeft:164,AltRight:165,
    NumpadMultiply:106,NumpadAdd:107,NumpadSubtract:109,NumpadDecimal:110,NumpadDivide:111,
    Semicolon:186,Equal:187,NumpadEqual:187,Comma:188,Minus:189,Period:190,Slash:191,Backquote:192,
    BracketLeft:219,Backslash:220,BracketRight:221,Quote:222
  };
  let sample,ground,commit=false;
  const opts=(cmd,tab,data={})=>({cmd,tab,...(localTabs.includes(tab)?{ground}:{}),
    ...(tab===7?{...sample,axis:ground?0:sample.axis,alternate:!ground&&sample.alternate}:{}),...data});
  const edit=(cmd,data={},tab=st.editing.tab)=>send('editor',opts(cmd,tab,data));
  function open(tab=4){
    if(st.editing)return;
    sample={axis:0,counts:120,alternate:false};
    ground=st.live.course===10;
    return edit('begin',{},tab);
  }
  function go(tab,scope=ground){
    ground=scope;
    return edit('view',{},tab);
  }
  async function finish(save){
    if(commit)return;
    commit=true;
    const quit=st.overlay==='leaveSettings'&&st.payload?.quit;
    const r=await send('editor',{cmd:save?'save':'close'});
    commit=false;
    if(r?.closed&&quit)return send("quit");
    if(save&&r?.closed)toast('设置已保存到本机','ok');
  }
  function back(){
    if(st.overlay){st.capture=null;return close();}
    if(st.editing.dirty)return overlay('leaveSettings');
    return finish(false);
  }
  function codeOf(e){
    if(e.type==='pointerdown')return [1,4,2,5,6][e.button];
    if(/^Key[A-Z]$|^Digit[0-9]$/.test(e.code))return e.code.charCodeAt(e.code.length-1);
    if(/^Numpad[0-9]$/.test(e.code))return Number(e.code.at(-1))+96;
    return keys[e.code];
  }
  function record(row,slot){
    st.capture={row,slot};
    overlay('awaitKey');
  }
  function capture(e){
    const cap=st.capture;
    if(!cap||e.target.closest?.('[data-skip-capture]')&&e.type==='pointerdown')return;
    e.preventDefault();e.stopImmediatePropagation();
    if(e.repeat)return;
    if(e.key==='Escape')return back();
    if(e.type==='pointerdown'){
      // A following DOM click must not confirm a new dialog or hit the row below.
      const swallow=x=>{x.stopImmediatePropagation();x.preventDefault();clear();};
      const clear=()=>{window.removeEventListener('click',swallow,true);window.removeEventListener('pointerdown',clear,true);};
      window.addEventListener('click',swallow,true);window.addEventListener('pointerdown',clear,true);
      setTimeout(clear,800);
    }
    const {row,slot}=cap;
    const key=e.key==='Delete'?0:codeOf(e);
    if(key===undefined||(!key&&!slot))return toast(!slot&&key===0?'主键不能留空。':'此键已保留，请换一个键。','warn');
    const rows=st.editing.keys,current=rows[row].vk[slot];
    if(key===current)return back();
    st.capture=null;
    const hit=key?rows.findIndex(a=>a.vk.includes(key)):-1;
    if(hit>=0)return overlay('keyConflict',{key,row,slot,hit,other:rows[hit].vk.indexOf(key)});
    return commitKey({row,slot,key});
  }
  async function commitKey({row,slot,key}){
    const r=await edit('key',{row,slot,key});
    st.capture=null;
    if(st.overlay==='awaitKey'||r?.editor)close();
  }
  function plan(kind,slot,op){
    ground=st.editing.gunner;
    overlay('plan',{kind,slot,op});
  }
  async function commitPlan(data){
    if(commit)return;
    commit=true;
    const r=await edit('plan',{...data,confirm:true},topic[data.kind]);
    commit=false;
    if(r?.editor){
      close();
      toast('方案已更新，点击「应用并返回」保存到本机。','ok');
    }
  }
  function apply(kind,slot){
    ground=st.editing.gunner;
    const scheme=st.editing.schemes[kind],v=scheme.slots[slot];
    if(!v.used)return plan(kind,slot,'store');
    if(scheme.active===slot)return go(topic[kind]);
    if(scheme.active<0)return plan(kind,slot,'apply');
    return edit('plan',{kind,slot,op:'apply'},topic[kind]);
  }
  function planBlock(p,kind){
    const scheme=p.schemes[kind];
    return h('div',{className:'plan-block'},
      h('div',{className:'barline'},h('button',{className:'plan-type kb-focus',id:'scheme-'+kind,
        onClick:()=>go(topic[kind])},labels[kind]+'方案',ic('chev-r','ic-18')),
        h('span',{className:'sec-hint'},scheme.active<0?'自定义 · 未存入槽位':'4 个槽位')),
      scheme.slots.map((v,i)=>h('div',{className:'slot-row'+(scheme.active===i?' on':'')},
        h('button',{id:'plan-'+kind+'-'+i,className:'plan-select kb-focus',onClick:()=>apply(kind,i),
          title:v.used?'套用 '+v.name:'存入当前'+labels[kind]},
          h('span',{className:'mono'},'0'+(i+1)),h('span',{className:v.used?'slot-name':'slot-name empty'},
            v.used?literal(v.name):'存入当前'+labels[kind]),scheme.active===i?ic('check','ic-18'):null),
        v.used?btn('manage-'+kind+'-'+i,ic('gear','ic-18'),()=>plan(kind,i,'manage'),'ghost sm',
          {'aria-label':'管理 '+v.name,title:'管理 '+v.name}):null)));
  }
  function plans(p){
    return h('aside',{className:'ws-col scheme-rail'},
      h('div',{className:'scope-heading'},ic(p.gunner?'heading':'eye','ic-18'),p.gunner?'防空车方案':'飞行方案'),
      planBlock(p,1),planBlock(p,0),p.gunner?null:planBlock(p,2),
      h('p',{className:'deck-hint'},p.gunner?'防空车和飞机分开保存。车内和车外共用炮塔键位。':
        '每份飞行方案可记录四种机型。调整后选一个空位，或点齿轮覆盖已有方案。'));
  }
  function bindings(p){
    return [
      h('div',{className:'keys-top'},h('span',null,'选择按键开始录入。Esc 取消，Delete 清空副键。'),
        h('span',null,'主键'),h('span',null,'副键'),h('span',null)),
      p.keys.map((r,i)=>h('div',{className:'bind-row'+(st.overlay==='keyConflict'&&[st.payload.hit,st.payload.row].includes(i)?' conflict':'')},
        h('div',{className:'bind-label'},r.label),
        r.keys.map((k,j)=>h('button',{id:'bind-'+i+'-'+j,className:'bind-key-btn kb-focus'+(r.vk[j]?'':' empty'),
          onClick:()=>record(i,j),'aria-label':r.label+(j?' 副键 ':' 主键 ')+k},r.vk[j]?k:'＋')),
        btn('clear-'+i,ic('close','ic-18'),()=>commitKey({row:i,slot:1,key:0}),'ghost sm',
          {disabled:!r.vk[1],'aria-label':'清空'+r.label+'的副键'})))
    ];
  }
  function rowView(r,i){
    if(['机能方案','灵敏度方案','键位方案'].includes(r.name))return null;
    if(r.name==='界面语言')return h('div',{className:'setting-row language-preview'},
      h('div',{className:'setting-copy'},r.name+'  /  '+r.value,h('p',null,r.help)),
      h('div',{className:'language-sample'},h('span',null,'示例 · AA 级景区'),
        h('span',{id:'language-sample'},'两辆 AA 只打 30 mm 机炮，全程无导弹。')));
    const name='setting-'+i;
    const adj=d=>edit('adjust',{row:i,step:d});
    const rail=r.level>=0&&!r.fixed;
    return h('div',{className:'setting-row'+(r.fixed?' fixed':'')},
      h('div',{className:'setting-copy'},h('div',null,r.name),
        h('p',null,literal(copy(r.help,true).replace('见上方试算','见响应试算').replace('前往方案页另存','在左侧另存').replace('去方案页另存','在左侧另存')))),
      rail?h('input',{type:'range',min:0,max:1000,id:name+'-range',value:Math.round(r.level*1000),
        'aria-label':r.name,'aria-valuetext':r.value,onChange:e=>edit('level',{row:i,value:+e.target.value/1000})}):null,
      h('div',{className:'setting-ctrl'+(rail?' rail':'')},
        !r.fixed?btn(name+'-down',ic('chev-l','ic-18'),()=>adj(-1),'ghost sm',{'aria-label':'上一项 '+r.name}):null,
        h('span',{className:'setting-value'},literal(r.value)),
        !r.fixed?btn(name+'-up',ic('chev-r','ic-18'),()=>adj(1),'ghost sm',{'aria-label':'下一项 '+r.name}):null));
  }
  const colors=['#3DDBB0','#79B6E8','#F2B544','#EE93BF'];
  function graph(m){
    const svg=(tag,attrs,children=[])=>{
      const el=document.createElementNS('http://www.w3.org/2000/svg',tag);
      for(const [k,v] of Object.entries(attrs))el.setAttribute(k,v);
      el.append(...children);
      return el;
    };
    const max=Math.max(1,Math.ceil(Math.max(...m.map(c=>c.peak))/5)*5);
    const heads=m.map(c=>c.name).join('、');
    return svg('svg',{class:'response-graph',viewBox:'0 0 420 155',role:'img','aria-label':heads+'的角速度变化'},[
      svg('rect',{x:0,y:0,width:240,height:124,fill:'#183032'}),
      ...[0,31,62,93,124].map(y=>svg('path',{d:'M0 '+y+'H420',stroke:'#384654'})),
      svg('path',{d:'M240 0 V124',stroke:'#8995a1','stroke-dasharray':'4 4'}),
      ...m.map((c,j)=>svg('polyline',{points:c.speed.map((v,i)=>((i+1)*5)+','+(124-122*Math.abs(v)/max)).join(' '),
        fill:'none',stroke:colors[j],'stroke-width':2,'stroke-linejoin':'round','stroke-dasharray':['','9 3','6 4','2 5'][j]})),
      ...[[0,'0'],[238,'松开 0.4 s'],[418,'0.7 s']].map(([x,t],i)=>svg('text',{x,y:146,fill:'#b9c6ce','font-size':14,
        'text-anchor':['start','middle','end'][i]},[t]))
    ]);
  }
  function meter(p){
    const air=!p.gunner,m=p.meter;
    const update=changes=>{Object.assign(sample,changes);return go(7);};
    const modes=p.craft===0?['巡航','悬停']:p.craft===3?['旋翼','巡航']:null;
    const showCounts=!air||sample.axis<2;
    return h('aside',{className:'meter settings-scroll'},
      head('响应试算',air?D.AIRCRAFT[p.craft].name:'LAV-AA'),
      air?seg('test-axis',['鼠标 Y','鼠标 X','俯仰键','偏航键','横滚键'],sample.axis,axis=>update({axis})):null,
      h('div',{className:'axis-switch'},showCounts?seg('test-count',counts.map(String),counts.indexOf(sample.counts),i=>update({counts:counts[i]})):null,
        air&&modes?seg('test-mode',modes,+sample.alternate,i=>update({alternate:!!i})):null),
      h('div',{className:'barline'},h('span',null,'角速度大小  °/s'),showCounts?sample.counts+' 计数':'按住 0.4 秒'),
      graph(m),
      h('div',{className:'meter-legend'},...['视角 / 武器','峰值 °/s','输入 °','松开后 °'].map(t=>h('span',null,t)),
        m.map((c,i)=>[h('span',{style:{color:colors[i]}},c.name),...[c.peak,c.turn,c.tail].map(n=>h('strong',null,n.toFixed(2)))])),
      h('p',{className:'deck-hint'},air?'从平稳姿态输入 0.4 秒，再松开 0.3 秒。每次调整都会用本机飞行模型重新试算。':
        '按手动炮塔水平转向的稳定倍率估算，不含转动车身、射界边缘和开镜过程。'));
  }
  function optionRows(p){
    if(p.tab===4)return bindings(p);
    const rows=p.rows.map(rowView);
    // Keep the underlying native row numbers intact for every slider.
    const lang=p.rows.findIndex(r=>r.name==='界面语言');
    if(lang>0)rows.unshift(...rows.splice(lang,1));
    return rows;
  }
  function center(p){
    const name=p.gunner?'LAV-AA':D.AIRCRAFT[p.craft].name;
    const hint=p.tab===4?p.schemes[1].current:p.tab===7?p.schemes[0].current:p.tab===2&&!p.gunner?p.schemes[2].current:'';
    return h('div',{className:'control-main'},
      h('div',{className:'control-head'},head(name+'  /  '+p.tabs[p.tab],hint?literal(hint):null),
        localTabs.includes(p.tab)?seg('scope',['飞机','防空车'],+p.gunner,i=>go(p.tab,!!i)):null),
      h('div',{className:'controls-inner'+(p.tab===7?' with-meter':'')},
        h('div',{className:'settings-scroll option-rows'},optionRows(p)),
        p.tab===7?meter(p):null));
  }
  function view(){
    const p=st.editing;
    if(!localTabs.includes(p.tab))ground=p.gunner;
    return h('section',{className:'work-page editor-page'},
      h('header',{className:'topbar'},h('div',{className:'shell-inner topbar-flex'},
        buttonBack(),h('strong',{className:'work-title'},'操控与设置'),
        h('nav',{className:'nav-tabs'},[4,7,2,3,0,1,5,6].map(i=>h('button',{id:'edit-tab-'+i,
          className:'nav-tab kb-focus'+(i===p.tab?' on':''),onClick:()=>go(i),
          'aria-pressed':String(i===p.tab)},p.tabs[i]))),
        h('div',{className:'topbar-right'},
          p.languageMenu?h('div',{className:'language-control',role:'group','aria-label':'界面语言'},
            h('span',null,'界面语言'),seg('language',['简体中文','极其猫中文'],+p.catChinese,
              i=>{if(!!i!==p.catChinese)return edit('language',{cat:!!i});})):null,
          p.dirty?h('span',{className:'chip warn'},'尚未保存'):null,
          btn('settings-save',[ic('check','ic-18'),'应用并返回'],()=>finish(true),'pri sm')))),
      h('div',{className:'shell-inner work-body'},h('div',{className:'ctrl-grid'},plans(p),center(p))));
  }
  const hint=text=>h('div',{className:'deck-hint'},text);
  const cancel=()=>btn('edit-cancel','取消',back);
  function planDialog(){
    const {op,slot,kind}=st.payload;
    const item=st.editing.schemes[kind].slots[slot],title=labels[kind]+'方案';
    const caption=title+'  /  0'+(slot+1);
    const run=op=>commitPlan({kind,slot,op});
    const reset=item.factory?'恢复初始方案':'清空这个槽位';
    if(op==='manage')return modal(literal(item.name),[
      btn('plan-apply','套用方案',()=>plan(kind,slot,'apply')),
      btn('plan-store','用当前'+labels[kind]+'覆盖',()=>plan(kind,slot,'store')),
      btn('plan-rename','重命名',()=>plan(kind,slot,'rename')),
      btn('plan-reset',reset,()=>plan(kind,slot,'reset'),'dng')],[cancel()],'sm',caption);
    if(op==='reset')return modal(reset+'？',hint('将替换「'+item.name+'」的存档，当前使用的设置保持不变。'),
      [cancel(),btn('plan-ok','确认',()=>run(op),'dng')],'sm warn',caption);
    if(op==='apply')return modal('套用「'+item.name+'」？',hint('当前'+labels[kind]+'会被替换。想留下刚才的调整，请先存到空位。'),
      [cancel(),btn('plan-ok','套用',()=>run(op),'pri')],'sm',caption);
    const field=h('input',{id:'plan-name',type:'text',value:item.name||'',placeholder:'输入 1–12 个字符',maxlength:24,autocomplete:'off'});
    const submit=()=>commitPlan({op,slot,kind,name:field.value.trim()});
    field.addEventListener('keydown',e=>{if(e.key==='Enter'&&!e.isComposing){e.preventDefault();submit();}});
    return modal(op==='rename'?'重命名':item.used?'覆盖「'+item.name+'」？':'保存当前'+labels[kind],
      [h('label',{className:'form-field'},'方案名称',field),
       hint('名称最多 12 个字符，同类方案不能重名。')],[cancel(),btn('plan-ok',op==='rename'?'确定':item.used?'确认覆盖':'存入',submit,'pri')],'sm',caption);
  }
  function dialog(){
    const p=st.editing;
    if(st.overlay==='plan')return planDialog();
    const quit=!!st.payload?.quit;
    if(st.overlay==='leaveSettings')return modal(quit?'退出前保存设置？':'保存这次调整？',hint('未保存的改键、参数和方案会一起丢失。'),
      [btn('settings-stay','继续编辑',close),btn('settings-discard',quit?'放弃并退出':'放弃修改',()=>finish(false),'dng'),
       btn('settings-apply',quit?'保存并退出':'保存并返回',()=>finish(true),'pri')],'warn sm');
    if(st.overlay==='awaitKey'){
      const {row,slot}=st.capture;
      return modal('请按键或点击鼠标',hint('按 Esc 取消录入。'+(slot?'按 Delete 清空副键。':'')),
        [btn('capture-cancel','取消录入',back,'',{'data-skip-capture':'1'})],'sm',p.keys[row].label+'  /  '+(slot?'副键':'主键'));
    }
    if(st.overlay==='keyConflict'){
      const {row,slot,hit,other}=st.payload;
      const a=p.keys[row],b=p.keys[hit],empty=!a.vk[slot]&&!other;
      return modal('「'+b.keys[other]+'」已用于'+b.label,
        hint(empty?'不能清空原动作的主键。请先给「'+b.label+'」换一个主键。':
          '「'+a.label+'」将改用 '+b.keys[other]+'，「'+b.label+'」'+(a.vk[slot]?'将改用 '+a.keys[slot]:'的副键将清空')+'。'),
        [cancel(),empty?null:btn('swap-keys','交换按键',()=>commitKey(st.payload),'pri')],'warn sm','键位冲突');
    }
  }
  window.Controls={open,back,view,modal:dialog,capture};
})();
