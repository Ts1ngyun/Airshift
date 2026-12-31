// Airshift | All lists, transfer results, sizes and digests are supplied by the
// native data service. Text from works is never parsed as markup.
(()=>{
  'use strict';
  const {st,h,ic,keycap,btn,buttonBack,wordmark,head,seg,overlay,close,modal,page,toast,send,render}=window.AS;
  const {literal,copy}=window.AirshiftDOM;
  const tabs={maps:'地图',liveries:'涂装',installed:'已安装',myWorks:'我的作品'};
  const modes={custom:'自定义训练',delivery:'摘车',stinger:'全都是毒刺',livery:'涂装'};
  const types={map:'地图',preset:'预设地图',paint:'涂装'};
  const get=id=>document.getElementById(id);
  let tab='maps',selected='',query='',mode='',status='',sort=0,next='',task='',submit=null,submission=null;
  let canUpload=false,repo='',sent=null;
  const request=(op,options={})=>{task=op;return send('workshop',{op,...options});};
  const list=()=>request('list');
  const icon=(n)=>'assets/project/Deck'+String(n).padStart(2,'0')+'.png';
  const photo=item=>item.id==='iceland'||item.base==='攀升'?'assets/Iceland.png':
    item.id==='spacecenter'||item.base==='航天基地'?'assets/SpaceCenter.png':
    item.index>=0?icon(item.index<4?item.index:item.index+11):'';
  const cover=(item,cls)=>photo(item)?h('img',{className:cls,src:photo(item),alt:item.title}):
    h('div',{className:cls+' work-empty-art'},ic(item.type==='paint'?'brush':'map','ic-48'));
  const fmt=n=>Number.isFinite(n)?n>=1073741824?(n/1073741824).toFixed(2)+' GiB':n>=1048576?(n/1048576).toFixed(1)+' MiB':Math.ceil(n/1024)+' KiB':'—';
  const pill=(v,cls='')=>h('span',{className:'chip '+cls},v);
  const link=(name,run,id)=>btn(id,[ic('ext','ic-18'),name],run,'link sm');
  const report=()=>send('contact');
  const rights=(item,install=false)=>h('div',{className:'rights-box'},
    h('div',{className:'rights-box-title'},'使用条件与免责声明'),
    item.type==='preset'||item.base?st.legal.presets:st.legal.install,
    h('div',null,st.legal.notice),
    install?null:h('div',{className:'rights-links'},link('举报或请求下架',report,'ws-report'),
      btn('ws-notice','工坊须知',()=>overlay('wsRules'),'link sm')));
  const relTime=version=>version&&version!=='0.0.0'?'v'+version:'本地文件';
  const byline=item=>item.author&&item.author!=='local'?'@'+item.author:'本机';
  function versionGt(a,b){
    if(!a||!b)return false;
    const v=a.split('.'),w=b.split('.');
    for(let i=0;i<3;i++)if(+v[i]!==+w[i])return +v[i]>+w[i];
    return false;
  }
  function itemList(){
    const m=st.market;
    if(!m)return [];
    const rows=tab==='myWorks'?m.mine:tab==='installed'?m.local:m.items.filter(x=>(x.type==='paint')===(tab==='liveries'));
    const q=query.trim().toLowerCase();
    const results=rows.map(entry=>{
      const local=m.local.find(k=>k.id===entry.id);
      const online=m.items.find(k=>k.id===entry.id);
      const upgrade=!!(local&&online&&versionGt(online.version,local.version));
      return {...online,...entry,local,online,status:upgrade?'update':local?'installed':'get',
        modes:entry.modes||online?.modes||[entry.type==='paint'?'livery':'custom']};
    }).filter(item=>(!mode||item.modes.includes(mode))&&(!status||item.status===status)&&
      (!q||[item.title,item.id,item.author,item.vehicle,item.vehicleName].join(' ').toLowerCase().includes(q)));
    if(sort===1)results.sort((a,b)=>a.title.localeCompare(b.title,'zh-CN'));
    return results;
  }
  function setTab(value,choice=''){
    tab=value;query=mode=status='';selected=choice;submit=null;submission=null;st.overlay=null;
  }
  function select(value){setTab(value);render();}
  async function open(value='maps',after=false,choice=''){
    if(st.job||st.editing||st.live.lessonNotice)return;
    setTab(value,choice);next=after;
    const result=await send('terms');
    if(!result)return;
    st.page='workshop';
    if(!st.accepted){overlay('wsTerms');return;}
    render();await list();
  }
  function received(p){
    if(p.selected){
      if(task==='import')setTab('installed',p.selected);
      else selected=p.selected;
    }
    if(task==='remove')selected='';
    if(p.submission){
      submission=p.submission;submit=null;canUpload=p.canUpload===true;repo='';sent=null;
    }
    if(p.sent)sent=p.sent;
    if(next){
      const after=next;next='';
      if(after==='pick')request('pick');
      else if(after===true&&st.files.length)overlay('wsImport');
    }
  }
  function back(){
    if(st.job)return;
    if(st.overlay==='wsTerms'){
      st.files=[];next='';send('clearFiles');page('hangar');return;
    }
    if(st.overlay==='wsImport'){st.files=[];send('clearFiles');}
    if(st.overlay)return close();
    if(submit){if(submit.step>1)submit.step--;else submit=null;render();return;}
    if(submission){submission=null;render();return;}
    page('hangar');
  }
  function key(e){
    if(e.key==='/'&&!submit){e.preventDefault();get('ws-search')?.focus();return;}
    if(e.key.toLowerCase()==='q'||e.key.toLowerCase()==='e'){
      const ids=Object.keys(tabs);select(ids[(ids.indexOf(tab)+(e.key.toLowerCase()==='q'?3:1))%4]);e.preventDefault();
    }
  }
  function header(){
    return h('header',{className:'topbar'},h('div',{className:'shell-inner topbar-flex'},
      btn('ws-back',[keycap('Esc'),'机库'],()=>{if(st.overlay)return back();submit=null;submission=null;page('hangar');},'sm'),
      wordmark(),h('span',{className:'work-title'},'创意工坊'),
      h('nav',{className:'nav-tabs','aria-label':'工坊分类'},Object.entries(tabs).map(([id,label])=>
        h('button',{id:'ws-tab-'+id,className:'nav-tab kb-focus'+(tab===id?' on':''),onClick:()=>select(id)},label))),
      h('div',{className:'topbar-right'},
        btn('ws-btn-import',[ic('import','ic-18'),'从文件导入'],()=>request('pick'),'sm'),
        btn('ws-sync',[ic('replay','ic-18'),'刷新目录'],()=>overlay('wsNetwork'),'sm'),
        st.market?.online?pill('GitHub · 已同步','ok fill'):pill('本地目录','info fill'))));
  }
  function flag(id,label,on,change){
    return h('button',{id,className:'chk-row kb-focus'+(on?' checked':''),'aria-pressed':String(on),onClick:change},
      h('span',{className:'chk-box'},on?ic('check','ic-18'):null),label);
  }
  function filters(){
    const m=st.market;
    return h('aside',{className:'ws-col filters'},head('筛选'),
      h('label',{className:'ws-search'},ic('search','ic-18'),h('input',{id:'ws-search',placeholder:'搜名称或作者   /',type:'text',maxLength:70,
       value:query,autocomplete:'off',spellcheck:'false',onInput:e=>{if(!e.isComposing){query=e.target.value;render();}},
       onCompositionend:e=>{query=e.target.value;render();}})),
      tab!=='liveries'?[h('div',{className:'ws-group-title'},'适用模式'),
        Object.entries(modes).filter(([key])=>key!=='livery'||tab==='installed').map(([key,name])=>
          flag('filter-'+key,name,mode===key,()=>{mode=mode===key?'':key;render();}))]:null,
      tab!=='installed'?[h('div',{className:'ws-group-title'},'状态'),
        Object.entries({get:'可安装',installed:'已安装',update:'有更新'}).map(([key,name])=>
          flag('filter-'+key,name,status===key,()=>{status=status===key?'':key;render();}))]:null,
      h('div',{className:'ws-group-title'},'排序'),seg('ws-sort',['目录顺序','名称'],sort,i=>{sort=i;render();}),
      btn('ws-clear-filter','重置筛选',()=>{query=status=mode='';sort=0;render();},'ghost sm'),
      h('div',{className:'work-disk'},h('span',null,'磁盘可用'),h('strong',{className:'num'},fmt(m.free))),
      btn('ws-check',[ic('shield','ic-18'),'校验已安装作品'],()=>request('verify'),'sm'),
      btn('ws-rules','声明与侵删渠道',()=>overlay('wsRules'),'ghost sm'));
  }
  function row(item,mine=false){
    const title=item.title+(item.vehicleName&&item.author==='local'?' · '+item.vehicleName:'');
    return h('button',{className:'ws-row kb-focus'+(selected===item.id?' on':''),id:'ws-row-'+item.id,title,
      onClick:()=>{selected=item.id;submit=null;submission=null;render();const detail=document.querySelector('.ws-detail');if(detail)detail.scrollTop=0;}},
      cover(item,'ws-row-thumb'),h('div',{className:'ws-row-main'},h('div',{className:'ws-row-name'},literal(title)),
        h('div',{className:'ws-row-meta'},mine?types[item.type]+' · '+fmt(item.bytes):byline(item)+' · '+relTime(item.version))),
      h('div',{className:'ws-row-right'},mine?ic('chev-r'):item.status==='update'?pill('有更新','warn'):
        item.local?pill(item.local.active?'使用中':'已安装','ok'):pill('可安装')));
  }
  function fact(k,v,cls=''){
    return h('div',{className:cls},h('div',{className:'fact-k'},k),h('div',{className:'fact-v'},v));
  }
  function taskModal(name,item){overlay(name,{item});}
  function detail(item){
    const local=item.local,remote=item.online;
    const label=item.type==='paint'?'涂装':'地图';
    const installable=remote&&(!local||item.status==='update');
    const ready=st.market.free>=remote?.needed;
    return h('article',{className:'ws-detail'},
      h('div',{className:'ws-detail-banner'},cover(item,''),h('div',{className:'ws-detail-title'},literal(item.title))),
      h('div',{className:'ws-detail-body'},
        h('div',{className:'line'},ic('user','ic-18'),byline(item),' · ',types[item.type]+'  '+relTime(item.version),item.local?.active?pill('已启用','ok'):null),
        h('div',{className:'work-actions'},
          installable?btn('ws-install',[ic('download'),local?'更新至 '+remote.version:'下载并安装'],()=>taskModal('wsDownload',remote),'pri lg',{disabled:!ready}):null,
          local?btn('ws-activate',[ic('check'),local.active?'重新启用':'启用'+label],()=>taskModal('wsActivate',item),'pri'):null,
          local&&local.active?btn('ws-hangar','返回机库',()=>page('hangar')):null,
          local?btn('ws-remove',ic('trash'),()=>taskModal('wsRemove',item),'dng',{title:'卸载'+label,'aria-label':'卸载'+label}):null),
        installable&&!ready?h('div',{className:'error-line'},'磁盘空间不足，安装前至少需要 '+fmt(remote.needed)):null,
        h('div',{className:'facts-grid'},
          fact('可用于',item.modes.map(k=>modes[k]).join('、')),
          fact(item.type==='paint'?'车型':'部署点',item.vehicleName||item.routes||'见作品文件'),
          remote?fact('下载大小',fmt(remote.bytes)):null,fact('安装占用',fmt(local?.bytes||remote?.size)),
          fact('许可',remote?.license||'请核实原作者许可'),fact('来源',remote?'GitHub 签名目录':'本地导入'),
          fact(remote?'下载文件 SHA-256':'内容 SHA-256',remote?.sha256||item.sha256,'hash-line mono selectable')),
        local&&item.type!=='paint'?btn('ws-plan',[ic('file'),'导出部署 JSON'],()=>taskModal('wsPlan',item),'sm'):null,
        rights(item)));
  }
  function empty(title,note,create){
    return h('section',{className:'empty-work'},ic(create==='paint'?'brush':create==='maplab'?'map':'cube','ic-48'),
      h('h2',null,title),h('p',null,note),
      create?btn('ws-create-empty',create==='paint'?'制作涂装':'制作地图',()=>send(create),'pri'):
       btn('ws-find-maps','浏览地图',()=>select('maps')),
      btn('ws-empty-import','导入本地文件',()=>request('pick'),'sm ghost'));
  }
  function browse(){
    const rows=itemList(),active=rows.find(i=>i.id===selected)||rows[0];
    selected=active?.id||'';
    const filtered=!!(mode||status||query);
    return h('div',{className:'ws-grid'},
      filters(),h('section',{className:'ws-col'},head(tabs[tab]+' · '+rows.length+' 项','目录 #'+st.market.revision),
        st.market.warning?h('div',{className:'rights-box'},st.market.warning):null,
        rows.length?rows.map(i=>row(i)):h('p',{className:'deck-hint'},filtered?'换个关键词，或者重置筛选。':tab==='liveries'?'当前目录还没有公开涂装。':'还没有安装作品。')),
      active?detail(active):filtered?empty('没有匹配的作品','试试其他模式或筛选条件。'):
        tab==='liveries'?empty('从自己的涂装开始','在编辑器里导入图片，调好位置，保存后到「我的作品」导出或准备投稿。','paint'):
          empty('装好之后，这里就能启用','从公开目录下载，或从本机导入地图和涂装。'));
  }
  function works(){
    const rows=st.market.mine,item=rows.find(k=>k.id===selected)||rows[0];
    selected=item?.id||'';
    const map=item?.type==='map';
    return h('div',{className:'works-grid'},
      h('aside',{className:'ws-col'},head('本机作品',rows.length+' 项'),
        h('div',{className:'work-actions'},btn('make-map',[ic('map'),'编辑地图'],()=>send('maplab'),'sm'),btn('make-paint',[ic('brush'),'编辑涂装'],()=>send('paint'),'sm')),
        h('p',{className:'deck-hint'},'在编辑器里保存后，作品会出现在这里。'),rows.map(x=>row(x,true))),
      submission?prepared():submit?submitFlow():!item?empty('还没有已保存的作品','从编辑器开始，选择地形后布置载具、步兵和路线。','maplab'):
      h('section',{className:'work-panel'},head(literal(item.title),types[item.type]),
        h('div',{className:'work-meta'},cover(item,'work-preview'),
          h('div',{className:'facts-grid'},fact('本机文件',fmt(item.bytes)),
            fact(map?'部署点':'适用载具',map?item.routes:item.vehicle),
            fact('导出格式',item.base?'部署 JSON':map?'.airmap / JSON':'.airpaint'),
            fact('来源',item.base?item.base+' · 个人部署':map?'本机保存':'本机保存 · 车型示意图'))),
        h('div',{className:'work-actions'},
          btn('work-edit',[ic(map?'map':'brush'),'继续编辑'],()=>send(map?'maplab':'paint')),
          !item.base?btn('work-export',[ic('download'),map?'导出地图':'导出涂装'],()=>taskModal('wsExport',item)):null,
          map?btn('work-plan',[ic('file'),'导出部署 JSON'],()=>taskModal('wsPlan',item)):null,
          !item.base?btn('work-submit',[ic('upload'),'准备投稿'],()=>begin(item),'pri'):null),
        h('p',{className:'deck-hint'},item.base?'预设地图仅导出你的部署设置，模型与贴图不会一同导出。':
          '本地导出和工坊投稿是两个步骤。投稿时要核对文件、声明权利并由你选择是否公开。'),
        rights(item)));
  }
  function begin(item){
    submit={item,step:1,fields:{title:item.title,author:'',slug:'',version:'1.0.0',license:'Airshift-NC-1.0'}};
    render();
  }
  function formField(name,title,hint,limit){
    return h('label',{className:'form-field'},h('span',null,title),
      h('input',{id:'entry-'+name,type:'text',maxLength:limit,value:submit.fields[name],placeholder:hint,autocomplete:'off',
       onInput:e=>submit.fields[name]=e.target.value}));
  }
  const declarations=[
    ['original','我拥有作品的发布权，或已取得相应授权。'],
    ['public','我了解公开作品可能被下载、保留和转交，违规作品会被下架。'],
    ['assets','作品不含原游戏提取的模型、贴图、音效、密钥或个人隐私。']
  ];
  function submitFlow(){
    const {item,fields:f,step}=submit;
    const nextStep=async()=>{
      if(step===1){
        if(!f.title.trim()||!f.slug||!f.author)return toast('请补全标题、作品代号和 GitHub 用户名。','warn');
        if(!/^[a-z0-9]+(-[a-z0-9]+)*$/.test(f.slug)||f.slug.startsWith('local-'))return toast('作品代号请用小写字母、数字和单个短横线，不能以 local- 开头。','warn');
        if(!/^[A-Za-z0-9]([A-Za-z0-9-]{0,37}[A-Za-z0-9])?$/.test(f.author))return toast('请输入 GitHub 用户名，无需 @。','warn');
        if(!/^(0|[1-9]\d{0,4})(\.(0|[1-9]\d{0,4})){2}$/.test(f.version))return toast('版本号请用三段数字，如 1.0.0。','warn');
      }
      if(step===2&&!declarations.every(([key])=>f[key]))return toast('请逐项阅读声明后再继续。','warn');
      if(step<3){submit.step++;render();}
      else request('submit',{...f,id:item.id,rights:true});
    };
    const type=item.type==='paint'?'paint':'map';
    return h('section',{className:'work-panel'},head('准备投稿',types[item.type]),
      h('nav',{className:'steps-bar'},['核对作品','声明与许可','生成投稿文件'].map((name,i)=>[
        i?h('span',{className:'step-line'}):null,h('span',{className:'step-node '+(i+1<step?'done':i+1===step?'on':'')},
          h('span',{className:'step-num'},i+1),name)])),
      step===1?h('div',{className:'fields-grid'},
        formField('title','作品名','显示在工坊列表中',46),formField('author','GitHub 用户名','不带 @',39),
        formField('slug','作品代号','例如 frost-stripe',40),formField('version','版本','1.0.0',17)):
      step===2?[h('div',{className:'rights-box'},st.legal.share),
        h('label',{className:'form-field'},'使用许可',h('select',{id:'entry-license',onChange:e=>f.license=e.target.value},
          ['Airshift-NC-1.0','CC-BY-NC-4.0','CC-BY-4.0','CC0-1.0'].map(n=>h('option',{value:n,selected:n===f.license},n)))),
        declarations.map(([key,label])=>h('label',{className:'ack-line declaration'},
          h('input',{type:'checkbox',id:'decl-'+key,checked:!!f[key],onChange:e=>f[key]=e.target.checked}),label))]:
        [h('div',{className:'facts-grid'},fact('标题',literal(f.title)),fact('投稿人','@'+f.author),fact('许可',f.license),fact('版本',f.version)),
          h('p',{className:'deck-hint'},'将保存两个文件。游戏会核验作品，计算 SHA-256，并写入清单。'),
          h('div',{className:'file-item'},ic('file'),type+'-'+f.slug+'-'+f.version+(type==='paint'?'.airpaint':'.airmap')),
          h('div',{className:'file-item'},ic('file'),'submission.json')],
      h('p',{className:'deck-hint'},st.legal.notice),
      h('div',{className:'modal-foot'},btn('submit-prev',step===1?'取消':'上一步',back),
        btn('submit-next',step<3?'下一步':'选择保存位置',nextStep,'pri')));
  }
  function prepared(){
    const b=submission,live=sent?.published,draft=!!sent?.draft&&!live;
    const title=live?'已在作者仓库公开':draft?'GitHub 草稿已校验':'投稿文件已保存';
    const prompt=live?'还差一步。打开工坊投稿页，核对链接和许可，说明你有权发布后提交。审核通过后，其他玩家才能在游戏里找到作品。':
      draft?'GitHub 回传的两份文件摘要都与本地一致。此时仅为草稿。公开前请确认仓库、作品与授权。':
      '只想发给朋友，直接把作品文件发给对方即可。想在工坊上架，需要在自己的公开仓库发布，再把链接交给工坊审核。';
    function destination(web){
      if(!/^[0-9A-Za-z][A-Za-z0-9._-]{0,80}$/.test(repo)||repo.endsWith('.')||repo.includes('..')){
        get('upload-repo')?.focus();return toast('填仓库名即可，不含网址和用户名。','warn');
      }
      if(web)return send('contact',{upload:true,repository:repo});
      overlay('wsDraft');
    }
    return h('section',{className:'work-panel'},head(title,live?'待提交审核':draft?'尚未公开':'仅在本机'),
      h('p',{className:'deck-hint'},prompt),
      h('div',{className:'facts-grid'},fact('标题',literal(b.title)),fact('作者与许可','@'+b.author+' · '+b.license),
        fact('作品文件 · '+fmt(b.bytes),b.file),fact('随附清单','submission.json'),
        fact('发布标签',b.tag,'hash-line mono selectable'),fact('作品 SHA-256',b.sha256,'hash-line mono selectable')),
      !sent?[h('label',{className:'form-field'},'发布到你的公开仓库',
        h('div',{className:'repository-field'},h('span',{className:'mono'},b.author+' / '),
          h('input',{type:'text',id:'upload-repo',value:repo,placeholder:'只填仓库名，例如 my-workshop',maxLength:81,
          onInput:e=>repo=e.target.value.trim(),autocomplete:'off',spellcheck:'false'}))),
        h('div',{className:'work-actions'},
          btn('open-bundle',[ic('file'),'在访达中显示'],()=>send('reveal')),
          btn('upload-site',[ic('ext'),'到网页上传'],()=>destination(true),canUpload?'':'pri'),
          canUpload?btn('upload-draft',[ic('upload'),'上传 GitHub 草稿'],()=>destination(false),'pri'):null),
        h('p',{className:'deck-hint'},'网页上传时，把作品和清单一起拖进 Release，填写上面的标签并发布。'+
          (canUpload?'也可以使用本机已登录的 GitHub CLI 上传草稿，公开时需另行确认。':''))]:
        [h('p',{className:'deck-hint selectable'},live?sent.link:sent.repository+'  /  草稿 #'+sent.draft),
         h('div',{className:'work-actions'},btn('view-releases',[ic('ext'),'查看仓库发布页'],()=>send('contact',{releases:true})),
           draft?btn('publish-now',[ic('upload'),'核对并公开'],()=>overlay('wsPublic'),'pri'):null)],
      h('p',{className:'rights-box'},st.legal.share,h('div',null,st.legal.notice)),
      h('div',{className:'work-actions'},btn('submit-end','返回作品',back),!draft?
        btn('open-contribute',[ic('ext'),live?'打开工坊投稿页':'已在网页发布，去投稿'],()=>send('contact',{submit:true}),live?'pri':''):null));
  }
  function view(){
    return h('section',{className:'work-page'},header(),
      h('div',{className:'shell-inner work-body'},!st.market||!st.accepted?
        h('div',{className:'empty-work'},ic('shield','ic-48'),'创意工坊'):tab==='myWorks'?works():browse()));
  }
  function actionConfirm(title,body,caption,onOk,rightsText){
    const run=btn('ws-confirm',caption,onOk,'pri',{disabled:!!rightsText});
    return modal(title,[body,rightsText?h('label',{className:'ack-line'},
      h('input',{id:'ws-agree',type:'checkbox',onChange:e=>run.disabled=!e.target.checked}),rightsText):null],
      [btn('ws-cancel','取消',back),run],'warn','创意工坊   /   操作确认');
  }
  function execute(op,params={}){
    st.overlay=null;st.files=[];render();
    return request(op,params);
  }
  function updateProgress(){
    const name=get('job-name'),bar=get('job-bar'),out=get('job-pc'),stop=get('job-stop');
    if(!name||!bar||!out||!stop||!st.job)return false;
    name.textContent=copy(st.job.phase,true);out.textContent=st.job.progress+'%';bar.style.width=st.job.progress+'%';
    stop.hidden=!st.job.cancel;return true;
  }
  function dialog(){
    if(st.job)return modal(task==='sync'?'刷新目录':task==='install'?'下载并安装':task==='verify'?'完整性校验':
      task==='import'?'导入本地作品':task==='remove'?'卸载作品':task==='activate'?'启用作品':task==='submit'?'生成投稿文件':task==='draft'?'上传 GitHub 草稿':task==='publish'?'公开作品':'创意工坊',
      h('div',null,h('div',{className:'barline'},h('span',{id:'job-name'}),h('strong',{id:'job-pc',className:'num'})),
        h('div',{className:'prog-track'},h('div',{className:'prog-fill',id:'job-bar'}))),
      [btn('job-stop',task==='sync'?'停止刷新':'取消下载',()=>send('cancel'))],'sm','AIRSHIFT   /   WORKSHOP');
    const item=st.payload?.item,law=st.legal;
    if(!st.overlay)return null;
    switch(st.overlay){
      case 'wsTerms':case 'wsRules':{
        const first=st.overlay==='wsTerms';
        return modal('工坊须知与免责声明',[
          h('div',{className:'rights-box'},law.notice),
          h('div',{className:'notice-copy'},[law.install,law.presets,law.privacy,law.share].map(t=>h('p',null,t))),
          link('GitHub @Ts1ngyun · 举报与侵删',report,'ws-report-terms')],
          [first?btn('ws-terms-back','返回机库',back):null,
           btn('ws-accept',first?'已阅读，进入工坊':'返回工坊',async()=>{
             if(first){const saved=await send('terms',{accept:true});if(!saved?.accepted)return;}
             close();if(first)await list();
           },'pri')],'warn','AIRSHIFT   /   创意工坊');
      }
      case 'wsDraft':case 'wsPublic':{
        const publish=st.overlay==='wsPublic',b=submission;
        return actionConfirm(publish?'公开这个 GitHub 版本？':'上传到 GitHub 草稿？',[
          h('div',{className:'facts-grid'},fact('目标仓库',b.author+'/'+repo),fact('许可',b.license),
            fact('上传文件',b.file+' 和 submission.json','hash-line'),fact('作品 SHA-256',b.sha256,'hash-line mono selectable')),
          h('p',{className:'deck-hint'},publish?'公开后任何人都可能下载和保留副本。此操作不会代你向工坊提交审核。':
            '调用你电脑上的 GitHub CLI 核对账号和仓库，只传这两个文件。不会公开版本，也不会上传存档、设置或回放。'),
          h('div',{className:'rights-box'},law.share,h('div',null,law.notice))],
          publish?'确认公开':'确认上传草稿',()=>execute(publish?'publish':'draft',
            {repository:repo,network:true,rights:true,confirmed:true,hash:b.sha256,allowPublic:publish}),
          publish?'我有权公开分发，已核对目标仓库和许可，同意立即公开此版本。':
            '我有权上传，已核对本机账号、仓库和文件，允许本次联网上传草稿。');
      }
      case 'wsNetwork':return actionConfirm('从 GitHub 刷新目录',h('p',{className:'deck-hint'},law.privacy),
        '联网刷新',()=>execute('sync',{network:true}));
      case 'wsDownload':
        return actionConfirm('下载并安装「'+item.title+'」',[
          h('div',{className:'facts-grid'},fact('作者与版本','@'+item.author+' · '+item.version),fact('许可',item.license),
            fact('下载',fmt(item.bytes)),fact('安装及校验所需空间',fmt(item.needed))),rights(item,true),
          h('div',{className:'deck-hint'},law.privacy)],'下载并安装',
          ()=>execute('install',{id:item.id,hash:item.sha256,network:true,rights:true}),
          item.type==='preset'?'我已核对来源和使用条件，了解配置许可不包含模型、贴图或音效。':'我已核对作者和许可，并了解安装风险。');
      case 'wsImport':
        return actionConfirm('导入 '+st.files.length+' 项',[
          h('div',{className:'file-list'},st.files.map(n=>h('div',{className:'file-item'},ic('file'),n))),
          h('div',{className:'rights-box'},law.presets,h('div',null,law.notice))],'导入并校验',()=>execute('import',{rights:true}),
          '我已核对来源，确认可以在本机使用这些数据文件。');
      case 'wsRemove':return actionConfirm('卸载「'+item.title+'」？',h('div',{className:'notice-copy'},
          item.type==='paint'?'如果涂装仍在使用，将恢复之前的个人涂装。':
          '使用中的地图会切回霜湾群岛。个人部署草稿会保留。相关回放需要重新安装地图才能播放。'),
          '确认卸载',()=>execute('remove',{id:item.id,confirmed:true}));
      case 'wsActivate':return actionConfirm('启用「'+item.title+'」',[
          h('p',{className:'deck-hint'},item.type==='paint'?'当前个人涂装会先备份。卸载作品时可恢复。':
          '更新当前训练的地图和部署，不覆盖个人草稿。'),rights(item,true)],'启用',
          ()=>execute('activate',{id:item.id,rights:true}),'我已了解本作品的使用条件。');
      case 'wsExport':case 'wsPlan':{
        const plan=st.overlay==='wsPlan';
        return actionConfirm(plan?'导出个人部署配置':'导出「'+item.title+'」',[
          h('div',{className:'deck-hint'},plan?'只保存出生点、载具、步兵与路线等部署信息，不含模型和贴图。':'保存独立文件，方便在其他设备导入。'),
          h('div',{className:'rights-box'},law.share)],'选择保存位置',
          ()=>execute(plan?'plan':'export',{id:item.id,rights:true}),'我了解导出和分享的许可要求。');
      }
    }
  }
  window.Market={open,back,key,view,list,modal:dialog,received,updateProgress};
})();
