/* ===== task ISL (Ilja, 14 Dec 2026): the interface size reacts live =====
   "I want it to react faster. I'd rather have it live resizing if it's possible." A real size change is one zoom value on the whole
   page: the browser restyles and lays out every element (measured 290 to 770 ms of work headless, v1.469), so it cannot run per frame.
   Round 3 (Ilja, 15 Dec 00:33, after trying the live stretch in v1.473 and v1.485): "it's still better to resize on release. I do like
   the settings window fading away when you're moving the slider ... with slower computers it might be a problem as well. So just have a
   change on release." So:
   - While the Interface size slider is held, the Settings window goes see-through: only the Interface size card stays visible
     (visibility, switched once at the start and once at the end; nothing per frame, nothing when idle).
   - The interface does not change while dragging; the real resize runs once, when the slider is let go.
   ISL.ms = how long the last real resize took until the next picture (also in the performance report).
   UI.islX=false = no fade (resize on release only, as before). */
const ISL={a:false,ms:0,n:0,card:null,
 on(){return UI.islX!==false},
 win(){return document.getElementById('set')},
 begin(){ISL.a=true;const w=ISL.win(),i=document.getElementById('setScale');
  ISL.card=i&&(i.closest('.sbox')||i.closest('.scalecard')||i.parentElement);if(ISL.card)ISL.card.classList.add('islCard');if(w)w.classList.add('islDrag')},
 input(){if(ISL.on()&&!ISL.a)ISL.begin()},
 unfade(){ISL.a=false;const w=ISL.win();if(w)w.classList.remove('islDrag');if(ISL.card){ISL.card.classList.remove('islCard');ISL.card=null}},
 real(){const t0=performance.now();applyScale();ISL.n++;requestAnimationFrame(()=>setTimeout(()=>{ISL.ms=Math.round(performance.now()-t0)},0))},
 txt(){return 'Interface size (task ISL): '+(ISL.n?'last resize took '+ISL.ms+' ms until the next picture ('+ISL.n+' since the app started), size '+(UI.scale??100)+' %':'not changed since the app started')+(ISL.on()?'':' (fade off)')},
 init(){const i=document.getElementById('setScale');if(!i)return;i.addEventListener('input',ISL.input);
  i.onchange=()=>{UI.scaleAuto=UI.scale===lfAutoScale();saveUI();ISL.unfade();ISL.real()};
  addEventListener('blur',()=>{if(ISL.a)ISL.unfade()})}};
{const st=document.createElement('style');st.id='islCss';st.textContent=
 '#set.islDrag{background:none!important}#set.islDrag .setw{visibility:hidden}'+
 '#set.islDrag .islCard{visibility:visible}'+
 '';document.head.appendChild(st)}
try{ISL.init()}catch(e){console.error('ISL',e)}
/* ===== end task ISL ===== */
