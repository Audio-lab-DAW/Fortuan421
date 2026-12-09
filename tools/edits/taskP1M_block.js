/* P1M (9 Dec 2026): the Push 1 follows the mapping made in the Push 1 editor (tools/push1-editor). Outside every other Push wrapper.
   A button whose action is the editor's default for it keeps the proven Push code (and gets the editor's light); any other action runs here. */
const P1M={D:__P1M_DATA__,wv:[],sent:{},st:{pm:'note',km:'device',mod:''},warn:{},lv:{}};
P1M.by={cc:{},nt:{},id:{}};for(const c of P1M.D.ctl){const o={id:c[0],k:c[1],note:!!c[2],num:c[3],led:c[4],grp:c[5],idx:c[6]};P1M.by.id[o.id]=o;(o.note?P1M.by.nt:P1M.by.cc)[o.num]=o}
P1M.use=()=>!(UI.p1m&&UI.p1m.off);
P1M.map=()=>UI.p1m&&UI.p1m.map?UI.p1m:P1M.D;
P1M.layers=(mod)=>{const s=P1M.st,m=mod==null?s.mod:mod,o=[];if(m)o.push('p:'+s.pm+'|'+m,'k:'+s.km+'|'+m,'all|'+m);o.push('p:'+s.pm+'|','k:'+s.km+'|','all|');return o};
P1M.get=(id,M)=>{M=M||P1M.map();for(const k of P1M.layers()){const e=M.map[k]&&M.map[k][id];if(e)return e}return null};
/* the buttons the old Push code already runs on their own CC: with the editor's default action they keep using it */
P1M.LEG=new Set(['play','rec','stop','metro','tap','undo','new','dup','delete','quantize','device','vol','pan','mute','solo','in','out','left','right','up','down','shift','scales','note','accent','octdn','octup','user','session']);
P1M.legacy=(id)=>{if(!P1M.LEG.has(id))return false;const a=P1M.get(id),b=P1M.get(id,P1M.D);return!!a&&!!b&&a.a===b.a};
P1M.vis=sel=>{const e=document.querySelector(sel);return!!e&&!!(e.offsetWidth||e.offsetHeight)&&!e.hidden};
P1M.run=id=>{const a=SCM.get(id);if(a)a.run()};
P1M.say=(k,t)=>{if(P1M.warn[k])return;P1M.warn[k]=1;try{toast(t)}catch(e){}};
P1M.trk=(d,i)=>{const b=p1b(d);return S.tracks[b.tb+i]};
/* going to a place in Fortuan when a mode button is pressed */
P1M.show=(d,w)=>{try{
  if(w==='device'){if(!P1M.vis('#fxin'))P1M.run('devs')}
  else if(w==='volume'||w==='pan'){if(!P1M.vis('#mixWin'))P1M.run('mixer')}
  else if(w==='track'){if(typeof hczOpen==='function')hczOpen()}
  else if(w==='clip'){P1M.run('pianoroll')}
  else if(w==='browse'){P1M.run('browser')}}catch(e){console.error('Fortuan 4:2:1 Push 1 mapping',e)}};
