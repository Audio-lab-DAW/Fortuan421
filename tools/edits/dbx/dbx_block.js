/* ===== task DBX (Ilja, 17 Dec 2026, 05:21): a lit dial screen only where it helps you find your way. "More important dials will be in boxes and less
   important ones not ... for important dials the box should be a little bit larger ... when there is a single dial it's fine to have it in a box."
   Every dial keeps the KRW layout (label, ring, value, ticks); dbxLv(k) says what it gets:
     2 = a main dial: screen, a little wider, ring a little bigger      1 = screen as before      0 = no screen, ring a little smaller, no lamp
   Rules, in this order: VST parameter pages keep every screen (Ilja); the table DBX_T (device type -> 'main dials|other boxed dials', by control id);
   a dial with no other dial near it (DBX.far px, same device) keeps its screen. Off: UI.dbxX=false (every dial boxed again), KRW_HOOKS.off as before. ===== */
const DBX={far:128,big:1.1,small:.9,wide:6,
  T:{saw:'cutoff',square:'cutoff',sub:'cutoff',bass:'cutoff',reese:'cutoff',pad:'cutoff',strings:'cutoff',pluck:'cutoff',keys:'cutoff',
    drums:'tune',acid:'cut',sfx:'tone',plant:'morph',perc:'tune',sampler:'tune',kick:'tune',wtab:'cut',zsnare:'tune|dec',zclap:'freq',zhat:'dec',ztom:'tune',
    growl:'mouth|fm,depth,scr,drive',emit:'rate1|lv1',vgrain:'gsz|gain',vfm:'idx|gain',fm6:'',orb:'idx|gain',sbass:'shp|drv',bball:'grav|tune',psyb:'cut|acc',
    'i:crk':'spd|mix',vxsyn:'str|thr',vxkit:'gain','i:rmat':'mat|hard,mix','i:fila':'loss|hard,mix',mlth:'imp,mlev|olev,xlev,gain',acen:'tune',quasar:'tune','i:cortex':'morph|mix,gate',
    comp:'ratio|mix',delay:'time|feedback,mix',reverb:'decay|mix',drive:'drive|mix',filter:'freq',chord:'|strum',side:'depth',ott:'depth',tdelay:'time|feedback,mix',
    blur:'blur|mix',phaser:'rate|mix',bnotes:'grav',spec:'',loud:'target',limit:'|rel',clip:'gain|mix',afilt:'freq|mix',filter2:'freq|mix',hall:'decay|mix',sat:'|mix',
    comb:'freq|mix',clouds:'dens|mix',chorus:'depth|mix',crush:'bits|mix',gate:'|floor',shaper:'depth',ftvs:'depth',ftms:'depth',ftrot:'deg',mutil:'trans',tuner:'|ref',
    imager:'|sg',mband:'',trans:'attack,sustain|mix',deess:'freq|range',vocoder:'formant|mix',fshift:'shift|mix',pshift:'pitch',pcorr:'speed',conv:'decay|mix',
    reson:'depth',vdelay:'fb|mix',bdelay:'bounce|mix',measure:'',crk:'spd|mix',voice:'corr|mix',duck:'amt',etape:'time|rep,blend',bhole:'mass|mix,morph',
    prism:'pitch|mix',rmat:'mat|mix',fila:'loss|mix',ftrack:'',glue:'thr',dbus:'drive',cortex:'morph|mix,gate',sing:'|vel'},M:null};
function dbxOn(){try{return UI.dbxX!==false}catch(e){return true}}
function dbxType(d){try{const t=S.tracks.find(x=>x.id===selT);if(!t||!d)return'';if(d.dataset.d==='fx'){const f=t.fx.find(x=>x.id===d.dataset.id);return f?f.type:''}
  if(d.dataset.d==='inst'&&t.inst){const p=t.inst.preset;return DBX.T['i:'+p]!=null?'i:'+p:p}}catch(e){}return''}
function dbxMap(ty){if(!DBX.M){DBX.M={};for(const k in DBX.T){const [a,b]=DBX.T[k].split('|'),m={};for(const x of (a||'').split(','))if(x)m[x]=2;for(const x of (b||'').split(','))if(x)m[x]=1;DBX.M[k]=m}}return DBX.M[ty]||null}
/* called once per layout for the dials of one device (read phase): cs = [{k,cx,cy}] in screen pixels */
function dbxMark(d,cs){const on=dbxOn(),m=on?dbxMap(dbxType(d)):null,far=DBX.far*(cs.length?krwZ(cs[0].k):1);
  for(const o of cs){const k=o.k;let lv=1;
    if(on&&!k.closest('.vrcs')){const id=(k.dataset.c||'').split(':').pop();lv=m&&m[id]||0;
      if(!lv){let near=false;for(const q of cs)if(q!==o&&Math.abs(q.cx-o.cx)<far&&Math.abs(q.cy-o.cy)<far){near=true;break}if(!near)lv=1}}
    k._dbx=lv}}
/* where the room under a row of dials ends: the container's bottom, or the top of the first other control under the dials */
function dbxBand(p,o,ch){let b=ch;for(const c of p.children){if(c.classList.contains('kn')||c.tagName==='I'||!c.offsetHeight)continue;const t=c.offsetTop;if(t>=o.y+o.h*.6&&t<b)b=t}return b}
function dbxLv(k){return k._dbx==null?1:k._dbx}
function dbxStrip(k){k.classList.add('dbxN');k.classList.remove('dbxM');for(const l of k.querySelectorAll(':scope>i.krwLp,:scope>i.krwMw'))l.remove();
  for(const t of k.querySelectorAll(':scope>span,:scope>output,:scope>svg')){if(t.style.clipPath)t.style.clipPath='';if(t.dataset.krwS)delete t.dataset.krwS}k._krwM=null;k._krwC=null}
window.DBX_HOOKS={lv:dbxLv,table:DBX.T,state:()=>({boxed:document.querySelectorAll('#fxin .krwR').length,plain:document.querySelectorAll('#fxin .kn.dbxN').length,main:document.querySelectorAll('#fxin .kn.dbxM').length})};
/* ===== end task DBX ===== */
