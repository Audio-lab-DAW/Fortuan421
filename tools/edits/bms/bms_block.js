/* ===== task BMS (14 Dec 2026, Ilja: finish the benchmark/report fixes on your own). Benchmark B1 1.455 reports: which engine played each step,
   a loud line when 421Thalamus fell back to the web engine, the '421Thalamus:' counters say since when they count, page memory per second
   and per step. Wrappers only; the in-place edits are in tools/edits/bms/bms_edit.py. */
const BMS={ev:[],last:'',hooked:false};
function bmsEngNow(){try{return typeof NBE==='object'&&NBE.on?'T':'W'}catch(e){return'W'}}
function bmsHook(){if(BMS.hooked)return;try{const A=typeof nbApi==='function'?nbApi():null;if(A&&A.on){BMS.hooked=true;A.on(e=>{if(e&&(e.ev==='restarted'||e.ev==='gave-up'))BMS.ev.push({t:performance.now(),k:e.ev,why:e.error||e.reason||''})})}}catch(e){}}
{const _rs=ltpRecStart;ltpRecStart=function(){if(!LTP.rec&&!PR2.pend){BMS.ev=[];BMS.last=''}return _rs.apply(this,arguments)}}
{const _s=pr2Sample;pr2Sample=function(){const r=_s.apply(this,arguments);try{bmsHook();const o=PR2.sm[PR2.sm.length-1],e=bmsEngNow();if(o){o.eng=e;o.fail=typeof NBE==='object'&&NBE.failed?1:0}
  if(BMS.last&&BMS.last!==e)BMS.ev.push({t:performance.now(),k:e==='T'?'start':'fallback',why:typeof NBN2==='object'&&NBN2.why||''});BMS.last=e}catch(x){}return r}}
/* the engine(s) that played between t0 and t1: 'T' = 421Thalamus, 'W' = web engine, 'T>W' = it fell back inside the step */
function bmsEng(s){const E=[];for(const x of PR2.sm){if(x.t<s.t0||x.t>s.t1||!x.eng)continue;if(E[E.length-1]!==x.eng)E.push(x.eng)}return E.length?E.join('>'):'?'}
function bmsEngName(e){return e==='T'?'421Thal':e==='W'?'web':e==='?'?'?':e.split('>').map(x=>x==='T'?'421T':'web').join('>')}
function bmsPageMB(x){if(!x||!x.mt||!x.mt.procs)return null;let m=0;for(const p of x.mt.procs)if(p.type==='Tab'||p.type==='Renderer')m+=p.mem||0;return m?m/1024:null}
function bmsMem(s){const M=PR2.sm.filter(x=>x.t>=s.t0&&x.t<=s.t1).map(bmsPageMB).filter(v=>v!=null);return{mem0:M.length?M[0]:null,mem1:M.length?M[M.length-1]:null}}
function bmsHeadLine(R){const L=[],st=R.steps||[];if(!st.length)return'Engine per step: (no steps yet)';const by={};for(const s of st){const e=bmsEng(s);(by[e]=by[e]||[]).push(s.k)}
 const keys=Object.keys(by),nm=e=>e==='T'?'421Thalamus':e==='W'?'web engine':e==='?'?'unknown':e.split('>').map(x=>x==='T'?'421Thalamus':'web engine').join(' then ');
 L.push('Engine per step: '+keys.map(e=>nm(e)+': '+by[e].join(', ')).join(' · '));
 const fb=BMS.ev.find(e=>e.k==='fallback'||e.k==='gave-up'),anyT=keys.some(k=>/T/.test(k)),anyW=keys.some(k=>/W/.test(k)),D=!!window.audiolabDesktop;
 if(fb||(anyT&&anyW)){const t=fb?' at '+((fb.t-PR2.t0)/1000).toFixed(0)+' s into the recording':'',w=fb&&fb.why?' ('+fb.why+')':'',first=st.find(s=>/W/.test(bmsEng(s)));
  L.push('!!! 421THALAMUS FELL BACK TO THE WEB ENGINE DURING THIS RUN'+t+w+(first?', from step "'+first.k+'" on':'')+': rows on the web engine are not comparable with 421Thalamus rows !!!')}
 else if(!anyT&&D)L.push('!!! THE WEB ENGINE PLAYED THE WHOLE RUN (421Thalamus was not running'+(typeof NBN2==='object'&&NBN2.why?': '+NBN2.why:'')+') !!!');
 const rs=BMS.ev.filter(e=>e.k==='restarted'||e.k==='start').length;if(rs)L.push('421Thalamus restarts during the recording: '+rs);
 return L.join('\n')}
/* the '421Thalamus: load ...' counters start at the engine's last (re)start */
function bmsSince(){const t0=PR2.t0||0,ev=BMS.ev.filter(e=>e.t>=t0&&(e.k==='restarted'||e.k==='start')),n=ev.length;
 return ev.length?' · counted since its restart at '+((ev[n-1].t-t0)/1000).toFixed(0)+' s of the recording ('+n+' restart'+(n>1?'s':'')+' during it)':' · counted since the engine started (0 restarts during the recording)'}
{const _u=ufpReportText;ufpReportText=function(){const t=_u.apply(this,arguments);try{return String(t).replace(/^421Thalamus: load [^\n]*$/m,m=>m+bmsSince())}catch(e){return t}}}
function bmsWarn(r,p){return p&&p.eng&&r.eng&&p.eng!==r.eng?'   ⚠ other engine: now '+bmsEngName(r.eng)+', was '+bmsEngName(p.eng):''}
window.BMS_HOOKS={state:BMS,pr2:()=>PR2,head:bmsHeadLine,since:bmsSince,mem:bmsMem,eng:bmsEng,warn:bmsWarn};
/* ===== end of task BMS ===== */