P1M.ACT={
  play:()=>P1M.run('play'),stop:()=>P1M.run('stop'),record:()=>P1M.run('rec'),loop:()=>P1M.run('loop'),metro:()=>P1M.run('click'),tap:(d)=>p1bTap(p1b(d)),
  stopall:()=>P1M.run('stop'),tostart:()=>P1M.run('home'),follow:()=>P1M.run('follow'),follow2:()=>P1M.run('follow'),
  undo:()=>undo(),redo:()=>redo(),delete:()=>p1bDelClip(),duplicate:()=>p1bDup(),quantize:()=>P1M.run('quant'),quantstr:()=>P1M.run('quant'),
  newtrack:()=>P1M.run('newmidi'),newaudio:()=>P1M.run('newaudio'),split:()=>P1M.run('split'),addfx:()=>P1M.run('fxbrowser'),
  openmixer:()=>P1M.run('mixer'),openbrowser:()=>P1M.run('browser'),openpiano:()=>P1M.run('pianoroll'),zoomIn:()=>P1M.run('zoomin'),zoomOut:()=>P1M.run('zoomout'),
  tmutesel:()=>P1M.run('mute'),tsolosel:()=>P1M.run('solo'),clipmute:()=>P1M.run('clipmute'),
  m_device:(d)=>{p1b(d).em='dev';P1M.st.km='device';P1M.show(d,'device')},
  m_volume:(d)=>{p1b(d).em='vol';P1M.st.km='vol';P1M.show(d,'volume')},
  m_pan:(d)=>{p1b(d).em='pan';P1M.st.km='pan';P1M.show(d,'pan')},
  m_track:(d)=>{P1M.st.km='track';P1M.show(d,'track')},m_clip:(d)=>{P1M.st.km='clip';P1M.show(d,'clip')},m_browse:(d)=>{P1M.st.km='browse';P1M.show(d,'browse')},
  m_scales:()=>{P1M.st.km='scales'},m_note:()=>{P1M.st.pm='note'},m_session:()=>{P1M.st.pm='session'},m_drum:()=>{P1M.st.pm='drum'},
  tsel:(d,c)=>{const t=P1M.trk(d,c.idx);if(t)selectTrack(t.id)},
  tarm:(d,c)=>{const t=P1M.trk(d,c.idx);if(!t)return;const b=p1b(d),o=b.lr;b.lr='arm';p1bLower(b,t);b.lr=o},
  tmute:(d,c)=>{const t=P1M.trk(d,c.idx);if(!t)return;const b=p1b(d),o=b.lr;b.lr='mute';p1bLower(b,t);b.lr=o},
  tsolo:(d,c)=>{const t=P1M.trk(d,c.idx);if(!t)return;const b=p1b(d),o=b.lr;b.lr='solo';p1bLower(b,t);b.lr=o},
  row_mute:(d)=>{const b=p1b(d);b.lr=b.lr==='mute'?'arm':'mute'},row_solo:(d)=>{const b=p1b(d);b.lr=b.lr==='solo'?'arm':'solo'},
  tprev:()=>{const k=S.tracks.findIndex(t=>t.id===selT),t=S.tracks[Math.max(0,k-1)];if(t)selectTrack(t.id)},
  tnext:()=>{const k=S.tracks.findIndex(t=>t.id===selT),t=S.tracks[Math.min(S.tracks.length-1,k+1)];if(t)selectTrack(t.id)},
  bankL:(d)=>{const b=p1b(d);b.tb=Math.max(0,b.tb-8)},bankR:(d)=>{const b=p1b(d);b.tb=Math.min(Math.max(0,Math.floor((S.tracks.length-1)/8)*8),b.tb+8)},
  mastersel:()=>{P1M.run('mixer')},
  dprev:(d)=>{const P=p1bParams(d);if(P.i>=0)p1b(d).dev[selT]=Math.max(0,P.i-1)},dnext:(d)=>{const P=p1bParams(d);if(P.i>=0)p1b(d).dev[selT]=Math.min(P.devs.length-1,P.i+1)},
  dbankL:(d)=>{const P=p1bParams(d);if(P.i>=0)p1b(d).bk[selT+':'+P.i]=Math.max(0,P.bank-1)},dbankR:(d)=>{const P=p1bParams(d);if(P.i>=0)p1b(d).bk[selT+':'+P.i]=Math.min(P.nb-1,P.bank+1)}
};
/* is the light "on" */
P1M.on=(d,c,a)=>{const b=p1b(d),s=P1M.st;
  switch(a){case'play':return!!play.on;case'record':return!!REC.on;case'metro':return!!S.click;
    case'm_device':return b.em==='dev';case'm_volume':return b.em==='vol';case'm_pan':return b.em==='pan';
    case'm_track':case'm_clip':case'm_browse':case'm_scales':return s.km==={m_track:'track',m_clip:'clip',m_browse:'browse',m_scales:'scales'}[a];
    case'm_note':return s.pm==='note';case'm_session':return s.pm==='session'||!!(d.p1&&d.p1.ses);case'm_drum':return s.pm==='drum';
    case'shift':return!!b.shift;case'row_mute':return b.lr==='mute';case'row_solo':return b.lr==='solo';
    case'tsel':{const t=P1M.trk(d,c.idx);return!!t&&t.id===selT}case'tarm':{const t=P1M.trk(d,c.idx);return!!t&&!!t.arm}
    case'tmute':{const t=P1M.trk(d,c.idx);return!!t&&!!t.mute}case'tsolo':{const t=P1M.trk(d,c.idx);return!!t&&!!t.solo}}
  return!!(P1M.flash&&P1M.flash[c.id])};
/* lights: bright when off but usable, the editor's own look when on; a wave glow steps through the shades the Push has */
P1M.levels=(led,v)=>{if(led==='single')return[0,1,127];if(led==='bi'){const g=Math.floor(((v.v|0)-1)/6)*6;return[0,g+1,g+4]}
  const k=v.c|0;if(k===3||k<=2&&k>0)return[0,1,2,3];if(k>=4&&k<=63){const g=k-((k-4)%4);return[0,g+3,g+2,g+1]}return[0,k]};
