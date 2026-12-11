/* ===== task SSE 2 (11 Dec 2026): work the single stereoscope made useless, switched off. Under the screens three older loops still ran and
   read every track's sound again: the header "stereo field fan" (a live fix of 6 Dec: every 80 ms, s1Field + s1Bal + w9PanDraw per header,
   and it could show the old fan behind the screen), the Mixer's live balance dot per channel (s1MixTick: s1Bal every second frame) and the
   Mixer's field (w9PanTick, off since SSE). The fan is now off for good (UI.w9pf is the switch that loop obeys) and hidden, the balance
   dot loop does nothing (the dot sits under the screen, unseen). The device strip's own pan and width displays keep working. ===== */
s1MixTick=function(){};
{const off=()=>{try{if(UI.w9pf!==false)UI.w9pf=false}catch(e){}};off();setInterval(off,1000);
 const st=document.createElement('style');st.id='sse2Css';st.textContent='html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin .lfpw .w9pf,html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin .lfpw .pbm{display:none!important}';document.head.appendChild(st)}
/* ===== end of task SSE 2 ===== */
