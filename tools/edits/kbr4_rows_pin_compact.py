# for: task KBR 4 (Ilja, 6 Dec 2026 22:51): rows switch (right-click 3-5 rows), resizing only resizes (bottom edge alone snaps rows),
# pinned = no head, grip + pin as a tab on the right above the window, compact keeps Pads and QWERTY as minis
import sys,re
P=sys.argv[1];s=open(P,encoding='utf-8').read()
if 'task KBR 4' in s: print('already applied');sys.exit(0)
def rep(a,b,n=1):
  global s
  assert s.count(a)==n,(s.count(a),a[:90]);s=s.replace(a,b)
# kbDraw
rep("dbl=mode==='piano'&&!cmp&&UI.kbRows===2,","dbl=mode==='piano'&&!cmp&&kbNR()===2,nr=mode==='piano'&&!cmp?kbNR():1,")
rep("ov.classList.toggle('cmp',cmp);ov.classList.toggle('qw',mode==='qwerty'&&!cmp);","ov.classList.toggle('cmp',cmp&&mode==='piano');ov.classList.toggle('kbmini',cmp&&mode!=='piano');ov.classList.toggle('qw',mode==='qwerty');")
rep("if(mode==='pads'&&!cmp)body.innerHTML=kbPadsHTML(lit);else if(mode==='qwerty'&&!cmp)body.innerHTML=kbQwertyHTML(base,lit);",
    "if(mode==='pads')body.innerHTML=kbPadsHTML(lit);else if(mode==='qwerty')body.innerHTML=kbQwertyHTML(base,lit);else if(nr>2)body.innerHTML=kbRowsHTML(nr,base,lit);")
rep("if(!ov._ap&&ov.offsetWidth){ov._ap=1;if(!cmp)kbApply(ov)}}","if(!ov._ap&&ov.offsetWidth){ov._ap=1;kbApply(ov)}}")
# piano keys below the base octave (3+ rows)
a=s.index('function kbPianoHTML(');b=s.index('\n',a);f=s[a:b];s=s[:a]+f.replace('includes(o%12)','includes((o%12+12)%12)')+s[b:]
# sizes
rep("if(m==='piano'){const kh=u*3.1;return rows===2?[12*u,2*kh+6]:[19*u,kh]}","if(m==='piano'){const kh=u*3.1;return rows===2?[12*u,2*kh+6]:rows>2?[10*u,rows*kh+(rows-1)*6]:[19*u,kh]}")
rep("const f=m==='piano'&&rows===2?{min:28,max:KBF.piano.max}:KBF[m],","const f=UI.kbCompact&&m!=='piano'?{min:KBMINI[m],max:KBMINI[m]}:m==='piano'&&rows>=2?{min:rows>2?34:28,max:KBF.piano.max}:KBF[m],")
rep("function kbApply(ov){ov=ov||$('#kbov');if(!ov||UI.kbCompact)return;const m=kbMd(),rows=m==='piano'&&UI.kbRows===2?2:1,ch=kbChrome(ov),d=kbDims(ov,m,kbUnit(m),rows,ch);",
    "function kbApply(ov){ov=ov||$('#kbov');if(!ov)return;const m=kbMd();if(UI.kbCompact&&m==='piano')return;const rows=m==='piano'&&!UI.kbCompact?kbNR():1,ch=kbChrome(ov),d=kbDims(ov,m,UI.kbCompact?KBMINI[m]:kbUnit(m),rows,ch);")
a=s.index('function kbFit(ov,w,h,k){');b=s.index('\nfunction kbPower(',a)
s=s[:a]+r'''function kbFit(ov,w,h,k){const m=kbMd();if(UI.kbCompact)return m==='piano'?[Math.max(460,w),ov.offsetHeight]:[ov.offsetWidth,ov.offsetHeight];const ch=kbChrome(ov),[cx,cy]=ch;
  let S=ov._rzS;if(!S)S=ov._rzS={w:ov.offsetWidth,h:ov.offsetHeight,rows:m==='piano'?kbNR():1,u:kbUnit(m)};
  let rows=S.rows,u=S.u;const horz=!/[ns]/.test(k),vert=!/[ew]/.test(k),cols=rows===2?12:rows>2?10:19;
  const uW=x=>m==='piano'?(x-cx)/cols:(x-cx),uH=y=>m==='piano'?(y-cy-(rows-1)*6)/(3.1*rows):m==='qwerty'?(y-cy)*3.3:(y-cy);
  /* task KBR 4: resizing only resizes; only the Piano's bottom edge snaps rows (down: two rows, up: one row less) */
  if(m==='piano'&&k==='s'){const SN=34;if(h>S.h+SN&&S.rows<2)rows=2;else if(h<S.h-SN&&S.rows>1)rows=S.rows-1;else rows=S.rows}
  else if(horz)u=uW(w);else if(vert)u=uH(h);else{const a=uW(w)/S.u,b=uH(h)/S.u;u=S.u*(Math.abs(a-1)>Math.abs(b-1)?a:b)}
  const d=kbDims(ov,m,u,rows,ch);UI.kbSz=Object.assign({},UI.kbSz,{[m]:+d.u.toFixed(2)});if(m==='piano'&&kbNR()!==rows){UI.kbRows=rows;kbDraw()}return[d.w,d.h]}'''+s[b:]