P1M.WSEC=[4,2.5,1.6,1,.6,1.2];
P1M.RB=[5,9,13,17,21,25,29,33,37,41,45,49,53,57];   /* rainbow: palette colours around the colour wheel, one full turn per period */
P1M.val=(d,c,v)=>{if(!v)return 0;if(c.led==='rgb'){if(v.c===-1){const t=P1M.trk(d,c.idx);return t?p1Col(t.color):0}return v.c|0}
  if(c.led==='single')return v.v===4?127:v.v|0;return v.v|0};
function p1mLights(d){if(!d||!d.p1||ctlOff(d)||!P1M.use())return;const wv=[];
  for(const c of Object.values(P1M.by.id)){if(c.k!=='b')continue;const e=P1M.get(c.id);const num=c.num,st=0xB0;
    if(!e||e.a==='none'){if(P1M.sent[num]!==0){P1M.sent[num]=0;p1Raw(d,[st,num,0])}continue}
    if((c.grp==='up'||c.grp==='lo')&&!P1M.trk(d,c.idx)){if(P1M.sent[num]!==0){P1M.sent[num]=0;p1Raw(d,[st,num,0])}continue}
    let on=P1M.on(d,c,e.a),v=on?(e.on||e.off):e.off;
    if(e.a==='tsel'&&c.led==='rgb'&&v){const t=P1M.trk(d,c.idx);v=Object.assign({},v,{c:t?p1Col(t.color):0})}   /* a track's own colour, as in the song */if(!v){if(P1M.sent[num]!==0){P1M.sent[num]=0;p1Raw(d,[st,num,0])}continue}
    const sm=c.led==='rgb'&&v.an==='smooth'&&c.grp==='lo';
    if(sm&&UI.p1m&&UI.p1m.nosmooth)v=Object.assign({},v,{an:'dimwave'});
    else if(sm){const t=P1M.trk(d,c.idx),m=t&&/^#?([0-9a-f]{6})$/i.exec(String(t.color||'').trim());if(m){const n=parseInt(m[1],16),pc=p1Col(t.color);if(P1M.sent[num]!==pc){P1M.sent[num]=pc;p1Raw(d,[st,num,pc])}wv.push({sm:true,num,n:64+c.idx,rgb:[n>>16&255,n>>8&255,n&255],ws:v.ws});continue}}
    const rb=c.led==='rgb'&&v.an==='rainbow';if(rb){wv.push({num,lv:P1M.RB,ws:v.ws,rb:true});continue}
    const wave=c.led==='rgb'?(v.an==='wave'||v.an==='dimwave'||v.an==='smooth'):!!v.wv,val=P1M.val(d,c,v);
    if(wave&&val>0){let lv=P1M.levels(c.led,c.led==='rgb'?{c:val}:v);if(v.an==='dimwave'&&lv.length>2)lv=lv.slice(lv.length>3?2:1);wv.push({num,lv,ws:v.ws});continue}
    if(c.led==='rgb'&&v.an&&v.an!=='wave'&&val>0){if(P1M.sent[num]!==val){P1M.sent[num]=val;p1Raw(d,[st,num,val])}p1Raw(d,[st|((v.an==='pulse'?6:11)+Math.min(4,v.sp|0)),num,v.an==='blink'?0:Math.max(1,val)]);continue}
    if(P1M.sent[num]!==val){P1M.sent[num]=val;p1Raw(d,[st,num,val])}}
  P1M.wv=wv;P1M.dev=d;if(wv.length&&!P1M.iv)P1M.iv=setInterval(P1M.tick,30);if(!wv.length&&P1M.iv){clearInterval(P1M.iv);P1M.iv=0}}
P1M.tick=()=>{const d=P1M.dev;if(!d||!d.p1||ctlOff(d)||!P1M.use()){clearInterval(P1M.iv);P1M.iv=0;return}const t=performance.now()/1000;
  for(const w of P1M.wv){if(w.sm){const per=P1M.WSEC[w.ws==null?1:w.ws],ph=(1-Math.cos(2*Math.PI*t/per))/2,f=Math.pow(.35+.65*ph,2.2),q='s'+Math.round(f*48);
      if(P1M.sent[w.num]===q)continue;P1M.sent[w.num]=q;const hx=x=>{const y=Math.round(x*f);return[(y>>4)&15,y&15]};p1Raw(d,P1.SX.concat([4,0,8,w.n,0],hx(w.rgb[0]),hx(w.rgb[1]),hx(w.rgb[2]),[0xF7]));continue}
    const per=P1M.WSEC[w.ws==null?1:w.ws],ph=w.rb?(t/per)%1:(1-Math.cos(2*Math.PI*t/per))/2,L=w.lv,val=L[Math.min(L.length-1,Math.floor(ph*L.length))];
    if(P1M.sent[w.num]===val)continue;P1M.sent[w.num]=val;p1Raw(d,[0xB0,w.num,val])}};
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{if(d&&d.p1&&P1M.use()){P1M.sent={};p1mLights(d)}}catch(e){console.error('Fortuan 4:2:1 Push 1 mapping',e)}return r}}
/* messages: a button runs its mapped action */
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg,_a=pf.attach,_y=pf.bye;
  pf.attach=function(d){P1M.sent={};P1M.wv=[];return _a.apply(this,arguments)};pf.bye=function(d){clearInterval(P1M.iv);P1M.iv=0;return _y.apply(this,arguments)};
  pf.msg=function(d,a){const st=d.p1,s=a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on||c!==0xB0||!P1M.use())return _m.apply(this,arguments);
    const n=a[1],ct=P1M.by.cc[n];if(!ct||ct.k!=='b')return _m.apply(this,arguments);if(p1fMapped(d,'cc',s&15,n,true))return _m.apply(this,arguments);
    const on=a[2]>0,e=P1M.get(ct.id);
    if(ct.id==='shift'||ct.id==='select'||ct.id==='delete'){P1M.st.mod=on?ct.id:(P1M.st.mod===ct.id?'':P1M.st.mod);if(ct.id==='shift')return _m.apply(this,arguments)}
    if(!e||e.a==='none'){return}
    const leg=P1M.legacy(ct.id);
    if(on&&P1M.ACT[e.a]&&/^m_/.test(e.a)&&leg){try{P1M.ACT[e.a](d,ct)}catch(er){console.error(er)}}   /* mode buttons: also go to the place in Fortuan, then the old code does the rest */
    if(leg)return _m.apply(this,arguments);
    if(!on)return;AQO.g=performance.now();
    const f=P1M.ACT[e.a];if(!f){P1M.say(e.a,'The Push action "'+e.a+'" is not built into Fortuan yet.');return}
    try{f(d,ct)}catch(er){console.error('Fortuan 4:2:1 Push 1 mapping',er)}
    p1All();return}}
