/* ===== task TME (Ilja, 12 Dec 2026): one theme pass for the light themes. The light themes (Chart paper, Blueprint whiteprint, Patent drawing)
   only reached the parts that read the theme tokens; everything styled with fixed dark colours (track headers, devices, mixer, transport,
   windows, Settings, the Push window) stayed dark. This pass reads every style rule ONCE when a light theme is applied and writes one style
   sheet that restates each rule's fixed neutral colours on the theme's own ramp (panel = lightest, ink = darkest): dark surfaces turn light,
   light text turns dark, coloured things keep their colour (bright coloured text is deepened so it reads on paper). Nothing runs per frame;
   dark themes have no sheet at all. Rules added later (windows built on first open) are picked up by one debounced re-read.
   UI.tmeX=false switches the pass off. TME.info() says how many rules it restated and how long it took. ===== */
const TME={el:null,n:0,ms:0,t:0,seen:0,
 SKIP:/tm-light|#splash|\.ab2?\b|\.abC|#loading|#ldg|\.tmcard|\.thcard|#tmCards|#dawPres|\.apic|\.lsp[A-Z](?![A-Za-z])|\.clip\b|\.mxcol|\.pianok|\.wk\b|\.bk\b/,
 PROP:/^(color|background-color|background-image|border-(top|right|bottom|left)-color|outline-color|fill|stroke|box-shadow|caret-color|text-decoration-color|column-rule-color|scrollbar-color)$/,
 /* task TEN: a rule for a chosen, lit or pressed state is restated whole (its colours that need no change too), so it still wins over the restated rule of the resting state */
 STATE:/\.(on|sel|act|active|cur|lit|open|pri)\b|\[aria-(pressed|selected|checked|current)|:checked|:hover|:active|:focus/,
 SH:['background','border','border-top','border-right','border-bottom','border-left','border-color','outline'],
 /* the few colours that live in inline styles (out of a style sheet's reach), restated by hand */
 EXTRA:'html.tm-light .lcd{--lc:var(--tm-ink)!important}html.tm-light{color-scheme:light;--lf-mxdark:.1}',
 hex(h){h=h.slice(1);if(h.length<5)h=[...h].map(c=>c+c).join('');return[parseInt(h.slice(0,2),16),parseInt(h.slice(2,4),16),parseInt(h.slice(4,6),16),h.length>6?parseInt(h.slice(6,8),16)/255:1]},
 /* one colour -> its light-theme colour, or null to leave it */
 map(r,g,b,a,kind){const mx=Math.max(r,g,b),mn=Math.min(r,g,b),ch=mx-mn,L=(mx+mn)/510,P=TME.P,I=TME.I,tx=kind==='t';
  if(a===0)return null;
  if(ch<30||(L<.22&&ch<80&&!tx)){/* a neutral, or a dark tinted panel */
   if(tx&&L<.16)return null;/* dark text sits on a bright fill: it stays */
   if(!tx&&mx<12){/* black: a shadow or a darkening veil: lighter, never inverted */return[r,g,b,a*(kind==='s'?.3:.22)]}
   if(a<1&&mn>236)return[I[0],I[1],I[2],Math.min(1,a*(tx?1:1.5))];/* a white veil or hairline: the ink at the same strength */
   const t=tx?Math.min(1,.3+L*1.05):Math.min(1,L);return[Math.round(P[0]+(I[0]-P[0])*t),Math.round(P[1]+(I[1]-P[1])*t),Math.round(P[2]+(I[2]-P[2])*t),a]}
  if(tx&&L>.52){/* bright coloured text or line: same hue, deep enough for paper */const k=.36/L,m=mx*k,s=Math.min(1,(ch/mx)*1.15);return[Math.round(m*(1-s*(1-(r-mn)/ch))+0),Math.round(m*(1-s*(1-(g-mn)/ch))),Math.round(m*(1-s*(1-(b-mn)/ch))),a]}
  return null},
 fmt(c){return c[3]>=1?'rgb('+c[0]+','+c[1]+','+c[2]+')':'rgba('+c[0]+','+c[1]+','+c[2]+','+(+c[3].toFixed(3))+')'},
 val(v,kind){let hit=false;
  const out=v.replace(/rgba?\(\s*([\d.]+)[\s,]+([\d.]+)[\s,]+([\d.]+)(?:\s*[,/]\s*([\d.]+%?))?\s*\)|#[0-9a-fA-F]{3,8}\b|\b(white|black)\b/g,(m,r,g,b,a,w)=>{let c;
    if(w)c=w==='white'?[255,255,255,1]:[0,0,0,1];else if(m[0]==='#'){if(m.length===6||m.length===8||m.length>9)return m;c=TME.hex(m)}else c=[+r,+g,+b,a==null?1:/%$/.test(a)?parseFloat(a)/100:+a];
    const o=TME.map(c[0],c[1],c[2],c[3],kind);if(!o)return m;hit=true;return TME.fmt(o)});
  return hit?out:null},
 sel(s){/* every selector of the list gets the light theme in front */let d=0,cur='',L=[];for(const ch of s){if(ch==='('||ch==='[')d++;else if(ch===')'||ch===']')d--;if(ch===','&&!d){L.push(cur);cur=''}else cur+=ch}L.push(cur);
  return L.map(x=>{x=x.trim();if(/^(html|:root)/.test(x))return x.replace(/^(html|:root)/,'html.tm-light');return'html.tm-light '+x}).join(',')},
 rules(list,out){for(const r of list){if(r.type===1){const st=r.style;if(!st||!st.length||TME.SKIP.test(r.selectorText))continue;let o='';const stt=TME.STATE.test(r.selectorText);
    for(let i=0;i<st.length;i++){const p=st[i],cu=p.charCodeAt(0)===45&&p.charCodeAt(1)===45;if(!cu&&!TME.PROP.test(p))continue;if(cu&&/^--tm-/.test(p))continue;const v=st.getPropertyValue(p);if(!v||v.length>900)continue;if(v.indexOf('var(--tm-')>=0){if(stt&&!cu)o+=p+':'+v+(st.getPropertyPriority(p)?'!important':'')+';';continue}
     if(cu){const m=/^\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})\s*$/.exec(v);if(m){/* a colour kept as "r,g,b" (glass tints, veils): the same ramp; !important so it also wins over a value the sliders wrote on <html> */const c=TME.map(+m[1],+m[2],+m[3],1,'b');if(c)o+=p+':'+c[0]+','+c[1]+','+c[2]+'!important;';continue}}
     const kind=p==='color'||p==='fill'||p==='stroke'||p==='caret-color'||p==='text-decoration-color'?'t':p==='box-shadow'?'s':'b',nv=TME.val(v,kind);if(nv||stt)o+=p+':'+(nv||v)+(st.getPropertyPriority(p)?'!important':'')+';'}
    /* a shorthand written with var() has no readable longhands: restate the shorthand itself */
    for(const p of TME.SH){const v=st.getPropertyValue(p);if(!v||v.indexOf('var(')<0||v.indexOf('var(--tm-')>=0||v.length>900)continue;const nv=TME.val(v,'b');if(nv||stt)o+=p+':'+(nv||v)+(st.getPropertyPriority(p)?'!important':'')+';'}
    if(o){out.push(TME.sel(r.selectorText)+'{'+o+'}');TME.n++}}
   else if(r.type===4||r.type===12){const sub=[];try{TME.rules(r.cssRules,sub)}catch(e){}if(sub.length)out.push((r.type===4?'@media '+r.conditionText:'@supports '+r.conditionText)+'{'+sub.join('')+'}')}}},
 build(){const t0=performance.now(),tok=window.TM_HOOKS&&TM_HOOKS.tokens&&TM_HOOKS.tokens(),on=UI.tmeX!==false&&tok&&tok.mode==='light'&&document.documentElement.classList.contains('tm-light');
  if(!on){if(TME.el){TME.el.remove();TME.el=null}TME.n=0;return}
  TME.P=TME.hex(tok.panel||'#fafafa');TME.I=TME.hex(tok.ink||'#18191b');TME.n=0;const out=[];let n=0;
  for(const sh of document.styleSheets){if(sh.ownerNode===TME.el)continue;n++;try{TME.rules(sh.cssRules,out)}catch(e){}}
  if(!TME.el){TME.el=document.createElement('style');TME.el.id='tmeCss'}TME.el.textContent=out.join('\n')+'\n'+TME.EXTRA;document.head.appendChild(TME.el);TME.seen=n;TME.ms=performance.now()-t0;try{if(window.TEN)TEN.settle()}catch(e){}},
 soon(ms){clearTimeout(TME.t);TME.t=setTimeout(()=>{try{TME.build()}catch(e){console.error('task TME',e)}},ms||60)},
 info(){return{rules:TME.n,ms:Math.round(TME.ms),sheets:TME.seen,on:!!TME.el}}};
try{TM_HOOKS.applied(()=>{if(!window.TEN)TME.soon(40)})}catch(e){}/* task TEN: the theme engine (below) runs this pass itself, in its own order */
/* style sheets that arrive later (a window built on its first opening): one re-read, only while a light theme is on */
try{new MutationObserver(m=>{if(!TME.el)return;for(const x of m)for(const nd of x.addedNodes)if(nd!==TME.el&&nd.nodeName==='STYLE'){TME.soon(400);return}}).observe(document.head,{childList:true})}catch(e){}
TME.soon(1200);window.TME=TME;
/* ===== end task TME ===== */