# clicks
rep("if(m){UI.kbMode=m.dataset.km;UI.kbCompact=false;saveUI();kbDraw();kbApply(ov);return}","if(m){UI.kbMode=m.dataset.km;saveUI();if(UI.kbCompact&&UI.kbMode==='piano'&&ov.offsetWidth<460)ov.style.width='460px';kbDraw();kbApply(ov);return}")
rep("if(UI.kbCompact){ov._h=ov.offsetHeight;ov.style.height='auto';if(ov.offsetWidth<460)ov.style.width='460px'}kbDraw();if(!UI.kbCompact)kbApply(ov);",
    "if(UI.kbCompact&&kbMd()==='piano'){ov._h=ov.offsetHeight;ov.style.height='auto';if(ov.offsetWidth<460)ov.style.width='460px'}kbDraw();kbApply(ov);")
rep("if(e.target.closest('.kbrows')){UI.kbRows=UI.kbRows===2?1:2;","if(e.target.closest('.kbrows')){UI.kbRows=kbNR()>1?1:2;")
rep("ov.dataset.kbm=cmp?'cmp':m;","ov.dataset.kbm=m;ov.dataset.kbc=cmp?'1':'';")
rep("ov._rzEnd=()=>{ov._rzS=null;kbSave()};","ov._rzEnd=()=>{ov._rzS=null;kbKeep(ov);kbSave()};")
# pinned: room above for the tab when dragged to the top
rep("T=clamp(d.t+(e.clientY-d.y0)/z,0,Math.max(0,vh-H));if(L<G)L=0;else if(Math.abs(L+W-vw)<G)L=vw-W;if(T<G)T=0;",
    "T0=UI.kbPin?24:0,T=clamp(d.t+(e.clientY-d.y0)/z,T0,Math.max(T0,vh-H));if(L<G)L=0;else if(Math.abs(L+W-vw)<G)L=vw-W;if(T<G+T0)T=T0;")
