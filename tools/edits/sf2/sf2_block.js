/* ===== task SF2 (Ilja, 12 Dec 2026): Settings, second round, on top of task SFB.
   1. Mixer tab: a small picture of two channels and the master. Every part of it is one of the switches: it fades when the switch is off,
      a click on the part flips the switch, the pointer on a switch lights its part. The width and fader sliders resize the picture.
   2. Shortcuts tab: a keyboard you can read (pick a modifier layer, every key shows its command's icon in its group's colour, the list of the
      layer below), and the long Editing and Windows lists cut by meaning (Edit, Clips and timeline, Notes and launcher, Sound and mixing,
      Windows, Insight views, Themes and devices) instead of "Editing 1, 2, 3". Every page has its own icon and colour.
   3. Performance tab: the two background switches are one control with three choices; Glass level (Look > Glass) goes to the Removed drawer,
      because the Performance slider already sets it; "Background freeze" says what it freezes.
   Everything is built when its tab opens and changes only on a click: no loop, no timer. UI.sf2X=false switches the round off (after a reload). ===== */
const SF2={kl:null,
 KP:[['transport','Transport','#3ecf8e','M6 4l10 6-10 6z',a=>a.g==='transport'],
  ['project','Project and files','#4c8dff','M4 3h10l3 3v11H4zM7 3v5h6V3',a=>a.g==='project'],
  ['edit','Edit','#f5c84c','M4 14l9-9 3 3-9 9H4zM11 7l3 3',a=>a.g==='edit'&&!a.id.includes('.')],
  ['clips','Clips and timeline','#ff9a3c','M2.5 5h8v3.4h-8zM7 9.6h10V13H7zM4 14.2h6v3H4z',a=>a.g==='edit'&&/^(clip|arr|time|auto|snap|tools|lt)\./.test(a.id)],
  ['notes','Notes and launcher','#ff6b6b','M8 15V5l8-2v10M8 15a2 2 0 1 1-4 0 2 2 0 0 1 4 0zM16 13a2 2 0 1 1-4 0 2 2 0 0 1 4 0z',a=>a.g==='edit'&&/^(note|midi|chord|ses|rec)\./.test(a.id)],
  ['sound','Sound and mixing','#38d6c4','M5 3v14M10 3v14M15 3v14M3.3 10h3.4M8.3 6h3.4M13.3 13h3.4',a=>a.g==='edit'],
  ['view','Windows','#b583ff','M3 4h14v12H3zM3 8h14M8 8v8',a=>a.g==='view'&&(!a.id.includes('.')||/^(view|mix)\./.test(a.id))],
  ['insight','Insight views','#6fb1ff','M3 16l4-6 3 3 4-8 3 5M3 17h14',a=>a.g==='view'&&/^(ni|arr)\./.test(a.id)],
  ['make','Themes and devices','#c9ced8','M10 3a7 7 0 1 0 0 14c1 0 1.5-.8 1.5-1.5s-.6-1.2-.6-2c0-.8.7-1.5 1.5-1.5H14a3 3 0 0 0 3-3c0-3.3-3.1-6-7-6z',a=>a.g==='view'],
  ['help','Help and tools','#ff7fb8','M10 17a7 7 0 1 0 0-14 7 7 0 0 0 0 14zM8 8a2 2 0 1 1 3 1.7c-.7.4-1 .9-1 1.6M10 14v.5',a=>true]],
 KBI:'M3 5.5h14a1 1 0 0 1 1 1v7.5a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1V6.5a1 1 0 0 1 1-1zM5 8.6h1M8 8.6h1M11 8.6h1M14 8.6h1M6 12h8',
 on(){return UI.sf2X!==false&&SFB.on()},
 A(id){if(!SF2.am){SF2.am=new Map();for(const a of SCA)SF2.am.set(a.id,a)}return SF2.am.get(id)},
 pageOf(a){for(const p of SF2.KP)if(p[4](a))return p;return SF2.KP[2]},
 /* ---------- Shortcuts: the keyboard ---------- */
 ROWS:[[['Esc','Escape'],['F1','F1'],['F2','F2'],['F3','F3'],['F4','F4'],['F5','F5'],['F6','F6'],['F7','F7'],['F8','F8'],['F9','F9'],['F10','F10'],['F11','F11'],['F12','F12'],['Home','Home'],['End','End']],
  [['`','`'],['1','1'],['2','2'],['3','3'],['4','4'],['5','5'],['6','6'],['7','7'],['8','8'],['9','9'],['0','0'],['-','-'],['=','='],['⌫','Backspace',2]],
  [['⇥','Tab',1.5],['Q','Q'],['W','W'],['E','E'],['R','R'],['T','T'],['Y','Y'],['U','U'],['I','I'],['O','O'],['P','P'],['[','['],[']',']'],['\\','\\',1.5]],
  [['⇪','CapsLock',1.8],['A','A'],['S','S'],['D','D'],['F','F'],['G','G'],['H','H'],['J','J'],['K','K'],['L','L'],[';',';'],["'","'"],['↵','Enter',2.2]],
  [['⇧','Shift',2.3,1],['Z','Z'],['X','X'],['C','C'],['V','V'],['B','B'],['N','N'],['M','M'],[',',','],['.','.'],['/','/'],['⇧','Shift',2.7,1]],
  [['⌃','Ctrl',1.4,1],['⌥','Alt',1.4,1],['⌘','Mod',1.7,1],['','Space',4.8],['⌘','Mod',1.7,1],['←','ArrowLeft'],['↑','ArrowUp'],['↓','ArrowDown'],['→','ArrowRight']]],
 OKK:/^(Mod|Shift|Alt|Ctrl|[A-Za-z0-9]|F\d{1,2}|Space|Home|End|Delete|Backspace|Enter|Tab|Escape|Arrow(Left|Right|Up|Down)|[,.\/;'\[\]\\`=\-?])$/,
 layers(){const L={};for(const a of SCA){const b=scBind(a);if(!b)continue;const ps=b.split('+');if(!ps.every(p=>SF2.OKK.test(p)))continue;
   let m=['Mod','Ctrl','Alt','Shift'].filter(x=>ps.includes(x));const ks=ps.filter(p=>!/^(Mod|Shift|Alt|Ctrl)$/.test(p));
   for(let k of ks){let mm=m;if(k==='?'){k='/';if(!mm.includes('Shift'))mm=mm.concat('Shift')}if(k.length===1)k=k.toUpperCase();if(k==='Delete')k='Backspace';const lk=mm.join('+');const o=L[lk]=L[lk]||{};(o[k]=o[k]||[]).push(a)}}
  return L},
 kbHost(){let h=document.getElementById('sf2Kb');if(h)return h;const box=document.getElementById('scBody');if(!box)return null;h=document.createElement('div');h.id='sf2Kb';h.hidden=true;box.before(h);
  h.addEventListener('click',e=>{const ly=e.target.closest('[data-sf2l]');if(ly){SF2.kl=ly.dataset.sf2l;SF2.kb();return}const k=e.target.closest('[data-sf2a]');if(k)SF2.goRow(k.dataset.sf2a)});
  h.addEventListener('mouseover',e=>{const k=e.target.closest('[data-sf2a]'),id=k?k.dataset.sf2a:'';if(id===SF2.hv)return;SF2.hv=id;for(const x of h.querySelectorAll('.hl'))x.classList.remove('hl');if(id)for(const x of h.querySelectorAll('[data-sf2a="'+id+'"]'))x.classList.add('hl')});
  return h},
 kb(){const h=SF2.kbHost();if(!h)return;const L=SF2.layers(),ks=Object.keys(L).sort((a,b)=>(a?1:0)-(b?1:0)||Object.keys(L[b]).length-Object.keys(L[a]).length);if(SF2.kl==null||!(SF2.kl in L))SF2.kl=L['Mod']?'Mod':ks[0]||'';
  const cur=L[SF2.kl]||{},mods=SF2.kl?SF2.kl.split('+'):[],nm=k=>k?scShow(k).join(' '):'Plain keys';
  let s='<div class="sf2L" role="tablist" aria-label="Modifier keys">'+ks.map(k=>'<button type="button" role="tab" class="sf2Lb'+(k===SF2.kl?' on':'')+'" data-sf2l="'+esc(k)+'" aria-selected="'+(k===SF2.kl)+'"><b>'+esc(nm(k))+'</b><em>'+Object.keys(L[k]).length+'</em></button>').join('')+'<span class="sf2Lh">Pick the keys you hold. Click a key or a line to change it.</span></div><div class="sf2B">';
  for(const row of SF2.ROWS){s+='<div class="sf2R'+(row===SF2.ROWS[0]?' fn':'')+'">';for(const[lab,key,w,mod]of row){const as=mod?null:cur[key],a=as&&as[0],p=a&&SF2.pageOf(a),held=mod&&mods.includes(key);
    s+='<'+(a?'button type="button"':'span')+' class="sf2k'+(a?' has':'')+(mod?' mod':'')+(held?' held':'')+'" style="--w:'+(w||1)+(p?';--c:'+p[2]:'')+'"'+(a?' data-sf2a="'+esc(a.id)+'" title="'+esc(scShow(scBind(a)).join(' ')+'   '+as.map(x=>x.l).join(' / '))+'"':'')+'><em>'+esc(lab)+'</em>'+(a?'<i>'+KIC(a.ic||p[3])+'</i><small>'+esc(a.l)+'</small>'+(as.length>1?'<u>+'+(as.length-1)+'</u>':''):'')+'</'+(a?'button':'span')+'>'}s+='</div>'}
  const all=[];for(const k in cur)for(const a of cur[k])if(!all.includes(a))all.push(a);all.sort((a,b)=>SF2.KP.indexOf(SF2.pageOf(a))-SF2.KP.indexOf(SF2.pageOf(b)));
  s+='</div><div class="sf2G">'+all.map(a=>{const p=SF2.pageOf(a);return'<button type="button" class="sf2g" data-sf2a="'+esc(a.id)+'" style="--c:'+p[2]+'"><i>'+KIC(a.ic||p[3])+'</i><span>'+esc(a.l)+'</span><kbd>'+scShow(scBind(a)).map(esc).join(' ')+'</kbd></button>'}).join('')+'</div>';
  h.innerHTML=s;SF2.hv=''},
 goRow(id){const a=SF2.A(id);if(!a)return;const p=SF2.pageOf(a),P=SF2.pages();SFB.kg=Math.max(0,P.findIndex(x=>x[0]===p[0]));SFB.keys();const r=document.querySelector('#scBody .scr[data-id="'+CSS.escape(id)+'"]');if(r){r.classList.add('sf2Fl');r.scrollIntoView({block:'nearest'});setTimeout(()=>r.classList.remove('sf2Fl'),1600)}},
 pages(){const box=document.getElementById('scBody'),cnt={};if(box)for(const r of box.querySelectorAll('.scr')){const a=SF2.A(r.dataset.id),p=a?SF2.pageOf(a):SF2.KP[2];r._p=p[0];cnt[p[0]]=(cnt[p[0]]||0)+1;const ic=r.querySelector('.nic');if(ic&&ic._c!==p[2]){ic._c=p[2];ic.style.setProperty('--ic',p[2])}}
  SF2.cnt=cnt;return[['kb','Keyboard','#f59ad0',SF2.KBI]].concat(SF2.KP.filter(p=>cnt[p[0]]))},
 keys(){const box=document.getElementById('scBody'),sub=document.getElementById('sfbSub');if(!box||!sub||SFB.tab!=='keys')return;const q=(document.getElementById('scQ')||{}).value||'',all=!!q.trim(),P=SF2.pages();
  if(SFB.kg==null||SFB.kg>=P.length)SFB.kg=0;const cur=P[SFB.kg][0],kbOn=!all&&cur==='kb',h=SF2.kbHost();box.classList.toggle('sfbAll',all);box.classList.toggle('sfbOff',kbOn);if(h){h.hidden=!kbOn;if(kbOn)SF2.kb()}
  for(const g of box.querySelectorAll('.scg')){let n=0;for(const r of g.querySelectorAll('.scr')){const off=!all&&r._p!==cur;r.classList.toggle('sfbOff',off);if(!off)n++}g.classList.toggle('sfbOff',!all&&!n);if(!all&&n){const p=P[SFB.kg];g.style.setProperty('--c',p[2])}}
  sub.innerHTML=all?'':P.map((p,i)=>'<button type="button" class="sfbS sfbK sf2K'+(i===SFB.kg?' on':'')+'" data-sfbkg="'+i+'" style="--sfc:'+p[2]+'">'+KIC(p[3])+'<span>'+p[1]+'</span>'+(p[0]==='kb'?'':'<em>'+SF2.cnt[p[0]]+'</em>')+'</button>').join('');SFB.lit()},
 /* ---------- Mixer: the picture ---------- */
 mx(){const set=document.getElementById('mxsSet');if(!set)return;let pic=document.getElementById('sf2Mx');
  if(!pic){const strip=(n,name,c,lv)=>'<div class="sf2s" style="--c:'+c+'"><i class="p gband" data-k="gband"></i><div class="nm"><i class="p num" data-k="num">'+n+'</i><span>'+name+'</span></div><i class="p fx" data-k="fx"><u></u><u></u><u class="add"></u></i><i class="p snd" data-k="snd"><u></u><b></b></i>'+
     '<i class="p view" data-k="view"><svg viewBox="0 0 40 16" preserveAspectRatio="none" aria-hidden="true"><path d="M0 8l2-5 2 9 2-7 2 5 2-8 2 11 2-6 2 3 2-7 2 9 2-5 2 4 2-8 2 10 2-6 2 3 2-5 2 6 2-4 2 1" fill="none" stroke="currentColor" stroke-width="1"/></svg></i><i class="p pan" data-k="pan"><u></u></i>'+
     '<div class="fd"><i class="p pkr" data-k="pkr">-'+(3+n)+'.1</i><i class="p sc" data-k="sc"><u>+6</u><u>0</u><u>-12</u><u>-40</u></i><span class="fr"><b></b></span><span class="mt"><b style="height:'+lv+'%"></b></span></div><i class="p val" data-k="val">-3.9</i><i class="p btn" data-k="btn"><u>M</u><u>S</u><u>●</u></i></div>';
   pic=document.createElement('div');pic.id='sf2Mx';pic.setAttribute('role','group');pic.setAttribute('aria-label','Mixer overview: click a part to show or hide it');
   pic.innerHTML='<div class="sf2row">'+strip(1,'Kick','#ff6b6b',62)+strip(2,'Bass','#4c8dff',48)+
    '<div class="sf2s ms" style="--c:#c9ced8"><div class="nm"><span>Master</span><i class="p pin" data-k="pin" title="Keep the master in view">⌖</i></div><i class="p xlu" data-k="mLu"><b>-14.0</b> LUFS</i><i class="p xtp" data-k="mTp">TP <b>-1.0</b></i><i class="p xcorr" data-k="mCorr"><u></u></i>'+
    '<div class="fd"><i class="p mtgt" data-k="mTgt"></i><span class="fr"><b></b></span><span class="mt"><b style="height:70%"></b></span><span class="mt"><b style="height:66%"></b></span></div></div></div>'+
    '<i class="p cab" data-k="cab"><svg viewBox="0 0 200 14" preserveAspectRatio="none" aria-hidden="true"><path d="M30 1v6q0 5 6 5h124q6 0 6-5V1M96 1v11" fill="none" stroke="currentColor" stroke-width="1.6"/></svg></i><small class="sf2cap">Click a part to show or hide it</small>';
   set.prepend(pic);set.classList.add('sf2On');
   pic.addEventListener('click',e=>{const p=e.target.closest('.p');if(!p)return;const i=set.querySelector('input[type=checkbox][data-mxs="'+p.dataset.k+'"]');if(i)i.click();SF2.mxSync()});
   set.addEventListener('change',()=>SF2.mxSync());set.addEventListener('input',e=>{if(e.target.type==='range')SF2.mxSync()});
   set.addEventListener('mouseover',e=>{const l=e.target.closest('label.mxst,label.mxsr'),p=e.target.closest('#sf2Mx .p');let k='';if(l){const i=l.querySelector('[data-mxs]');k=i?i.dataset.mxs:''}else if(p)k=p.dataset.k;if(k===SF2.mh)return;SF2.mh=k;
    for(const x of set.querySelectorAll('.sf2hl'))x.classList.remove('sf2hl');if(!k)return;for(const x of pic.querySelectorAll('.p[data-k="'+k+'"]'))x.classList.add('sf2hl');const i=set.querySelector('[data-mxs="'+k+'"]');if(i&&i.closest('label'))i.closest('label').classList.add('sf2hl');
    if(k==='w'||k==='mw'||k==='fh')pic.dataset.hl=k;else delete pic.dataset.hl});
   for(const p of pic.querySelectorAll('.p')){const i=set.querySelector('input[data-mxs="'+p.dataset.k+'"]'),l=i&&i.closest('label');if(l&&!p.title)p.title=(l.textContent||'').trim()}}
  SF2.mxSync()},
 mxSync(){const set=document.getElementById('mxsSet'),pic=document.getElementById('sf2Mx');if(!set||!pic)return;for(const p of pic.querySelectorAll('.p')){const i=set.querySelector('input[type=checkbox][data-mxs="'+p.dataset.k+'"]');if(i)p.classList.toggle('off',!i.checked)}
  const v=k=>{const i=set.querySelector('input[type=range][data-mxs="'+k+'"]');return i?(+i.value-+i.min)/((+i.max-+i.min)||1):.3};pic.style.setProperty('--sw',(40+v('w')*17).toFixed(1)+'px');pic.style.setProperty('--mw',(52+v('mw')*22).toFixed(1)+'px');pic.style.setProperty('--fh',(112+v('fh')*34).toFixed(1)+'px')},
 /* ---------- Performance: one control for the background ---------- */
 perf(){const sec=SFB.sec('perf');if(!sec)return;const f=sec.querySelector('#aoFrz'),v=sec.querySelector('#aoVis'),bg=sec.querySelector('[data-pr=bgf] b.pmq');if(bg&&bg.textContent==='Background freeze')bg.textContent='Freeze idle instruments';
  if(!f||!v)return;let r=document.getElementById('sf2Bg');
  if(!r){const at=f.closest('.pmr');if(!at)return;r=document.createElement('div');r.id='sf2Bg';r.className='pmr on';r.title='What Fortuan 4:2:1 does when you switch to another app and nothing is playing. Rest: after about 2 seconds all drawing, timers and the audio engine stop; it is back at once when you return. Keep pictures: meters and the playhead keep moving, only the audio engine rests. Stay awake: nothing stops.';
   r.innerHTML='<span class="pic"><svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2.5" y="4" width="11" height="8" rx="1.5"/><path d="M7 15.5h10.5v-8"/></svg></span><b class="pmq">In the background</b><span class="sf2seg" role="radiogroup" aria-label="In the background"><button type="button" role="radio" data-v="rest">Rest</button><button type="button" role="radio" data-v="pics">Keep pictures</button><button type="button" role="radio" data-v="awake">Stay awake</button></span>';
   at.before(r);r.addEventListener('click',e=>{const b=e.target.closest('[data-v]');if(!b)return;const want=b.dataset.v==='awake'?[false,null]:b.dataset.v==='pics'?[true,true]:[true,false];if(f.checked!==want[0])f.click();if(want[1]!==null&&v.checked!==want[1])v.click();SF2.perf()})}
  r.hidden=!!SFB.back().perfBg;
  const st=!f.checked?'awake':v.checked?'pics':'rest';for(const b of r.querySelectorAll('[data-v]')){const on=b.dataset.v===st;b.classList.toggle('on',on);b.setAttribute('aria-checked',on?'true':'false')}}};
if(SF2.on()){
 SFB.R.push(['perfBg','perf','Two background switches','"Freeze when in the background" and "Keep visuals in the background" are one control now (In the background: Rest, Keep pictures, Stay awake).','perf|[data-pr=aoF],[data-pr=aoV]'],
  ['lookGlLv','look','Glass level','The Performance slider already sets it (Full effects and Optimised: Glass, Lighter: Light, Lightest: Solid). A level you picked here before still holds until you bring this back and change it.','appearance|[data-pr=gl_lv]']);
 SFB.keys=SF2.keys;{const _g=SFB.gone;SFB.gone=function(){const r=_g.apply(this,arguments);try{SF2.perf()}catch(e){}return r}}
 {const _p=SFB.paint;SFB.paint=function(tab){const r=_p.apply(this,arguments);try{if(SFB.tab==='mixer')SF2.mx();else if(SFB.tab==='perf')SF2.perf()}catch(e){console.error('task SF2',e)}return r}}}
window.SF2=SF2;
/* ===== end task SF2 ===== */
