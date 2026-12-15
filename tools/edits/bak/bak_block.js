/* ===== task BAK (Ilja, 15 Dec 2026): bake what never changes, so the browser does not draw it again and again =====
   Ilja: "analyze the whole DAW and see if you can bake in more things like this ... this should have been baked in all along".
   Ranked list and measurements: docs/perf/baking-audit.md. Every piece has its own switch UI.bak<Piece>=false (old drawing); UI.bakX=false = all off.
     Edge   the glass edge light (the ::before hairline ring and ::after inner glow of .lg / .fwin / #ctxm / .modal>div / .setw) is drawn
            from colours multiplied by --edge. Edge light is 0 by default (Settings), so every panel drew fully transparent gradients
            through an xor mask, on the panel's whole area, at each repaint (the dock: 12.6 ms of 34 ms headless). While --edge is 0 and
            no live edge (--elb) is set, those two pseudo-elements are not drawn at all. Pixel-identical: they were invisible.
   Counters: BAK_HOOKS.n(). Names start with bak / BAK. */
const BAK={n:{edge:0}};
function bakOn(k){try{return UI.bakX!==false&&(!k||UI['bak'+k]!==false)}catch(e){return false}}
{const st=document.createElement('style');st.id='bakCss';
 const P=['.lg','.fwin','#ctxm','.modal>div','.setw'],S=[];for(const p of P)for(const w of['::before','::after'])S.push('html.bakE0 '+p+w);
 st.textContent=S.join(',')+'{display:none!important}';document.head.appendChild(st)}
/* Edge: follow --edge as applyTrans writes it (the only writer) */
function bakEdge(){const r=document.documentElement,v=r.style.getPropertyValue('--edge'),z=bakOn('Edge')&&v!==''&&!(parseFloat(v)>0);
  if(r.classList.contains('bakE0')!==z){r.classList.toggle('bakE0',z);BAK.n.edge++}}
{const _a=applyTrans;applyTrans=function(){const x=_a.apply(this,arguments);try{bakEdge()}catch(e){}return x}}
try{bakEdge()}catch(e){}
window.BAK_HOOKS={n:()=>({...BAK.n}),edge:bakEdge};
/* ===== end of task BAK ===== */