# rows switch
a=s.index('function kbRowsBtn(b){');b=s.index('\n',a)
s=s[:a]+r'''const kbNR=()=>clamp(Math.round(+UI.kbRows||1),1,5);
function kbRowsBtn(b){if(!b)return;const n=kbNR();if(b._r===n)return;b._r=n;b.innerHTML=`<small>Rows</small><span class="kbsw"><b>1</b><i class="${n>1?'r':''}"></i><b>${n>2?n:2}</b></span>`;b.setAttribute('role','switch');b.setAttribute('aria-checked',String(n>1));
  b.title=(n>1?n+' rows: click for one row':'One row: click for two rows')+'. Right-click for 3, 4 or 5 rows';b.setAttribute('aria-label',b.title)}
function kbRowsHTML(n,base,lit){const e=Math.min(Math.floor((n-1)/2),Math.floor(base/12));let h='';for(let k=n-1;k>=0;k--){const o0=12*(k-e);h+=`<div class="kbk2">${kbPianoHTML(o0,o0+16,base,lit,o0===0?kbLab(c=>!UPPER.has(c)):o0===12?kbLab(c=>UPPER.has(c)):new Map())}</div>`}return h}
function kbRowsMenu(b){const old=document.querySelector('.kbrm');if(old)old.remove();const r=b.getBoundingClientRect(),z=ZOOM||1,m=document.createElement('div');m.className='kbrm';
  m.innerHTML='<small>Rows</small>'+[1,2,3,4,5].map(n=>`<button data-rn="${n}"${kbNR()===n?' class="on"':''}>${n}</button>`).join('');document.body.appendChild(m);Object.assign(m.style,{left:clamp(r.left/z,4,innerWidth/z-m.offsetWidth-4)+'px',top:(r.bottom/z+6)+'px'});
  const off=e=>{if(!m.contains(e.target)){m.remove();document.removeEventListener('pointerdown',off,true)}};setTimeout(()=>document.addEventListener('pointerdown',off,true),0);
  m.onclick=e=>{const x=e.target.closest('[data-rn]');if(!x)return;UI.kbRows=+x.dataset.rn;saveUI();m.remove();document.removeEventListener('pointerdown',off,true);const ov=$('#kbov');kbDraw();kbApply(ov)}}
document.addEventListener('contextmenu',e=>{const b=e.target.closest&&e.target.closest('#kbov .kbrows');if(!b)return;e.preventDefault();e.stopPropagation();kbRowsMenu(b)},true);
const KBMINI={qwerty:340,pads:256};
{const st=document.createElement('style');st.textContent=[
 '#kbov .kbrows{all:unset;box-sizing:border-box;display:inline-flex;flex-direction:column;align-items:center;justify-content:center;gap:2px;flex:none;cursor:pointer;padding:0 3px;height:26px}',
 '#kbov .kbrows small{font:var(--fw6) 8.5px/1 var(--ffu);letter-spacing:.06em;text-transform:uppercase;color:#8a8e99}',
 '#kbov .kbrows .kbsw,#kbov.kbn2 .kbrows .kbsw{display:flex!important;align-items:center;gap:4px;font:var(--fw6) 10px/1 var(--ffu);color:#9aa0ad}',
 '#kbov .kbsw i{position:relative;display:block;width:24px;height:12px;border-radius:6px;background:#3a3d46;box-shadow:inset 0 0 0 1px rgba(255,255,255,.14);transition:background .15s}',
 '#kbov .kbsw i::after{content:"";position:absolute;top:2px;left:2px;width:8px;height:8px;border-radius:50%;background:#fff;box-shadow:0 1px 2px rgba(0,0,0,.5);transition:left .15s}',
 '#kbov .kbsw i.r{background:#2a8fc4}#kbov .kbsw i.r::after{left:14px}#kbov .kbrows:hover small{color:#cfd3db}#kbov .kbrows:focus-visible{outline:1px solid var(--blf,#4c8dff)}',
 '#kbov[data-kbc="1"] .kbrows,#kbov:not([data-kbm=piano]) .kbrows{display:none!important}#kbov[data-kbm=pads] .kboct{display:none}',
 '.kbrm{position:fixed;z-index:10050;display:flex;align-items:center;gap:4px;padding:5px 6px;border-radius:9px;background:#1b1d24;border:1px solid rgba(255,255,255,.14);box-shadow:0 10px 28px rgba(0,0,0,.55)}',
 '.kbrm small{font:var(--fw6) 9px var(--ffu);letter-spacing:.06em;text-transform:uppercase;color:#8a8e99;margin:0 3px}.kbrm button{min-width:24px;min-height:22px;padding:0;font:var(--fw6) var(--fs1) var(--ffu)}.kbrm button.on{color:#fff;background:var(--blue);border-color:var(--blue)}',
 /* compact minis */
 '#kbov.kbmini .kbpad small,#kbov.kbmini .qk small{display:none}#kbov.kbmini .kbpads{gap:4px}#kbov.kbmini .kbpad{border-radius:6px}#kbov.kbmini .qwerty,#kbov.kbmini .qr{gap:3px}',
 /* pinned: no head; the grip and the pin sit as a small tab at the top right, outside the window */
 '#kbov.kbpinned{overflow:visible!important;padding:8px!important}',
 '#kbov.kbpinned .kbh{position:absolute!important;right:12px;bottom:100%;height:24px!important;margin:0!important;padding:0 3px 0 9px;gap:7px!important;justify-content:flex-end!important;border-radius:9px 9px 0 0;background:rgba(var(--gtr2),.6);border:1px solid rgba(255,255,255,.16);border-bottom:0;cursor:grab}',
 '#kbov.kbpinned .kbgrip{width:16px!important;height:12px!important;background-size:5px 4px!important}'
].join('');document.head.appendChild(st)}'''+s[b:]
open(P,'w',encoding='utf-8').write(s);print('ok')
