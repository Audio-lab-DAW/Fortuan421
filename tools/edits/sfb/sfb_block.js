/* ===== task SFB (Ilja, 12 Dec 2026): Settings rebuilt. One fixed-size window, ten tabs with sub-pages instead of scrolling, a "Removed" drawer
   at the bottom of every tab (what was taken out; each item can be brought back), the app's design language (light-engine keys, sunk-in screens,
   textured plates), glass only behind the side rail. Every control keeps its id and its code: the cards stay in their old sections (search,
   Reset this page, ST5.go and the quick routes keep working), this layer only decides which cards a sub-page shows and how the window looks.
   UI.sfbX=false brings the old Settings window back (after a reload). ===== */
const SFB={done:false,tab:'general',sub:{},
 I:{general:'<path d="M4 5h7M15 5h1M4 10h2M10 10h6M4 15h9"/><circle cx="13" cy="5" r="1.8"/><circle cx="8" cy="10" r="1.8"/><circle cx="15" cy="15" r="1.8"/>',
  look:'<path d="M10 3a7 7 0 1 0 0 14c1 0 1.5-.8 1.5-1.5s-.6-1.2-.6-2c0-.8.7-1.5 1.5-1.5H14a3 3 0 0 0 3-3c0-3.3-3.1-6-7-6z"/><circle cx="6.6" cy="9.6" r=".9" fill="currentColor"/><circle cx="9" cy="6.5" r=".9" fill="currentColor"/><circle cx="13" cy="7" r=".9" fill="currentColor"/>',
  perf:'<path d="M3.5 14a6.5 6.5 0 1 1 13 0"/><path d="M10 14l3.2-4.6"/><circle cx="10" cy="14" r="1.2" fill="currentColor"/>',
  keys:'<rect x="2" y="5.5" width="16" height="9.5" rx="2"/><path d="M5 8.6h1M8 8.6h1M11 8.6h1M14 8.6h1M6 12h8"/>',
  arrange:'<rect x="2.5" y="4" width="8" height="3.4" rx="1"/><rect x="7" y="8.6" width="10" height="3.4" rx="1"/><rect x="4" y="13.2" width="6" height="3.4" rx="1"/><path d="M13 3v14"/>',
  mixer:'<path d="M5 3v14M10 3v14M15 3v14"/><rect x="3.3" y="10" width="3.4" height="2.6" rx=".8"/><rect x="8.3" y="5.5" width="3.4" height="2.6" rx=".8"/><rect x="13.3" y="12" width="3.4" height="2.6" rx=".8"/>',
  audio:'<path d="M3 12V8M6.5 15V5M10 13V7M13.5 16V4M17 11V9"/>',
  record:'<circle cx="10" cy="10" r="6.5"/><circle cx="10" cy="10" r="2.6" fill="currentColor"/>',
  project:'<path d="M3 6.5A1.5 1.5 0 0 1 4.5 5H8l1.6 2h5.9A1.5 1.5 0 0 1 17 8.5v6A1.5 1.5 0 0 1 15.5 16h-11A1.5 1.5 0 0 1 3 14.5z"/>',
  export:'<path d="M10 3v9M6.5 8.5L10 12l3.5-3.5M4 15.5h12"/>'},
 /* id, name, colour, sub-pages: [id, name, old section, cards ('*' = every card of the section not named by another sub-page)] */
 T:[['general','General','#c9ced8',[['start','Start and help','general',['h:Help while you work','h:Closing projects','h:About','h:Performance']],['routes','Quick routes','general',['#st16Rt']],['backup','Backup','general',['#st7Bk','#st18Fx']]]],
  ['look','Look','#ff7fb8',[['theme','Theme','appearance',['.stfsc','#tmBox','#lfPhCard']],['glass','Glass','appearance',['.st5sec']],['layout','Layout','appearance',['.stfl']],['colours','Colours','appearance','*']]],
  ['perf','Performance','#3ecf8e',[['perf','Performance','perf','*']]],
  ['keys','Shortcuts','#f59ad0',[['keys','Shortcuts','keys','*']]],
  ['arrange','Arrange','#b583ff',[['zoom','Zoom and scroll','nav',['h:Zoom style','.st5zs']],['playhead','Playhead','nav','*'],['editing','Editing','editing','*']]],
  ['mixer','Mixer','#38d6c4',[['mixer','Mixer','mixer',['#st5Mx','h:Mixer']],['meters','Level meters','mixer','*']]],
  ['audio','Audio','#6fb1ff',[['devices','Devices','audio',['#st11Dev','#st10Now','#st13Safe','#sfbMon']],['engine','Engine','audio','*'],['dac','Interface and DAC','dac','*']]],
  ['record','Record and MIDI','#ff6b6b',[['rec','Recording','recording','*'],['midi','Controllers','midi','*']]],
  ['project','Project','#ffa24a',[['file','File','files',['h:Current project','h:Autosave','h:Inside a .421 file','h:Where files are saved']],['song','Song','files','*']]],
  ['export','Export','#ffd15c',[['export','Export','export','*']]]],
 /* what was taken out: key, tab, name, why, selector(s). UI.sfbBack[key]=1 brings one back. */
 R:[['genPerf','general','Performance link card','It only pointed at the Performance tab, which is one click away in the side rail.','general|h:Performance'],
  ['genDev','general','Developer: measure scrolling and automation drawing','Measuring tools for building the app, not settings. They also run from the performance report.','general|#gvDev,#lfRow'],
  ['lookLinks','look','Picture buttons to Playhead look and Fader design','Two links to other tabs; the tabs are in the side rail (Arrange > Playhead, Mixer > Mixer).','appearance|#lfPhCard'],
  ['edPr','arrange','Piano roll note','A text card without any setting: the piano roll keeps its options in its own header.','editing|#st5Pr'],
  ['mxDoor','mixer','"The mixer" link card','Two buttons that close Settings and open the mixer; the mixer has its own button in the transport bar.','mixer|#st5Mx'],
  ['dacExcl','audio','Exclusive use of the DAC','An explanation of something the app cannot do, not a setting.','dac|hh:Exclusive use of the DAC'],
  ['recIn','record','Inputs link card','It only pointed at Audio > Interface and DAC.','recording|#st5In'],
  ['recLat','record','Latency link card','It only pointed at Audio > Engine.','recording|#st5Lat'],
  ['recCtl','record','MIDI controllers link card','The controllers are now the second page of this tab.','recording|#st5Ctl'],
  ['prjIn','project','Inside a .421 file','An explanation, not a setting.','files|h:Inside a .421 file'],
  ['prjWhere','project','Where files are saved','An explanation, not a setting.','files|h:Where files are saved'],
  ['expLink','export','Link to Project','A line that only pointed at the Project tab.','export|.pmlink']],
 on(){return UI.sfbX!==false},
 open(){openSettings()},go(t,s){ST5.go(t,s)},back(){return UI.sfbBack||{}},
 sec(pg){return document.querySelector('#setBody>section[data-page="'+pg+'"]')},
 find(pg,sel){const s=SFB.sec(pg);if(!s)return[];if(sel.startsWith('hh:')){const t=sel.slice(3),o=[];for(const h of s.querySelectorAll('h4'))if(h.textContent.trim().startsWith(t)){o.push(h);if(h.nextElementSibling)o.push(h.nextElementSibling)}return o}if(sel.startsWith('h:')){const t=sel.slice(2);return[...s.children].filter(c=>{const h=c.querySelector('h4');return h&&h.textContent.trim().startsWith(t)})}
  return[...s.querySelectorAll(sel)]},
 tabOf(id){return SFB.T.find(t=>t[0]===id)},
 /* which tab and sub-page shows this card of an old section */
 where(pg,card){for(const t of SFB.T)for(const s of t[3])if(s[2]===pg&&(!card||card.dataset.sfbS===t[0]+'.'+s[0]))return[t[0],s[0]];for(const t of SFB.T)for(const s of t[3])if(s[2]===pg)return[t[0],s[0]];return null},
 build(){if(SFB.done||!SFB.on())return;const set=document.getElementById('set'),nav=document.getElementById('setNav'),body=document.getElementById('setBody'),grid=set&&set.querySelector('.setgrid');
  if(!set||!nav||!body||!grid||typeof ST5!=='object'||!ST5.done)return;SFB.done=true;set.classList.add('sfb');const sh=set.querySelector('.setw');sh.style.width='';sh.style.height='';
  /* Monitoring (balance, mono, swap) and Protection (the safety limiter) leave the long DAC page for a card on Audio > Devices */
  try{const A=SFB.sec('audio'),mg=document.getElementById('ifdMonG'),pr=SFB.find('dac','h:Protection')[0];if(A&&(mg||pr)){const c=document.createElement('div');c.className='sbox';c.id='sfbMon';c.innerHTML='<h4>Monitoring and protection</h4>';
    if(mg){const h=mg.previousElementSibling;if(h&&h.tagName==='H4')h.remove();c.appendChild(mg)}if(pr){const h=pr.querySelector('h4');if(h)h.remove();while(pr.firstChild)c.appendChild(pr.firstChild);pr.remove()}A.appendChild(c)}}catch(e){}
  SFB.assign();
  /* the side rail */
  const ic=k=>'<i class="sfbI"><svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">'+SFB.I[k]+'</svg></i>';
  const rail=document.createElement('div');rail.id='sfbRail';rail.setAttribute('role','tablist');rail.innerHTML=SFB.T.map(t=>'<button type="button" role="tab" class="sfbN" data-sfb="'+t[0]+'" style="--sfc:'+t[2]+'">'+ic(t[0])+'<span>'+t[1]+'</span></button>').join('');
  const atom=nav.querySelector('.navAtom');atom?atom.before(rail):nav.appendChild(rail);
  /* the page head: title, sub-pages, reset */
  const head=document.createElement('div');head.id='sfbHead';head.innerHTML='<b id="sfbT"></b><div id="sfbSub" role="tablist"></div><span id="sfbHr"></span>';grid.insertBefore(head,body);
  try{const tp=body.querySelector('.scTop');if(tp)head.insertBefore(tp,head.querySelector('#sfbHr'))}catch(e){}
  try{const rs=document.getElementById('st7Pg');if(rs)head.querySelector('#sfbHr').appendChild(rs)}catch(e){}
  /* the Removed drawer */
  const dr=document.createElement('div');dr.id='sfbRm';dr.innerHTML='<button type="button" id="sfbRmB" aria-expanded="false"><svg viewBox="0 0 12 12" aria-hidden="true"><path d="M3 4.5l3 3 3-3" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg><span>Removed from this tab</span><em id="sfbRmN"></em></button><div id="sfbRmL" hidden></div>';
  body.after(dr);
  {const pl=document.createElement('div');pl.id='sfbPlate';sh.prepend(pl)}
  try{const rst=document.getElementById('genReset');if(rst)nav.appendChild(rst)}catch(e){}
  body.addEventListener('click',e=>{const q=e.target.closest('.sfbQ');if(q){q.parentNode.classList.toggle('sfbHintOn');e.preventDefault();e.stopPropagation()}});
  rail.addEventListener('click',e=>{const b=e.target.closest('[data-sfb]');if(b)SFB.show(b.dataset.sfb)});
  head.addEventListener('click',e=>{const k=e.target.closest('[data-sfbkg]');if(k){SFB.kg=+k.dataset.sfbkg;SFB.keys();document.getElementById('setBody').scrollTop=0;return}const b=e.target.closest('[data-sfbs]');if(b)SFB.show(SFB.tab,b.dataset.sfbs)});
  dr.addEventListener('click',e=>{if(e.target.closest('#sfbRmB')){const l=document.getElementById('sfbRmL'),o=l.hidden;l.hidden=!o;document.getElementById('sfbRmB').setAttribute('aria-expanded',o?'true':'false');dr.classList.toggle('open',o);SFB.lit();return}
   const b=e.target.closest('[data-sfbk]');if(b){UI.sfbBack=UI.sfbBack||{};if(UI.sfbBack[b.dataset.sfbk])delete UI.sfbBack[b.dataset.sfbk];else UI.sfbBack[b.dataset.sfbk]=1;try{saveUI()}catch(x){}SFB.gone();SFB.drawer();SFB.lit()}});
  /* the old doors keep working: ST5.show / ST5.go land on the right tab and sub-page */
  const _sh=ST5.show;ST5.show=function(t,quiet){const r=_sh.apply(this,arguments);try{if(!SFB.busy){const w=SFB.where(ST5.cur);if(w){const cur=SFB.tabOf(SFB.tab),keep=cur&&cur[3].find(s=>s[0]===SFB.sub[SFB.tab]&&s[2]===ST5.cur);SFB.paint(keep?SFB.tab:w[0],keep?keep[0]:w[1])}}}catch(e){}return r};
  const _go=ST5.go;ST5.go=function(t,sel){const r=_go.apply(this,arguments);try{let el=null;if(sel)el=typeof sel==='string'?document.querySelector(sel):sel;if(!el&&ST5A[t])el=document.querySelector(ST5A[t][1]);const c=el&&el.closest('#setBody>section>*');if(c&&c.dataset.sfbS){const[a,b]=c.dataset.sfbS.split('.');SFB.show(a,b)}}catch(e){}return r};
  SFB.gone();
  try{if(window.LSP_HOOKS&&LSP_HOOKS.room){LSP_HOOKS.material('#set.sfb .setw','matte');/* task SFT (Ilja, 15 Dec): the light's grain and the lit tab's pool reached into the page area under the tab strip; height 0 cuts the whole page area out of the light, the wells inside keep their own rim */LSP_HOOKS.relief('#set.sfb #setBody',0);LSP_HOOKS.relief('#set.sfb .sbox,#set.sfb #st5Strip,#set.sfb .setsrch',-2);LSP_HOOKS.relief('#set.sfb .sfbN,#set.sfb .sfbS',2.5);
    LSP_HOOKS.room({sel:'#set.sfb .setw',lit:'#set.sfb .sfbN.on,#set.sfb .sfbS.on,#set.sfb #setDone',own:true,matte:true})}}catch(e){}
  const w=SFB.where(ST5.cur)||['general','start'];SFB.show(w[0],SFB.sub[w[0]]||w[1])},
 /* every card learns its sub-page (again on every open: other blocks add their cards late) */
 assign(){for(const t of SFB.T){for(const s of t[3])if(s[3]!=='*')for(const q of s[3])for(const el of SFB.find(s[2],q)){const c=el.parentNode===SFB.sec(s[2])?el:el.closest('#setBody>section>*');if(c&&!c.dataset.sfbS)c.dataset.sfbS=t[0]+'.'+s[0]}}
  for(const t of SFB.T){for(const s of t[3])if(s[3]==='*'){const S=SFB.sec(s[2]);if(S)for(const c of S.children)if(!c.dataset.sfbS)c.dataset.sfbS=t[0]+'.'+s[0]}}},
 /* long explanations fold behind a small ? on their card */
 hints(){for(const c of document.querySelectorAll('#setBody .sbox,#setBody .pmhero')){if(c.querySelector(':scope>.sfbQ'))continue;if(!c.querySelector('p.hint,.glnote'))continue;if(c.querySelector('.sbox'))continue;const b=document.createElement('button');b.type='button';b.className='sfbQ';b.textContent='?';b.title='Show or hide the explanation';b.setAttribute('aria-label','Explanation');c.prepend(b)}},
 gone(){const bk=UI.sfbBack||{};for(const[k,,, ,q]of SFB.R){const[pg,sel]=q.split('|');for(const el of SFB.find(pg,sel))el.classList.toggle('sfbGone',!bk[k])}},
 drawer(){const L=SFB.R.filter(r=>r[1]===SFB.tab),bk=UI.sfbBack||{},dr=document.getElementById('sfbRm');if(!dr)return;dr.hidden=!L.length;
  document.getElementById('sfbRmN').textContent=L.length?String(L.length):'';
  document.getElementById('sfbRmL').innerHTML=L.map(r=>'<div class="sfbRi'+(bk[r[0]]?' back':'')+'"><span><b>'+esc(r[2])+'</b><small>'+esc(r[3])+'</small></span><button type="button" data-sfbk="'+r[0]+'" aria-pressed="'+(bk[r[0]]?'true':'false')+'">'+(bk[r[0]]?'Back in the tab':'Bring back')+'</button></div>').join('')},
 paint(tab,sub){const t=SFB.tabOf(tab);if(!t)return;const s=t[3].find(x=>x[0]===sub)||t[3][0];SFB.tab=tab;SFB.sub[tab]=s[0];const set=document.getElementById('set');set.dataset.sfbTab=tab;set.dataset.sfbSub=s[0];set.style.setProperty('--sfc',t[2]);
  for(const b of document.querySelectorAll('#sfbRail .sfbN')){const on=b.dataset.sfb===tab;b.classList.toggle('on',on);b.setAttribute('aria-selected',on?'true':'false')}
  document.getElementById('sfbT').textContent=t[1];
  document.getElementById('sfbSub').innerHTML=t[3].length>1?t[3].map(x=>'<button type="button" role="tab" class="sfbS'+(x[0]===s[0]?' on':'')+'" data-sfbs="'+x[0]+'" aria-selected="'+(x[0]===s[0])+'">'+x[1]+'</button>').join(''):'';
  SFB.assign();SFB.gone();SFB.hints();const S=SFB.sec(s[2]),key=tab+'.'+s[0];if(S)for(const c of S.children)c.classList.toggle('sfbOff',!!c.dataset.sfbS&&c.dataset.sfbS!==key);
  try{if(tab==='keys')scRender();else if(s[0]==='playhead')phPrevRun()}catch(e){}
  const body=document.getElementById('setBody');if(body)body.scrollTop=0;SFB.drawer();SFB.lit()},
 /* Shortcuts: one page at a time (chips in the page head; a long group is cut into pages of 32); a search shows every group that matches */
 keys(){const box=document.getElementById('scBody'),sub=document.getElementById('sfbSub');if(!box||!sub||SFB.tab!=='keys')return;const gs=[...box.querySelectorAll('.scg')],q=(document.getElementById('scQ')||{}).value||'',N=32,P=[];
  gs.forEach((g,gi)=>{const n=g.querySelectorAll('.scr').length,k=Math.max(1,Math.ceil(n/N));for(let i=0;i<k;i++)P.push([gi,i,k,Math.min(N,n-i*N)])});
  if(SFB.kg==null||SFB.kg>=P.length)SFB.kg=0;const all=!!q.trim(),cur=P[SFB.kg]||[0,0,1];box.classList.toggle('sfbAll',all);
  gs.forEach((g,gi)=>{g.classList.toggle('sfbOff',!all&&gi!==cur[0]);[...g.querySelectorAll('.scr')].forEach((r,ri)=>r.classList.toggle('sfbOff',!all&&gi===cur[0]&&Math.floor(ri/N)!==cur[1]))});
  sub.innerHTML=all?'':P.map((p,i)=>{const g=gs[p[0]],b=g.querySelector('.sch b');return'<button type="button" class="sfbS sfbK'+(i===SFB.kg?' on':'')+'" data-sfbkg="'+i+'" style="--sfc:'+(g.style.getPropertyValue('--c')||'#f59ad0')+'">'+esc(b?b.textContent:'')+(p[2]>1?' '+(p[1]+1):'')+'<em>'+p[3]+'</em></button>'}).join('');SFB.lit()},
 show(tab,sub){const t=SFB.tabOf(tab);if(!t)return;const s=t[3].find(x=>x[0]===(sub||SFB.sub[tab]))||t[3][0];SFB.busy=true;try{ST5.show(s[2])}finally{SFB.busy=false}SFB.paint(tab,s[0])},
 lit(){try{window.LSP_HOOKS&&LSP_HOOKS.touch&&LSP_HOOKS.touch()}catch(e){}}};
{const _o=openSettings;openSettings=function(){const r=_o.apply(this,arguments);try{if(SFB.done)SFB.paint(SFB.tab,SFB.sub[SFB.tab]);else SFB.build()}catch(e){console.error('task SFB',e)}return r}}
{const _r=scRender;scRender=function(){const r=_r.apply(this,arguments);try{if(SFB.done)SFB.keys()}catch(e){}return r}}
/* the glass engine frosts only the side rail of the new Settings window (about a fifth of it), not the whole sheet */
{const _gc=glfCands;glfCands=function(n){const L=_gc.apply(this,arguments);try{if(SFB.done&&UI.sfbGl!==false){const sh=document.querySelector('#set.sfb>.sheet'),nv=document.getElementById('setNav');if(sh&&nv)for(const c of L)if(c[0]===sh)c[0]=nv}}catch(e){}return L}}
window.SFB=SFB;
/* ===== end task SFB ===== */
