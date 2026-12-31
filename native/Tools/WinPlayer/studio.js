// Airshift / personal workshop. Editors are local sheets over the live renderer.
(() => {
  'use strict';
  const {h, literal, copy}=window.AirshiftDOM;
  const cap=(v,a,b)=>Math.max(a,Math.min(b,v));
  const node=(tag,cls,...items)=>h(tag,{className:cls},...items);
  const box=(...items)=>node('div','st-row',...items);
  const section=(label,...items)=>node('section','st-group',node('h3','',label),...items);
  const field=(label,control)=>h('label',{className:'st-field'},h('span',{},label),control);
  const button=(label,fn,cls='',disabled=false)=>h('button',{type:'button',className:cls,disabled,onClick:fn},label);
  const pick=(names,current,change)=>h('select',{onChange:e=>change(Number(e.target.value))},
      names.map((s,i)=>h('option',{value:i,selected:i===current},literal(s))));
  const toggle=(label,value,change,disabled=false)=>h('label',{className:'st-check'},
      h('input',{type:'checkbox',checked:value,disabled,onChange:e=>change(e.target.checked)}),label);
  const numeric=(v,min,max,cb,disabled=false)=>h('input',{type:'number',step:1,min,max,disabled,value:Math.round(v),
    onChange:e=>{const el=e.target;el.value=cap(Math.round(Number(el.value)||0),min,max);cb(Number(el.value));}});
  const units=['infantry','aa','tank','ifv','lightTank','assault','light','laser'];
  const titles=['步兵','防空车','主战坦克','步战车','轻型坦克','突击车','战术车','镭射指示器'];
  const speeds=[6,28,25,32,38,50,45,0];
  const faceNames=['左侧','右侧','顶部','底部','前部','尾部'];
  const viewport=document.getElementById('app-viewport');
  let root,stage,aside,tip,title,saveButton,header,modal,mode='',busy=false,dirty=false,frame=0,originalFocus;
  let paint,zoom=1,controls={},editFrame=0;
  let map,plan,atlas,board,ctx,route=-1,waypoint=0,tool='pilot',kind=1,scale=1,cx=0,cy=0;
  let options={},mapping={},hist=[],redo=[],pathInfo=null;
  const notify=(msg,warn=false)=>{if(tip){tip.textContent=copy(msg);tip.classList.toggle('st-error',warn);}};
  const changed=()=>{dirty=true;title.classList.add('st-edited');};
  const saved=()=>{dirty=false;title.classList.remove('st-edited');};
  const command=async(op,params={})=>{
    const line=JSON.stringify({action:'studio',op,...params});
    const result=JSON.parse(await window.webkit.messageHandlers.airshift.postMessage(line));
    if(result.state)window.receiveAirshift?.(result);
    return result.studio;
  };
  async function task(label,fn){
    if(!root||busy)return;
    busy=true;root.classList.add('st-busy');root.setAttribute('aria-busy','true');
    if(label)notify(label);
    try{await fn();}catch(e){notify(e.message||'操作未能完成。',true);}
    finally{busy=false;if(root){root.classList.remove('st-busy');root.removeAttribute('aria-busy');}}
  }
  function ask(message,label,fn){
    if(!root||modal||busy)return;
    const hide=()=>{modal.remove();modal=null;};
    const cancel=button('返回编辑',hide);
    modal=h('div',{className:'st-confirm',role:'alertdialog','aria-modal':'true'},
      node('div','st-dialog',node('h2','','请确认'),h('p',{},message),box(cancel,button(label,()=>{hide();fn();},'primary'))));
    root.append(modal);cancel.focus();
  }
  const abandon=fn=>dirty?ask('当前修改还没保存，继续会丢失这些修改。','放弃修改',fn):fn();
  async function close(quit=false){
    await command('close');
    cancelAnimationFrame(frame);cancelAnimationFrame(editFrame);frame=editFrame=0;
    root.remove();viewport.inert=false;viewport.style.removeProperty('visibility');document.body.classList.remove('st-open');
    root=stage=aside=tip=title=header=saveButton=modal=map=plan=paint=atlas=board=ctx=pathInfo=null;
    mode='';hist=[];redo=[];controls={};
    if(originalFocus?.isConnected)originalFocus.focus({preventScroll:true});
    window.dispatchEvent(new Event('resize'));
    if(quit)window.AS.send('quit');
  }
  function leave(quit=false){
    if(!root||busy||modal)return;
    abandon(()=>task('',()=>close(quit)));
  }
  function save(){
    if(!root||busy||modal||!map&&!paint)return;
    const store=()=>task('正在保存…',async()=>{
      cancelAnimationFrame(editFrame);editFrame=0;
      const reply=await command('save',mode==='paint'?payload():{plan});
      if(!reply.saved)return;
      const completed=mode;saved();await close();
      window.AS.toast(completed==='paint'?'已保存涂装。':'已保存到本机。','ok');
    });
    if(mode==='paint'&&!paint.hasImage&&dirty)ask('移除这个载具当前使用的涂装？其他载具不会改变。','恢复原厂',store);
    else if(mode==='map'&&map.draft)ask('保存后会启用这份个人地图。之前的草稿会备份到 MapLab 的 previous.airmap。','保存并启用',store);
    else store();
  }
  function paintView(){
    if(!stage||!paint)return;
    let r=stage.getBoundingClientRect();
    if(r.width<64||r.height<64)return;
    command('view',{l:cap(r.left/innerWidth,0,1),r:cap(r.right/innerWidth,0,1),
      t:cap(r.top/innerHeight,0,1),b:cap(r.bottom/innerHeight,0,1),scale:zoom}).catch(e=>notify(e.message,true));
  }
  function payload(){return {link:paint.link,layers:paint.layers,face:paint.face};}
  function sync(){
    if(!paint)return;
    const face=paint.face,l=paint.layers[face];
    if(paint.link&&face<2)paint.layers[1-face]={...l,dx:-l.dx,angle:-l.angle};
  }
  function edit(){
    changed();sync();
    if(!editFrame)editFrame=requestAnimationFrame(()=>{
      editFrame=0;if(paint)command('edit',payload()).catch(e=>notify(e.message,true));
    });
  }
  async function flush(){
    cancelAnimationFrame(editFrame);editFrame=0;
    await command('edit',payload());
  }
  function slider(label,key,min,max,step,fmt){
    const layer=paint.layers[paint.face];
    const value=node('output','',fmt(layer[key]));
    const control=h('input',{type:'range',min,max,step,value:layer[key],disabled:!paint.hasImage,
        onInput:e=>{layer[key]=+e.target.value;value.textContent=fmt(layer[key]);edit();}});
    controls[key]=()=>{control.value=layer[key];value.textContent=fmt(layer[key]);};
    return h('label',{className:'st-slider'},h('span',{},label),control,value);
  }
  function paintAction(op){
    task(op==='image'?'请选择 PNG 或 JPEG 图片…':'',async()=>{
      await flush();const result=await command(op);
      if(result.cancelled){notify('已取消，原图未更改。');return;}
      paint=result;if(op==='revert')saved();else changed();
      drawPaint();
    });
  }
  function switchBody(i){
    const sel=aside.querySelector('select');if(sel)sel.value=paint.body;
    abandon(()=>task('切换预览…',async()=>{
      await flush();paint=await command('body',{body:i});saved();zoom=1;drawPaint();
    }));
  }
  function drawPaint(){
    const f=paint.face,l=paint.layers[f],has=paint.hasImage;
    const pct=n=>Math.round(n*100)+'%';controls={};
    const setFace=async i=>{
      if(f===i)return;
      paint.face=i;drawPaint();
      try{await flush();}catch(e){notify(e.message,true);}
    };
    const sides=node('div','st-faces',faceNames.map((s,i)=>button(s,()=>setFace(i),
      (i===f?'active ':'')+(paint.layers[i].active&&has?'marked':''))));
    aside.replaceChildren(section('01   /   载具与图案',pick(paint.bodies,paint.body,switchBody),
      box(button(has?'更换图片':'选择图片',()=>paintAction('image'),'hot'),button('恢复原厂',()=>paintAction('clear'),'',!has&&!paint.damaged)),
      node('small','','PNG 或 JPEG，长边超过 2048 像素会缩小。图片保存在本机。')),
      section('02   /   贴附位置',sides,box(
        toggle('在此面显示',l.active&&has,v=>{l.active=v;edit();drawPaint();},!has),
        toggle('左右联动',paint.link,v=>{paint.link=v;if(v&&f>=2){const a=paint.layers[0];paint.layers[1]={...a,dx:-a.dx,angle:-a.angle};}edit();drawPaint();}))),
      section('03   /   位置与大小',
        slider('左右','dx',-1.25,1.25,.005,pct),slider('上下','dy',-1.25,1.25,.005,pct),
        slider('缩放','size',.025,3,.005,pct),slider('旋转','angle',-180,180,1,n=>Math.round(n)+'°'),
        slider('不透明度','opacity',0,1,.01,pct),
        box(toggle('水平翻转',l.uFlip,v=>{l.uFlip=v;edit();},!has),toggle('垂直翻转',l.vFlip,v=>{l.vFlip=v;edit();},!has)),
        box(button('重置这一面',()=>{Object.assign(l,{dx:0,dy:0,size:.49,angle:0,opacity:1,uFlip:false,vFlip:false});edit();drawPaint();},'',!has),
          button('撤销所有修改',()=>paintAction('revert')))));
    stage.replaceChildren(node('span','st-caption',paint.bodies[paint.body]+'   /   '+faceNames[f]),
      node('div','st-scale',button('−',()=>changeZoom(-.18)),button('重置视距',()=>{zoom=1;paintView();}),button('＋',()=>changeZoom(.18))));
    let drag=null;
    const changeZoom=d=>{zoom=cap(zoom+d,.55,2.8);paintView();};
    stage.onwheel=e=>{e.preventDefault();changeZoom(e.deltaY<0?.12:-.12);};
    stage.onpointerdown=e=>{
      if(!has||!l.active||e.button!==0||e.target.closest('button'))return;
      stage.setPointerCapture(e.pointerId);drag=[e.clientX,e.clientY,l.dx,l.dy];
    };
    stage.onpointermove=e=>{
      if(!drag||!stage.hasPointerCapture(e.pointerId))return;
      const span=Math.max(128,stage.clientWidth*.76*zoom);
      l.dx=cap(drag[2]+(e.clientX-drag[0])/span,-1.25,1.25);
      l.dy=cap(drag[3]+(e.clientY-drag[1])/Math.min(span,stage.clientHeight*.62*zoom),-1.25,1.25);
      controls.dx();controls.dy();edit();
    };
    stage.onpointerup=stage.onpointercancel=()=>{drag=null;};
    saveButton.disabled=false;paintView();
    notify(paint.damaged?'原有文件无法读取，保存会替换这份涂装。':has?'拖动图案调整位置，滚轮缩放载具。保存后可以在工坊导出。':'选一张有权使用的图片，再选择要贴到哪一面。',paint.damaged);
  }

  function remember(){
    hist.push({plan:structuredClone(plan),route,waypoint});if(hist.length>20)hist.shift();
    redo=[];changed();
  }
  function undo(back=true){
    const from=back?hist:redo,to=back?redo:hist;if(!from.length)return;
    to.push({plan,route,waypoint});({plan,route,waypoint}=from.pop());
    tool=route<0?'pilot':'edit';changed();mapPanels();draw();
  }
  const current=()=>route<0?plan.player:plan.routes[route];
  const pos=()=>route<0?plan.player.ground:current().points[waypoint];
  const span=()=>Math.max(map.east,map.north);
  const unitScale=()=>Math.min(board.clientWidth,board.clientHeight)*scale/(2*span());
  function screen(p){const s=unitScale();return [board.clientWidth*.5+(p[1]-cy)*s,board.clientHeight*.5-(p[0]-cx)*s];}
  function world(x,y){
    const s=unitScale(),n=(board.clientHeight*.5-y)/s+cx,e=(x-board.clientWidth*.5)/s+cy;
    return [Math.round(n*10)/10,Math.round(e*10)/10,0];
  }
  function bounded(p){
    return Math.abs(p[0])<=Math.min(9992,map.north-8)&&Math.abs(p[1])<=Math.min(9992,map.east-8);
  }
  function travelAt(x,y){
    const p=world(x,y);
    return '北 '+p[0].toFixed(0)+' m     东 '+p[1].toFixed(0)+' m';
  }
  function changeMapZoom(k,x=board.clientWidth*.5,y=board.clientHeight*.5){
    const before=world(x,y);scale=cap(scale*k,.75,24);
    const after=world(x,y);cx=cap(cx+before[0]-after[0],-span(),span());cy=cap(cy+before[1]-after[1],-span(),span());draw();
  }
  function draw(){
    if(!board||!board.isConnected)return;
    const w=board.clientWidth,bh=board.clientHeight,dpr=cap(window.devicePixelRatio||1,1,2);
    const s=unitScale(),side=2*span()*s;
    if(!w||!bh)return;
    if(board.width!==Math.round(w*dpr)||board.height!==Math.round(bh*dpr)){
      board.width=Math.round(w*dpr);board.height=Math.round(bh*dpr);
    }
    ctx.setTransform(dpr,0,0,dpr,0,0);ctx.clearRect(0,0,w,bh);
    const [x0,y0]=screen([span(),-span()]);
    ctx.drawImage(atlas,x0,y0,side,side);
    const step=[10,25,50,100,200,500,1000,2000,5000,10000].find(n=>n*s>66)||10000;
    ctx.lineWidth=1;ctx.strokeStyle='#bce4e21e';ctx.beginPath();
    for(let n=-Math.floor(span()/step);n<=Math.floor(span()/step);n++){
      const [x,y]=screen([n*step,n*step]);
      if(x>=0&&x<=w){ctx.moveTo(x,y0);ctx.lineTo(x,y0+side);}
      if(y>=0&&y<=bh){ctx.moveTo(x0,y);ctx.lineTo(x0+side,y);}
    }
    ctx.stroke();
    const [xl,yt]=screen([map.north,-map.east]);ctx.strokeStyle='#a7d2d366';ctx.strokeRect(xl,yt,2*map.east*s,2*map.north*s);
    ctx.font='bold 12px Bahnschrift, sans-serif';ctx.textAlign='center';ctx.textBaseline='middle';
    const dot=(x,y,rad,color,active,label='')=>{
      ctx.beginPath();ctx.arc(x,y,rad,0,2*Math.PI);ctx.fillStyle=color;ctx.fill();
      ctx.lineWidth=active?2:1.4;ctx.strokeStyle=active?'#fff':'#101a20';ctx.stroke();
      if(active){ctx.beginPath();ctx.arc(x,y,rad+5,0,2*Math.PI);ctx.strokeStyle='#fff9';ctx.lineWidth=1;ctx.stroke();}
      if(label){ctx.fillStyle='#081216';ctx.fillText(label,x,y+1);}
    };
    function line(row,i){
      const selected=i===route,color=selected?'#ffae60':'#ff905a';
      const points=row.points.map(screen);
      if(points.length>1){
        ctx.beginPath();ctx.moveTo(...points[0]);for(const p of points.slice(1))ctx.lineTo(...p);
        if(row.loop)ctx.closePath();ctx.strokeStyle=selected?'#ffc388':'#ffa76988';ctx.lineWidth=selected?2:1;
        if(!row.speedKmh)ctx.setLineDash([4,4]);ctx.stroke();ctx.setLineDash([]);
      }
      points.forEach(([x,y],n)=>{
        if(x< -20||x>w+20||y< -20||y>bh+20)return;
        dot(x,y,n?(selected?5:2.7):10,color,selected&&n===waypoint,n?'':String(i+1));
      });
    }
    plan.routes.forEach((row,i)=>{if(route!==i)line(row,i);});
    if(route>=0)line(current(),route);
    const [px,py]=screen(plan.player.ground);
    ctx.save();ctx.translate(px,py);ctx.rotate(plan.player.headingDegrees*Math.PI/180);
    ctx.beginPath();ctx.moveTo(0,-16);ctx.lineTo(10,11);ctx.lineTo(0,6);ctx.lineTo(-10,11);ctx.closePath();
    ctx.fillStyle='#49f1c3';ctx.fill();ctx.lineWidth=2;ctx.strokeStyle=route<0?'#fff':'#041e18';ctx.stroke();ctx.restore();
    ctx.fillStyle='#08131ddb';ctx.fillRect(12,bh-42,116,30);ctx.fillStyle='#d9ecef';ctx.fillText('网格  '+step+' m',70,bh-26);
  }
  function closest(x,y){
    let best=null,min=14;
    const consider=(point,r,i)=>{const [a,b]=screen(point),d=Math.hypot(a-x,b-y);if(d<min){min=d;best=[r,i];}};
    consider(plan.player.ground,-1,0);
    plan.routes.forEach((row,r)=>row.points.forEach((p,i)=>consider(p,r,i)));return best;
  }
  async function place(p,replace=false){
    if(!bounded(p)){notify('这个位置超出地图边界。',true);return;}
    if(tool==='add'&&plan.routes.length>=64){notify('一张地图最多 64 个单位。',true);return;}
    if(tool==='path'&&(route<0||current().unit==='laser'||current().points.length>=128)){
      notify('请选择可移动的单位，每条路线最多 128 个点。',true);return;
    }
    await task('',async()=>{
      const q=await command('height',{n:p[0],e:p[1]});p[2]=q.height;
      remember();
      if(tool==='pilot'){plan.player.ground=p;route=-1;waypoint=0;}
      else if(tool==='add'){
        route=plan.routes.length;waypoint=0;
        plan.routes.push({unit:units[kind],points:[p],speedKmh:0,respawnSeconds:8,headingDegrees:0,loop:false});
        tool='edit';
      }else if(tool==='path'&&!replace){
        const row=current();waypoint=row.points.length;row.points.push(p);
        if(!row.speedKmh)row.speedKmh=speeds[units.indexOf(row.unit)];
      }else if(route>=0)current().points[waypoint]=p;
      mapPanels();draw();notify(tool==='path'?'继续单击来加点，选中已有点可调整位置。':'已更新位置，离开前记得保存。');
    });
  }
  function bindBoard(){
    let down;
    const local=e=>{const rect=board.getBoundingClientRect();return [e.clientX-rect.left,e.clientY-rect.top];};
    board.oncontextmenu=e=>e.preventDefault();
    board.onwheel=e=>{e.preventDefault();changeMapZoom(e.deltaY<0?1.2:1/1.2,...local(e));};
    board.onpointerdown=e=>{
      if(busy||modal)return;
      const [x,y]=local(e),hit=closest(x,y);
      const pan=e.button!==0||e.shiftKey;board.setPointerCapture(e.pointerId);
      down={x,y,cx,cy,pan,hit,moved:false};
      if(!pan&&hit){
        [route,waypoint]=hit;tool=route<0?'pilot':'edit';mapPanels();draw();
      }
    };
    board.onpointermove=e=>{
      const [x,y]=local(e);pathInfo.textContent=travelAt(x,y);
      if(down){
        if(Math.hypot(x-down.x,y-down.y)>4)down.moved=true;
        if(down.moved&&(down.pan||!down.hit)){
          cx=cap(down.cx+(y-down.y)/unitScale(),-span(),span());
          cy=cap(down.cy-(x-down.x)/unitScale(),-span(),span());draw();
        }else if(down.moved){
          draw();ctx.strokeStyle='#fff';ctx.beginPath();ctx.arc(x,y,8,0,Math.PI*2);ctx.stroke();
        }
      }
    };
    board.onpointercancel=()=>{down=null;draw();};
    board.onpointerup=e=>{
      if(!down)return;
      const {pan,moved,hit}=down;down=null;draw();
      if(pan||moved&&!hit||!moved&&hit)return;
      place(world(...local(e)),!!hit);
    };
  }
  function mapPanels(){
    const old=aside.scrollTop;
    const select=(r,w=0)=>{route=r;waypoint=w;tool=r<0?'pilot':'edit';mapPanels();draw();};
    function setMode(m){
      tool=m;if(m==='pilot'){route=-1;waypoint=0;}
      mapPanels();draw();
      notify(m==='add'?'在图上单击，部署一个'+titles[kind]+'。':m==='path'?'单击添加路径点，选中单位退出画线。':'单击空白处调整位置，拖动空白处平移地图。');
    }
    const chosen=current(),moving=route>=0&&chosen.unit!=='laser',selected=route<0?'玩家出生点':(route+1)+'  '+titles[units.indexOf(chosen.unit)];
    const attrs=(name,label,min,max,disabled=false)=>field(label,numeric(chosen[name],min,max,n=>{remember();chosen[name]=n;draw();},disabled));
    const loc=(i,name)=>field(name,numeric(pos()[i],-10000,10000,n=>{let p=[...pos()];p[i]=n;
      tool=route<0?'pilot':'edit';place(p,true);}));
    const editTitle=h('input',{type:'text',maxlength:48,value:plan.mapName,'aria-label':'地图名称',
      onChange:e=>{if(e.target.value.trim()){remember();plan.mapName=e.target.value.trim();}e.target.value=plan.mapName;}});
    const tabs=box(button('玩家出生点',()=>setMode('pilot'),tool==='pilot'?'active':''),
      button('部署单位',()=>setMode('add'),tool==='add'?'active':''),
      button('添加路径',()=>setMode('path'),tool==='path'?'active':'',!moving));
    const type=pick(titles,kind,i=>{kind=i;setMode('add');});
    const choices=pick(['玩家出生点',...plan.routes.map((p,i)=>(i+1)+'   '+titles[units.indexOf(p.unit)]+'   ·   '+p.points.length+' 点')],route+1,i=>select(i-1));
    const p=pos();
    const del=()=>{remember();if(waypoint>0){chosen.points.splice(waypoint,1);select(route,waypoint-1);}
        else{plan.routes.splice(route,1);select(-1);}};
    aside.replaceChildren(section('01   /   部署',editTitle,tabs,field('新单位类型',type),
        field('选中对象',choices),node('small','',plan.routes.length+' / 64 个单位   ·   '+map.faces.toLocaleString()+' 个三角面')),
      section('02   /   '+selected,
        route>=0&&field('路径点',pick(chosen.points.map((pt,k)=>k?'路径点 '+k:'出生点'),waypoint,i=>select(route,i))),
        box(loc(0,'北 / m'),loc(1,'东 / m')),
        attrs('headingDegrees','初始朝向 / °',-360,360),
        route<0?attrs('heightAGL','离地高度 / m',50,1100):[
          attrs('speedKmh','速度 / km/h',0,chosen.unit==='infantry'?25:moving?100:0,!moving),
          attrs('respawnSeconds','重生间隔 / 秒',0,300),
          moving&&toggle('循环路线，关闭后往返',chosen.loop,v=>{remember();chosen.loop=v;draw();}),
          node('small','','速度为 0 时静止，重生间隔为 0 时不再重生。至少两个路径点才能移动。'),
          button(waypoint?'删除这个路径点':'删除单位和路线',()=>waypoint?del():ask('删除这个单位及全部路径点？','删除',del),'danger')
        ],node('small','','当前地面高度 '+p[2].toFixed(1)+' m')),
      section('03   /   地图与文件',
        box(button('新建霜湾',()=>switchMap('empty')),button('上一份草稿',()=>switchMap('draft'),'',!map.draft)),
        box(button('打开个人地图',()=>switchMap('project')),button('导入部署',()=>switchMap('plan'))),
        field('模型单位',pick(['自动','米','厘米','毫米'],options.unit,i=>options.unit=i)),
        field('竖轴',pick(['自动','Z 向上','Y 向上'],options.axis,i=>options.axis=i)),
        field('旋转',pick(['0°','90°','180°','270°'],options.turns,i=>options.turns=i)),
        toggle('镜像模型',options.mirror,v=>options.mirror=v),button('选择 FBX、OBJ、GLB 或 glTF',()=>switchMap('model'),'hot'),
        button('只导出部署 JSON',()=>task('请选择保存位置…',async()=>{
          const r=await command('export',{plan});notify(r.exported?'已导出部署文件，仅含位置和路线。':'已取消导出。');
        })),
        node('small','',map.preset?'预设地图只导出部署，不包含原图资源。':'个人地图保存后，可在工坊的已安装页导出。')
      ));
    aside.scrollTop=old;
  }
  function showMap(result,op){
    const pixels=atob(result.atlas);delete result.atlas;
    map=result;plan=map.plan;
    atlas=h('canvas',{width:map.dim,height:map.dim});
    const canvas=atlas.getContext('2d'),data=canvas.createImageData(map.dim,map.dim);
    if(pixels.length!==data.data.length)throw Error('地图缩略图不完整。');
    for(let i=0;i<pixels.length;++i)data.data[i]=pixels.charCodeAt(i);
    canvas.putImageData(data,0,0);
    board=h('canvas',{'aria-label':'地图部署画布'});ctx=board.getContext('2d');
    route=-1;waypoint=0;tool='pilot';scale=.96;cx=cy=0;hist=[];redo=[];kind=1;
    pathInfo=node('span','st-caption','北 ↑   /   东 →');
    stage.replaceChildren(board,pathInfo,node('div','st-scale',
      button('撤销',()=>undo()),button('重做',()=>undo(false)),
      button('−',()=>changeMapZoom(1/1.35)),button('全图',()=>{cx=cy=0;scale=.96;draw();}),button('＋',()=>changeMapZoom(1.35))));
    bindBoard();mapPanels();draw();saveButton.disabled=false;
    if(['model','project','plan','empty'].includes(op))changed();else saved();
    notify(map.missing?'未载入 '+map.missing+' 张贴图，已保留几何和底色。':'单击放置，拖动标记调整位置。拖动空白处平移，滚轮缩放。',!!map.missing);
  }
  function switchMap(op){
    abandon(()=>task('准备地图与部署…',async()=>{
      const result=await command(op,options);if(result.cancelled){notify('已取消，当前地图未改变。');return;}
      showMap(result,op);
    }));
  }

  function open(kind){
    if(root||!['paint','map'].includes(kind))return;
    mode=kind;dirty=false;zoom=1;options={unit:0,axis:0,turns:0,mirror:false};
    originalFocus=document.activeElement;viewport.inert=true;viewport.style.visibility='hidden';
    document.body.classList.add('st-open');
    title=node('h2','',kind==='paint'?'载具涂装':'地图部署');
    stage=node('div','st-stage');aside=node('aside','st-side');
    saveButton=button(kind==='paint'?'保存涂装':'保存并启用',save,'primary',true);
    tip=h('div',{className:'st-tip',role:'status','aria-live':'polite'});
    header=node('header','',box(node('span','st-id','AIRSHIFT   /   WORKSHOP'),title),
      box(button('返回',()=>leave()),saveButton));
    root=h('section',{id:'air-studio',className:kind,role:'dialog','aria-modal':'true','aria-label':title.textContent},
      header,node('div','st-workspace',stage,aside),node('footer','',tip,node('span','st-id','ESC   返回     /     CTRL + S   保存')));
    document.body.append(root);
    task(kind==='paint'?'准备载具预览…':'正在生成地图…',async()=>{
      const view=await command('begin',{kind});
      if(kind==='paint'){paint=view;drawPaint();}
      else showMap(view,'active');
    });
  }
  window.addEventListener('keydown',e=>{
    if(!root)return;
    e.stopImmediatePropagation();if(e.isComposing)return;
    if(e.key==='Escape'){
      e.preventDefault();if(e.repeat)return;
      if(modal){modal.remove();modal=null;}
      else leave();return;
    }
    if(e.key==='Tab'){
      const set=Array.from((modal||root).querySelectorAll('button:enabled,input:enabled,select:enabled'));
      if(!set.length||(!e.shiftKey&&document.activeElement===set.at(-1))||
          e.shiftKey&&document.activeElement===set[0]){
        e.preventDefault();set[e.shiftKey?set.length-1:0]?.focus();
      }
    }
    if(e.ctrlKey&&e.key.toLowerCase()==='s'){
      e.preventDefault();if(!e.repeat){document.activeElement?.blur();save();}
    }
    if(map&&!busy&&!modal&&e.ctrlKey&&e.target.tagName!=='INPUT'&&['z','y'].includes(e.key.toLowerCase())){
      e.preventDefault();undo(e.key.toLowerCase()==='z'&&!e.shiftKey);
    }
  },true);
  window.addEventListener('resize',()=>{
    if(!root||frame)return;
    frame=requestAnimationFrame(()=>{frame=0;if(paint)paintView();if(map)draw();});
  });
  window.AirshiftStudio={open,leave};
})();