/* Settings: the mapping from the editor */
function p1mBox(){const b=CTL.host,w=b&&b.querySelector('.p1set');if(!w||w.querySelector('.p1mbox'))return;
  const x=document.createElement('div');x.className='p1mbox';x.style.cssText='display:flex;gap:8px;align-items:center;flex-wrap:wrap;padding:4px';
  const src=UI.p1m&&UI.p1m.map?'your editor mapping':'the built-in mapping (the editor defaults)';
  x.innerHTML='<label style="display:flex;gap:6px;align-items:center"><input type="checkbox" id="p1mUse"'+(P1M.use()?' checked':'')+'> Follow the Push 1 editor mapping</label><span style="opacity:.7">Using '+src+'.</span>'+
    '<label style="display:flex;gap:6px;align-items:center" title="The selected track pulses in its exact colour with many brightness steps (exact RGB message). Turn off if your Push stays steady."><input type="checkbox" id="p1mSm"'+(UI.p1m&&UI.p1m.nosmooth?'':' checked')+'> Smooth pulse</label><button type="button" data-p1m="load">Load mapping file…</button><button type="button" data-p1m="def">Back to built-in</button><input type="file" accept=".json,application/json" hidden id="p1mFile">';
  const bar=w.querySelector('.cbar');if(bar)bar.before(x);else w.prepend(x);
  x.addEventListener('change',e=>{if(e.target.id==='p1mUse'){e.stopPropagation();UI.p1m=Object.assign({},UI.p1m||{},{off:!e.target.checked});saveUI();P1M.sent={};p1All()}
    if(e.target.id==='p1mSm'){e.stopPropagation();UI.p1m=Object.assign({},UI.p1m||{},{nosmooth:!e.target.checked});saveUI();P1M.sent={};p1All()}
    if(e.target.id==='p1mFile'){e.stopPropagation();const f=e.target.files[0];if(!f)return;f.text().then(t=>{try{const j=JSON.parse(t);if(j.v!==1||!j.map)throw 0;UI.p1m=Object.assign({},j,{off:false});saveUI();P1M.sent={};p1All();x.remove();p1mBox();toast('Push 1 mapping loaded.')}catch(er){toast('That file is not a Push 1 editor mapping.')}})}});
  x.addEventListener('click',e=>{const t=e.target.closest('[data-p1m]');if(!t)return;e.stopPropagation();if(t.dataset.p1m==='load')x.querySelector('#p1mFile').click();else{UI.p1m=null;saveUI();P1M.sent={};p1All();x.remove();p1mBox()}})}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{p1mBox()}catch(e){console.error('Fortuan 4:2:1 Push 1 mapping',e)}return r}}
