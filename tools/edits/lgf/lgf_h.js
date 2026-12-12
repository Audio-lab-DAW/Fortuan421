/*LGF-H*/
/* task LGF H (Ilja, 12 Dec): auto track zoom like Logic. With the button on (UI.lgz), the selected track opens tall and the others
   keep their height. lgzTh(track or row index) is that row's height; everything that lays out, draws or hit-tests a track row asks
   it instead of V.th (rows, clips, lanes, headers, the tile and glass engines). No loop or timer: the header row is sized when the
   arrangement lays out its headers (one key compare per frame). */
function lgzTh(x){const b=V.th;if(UI.lgz!==true||UI.collAll||selT==null)return b;const t=typeof x==='number'?S.tracks[x]:x;if(!t||t.id!==selT)return b;
  return Math.max(b,Math.round(Math.min(Math.max(b*2.2,150),Math.max(b,(laneH>0?laneH:600)*.55),400)))}
function lgzKey(){return UI.lgz===true&&!UI.collAll&&selT!=null?selT+'@'+lgzTh(S.tracks.findIndex(t=>t.id===selT)):''}
function lgzHdr(){const k=lgzKey()+'|'+V.th,L=lgzHdr;if(L.k===k&&(!L.el||L.el.isConnected))return;L.k=k;
  if(L.el){L.el.style.removeProperty('--th');L.el.style.removeProperty('--mh');L.el.classList.remove('lgzbig');L.el=null}
  if(!k.startsWith('|')&&typeof hdrin!=='undefined'&&hdrin){const i=S.tracks.findIndex(t=>t.id===selT),h=lgzTh(i);if(h>V.th){const el=[...hdrin.children].find(e=>e.classList.contains('hdr')&&e.dataset&&e.dataset.id===String(selT));
    if(el){el.style.setProperty('--th',h+'px');el.style.setProperty('--mh',Math.max(4,h-7)+'px');el.classList.add('lgzbig');L.el=el}}}}
function lgzPaint(){const b=document.getElementById('bLgz');if(!b)return;const on=UI.lgz===true;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on?'true':'false');
  b.title=on?'Auto track zoom is on: the selected track opens tall. Click to turn off.':'Auto track zoom: the selected track opens tall, the others stay small'}
function lgzSet(on){UI.lgz=!!on;saveUI();lgzHdr.k=null;layoutRows();clampV();dirty=true;lgzPaint();try{renderHeaders()}catch(e){}}
function lgzMount(){if(document.getElementById('bLgz'))return;const hc=document.querySelector('#hdrcol .cap');if(!hc)return;const b=document.createElement('button');b.id='bLgz';b.type='button';b.setAttribute('aria-label','Auto track zoom');
  b.innerHTML='<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="2" y="1.8" width="12" height="2.6" rx=".8" fill="none" stroke="currentColor" stroke-width="1.2"/><rect x="2" y="5.8" width="12" height="5.6" rx="1" fill="currentColor" opacity=".85"/><rect x="2" y="12.6" width="12" height="2.2" rx=".8" fill="none" stroke="currentColor" stroke-width="1.2"/></svg>';
  const s=document.getElementById('bSecs');if(s)s.after(b);else{const tn=[...hc.childNodes].find(n=>n.nodeType===3&&/Tracks/.test(n.textContent));if(tn)tn.after(b);else hc.prepend(b)}
  b.addEventListener('pointerdown',e=>e.stopPropagation());b.addEventListener('click',e=>{e.stopPropagation();lgzSet(UI.lgz!==true)});lgzPaint()}
{const st=document.createElement('style');st.textContent='#bLgz{position:relative;margin-left:4px;height:16px;width:20px;justify-content:center;display:inline-flex;vertical-align:middle;align-items:center;padding:0 3px;border-radius:5px;border:1px solid rgba(255,255,255,.08);background:rgba(255,255,255,.03);color:#8a90a0;pointer-events:auto;cursor:pointer;z-index:3}#bLgz svg{width:12px;height:12px}#bLgz:hover{color:#d6dae3;background:rgba(255,255,255,.07)}#bLgz.on{color:#e8f1ff;border-color:rgba(255,255,255,.2);background:rgba(120,170,255,.16)}';document.head.appendChild(st)}
setTimeout(lgzMount,0);setTimeout(lgzMount,1600);
try{SCA.push({id:'view.autozoom',g:'view',l:'Auto track zoom (selected track opens tall)',ic:'M2 2h12M2 6h12v5H2zM2 14h12',run:()=>lgzSet(UI.lgz!==true)});SCM.set('view.autozoom',SCA[SCA.length-1])}catch(e){}
/*LGF-H-END*/
