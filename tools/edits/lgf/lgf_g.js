/*LGF-G*/
/* task LGF G (Ilja, 12 Dec): MIDI In / Out display in the transport, like Logic's "No In / No Out". In = the last note a MIDI
   device sent (and which device), Out = the last note the app played live and on which track. Written only when a note comes
   (no loop, no timer while idle); lights up for 1.5 s. UI.lgmio=false hides it; hidden in Lightest. */
const LGM={el:null,i:null,o:null,ti:0,to:0,N:['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B']};
function lgmName(p){p=Math.round(p);return LGM.N[((p%12)+12)%12]+Math.floor(p/12)}/* same names as the piano roll (internal pitch = MIDI note - 24, MIDI 60 = C3) */
function lgmMount(){if(LGM.el||UI.lgmio===false)return;const a=document.getElementById('posTime'),box=a&&a.closest('.lcd');if(!box)return;
  if(!document.getElementById('lgmcss')){const st=document.createElement('style');st.id='lgmcss';st.textContent=`#lgmio{order:85;display:flex;flex-direction:column;justify-content:center;gap:0;min-width:104px;max-width:170px;padding:0 8px;font:500 9px "JetBrains Mono",ui-monospace,Menlo,monospace;letter-spacing:.02em;line-height:1.25;cursor:default}
#lgmio .r{display:flex;gap:6px;white-space:nowrap;opacity:.42;transition:opacity .25s}#lgmio .r.on{opacity:1;transition:none}#lgmio .k{width:22px;opacity:.6}#lgmio .v{overflow:hidden;text-overflow:ellipsis;max-width:110px}
#lgmio .r.on .k{color:#3ecf8e;opacity:1}body.fxmin #lgmio{display:none}`;document.head.appendChild(st)}
  const d=document.createElement('div');d.className='lcd';d.id='lgmio';d.title='MIDI In / Out: the last note a MIDI device sent, and the last note played live on a track. Right-click to hide.';
  d.innerHTML='<div class="r" id="lgmI"><span class="k">IN</span><span class="v">No in</span></div><div class="r" id="lgmO"><span class="k">OUT</span><span class="v">No out</span></div>';
  d.addEventListener('contextmenu',e=>{e.preventDefault();openMenu(e.clientX,e.clientY,[{label:'Hide MIDI In / Out',act:()=>{UI.lgmio=false;saveUI();d.remove();LGM.el=null;toast('MIDI In / Out hidden. Command palette: "MIDI In / Out" brings it back.')}}])});
  box.after(d);LGM.el=d;LGM.i=d.querySelector('#lgmI');LGM.o=d.querySelector('#lgmO')}
function lgmSet(row,txt,tk){if(!row)return;const v=row.lastChild;if(v.textContent!==txt)v.textContent=txt;row.classList.add('on');clearTimeout(LGM[tk]);LGM[tk]=setTimeout(()=>row.classList.remove('on'),1500)}
{const _m=ctlMsg;ctlMsg=function(d,data){const r=_m.apply(this,arguments);try{if(LGM.i&&data&&(data[0]&0xf0)===0x90&&data[2]>0)lgmSet(LGM.i,lgmName(data[1]-24)+' · '+data[2]+' '+String(d&&d.name||'MIDI').replace(/\s*(MIDI|Port \d+|User Port|Live Port)\s*/gi,' ').trim(),'ti')}catch(e){}return r}}
{const _n=noteOn;noteOn=function(p,v,key){const had=LIVE.has(key);const r=_n.apply(this,arguments);try{if(LGM.o&&!had){const L=LIVE.get(key);if(L&&L.hs&&L.hs.length){const t=L.hs[0].t;lgmSet(LGM.o,lgmName(p)+' · '+Math.round(v<=1?v*127:v)+' '+(t.name||'')+(L.hs.length>1?' +'+(L.hs.length-1):''),'to')}}}catch(e){}return r}}
try{lgmMount()}catch(e){}
try{SCA.push({id:'view.midiio',g:'view',l:'MIDI In / Out display on or off',ic:'M2 8h4M10 8h4M6 5v6M10 5v6',run:()=>{UI.lgmio=UI.lgmio===false;saveUI();if(UI.lgmio===false){if(LGM.el){LGM.el.remove();LGM.el=null}}else lgmMount()}});SCM.set('view.midiio',SCA[SCA.length-1])}catch(e){}
/*LGF-G-END*/
