/* ===== task PIB (Ilja, 14 Dec 2026): selection bar on the Push 1 screen =====
   Ilja: "when you select something, all the letters go inverse, as if you have a selection bar ... for everything that is selected,
   highlighted bar and you can read the text". The Push 1 LCD has a fixed character ROM: its SysEx only writes or clears a whole line
   (F0 47 7F 15 18..1B 00 45 00 <68 chars> F7), there is no inverse attribute and no way to upload a character. So on the Push the
   selected item becomes a lit bar made of the full block (code 5): the arrow and every space of that item turn into blocks, the
   letters stay, and the bar runs to the end of its cell or box. Every page marks a selection with the arrow (P1GL.sel, code 127),
   so one rule covers them all (tracks, browser lists, chord sets, chords, tempo/volume read-outs, hold pages).
   It is applied where the line leaves for the Push (ctlSend), so d.p1.disp keeps the arrow; the Push window's screen mirror shows the
   same span as real inverse (lit cell, dark letter). Off switch: UI.p1bar=false (Settings > Push 1 > Selected: Arrow). Costs nothing
   per frame: only lines that are sent anyway. */
const PIB={BOX:[0,17,34,51],END:[8,17,25,34,42,51,59,68],GAP:[8,25,42,59]};
const pibOn=()=>UI.p1bar!==false;
/* the bars of one 68-character line: [[from,to),...]; pure function of the text */
function pibSpans(s){const r=[];s=String(s||'');const N=Math.min(68,s.length);
  for(let p=0;p<N;p++){if(s[p]!=='\x7f')continue;
    const cap=PIB.BOX.includes(p)?Math.min(68,p+16):(PIB.END.find(e=>e>p)||68);
    let t=p+1;while(t<cap&&s[t]!=='\x7f'){if(s[t]===' '&&(t+1>=cap||s[t+1]===' '||PIB.GAP.includes(t)))break;t++}
    let n=t;while(n<cap&&s[n]===' ')n++;const e=n>=cap?cap:Math.max(t,n-1);/* through the free space, one space before the next text */
    if(r.length&&r[r.length-1][1]>p)continue;r.push([p,e]);p=e-1}
  return r}
/* a name that fills its whole cell is shortened by one letter (the app's own shortener) so the bar shows on both ends: ▮Bassln▮ */
function pibText(s){if(!pibOn()||String(s).indexOf('\x7f')<0)return s;const a=[...s];
  for(const[f,t]of pibSpans(s)){const w=t-f;if(w>=4&&a[t-1]!==' '&&a[t-1]!=='\x7f'){let x=a.slice(f+1,t).join('').trim();try{x=p1Short(x,w-2)}catch(e){}x=x.slice(0,w-2).padEnd(w-1);for(let i=0;i<w-1;i++)a[f+1+i]=x[i]}
    for(let i=f;i<t;i++)if(a[i]===' '||a[i]==='\x7f')a[i]=P1GL.full}return a.join('')}
/* one place for every writer (p1Line, the hold pages' phmLine): a Push 1 line write */
{const _s=ctlSend;ctlSend=function(d,bytes){try{if(pibOn()&&d&&d.p1&&bytes&&bytes.length===77&&bytes[0]===0xF0&&bytes[1]===0x47&&bytes[2]===0x7F&&bytes[3]===0x15&&bytes[4]>=0x18&&bytes[4]<=0x1B&&bytes[76]===0xF7&&bytes.indexOf(0x7F,8)>0){
    const s=String.fromCharCode.apply(null,bytes.slice(8,76)),o=pibText(s);if(o!==s){const b=bytes.slice(0,8);for(let i=0;i<68;i++)b.push(o.charCodeAt(i));b.push(0xF7);arguments[1]=b}}}catch(e){}
  return _s.apply(this,arguments)}}
/* the Push window's screen mirror: the same spans in real inverse */
{const _p=p1pMirPaint;p1pMirPaint=function(B,d){const r=_p.apply(this,arguments);try{const M=B&&B.querySelector('.p1pMir'),cs=M&&M._cs;if(!cs||cs.length!==272||!d||!d.p1)return r;
  const L=d.p1.disp||[],K=M._pib||(M._pib=['','','','']),on=pibOn();
  for(let i=0;i<4;i++){const t=String(L[i]||'').padEnd(68),key=on+t;if(K[i]===key)continue;K[i]=key;const w=new Uint8Array(68);if(on)for(const[f,e]of pibSpans(t))w.fill(1,f,e);
    for(let c=0;c<68;c++){const el=cs[i*68+c],y=!!w[c];if(el.classList.contains('pib')!==y)el.classList.toggle('pib',y);
      if(t[c]==='\x7f'){const tx=y?'':(P1P_GL['\x7f']||' ');if(el.textContent!==tx)el.textContent=tx}}}}catch(e){console.error('Fortuan Push selection bar',e)}return r}}
{const st=document.createElement('style');st.textContent='.p1pMir s.pib{background:#ff9d3a;color:#1c0c00;text-shadow:none}.p1pMir s.pib.f::before,.p1pMir s.pib.h::before,.p1pMir s.pib.e::before{background:#1c0c00}';document.head.appendChild(st)}
/* Settings > Push 1: Selected = Bar (default) or Arrow (the old look) */
function pibRepaint(){try{for(const d of CTL.devs.values())if(d&&d.p1&&!ctlOff(d)){d.p1.disp=['','','',''];p1Disp(d)}}catch(e){}try{if(typeof p1pSoon==='function')p1pSoon()}catch(e){}}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{const w=CTL.host&&CTL.host.querySelector('.p1set .cbar');
  if(w&&!w.querySelector('[data-pib]')){const tip='How the Push screen shows what is selected: Bar = a lit bar behind the name (the Push has no real inverse letters, so the bar is made of full blocks around them); Arrow = the small arrow in front, as before.';
    const l=document.createElement('label');l.title=tip;l.innerHTML='Selected <select data-pib="1" title="'+tip+'"><option value="bar"'+(pibOn()?' selected':'')+'>Bar</option><option value="arrow"'+(pibOn()?'':' selected')+'>Arrow</option></select>';w.appendChild(l);
    l.querySelector('select').addEventListener('change',e=>{e.stopPropagation();if(e.target.value==='arrow')UI.p1bar=false;else delete UI.p1bar;saveUIq();pibRepaint()})}}catch(e){}return r}}
window.PIB_HOOKS={spans:pibSpans,text:pibText,repaint:pibRepaint};
/* ===== end task PIB ===== */
