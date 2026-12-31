/* AIRSHIFT 掠空 · 机库视图（H0 外壳 + P0-01 狗斗 + P0-02 AA练习 + P1 自定义/教学/挑战/专项） */
(function () {
  'use strict';

  const D = window.AIRSHIFT_DATA;
  const S = window.AirshiftStore;
  const { h, ic, keycap, fmtHp, fmtRespawn } = window.AirshiftDOM;


  const {btn,head,seg,send,pick,changeCourse,duration,step}=window.AS;
  function getActiveStageVehicle(st) {
    return st.live.course===10?{name:'LAV-AA',role:'防空车'}:D.AIRCRAFT[st.live.craft];
  }
  function renderStage(st) {
    const stage=h('div',{className:'stage-viewport',id:'metal-orbit','aria-label':'拖动旋转，滚轮缩放，右键复位'});
    let held=null,dx=0,dy=0,tick=0;
    function move(){
      if(!dx&&!dy){tick=0;return;}
      send('orbit',{x:Math.max(-4000,Math.min(4000,dx)),y:Math.max(-4000,Math.min(4000,dy)),wheel:0});
      tick=dx=dy=0;
    }
    stage.onpointerdown=e=>{
      if(e.button===2){send('orbit',{reset:true});return;}
      if(e.button!==0)return;
      held=e;stage.setPointerCapture(e.pointerId);
    };
    stage.onpointermove=e=>{
      if(!held)return;
      const scale=Number(document.documentElement.style.getPropertyValue('--u'))||1;
      dx+=(e.clientX-held.clientX)/scale;dy+=(e.clientY-held.clientY)/scale;held=e;
      if(!tick)tick=requestAnimationFrame(move);
    };
    stage.onpointerup=stage.onpointercancel=stage.onlostpointercapture=()=>{held=null;};
    stage.addEventListener('wheel',e=>{
      e.preventDefault();
      if(e.deltaY)send('orbit',{x:0,y:0,wheel:e.deltaY>0?-1:1});
    },{passive:false});
    return stage;
  }

  /* 机库顶栏 H0 */
  function renderHangarTopbar(st) {
    const tabs = [
      { id: 'custom', label: '自定义训练', key: '1' },
      { id: 'dogfight', label: '狗斗对练', key: '2' },
      { id: 'lesson', label: '飞行教学', key: '3' },
      { id: 'challenge', label: '趣味挑战', key: '4' },
      { id: 'special', label: '专项训练', key: '5' }
    ];
    return h('header', { className: 'topbar' },
      h('div', { className: 'shell-inner topbar-flex' },
        h('img', { className: 'wordmark-img', src: 'assets/wordmark.svg', alt: 'AIRSHIFT 掠空' }),
        h('nav', { className: 'nav-tabs', 'aria-label': '训练模式' },
          tabs.map(t => h('button', {
            id: 'nav-tab-' + t.id,
            className: 'nav-tab kb-focus' + (st.hangarTab === t.id ? ' on' : ''),
            onClick: () => S.dispatch({ type: 'SET_HANGAR_TAB', tab: t.id })
          }, t.label, keycap(t.key)))
        ),
        h('div', { className: 'topbar-right' },
          h('button', {
            id: 'nav-workshop',
            className: 'btn ghost sm kb-focus',
            style: { color: 'var(--text-1)' },
            onClick: () => S.dispatch({ type: 'OPEN_WORKSHOP', opener: 'nav-workshop' })
          }, keycap('G'), '创意工坊', ic('cube','ic-18')),
          h('div', { className: 'v-sep' }),
          h('button', {
            id: 'nav-guide',
            className: 'btn ghost sm kb-focus',
            onClick: () => S.dispatch({ type: 'OPEN_PAGE', page: 'guide', opener: 'nav-guide', guideTab: st.hangarTab === 'special' && st.specialSub === 'aa' ? 'aaIn' : 'air' })
          }, keycap('F1'), '操作指南'),
          h('button', {
            id: 'nav-settings',
            className: 'btn ghost sm kb-focus',
            onClick: () => S.dispatch({ type: 'OPEN_PAGE', page: 'settings', opener: 'nav-settings' })
          }, ic('gear', 'ic-18'), '训练设置')
        )
      )
    );
  }

  /* 机库底栏 H0 */
  function renderFooter(st) {
    const kName = st.live.schemes[1].current;
    const sName = st.live.schemes[0].current;
    return h('div', { className: 'footer-bar interactive' },
      h('div', { className: 'footer-group' },
        h('button', {
          id: 'foot-quit', className: 'btn ghost sm kb-focus',
          onClick: () => S.dispatch({ type: 'OPEN_OVERLAY', overlay: 'quitConfirm', opener: 'foot-quit' })
        }, keycap('Esc'), '退出'),
        h('div', { className: 'v-sep' }),
        h('button', {
          id: 'foot-controls', className: 'btn ghost sm kb-focus', style: { color: 'var(--text-1)' },
          onClick: () => S.dispatch({ type: 'OPEN_CONTROLS', opener: 'foot-controls' })
        }, ic('gear', 'ic-18'), '操控与方案'),
        h('span', { className: 'scheme-summary', title: `键位 ${kName} · 灵敏度 ${sName}` }, `键位 ${kName} · 灵敏度 ${sName}`)
      ),
      h('div', { className: 'footer-group' },
        h('button', {
          id: 'foot-livery', className: 'btn ghost sm kb-focus',
          onClick: () => send('paint')
        }, keycap('L'), ic('brush', 'ic-18'), '涂装工坊'),
        h('button', {
          id: 'foot-maplab', className: 'btn ghost sm kb-focus',
          onClick: () => send('maplab')
        }, keycap('M'), ic('map', 'ic-18'), '地图工坊'),
        h('button', {
          id: 'foot-import', className: 'btn ghost sm kb-focus',
          onClick: () => window.Market.open('installed','pick')
        }, keycap('I'), ic('import', 'ic-18'), '本地导入')
      )
    );
  }

  /* 公共：回放 B / 观察上局 O */
  function renderReplayControls(st) {
    const hasLast = !!st.lastSession;
    return h('div', { className: 'context-right interactive' },
      h('button', {
        id: 'btn-replays', className: 'btn ghost sm kb-focus',
        onClick: () => S.dispatch({ type: 'OPEN_PAGE', page: 'replays', opener: 'btn-replays' })
      }, keycap('B'), '打开回放'),
      h('button', {
        id: 'btn-observe', className: 'btn ghost sm kb-focus',
        disabled: !hasLast,
        title: hasLast ? '切到上一局双机/对手视角' : '还没有上一局',
        onClick: () => hasLast && S.dispatch({ type: 'OPEN_PAGE', page: 'debrief', opener: 'btn-observe' })
      }, keycap('O'), '观察上局', !hasLast ? h('span', { style: { fontSize: '12px', color: 'var(--text-3)' } }, '（无上局）') : null)
    );
  }

  /* 公共：左侧「我开」4 机列表 */
  function renderAircraftRail(st, selectedId, onSelect, disabledReasons, titleText, countMap) {
    return h('section', { className: 'left-rail interactive' },
      h('div', { className: 'sec-head' },
        h('div', { className: 'sec-title' }, titleText || '我开'),
        h('span', { className: 'sec-hint' }, '↑ ↓ 换机')
      ),
      st.special.autoSwitchNote && st.hangarTab === 'special'
        ? h('div', {
          style: {
            background: 'rgba(242,181,68,0.14)', borderLeft: '3px solid var(--warn)',
            padding: '8px 12px', fontSize: '13px', color: 'var(--text-1)', marginBottom: '10px'
          }
        }, st.special.autoSwitchNote)
        : null,
      h('div', { className: 'vehicle-list' },
        D.AIRCRAFT.map(ac => {
          const reason = disabledReasons && disabledReasons[ac.id];
          const on = ac.id === selectedId;
          return h('button', {
            id: `veh-row-${ac.id}`,
            className: 'veh-row kb-focus' + (on ? ' on' : ''),
            disabled: !!reason,
            title: reason || `${ac.name} ${ac.role}`,
            onClick: () => !reason && onSelect(ac.id)
          },
            h('img', { className: 'veh-thumb', src: ac.thumb, alt: ac.name }),
            h('div', { className: 'veh-info' },
              h('div', { className: 'veh-name' }, ac.name),
              h('div', { className: 'veh-role' },
                reason ? reason : (countMap ? `${ac.role} · ${countMap[ac.id]} 项` : ac.role)
              )
            ),
            on ? ic('check', 'veh-mark') : (reason ? ic('lock', 'veh-mark lock') : null)
          );
        })
      )
    );
  }

  /* 公共：配装抽屉 H2-L */
  function renderLoadoutDrawer(st, acId, primaryIdx, secIdx, onPrimary, onSec) {
    const ac = D.AIRCRAFT[acId];
    return h('div', { className: 'loadout-drawer interactive', role: 'dialog', 'aria-label': '我的挂载' },
      h('div', { style: { display: 'flex', justifyContent: 'space-between', alignItems: 'baseline' } },
        h('div', { style: { fontSize: '20px', fontWeight: '500' } }, `我的挂载 · ${ac.name}`),
        h('span', { style: { fontSize: '13px', color: 'var(--text-3)' } }, 'Esc 收起 · 改动立即生效')
      ),
      ac.main.length === 0 && ac.secondary.length === 0
        ? h('div', { style: { padding: '24px 0', color: 'var(--text-2)' } }, '运输直升机不携带武器。')
        : h('div', { className: 'drawer-cols' },
          h('div', null,
            h('div', { style: { fontSize: '13px', color: 'var(--text-2)', marginBottom: '8px' } }, '主武器'),
            ac.main.map((w, i) => h('button', {
              id: `loadout-pri-${i}`,
              className: 'radio-item kb-focus' + (i === primaryIdx ? ' on' : ''),
              onClick: () => onPrimary(i)
            }, h('span', { className: 'radio-dot' }), w))
          ),
          h('div', null,
            h('div', { style: { fontSize: '13px', color: 'var(--text-2)', marginBottom: '8px' } }, '副武器'),
            ac.secondary.map((w, i) => h('button', {
              id: `loadout-sec-${i}`,
              className: 'radio-item kb-focus' + (i === secIdx ? ' on' : ''),
              onClick: () => onSec(i)
            }, h('span', { className: 'radio-dot' }), w))
          )
        ),
      h('div', { style: { fontSize: '13px', color: 'var(--text-3)', marginTop: '10px' } },
        st.hangarTab === 'dogfight' ? '挂载随当前机型保存。对手的副武器在右侧单独设置。' : '挂载随当前机型保存。'
      )
    );
  }

  /* 公共：放行条 + 开始按钮 */
  function renderReleaseStrip(cells, startLabel, onStart) {
    return h('div', { className: 'strip-row interactive' },
      h('div', { className: 'strip-cells' },
        cells.map((c, idx) => {
          const Tag = c.onClick ? 'button' : 'div';
          return h(Tag, {
            id: c.id || `strip-cell-${idx}`,
            className: 'strip-cell kb-focus' + (c.wide ? ' flex-wide' : '') + (c.onClick ? ' clickable' : '') + (c.active ? ' active' : ''),
            onClick: c.onClick
          },
            h('div', { className: 'strip-meta' },
              h('span', { className: 'strip-dot', style: c.warnDot ? { background: 'var(--warn)' } : null }),
              h('span', { className: 'strip-idx' }, String(idx + 1).padStart(2, '0')),
              h('span', null, c.label)
            ),
            h('div', { className: 'strip-val-row' },
              h('span', { className: 'strip-val' }, c.value),
              c.sub ? h('span', { className: 'strip-sub ' + (c.subCls || '') }, c.sub) : null
            ),
            c.onClick ? ic(c.active ? 'chev-d' : 'chev-r', 'strip-chev') : null
          );
        })
      ),
      h('button', {
        id: 'btn-start-primary', className: 'start-btn kb-focus',
        onClick: onStart
      },
        h('span', { className: 'start-btn-left' }, ic('heading', 'ic-26'), startLabel),
        keycap('Enter', true)
      )
    );
  }

  /* =================== P0-01 狗斗机库 H2 =================== */
  function renderDogfightHud(st) {
    const df = st.dogfight;
    const ac = D.AIRCRAFT[df.player];
    const opp = D.OPPONENTS[df.opponent];
    const priIdx = df.primaryByAircraft[df.player];
    const secIdx = df.secondaryByAircraft[df.player];
    const loadoutText = ac.main.length ? `${ac.main[priIdx] || ac.main[0]} + ${ac.secondary[secIdx] || ac.secondary[0]}` : '无挂载';
    const oppOpen = st.overlay === 'oppDrawer';

    const ctx = h('div', { className: 'context-row' },
      h('div', { className: 'context-left' },
        ic('map', 'ic-18', 'var(--text-2)'),
        h('strong', { style: { fontWeight: '500' } }, '霜湾群岛'),
        h('span', { className: 'context-rule' }, `狗斗对练 · 双方 1,500 m 斜向入场 · ${duration()}`)
      ),
      renderReplayControls(st)
    );

    const left = renderAircraftRail(st, df.player, id => S.dispatch({ type: 'DF_SET_PLAYER', id }));

    const right = h('aside', { className: 'right-card interactive' + (oppOpen ? ' wide' : '') },
      h('div', { className: 'panel accent-opp' + (oppOpen ? ' raised' : '') },
        h('div', { className: 'sec-head' },
          h('div', { className: 'sec-title opp' }, '对面'),
          h('button', {
            id: 'btn-opp-toggle', className: 'btn ghost sm kb-focus',
            style: { height: '26px', fontSize: '13px' },
            onClick: () => S.dispatch({ type: oppOpen ? 'CLOSE_OVERLAY' : 'OPEN_OVERLAY', overlay: 'oppDrawer', opener: 'btn-opp-toggle' })
          }, oppOpen ? 'Esc 收起' : '← → 换对手 · 展开')
        ),
        !oppOpen
          ? [
            h('div', {
              className: 'opp-banner', style: { cursor: 'pointer' },
              title: '点击展开对手列表',
              onClick: () => S.dispatch({ type: 'OPEN_OVERLAY', overlay: 'oppDrawer', opener: 'btn-opp-toggle' })
            },
              h('img', { src: opp.banner, alt: opp.name }),
              h('span', { className: 'opp-banner-idx' }, `0${df.opponent + 1} / 04`)
            ),
            h('div', { className: 'opp-name-row' },
              h('span', { className: 'opp-name' }, opp.name),
              h('span', { className: 'opp-role' }, opp.role)
            )
          ]
          : h('div', { style: { marginBottom: '12px' } },
            D.OPPONENTS.map(o => h('button', {
              id: `opp-pick-${o.id}`,
              className: 'opp-pick-row kb-focus' + (o.id === df.opponent ? ' on' : ''),
              onClick: () => S.dispatch({ type: 'DF_SET_OPPONENT', id: o.id })
            },
              h('img', { className: 'opp-pick-thumb', src: o.banner, alt: o.name }),
              h('div', { style: { flex: '1', minWidth: '0' } },
                h('div', { className: 'num', style: { fontSize: '20px', fontWeight: '700' } }, o.name),
                h('div', { style: { fontSize: '13px', color: 'var(--text-2)' } }, o.role)
              ),
              o.id === df.opponent ? ic('check', '', 'var(--opp)') : null
            ))
          ),
        // 机动档
        h('div', { className: 'ctrl-row' },
          h('span', { className: 'ctrl-label' }, '机动'),
          h('div', { className: 'seg opp' },
            D.DOGFIGHT_DEFAULTS.styles.map(stName => h('button', {
              id: `df-style-${stName}`,
              className: 'kb-focus' + (df.style === stName ? ' on' : ''),
              onClick: () => S.dispatch({ type: 'DF_SET_STYLE', style: stName })
            }, stName))
          )
        ),
        // 固定翼对手副武器（单选）
        h('div', { className: 'ctrl-row' },
          h('span', { className: 'ctrl-label' }, '副武器'),
          h('div', { className: 'seg opp' },
            D.DOGFIGHT_DEFAULTS.aiJetStoresShort.map((sLabel, idx) => h('button', {
              id: `df-aistore-${idx}`,
              className: 'kb-focus' + (opp.isJet && df.aiJetStore === idx ? ' on' : ''),
              disabled: !opp.isJet,
              title: opp.isJet ? D.DOGFIGHT_DEFAULTS.aiJetStores[idx] : '只有固定翼对手可选副武器',
              onClick: () => opp.isJet && S.dispatch({ type: 'DF_SET_AI_STORE', idx })
            }, sLabel))
          )
        ),
        !opp.isJet ? h('div', { className: 'disabled-note' }, '只有固定翼对手可选副武器') : null,
        // 对手开火大开关行（两秒核心信息）
        h('button', {
          id: 'btn-df-fire',
          className: 'fire-row kb-focus' + (df.enemyFire ? '' : ' off'),
          'aria-pressed': String(df.enemyFire),
          onClick: () => S.dispatch({ type: 'DF_TOGGLE_FIRE' })
        },
          ic(df.enemyFire ? 'fire' : 'nofire', 'ic-26', df.enemyFire ? 'var(--fire-on)' : 'var(--fire-off)'),
          h('div', null,
            h('div', { className: 'fire-title' }, df.enemyFire ? '对手开火' : '对手不开火'),
            h('div', { className: 'fire-sub' }, df.enemyFire ? '会还击，被打中会掉血' : '只练跟飞和占位')
          ),
          h('span', { className: 'toggle-pill' })
        ),
        oppOpen ? h('div', { style: { marginTop: '12px', fontSize: '13px', color: 'var(--text-3)', display: 'flex', justifyContent: 'space-between' } },
          h('span', null, '双方 1,500 m 斜向入场'),
          h('span', { style: { color: 'var(--text-1)' } }, duration())
        ) : null
      )
    );

    const stageTitle = h('div', { className: 'stage-title-block' + (st.overlay === 'loadoutDrawer' ? ' hidden' : '') },
      h('div', { className: 'stage-big-name' }, ac.name),
      h('div', { className: 'stage-big-sub' }, `${ac.role} · 我开`)
    );

    const hint = !st.overlay
      ? h('div', { className: 'stage-hint' }, '拖动旋转 · 滚轮缩放 · 右键复位 · V 只看机体')
      : null;

    const drawer = st.overlay === 'loadoutDrawer'
      ? renderLoadoutDrawer(st, df.player, priIdx, secIdx,
        i => S.dispatch({ type: 'DF_SET_PRIMARY', idx: i }),
        i => S.dispatch({ type: 'DF_SET_SECONDARY', idx: i }))
      : null;

    const dock = h('div', { className: 'bottom-dock' },
      renderReleaseStrip([
        { id: 'strip-01', label: '机体', value: ac.name, sub: ac.role, onClick: () => document.getElementById(`veh-row-${df.player}`)?.focus() },
        {
          id: 'strip-02', label: '我的挂载', value: loadoutText, wide: true,
          active: st.overlay === 'loadoutDrawer',
          onClick: () => S.dispatch({ type: st.overlay === 'loadoutDrawer' ? 'CLOSE_OVERLAY' : 'OPEN_OVERLAY', overlay: 'loadoutDrawer', opener: 'strip-02' })
        },
        {
          id: 'strip-03', label: '对面', value: `${opp.name} · ${df.style}`,
          sub: df.enemyFire ? '对手开火' : '对手不开火',
          subCls: df.enemyFire ? 'fire-on' : 'fire-off',
          wide: true, active: oppOpen,
          onClick: () => S.dispatch({ type: oppOpen ? 'CLOSE_OVERLAY' : 'OPEN_OVERLAY', overlay: 'oppDrawer', opener: 'strip-03' })
        },
        { id: 'strip-04', label: '每轮', value: duration(), onClick: timeNext }
      ], '开始飞行', () => S.dispatch({ type: 'LAUNCH' })),
      renderFooter(st)
    );

    return [ctx, left, right, stageTitle, hint, drawer, dock];
  }

  /* =================== P0-02 AA 练习 H5c =================== */
  function renderSpecialSubBar(st, subtitle) {
    const subs = [
      { id: 'ground', label: '对地打击' },
      { id: 'pick', label: '摘车' },
      { id: 'aa', label: 'AA 练习' }
    ];
    return h('div', { className: 'context-row' },
      h('div', { className: 'context-left interactive' },
        h('div', { className: 'seg', style: { width: '380px' } },
          subs.map(sub => h('button', {
            id: `special-sub-${sub.id}`,
            className: 'kb-focus' + (st.specialSub === sub.id ? ' on' : ''),
            onClick: () => S.dispatch({ type: 'SET_SPECIAL_SUB', sub: sub.id })
          }, sub.label))
        ),
        h('span', { className: 'context-rule' }, subtitle)
      ),
      renderReplayControls(st)
    );
  }

  function renderAAHud(st) {
    const aa = st.aa;
    const takeoverKey = S.getActiveKeyBinding('aaIn', 'aaTakeover');

    const ctx = renderSpecialSubBar(st, '你开防空车，对面目前只有武直');

    const left = h('section', { className: 'left-rail interactive' },
      h('div', { className: 'sec-head' },
        h('div', { className: 'sec-title' }, '我开'),
        h('span', { className: 'sec-hint' }, 'AA 练习固定用车')
      ),
      h('button', {
        id: 'aa-veh-ro', className: 'veh-row on kb-focus',
        title: 'AA 练习由玩家驾驶 LAV-AA（只读）',
        onClick: () => S.dispatch({ type: 'OPEN_OVERLAY', overlay:'inspect' })
      },
        h('img', { className: 'veh-thumb', src: D.AA_CONFIG.thumb, alt: 'LAV-AA' }),
        h('div', { className: 'veh-info' },
          h('div', { className: 'veh-name' }, D.AA_CONFIG.vehicle),
          h('div', { className: 'veh-role' }, D.AA_CONFIG.vehicleRole)
        ),
        ic('lock', 'veh-mark lock')
      ),
      h('div', { className: 'panel', style: { marginTop: '14px' } },
        h('div', { style: { fontSize: '15px', color: 'var(--text-2)', marginBottom: '8px' } }, '机炮'),
        h('div', { className: 'seg', style: { marginBottom: '16px' } },
          D.AA_CONFIG.weapons.map(w => h('button', {
            id: `aa-gun-${w.replace(/\s+/g, '')}`,
            className: 'kb-focus' + (aa.gun === w ? ' on' : ''),
            onClick: () => S.dispatch({ type: 'AA_SET_GUN', gun: w })
          }, w))
        ),
        h('div', { style: { fontSize: '15px', color: 'var(--text-2)', marginBottom: '8px' } }, '导弹'),
        h('div', { className: 'seg' },
          D.AA_CONFIG.stores.map(s => h('button', {
            id: `aa-store-${s}`,
            className: 'kb-focus' + (aa.store === s ? ' on' : ''),
            onClick: () => S.dispatch({ type: 'AA_SET_STORE', store: s })
          }, s))
        ),
        aa.gunAutoTip
          ? h('div', {
            style: {
              marginTop: '14px', padding: '10px 12px',
              background: 'rgba(121,182,232,0.12)', borderLeft: '3px solid var(--info)',
              fontSize: '13px', color: 'var(--text-1)'
            }
          }, aa.gunAutoTip)
          : null
      ),
      h('button', {
        id: 'btn-aa-help', className: 'btn sm kb-focus',
        style: { width: '100%', marginTop: '12px', justifyContent: 'space-between' },
        onClick: () => window.AS.page('guide')
      }, '查看防空车操作（车内 / 车外）', ic('chev-r', 'ic-18'))
    );

    // 顶部居中辅助卡：天空属于哈夫克（辅助瞄准）
    const assistCard = h('section', { className: 'aa-assist-card interactive' },
      h('div', { className: 'aa-assist-title' }, '天空属于哈夫克（辅助瞄准）'),
      h('div', { className: 'seg' },
        D.AA_CONFIG.assist.map(a => h('button', {
          id: `aa-assist-${a.replace(/\s+/g, '')}`,
          className: 'kb-focus' + (aa.assist === a ? ' on' : ''),
          onClick: () => S.dispatch({ type: 'AA_SET_ASSIST', assist: a })
        }, a))
      ),
      h('div', { className: 'aa-assist-desc' }, D.AA_CONFIG.assistDesc[aa.assist]),
      aa.assist === '接管'
        ? h('div', { className: 'aa-takeover-bar' },
          ic('info', 'ic-18', takeoverKey === '未绑定' ? 'var(--warn)' : 'var(--info)'),
          '交回控制',
          keycap(takeoverKey),
          takeoverKey === '未绑定'
            ? h('button', {
              className: 'btn sm ghost', style: { color: 'var(--warn)', height: '24px' },
              onClick: () => S.dispatch({ type: 'OPEN_CONTROLS', tab: 'aaIn', opener: 'aa-assist-接管' })
            }, '去绑定')
            : h('span', null, '再按一次恢复接管')
        )
        : null
    );

    // 右侧对面卡：武直 + 机动 + 双方血量
    const hpSelfIdx = D.HEALTH_VALUES.indexOf(aa.hpSelf);
    const hpOppIdx = D.HEALTH_VALUES.indexOf(aa.hpOpp);
    const right = h('aside', { className: 'right-card interactive' },
      h('div', { className: 'panel accent-opp' },
        h('div', { className: 'sec-head' },
          h('div', { className: 'sec-title opp' }, '对面'),
          h('span', { className: 'sec-hint' }, '目前仅武直')
        ),
        h('div', { className: 'opp-banner' },
          h('img', { src: D.AA_CONFIG.oppBanner, alt: 'AH-1035D' })
        ),
        h('div', { className: 'opp-name-row', style: { marginBottom: '4px' } },
          h('span', { className: 'opp-name' }, 'AH-1035D'),
          h('span', { className: 'opp-role' }, '突击直升机')
        ),
        h('div', { style: { fontSize: '13px', color: 'var(--text-3)', marginBottom: '14px' } }, 'MH-33D · F-45A · CSV-35 未开放'),
        h('div', { style: { fontSize: '15px', color: 'var(--text-2)', marginBottom: '8px' } }, '机动'),
        D.AA_CONFIG.patterns.map(p => h('button', {
          id: `aa-pat-${p}`,
          className: 'radio-item kb-focus' + (aa.pattern === p ? ' on' : ''),
          style: aa.pattern === p ? { borderLeftColor: 'var(--opp)' } : null,
          onClick: () => S.dispatch({ type: 'AA_SET_PATTERN', pattern: p })
        },
          h('span', { style: { flex: '1' } }, p),
          aa.pattern === p ? ic('check', 'ic-18', 'var(--opp)') : null
        )),
        h('div', { style: { display: 'flex', alignItems: 'center', justifyContent: 'space-between', marginTop: '14px', gap: '8px' } },
          h('div', { className: 'stepper', style: { flex: '1' } },
            h('button', { className: 'kb-focus', disabled: hpSelfIdx <= 0, onClick: () => S.dispatch({ type: 'AA_STEP_HP', who: 'self', delta: -1 }) }, ic('chev-l', 'ic-18')),
            h('span', null, `我 ${fmtHp(aa.hpSelf)}`),
            h('button', { className: 'kb-focus', disabled: hpSelfIdx >= D.HEALTH_VALUES.length - 1, onClick: () => S.dispatch({ type: 'AA_STEP_HP', who: 'self', delta: 1 }) }, ic('chev-r', 'ic-18'))
          ),
          h('div', { className: 'stepper opp', style: { flex: '1' } },
            h('button', { className: 'kb-focus', disabled: hpOppIdx <= 0, onClick: () => S.dispatch({ type: 'AA_STEP_HP', who: 'opp', delta: -1 }) }, ic('chev-l', 'ic-18')),
            h('span', null, `对面 ${fmtHp(aa.hpOpp)}`),
            h('button', { className: 'kb-focus', disabled: hpOppIdx >= D.HEALTH_VALUES.length - 1, onClick: () => S.dispatch({ type: 'AA_STEP_HP', who: 'opp', delta: 1 }) }, ic('chev-r', 'ic-18'))
          )
        )
      )
    );

    const dock = h('div', { className: 'bottom-dock' },
      renderReleaseStrip([
        { id: 'aa-strip-01', label: '车辆', value: 'LAV-AA' },
        { id: 'aa-strip-02', label: '枪弹', value: `${aa.gun} · ${aa.store}`, wide: true },
        { id: 'aa-strip-03', label: '对面', value: 'AH-1035D', sub: aa.pattern, wide: true },
        { id: 'aa-strip-04', label: '辅助', value: aa.assist, subCls: aa.assist === '接管' ? 'self' : '' }
      ], '开始练习', () => S.dispatch({ type: 'LAUNCH' })),
      renderFooter(st)
    );

    right.firstChild.append(selectRow('难度','aa-level',['轻松','标准','困难'],st.live.level,i=>pick('level',i),true));
    const slope=h('div',{className:'deck-slope'},ic('info','ic-18'),'车头朝上坡，炮口就能抬得更高。');
    return [ctx, left, assistCard, right, slope, dock];
  }

  /* =================== P1 自定义训练 H1 =================== */
  function renderCustomHud(st) {
    const cu = st.custom;
    const ac = D.AIRCRAFT[cu.aircraft];
    const maps = S.getInstalledMapsForCourse(D.COURSE_IDS.custom);
    const hpIdx = D.HEALTH_VALUES.indexOf(cu.hpSelf);
    const rpIdx = D.RESPAWN_SECONDS.indexOf(cu.respawn);

    const ctx = h('div', { className: 'context-row' },
      h('div', { className: 'context-left interactive' },
        ic('map', 'ic-18', 'var(--text-2)'),
        maps.map(m => h('button', {
          id: `custom-map-${m.id}`,
          className: 'btn sm kb-focus' + (cu.mapId === m.id ? ' pri' : ''),
          onClick: () => S.dispatch({ type: 'CUSTOM_SET_MAP', mapId: m.id })
        }, m.name, m.deployCount ? ` · ${m.deployCount} 部署` : ''))
      ),
      renderReplayControls(st)
    );

    const left = renderAircraftRail(st, cu.aircraft, id => S.dispatch({ type: 'CUSTOM_SET_AIRCRAFT', id }));

    const right = h('aside', { className: 'right-card wide interactive' },
      h('div', { className: 'panel accent-self threats-panel' },
        h('div', { className: 'sec-head', style: { marginBottom: '10px' } },
          h('div', { className: 'sec-title' }, '来袭与规则'),
          h('span', { className: 'sec-hint' }, cu.threats.length ? `已开 ${cu.threats.length} 项` : '自由飞行')
        ),
        h('div', { style: { fontSize: '13px', color: 'var(--text-2)', marginBottom: '6px' } }, '预设（9 档）'),
        h('div', { style: { display: 'flex', flexWrap: 'wrap', gap: '6px', marginBottom: '14px' } },
          Object.keys(D.THREAT_PRESETS).map(p => h('button', {
            id: `preset-${p}`,
            className: 'btn sm kb-focus' + (cu.preset === p ? ' pri' : ''),
            style: { height: '30px', padding: '0 10px', fontSize: '13px' },
            onClick: () => S.dispatch({ type: 'CUSTOM_SET_PRESET', preset: p })
          }, p))
        ),
        h('div', { style: { fontSize: '13px', color: 'var(--text-2)', marginBottom: '6px' } }, '来袭多选（地载哈气与 AA 30 机炮独立，可全关）'),
        h('div', { style: { display: 'grid', gridTemplateColumns: '1fr 1fr', gap: '6px', marginBottom: '14px' } },
          D.THREAT_ITEMS.map(t => {
            const on = cu.threats.includes(t.id);
            return h('button', {
              id: `threat-${t.id}`,
              className: 'chk-row kb-focus' + (on ? ' checked' : ''),
              style: { padding: '7px 10px', fontSize: '14px' },
              onClick: () => S.dispatch({ type: 'CUSTOM_TOGGLE_THREAT', id: t.id })
            }, h('span', { className: 'chk-box' }, on ? ic('check', 'ic-18') : null), t.label);
          })
        ),
        h('div', { style: { display: 'flex', gap: '10px', alignItems: 'center' } },
          h('div', { className: 'stepper', style: { flex: '1' } },
            h('button', { className: 'kb-focus', disabled: hpIdx <= 0, onClick: () => S.dispatch({ type: 'CUSTOM_STEP_HP', delta: -1 }) }, ic('chev-l', 'ic-18')),
            h('span', null, `血量 ${fmtHp(cu.hpSelf)}`),
            h('button', { className: 'kb-focus', disabled: hpIdx >= D.HEALTH_VALUES.length - 1, onClick: () => S.dispatch({ type: 'CUSTOM_STEP_HP', delta: 1 }) }, ic('chev-r', 'ic-18'))
          ),
          h('div', { className: 'stepper', style: { flex: '1.3' } },
            h('button', { className: 'kb-focus', disabled: rpIdx <= 0, onClick: () => S.dispatch({ type: 'CUSTOM_STEP_RESPAWN', delta: -1 }) }, ic('chev-l', 'ic-18')),
            h('span', null, `重生 ${fmtRespawn(cu.respawn)}`),
            h('button', { className: 'kb-focus', disabled: rpIdx >= D.RESPAWN_SECONDS.length - 1, onClick: () => S.dispatch({ type: 'CUSTOM_STEP_RESPAWN', delta: 1 }) }, ic('chev-r', 'ic-18'))
          )
        )
      )
    );

    const stageTitle = h('div', { className: 'stage-title-block' },
      h('div', { className: 'stage-big-name' }, ac.name),
      h('div', { className: 'stage-big-sub' }, `${ac.role} · ${S.getMapName(cu.mapId)}`)
    );

    const dock = h('div', { className: 'bottom-dock' },
      renderReleaseStrip([
        { label: '地图', value: window.AirshiftDOM.literal(S.getMapName(cu.mapId)) },
        { label: '机体', value: ac.name, sub: ac.role },
        { label: '来袭', value: cu.threats.length ? `${cu.preset}（${cu.threats.length} 项）` : '来袭全关（自由飞行）', wide: true },
        { label: '血量 / 重生', value: `${fmtHp(cu.hpSelf)} · ${fmtRespawn(cu.respawn)}`, wide: true }
      ], '开始训练', () => S.dispatch({ type: 'LAUNCH' })),
      renderFooter(st)
    );

    right.firstChild.append(selectRow('敌方开火','custom-fire',['关闭','开启'],+st.live.firing,i=>{if(i!==+st.live.firing)pick('fire',1);},true));
    left.append(mapTools(st));if(ac.main.length)left.append(gearButton(st));
    return [ctx, left, right, stageTitle, dock];
  }

  /* =================== P1 飞行教学 H3 =================== */
  function renderLessonHud(st) {
    const ls = st.lesson;
    const ac = D.AIRCRAFT[ls.aircraft];
    const list = st.live.courses;
    const counts=st.live.counts;
    const ctx = h('div', { className: 'context-row' },
      h('div', { className: 'context-left' },
        ic('book', 'ic-18', 'var(--text-2)'),
        h('span', { className: 'context-rule' }, '先选机型，再选动作。页面显示当前键位。')
      ),
      renderReplayControls(st)
    );

    const left = renderAircraftRail(st, ls.aircraft, id => S.dispatch({ type: 'LESSON_SET_AIRCRAFT', id }), null, '1. 先选机型', counts);

    const right = h('aside', { className: 'right-card wide interactive' },
      h('div', { className: 'panel accent-self', style: { display: 'flex', flexDirection: 'column', maxHeight: '610px' } },
        h('div', { className: 'sec-head', style: { marginBottom: '10px' } },
          h('div', { className: 'sec-title' }, `2. 再选动作 · ${list.length} 项`),
          h('span', { className: 'sec-hint' }, ac.name)
        ),
        h('div', { className:'lesson-list',style: { overflowY: 'auto', flex: '1', marginBottom: '12px' } },
          list.map((name, i) => h('button', {
            id: `lesson-item-${i}`,
            className: 'radio-item kb-focus' + (i === ls.selectedIdx ? ' on' : ''),
            onClick: () => S.dispatch({ type: 'LESSON_SELECT', idx: i })
          },
            h('span', { className: 'num', style: { color: 'var(--text-3)', width: '24px' } }, String(i + 1).padStart(2, '0')),
            h('span', { style: { flex: '1' } }, name)
          ))
        ),
        h('div', { style: { background: 'rgba(11,15,18,0.6)', padding: '12px', fontSize: '13px', color: 'var(--text-2)' } },
          h('div', { style: { marginBottom: '6px', color: 'var(--text-1)' } }, window.AirshiftDOM.literal(window.AirshiftDOM.copy(st.live.lessonTip,true))),
          h('div', { style: { display: 'flex', gap: '12px', alignItems: 'center' } },
            '本课操作',keycap(st.live.lessonKeys)
          )
        )
      )
    );

    const dock = h('div', { className: 'bottom-dock' },
      h('div', { className: 'strip-row interactive' },
        h('div', { className: 'strip-cells' },
          h('div', { className: 'strip-cell' }, h('div', { className: 'strip-meta' }, h('span', { className: 'strip-dot' }), '01 机型'), h('div', { className: 'strip-val' }, ac.name)),
          h('div', { className: 'strip-cell flex-wide' }, h('div', { className: 'strip-meta' }, h('span', { className: 'strip-dot' }), '02 科目'), h('div', { className: 'strip-val' }, `${String(ls.selectedIdx + 1).padStart(2, '0')} · ${list[ls.selectedIdx]}`))
        ),
        h('button', {
          className: 'btn lg kb-focus', style: { height: '100%', width: '190px' },
          id:'lesson-demo',onClick: () => S.dispatch({ type: 'LAUNCH',demo:true })
        }, '看动作演示'),
        h('button', {
          id: 'btn-start-primary', className: 'start-btn kb-focus', style: { width: '280px' },
          onClick: () => S.dispatch({ type: 'LAUNCH' })
        }, h('span', { className: 'start-btn-left' }, ic('heading', 'ic-26'), '开始实操'), keycap('Enter', true))
      ),
      renderFooter(st)
    );

    return [ctx, left, right, dock];
  }

  /* =================== P1 趣味挑战 H4 =================== */
  const levels=['轻松','标准','困难'];
  const timeNext=()=>pick('duration',({0:120,120:300,300:0})[window.AS.st.live.duration]);
  const selectRow=(label,id,options,chosen,run,opp=false)=>h('div',{className:'ctrl-row'},
    h('span',{className:'ctrl-label'},label),seg(id,options,chosen,run,opp));
  const deckTitle=(name,description)=>h('div',{className:'stage-title-block'},
    h('div',{className:'stage-big-name'},name),h('div',{className:'stage-big-sub'},description));
  const option=(label,value,click)=>h('button',{className:'field-action kb-focus',onClick:click},
    h('span',null,label),h('strong',null,value),ic('chev-r','ic-18'));
  function mapTools(st){
    const x=st.live;
    return h('div',{className:'panel range-tools'},
      x.map!==0?h('div',{className:'note-line'},ic('map','ic-18'),x.routes+' 个部署点'):null,
      (x.map>0&&x.course===2||x.course===9&&x.drop||x.course===5&&x.swarm)?
        selectRow('模型','map-hd',['低模','高模'],+x.hd,i=>pick('hd',i)):null,
      selectRow('画质','map-quality',['低','中','高'],x.quality,i=>pick('quality',i)));
  }
  function gearButton(st){
    const x=st.live,k=x.craft,ac=D.AIRCRAFT[k];
    if(!ac.main.length)return null;
    return btn('gear-craft',[ic('cube','ic-18'),h('span',null,'我的挂载'),ic('chev-r','ic-18')],
      ()=>st.overlay==='loadoutDrawer'?window.AS.close():window.AS.overlay('loadoutDrawer'),'wide-action',
      {title:ac.main[x.primary[k]]+' + '+ac.secondary[x.secondary[k]]});
  }
  function stepper(label,id,values,value,format){
    const i=values.indexOf(value);
    const arrow=d=>h('button',{className:'kb-focus',id:id+(d>0?'-next':'-prev'),disabled:values[i+d]===undefined,
      'aria-label':(d>0?'增加':'减少')+label,onClick:()=>step(id,values,value,d)},ic(d>0?'chev-r':'chev-l','ic-18'));
    return h('div',{className:'stepper fill'},arrow(-1),h('span',null,label+' '+format(value)),arrow(1));
  }
  function slider(label,id,low,high,value,unit){
    const indicator=h('output',null,value+unit);
    return h('label',{className:'deck-slider'},h('span',null,label),
      h('input',{type:'range',min:low,max:high,value,id:'slider-'+id,step:1,
        onInput:e=>indicator.textContent=e.target.value+unit,onChange:e=>pick(id,+e.target.value)}),indicator);
  }
  function groundMap(st,drop){
    const x=st.live,k=drop?1:2,field=drop?'drop':'swarm',name=drop?'攀升':'航天基地';
    const options=[drop?'自制图':'霜湾群岛'];
    if(x.installed[k])options.push(name);
    return h('div',{className:'field-group'},h('div',{className:'field-label'},'训练地图'),
      seg(field+'-map',options,+(drop?x.drop:x.swarm),i=>pick(field,i?k:0)),
      !x.installed[k]?btn('locate-map',[ic('download','ic-18'),'去工坊找地图'],()=>window.Market.open('maps',false,drop?'iceland':'spacecenter'),'link sm'):null);
  }
  function renderChallengeHud(st){
    const x=st.live,v=x.arcade,ch=D.CHALLENGES[x.course-5],ac=D.AIRCRAFT[x.craft];
    const ctx=h('div',{className:'context-row'},h('div',{className:'context-left interactive'},
      seg('chal-sub',D.CHALLENGES.map(c=>c.name),x.course-5,i=>changeCourse(5+i))),renderReplayControls(st));
    const left=renderAircraftRail(st,x.craft,i=>pick('craft',i));
    if(x.swarm&&x.course===5)left.append(mapTools(st));
    const right=h('aside',{className:'right-card interactive'},h('div',{className:'panel accent-opp'},
      head(ch.name,'',true),h('div',{className:'opp-banner'},h('img',{src:ch.banner,alt:ch.name})),
      h('p',{className:'deck-hint'},ch.rule),
      h('div',{className:'challenge-target'},h('strong',null,v.name),
        x.course===5?(v.personnel+' 名射手  ·  '+(x.free?'不限时练习':'规避 '+v.quota+' 枚')):v.seconds+' 秒内通过 '+v.quota+' / '+v.rings+' 环'),
      selectRow('难度','trial-level',levels,x.tier,i=>pick('tier',i),true),
      x.course===5?[groundMap(st,false),selectRow('计时','swarm-time',[v.seconds+' 秒','不限时'],+x.free,i=>pick('free',i))]:
        h('div',{className:'note-line'},ic('flag','ic-18'),'尽量穿环心，漏一个环加 4 秒。'),
      h('div',{className:'record-row'},'本机最佳',h('strong',{className:'num'},x.points?x.points.toLocaleString()+'  '+'★'.repeat(x.stars):'—'))));
    const dock=h('div',{className:'bottom-dock'},renderReleaseStrip([
      {label:'挑战',value:ch.name},{label:'机体',value:ac.name,sub:ac.role},
      {label:'难度',value:levels[x.tier]},{label:x.course===5?'地图':'规则',value:x.course===5?(x.swarm?'航天基地':'霜湾群岛'):x.course===7?'双 AA · 仅机炮':'绕岛穿环',wide:true}
    ],x.course===5&&x.free?'开始练习':'开始挑战',()=>window.AS.launch()),renderFooter(st));
    return [ctx,left,right,deckTitle(ac.name,ac.role),dock];
  }
  function renderSpecialOtherHud(st){
    const x=st.live,drop=x.course===9,ac=D.AIRCRAFT[x.craft],target=x.targets[x.target];
    const ctx=renderSpecialSubBar(st,drop?'空投落地之前，击毁目标':'选好车型和车速，再练进场与拉起');
    const left=renderAircraftRail(st,x.craft,i=>pick('craft',i),drop?{1:'仅武直或固定翼',3:'无挂载'}:{3:'无挂载'});
    if(drop&&x.drop)left.append(mapTools(st));
    if(ac.main.length)left.append(gearButton(st));
    const card=h('div',{className:'panel accent-opp'},
      head(drop?'空投车辆':'地面目标','6 种车型',true),
      h('div',{className:'target-grid'},x.targets.map((t,i)=>h('button',{
        id:'target-'+i,className:'target kb-focus'+(x.target===i?' on':''),
        onClick:()=>pick('target',i),'aria-pressed':String(x.target===i)},
        h('img',{src:'assets/project/Deck'+(15+i)+'.png',alt:''}),h('span',null,t.name)))),
      drop?[groundMap(st,true),selectRow('落点','drop-site',x.sites,x.site,i=>pick('location',i)),
        selectRow('叫车','drop-call',['3 秒后自动','手动'],+x.manual,i=>pick('manual',i)),
        h('p',{className:'deck-hint'},x.manual?['按 ',keycap(x.markKey),' 标记叫车。']:null,'伞降 10 秒，反推 1.5 秒。'),
        h('div',{className:'note-line warn'},target.aa?'AA 落地后还能打。0.5 秒后它会用德穆兰 Pro 还击。':'载具一落地，本轮挑战就结束。')]:
        [selectRow('状态','ground-state',['静止','移动'],+x.moving,i=>pick('moving',i)),
         slider('车速','speed',5,85,x.speed,' km/h'),
         target.aa?[selectRow('还击','aa-return',['关闭','开启'],+x.shootBack,i=>pick('return',i),true),slider('准度','accuracy',0,100,x.accuracy,'%')]:null,
         h('div',{className:'pair'},stepper('血量','hp',x.hpValues,x.hp,fmtHp),stepper('重生','respawn',x.delays.slice(1),x.delay,fmtRespawn)),
         option('每轮时长',duration(),timeNext)]);
    const right=h('aside',{className:'right-card wide interactive'},card);
    const dock=h('div',{className:'bottom-dock'},renderReleaseStrip([
      {label:'机体',value:ac.name,sub:ac.role},
      {label:'挂载',wide:true,value:ac.main[x.primary[x.craft]]+' + '+ac.secondary[x.secondary[x.craft]],onClick:()=>document.getElementById('gear-craft')?.click()},
      {label:drop?'空投':'地面目标',value:target.name},
      {label:drop?'落点':'移动',value:drop?x.sites[x.site]:x.moving?x.speed+' km/h':'静止',
       sub:drop?(x.drop?'攀升':'自制图'):null}
    ],'开始训练',()=>window.AS.launch()),renderFooter(st));
    return [ctx,left,right,deckTitle(ac.name,ac.role),dock];
  }

  /* 机库总装配 */
  function renderHangarPage(st) {
    const isInspect = st.overlay === 'inspect';
    const isLaunching = st.overlay === 'launchTransition';
    const wrap = h('div', {
      style: { position: 'absolute', inset: '0' },
      className: isLaunching ? 'launching-out' : ''
    });


    wrap.appendChild(renderStage(st));
    wrap.appendChild(h('div', { className: 'scrim-top' }));
    wrap.appendChild(h('div', { className: 'scrim-bottom' }));

    if (isInspect) {
      const v = getActiveStageVehicle(st);
      wrap.appendChild(h('div', { className: 'inspect-hud' },
        h('div', { className: 'inspect-top' },
          h('div', { className: 'num', style: { fontSize: '40px', fontWeight: '700', lineHeight: '42px' } }, v.name),
          h('div', { style: { fontSize: '16px', color: 'var(--text-2)' } }, v.role)
        ),
        h('div', { className: 'inspect-bottom interactive' },
          h('button', { className: 'btn sm kb-focus', onClick: () => S.dispatch({ type: 'CLOSE_OVERLAY' }) }, keycap('Esc'), '返回'),
          h('button', { className: 'btn sm kb-focus', onClick: () => S.dispatch({ type: 'CLOSE_OVERLAY' }) }, keycap('V'), '显示界面'),
          h('span', null, '拖动旋转 · 滚轮缩放 · 右键复位')
        )
      ));
      return wrap;
    }

    wrap.appendChild(renderHangarTopbar(st));
    const hud = h('div', { className: 'hangar-hud' });
    const inner = h('div', { className: 'shell-inner' });

    let parts;
    if (st.hangarTab === 'dogfight') parts = renderDogfightHud(st);
    else if (st.hangarTab === 'special' && st.specialSub === 'aa') parts = renderAAHud(st);
    else if (st.hangarTab === 'custom') parts = renderCustomHud(st);
    else if (st.hangarTab === 'lesson') parts = renderLessonHud(st);
    else if (st.hangarTab === 'challenge') parts = renderChallengeHud(st);
    else parts = renderSpecialOtherHud(st);

    for (const p of parts) if (p) inner.appendChild(p);
    if(st.overlay==='loadoutDrawer'&&st.live.course!==3){
      const x=st.live;
      inner.querySelector('.stage-title-block')?.classList.add('hidden');
      inner.append(renderLoadoutDrawer(st,x.craft,x.primary[x.craft],x.secondary[x.craft],i=>pick('main',i),i=>pick('alt',i)));
    }
    if(!st.overlay&&!inner.querySelector('.stage-hint')&&st.live.course!==10)
      inner.append(h('div',{className:'stage-hint'},'拖动旋转 · 滚轮缩放 · 右键复位 · V 检视'));
    hud.appendChild(inner);
    wrap.appendChild(hud);

    // 出击过渡视觉（0–440 ms 可按 Esc 打断）
    if (isLaunching && st.launching) {
      wrap.appendChild(h('div', { className: 'launch-sweep' + (st.launching.phase === 'sweep' || st.launching.phase === 'blackout' ? ' go' : '') }));
      wrap.appendChild(h('div', { className: 'launch-blackout' + (st.launching.phase === 'blackout' || st.launching.phase === 'fade' ? ' on' : '') }));
      if (st.launching.phase !== 'blackout') {
        wrap.appendChild(h('div', { className: 'launch-cancel-hint' }, keycap('Esc'), '取消出击'));
      }
    }

    return wrap;
  }

  window.AirshiftViewsHangar = { renderHangarPage };
})();
