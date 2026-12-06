/* ---- v0.7xx (task EQS S3): the analyser's settings, in the Pro EQ's own menu (right-click the empty graph) and behind a small
   '...' button at the end of the Off / Post / Pre+Post switch (eqan, which the More drawer carries): Speed (Slow, Medium, Fast,
   Very fast), Resolution (Low, Medium, High, Maximum), Tilt (0, 3, 4.5, 6 dB an octave), Range (60, 90, 120 dB) and the Peak line
   (Off, Hold, Freeze, Reset). Saved in the project with the EQ (f.p.eqs = {sp,res,tilt,rng,pk}); defaults Medium, Medium, 4.5, 90, Off.
   Control id device.eq.analyserMenu (docs/ids.md). The EQ's sound does not change. ---- */
const EQS3={menu:null,opens:0,
  SP:[['s','Slow'],['m','Medium'],['f','Fast'],['v','Very fast']],RES:[['l','Low'],['m','Medium'],['h','High'],['x','Maximum']],
  TILT:[0,3,4.5,6],RNG:[60,90,120],PK:[['off','Off'],['hold','Hold'],['freeze','Freeze']]};
function eqsFxById(id){id=String(id);const t=typeof curT==='function'?curT():null;let f=t&&t.fx&&t.fx.find(x=>String(x.id)===id);
  if(!f)for(const T of S.tracks){f=(T.fx||[]).find(x=>String(x.id)===id);if(f)break}return f&&f.type==='eq'?f:null}
function eqsSet(f,k,v){pushUndo();f.p.eqs=Object.assign({},f.p.eqs||{},{[k]:v});if(k==='pk'){const s=EQS2.st.get(String(f.id));if(s){s.post.K.fill(EQS2.FL);s.pkOn=false}}changed(false)}
/* the menu's items for one EQ */
function eqsMenuItems(f){const c=f.p.eqs||{},sp=EQS2.SP[c.sp]?c.sp:'m',res=EQS2.RES[c.res]?c.res:'m',tilt=c.tilt!=null&&EQS3.TILT.includes(+c.tilt)?+c.tilt:4.5,
  rng=EQS3.RNG.includes(c.rng)?c.rng:90,pk=c.pk==='hold'||c.pk==='freeze'?c.pk:'off',it=[];
  it.push({head:'Analyser speed'});for(const[k,l]of EQS3.SP)it.push({label:l,check:sp===k,act:()=>eqsSet(f,'sp',k)});
  it.push({head:'Resolution'});for(const[k,l]of EQS3.RES)it.push({label:l,check:res===k,act:()=>eqsSet(f,'res',k)});
  it.push({head:'Tilt'});for(const v of EQS3.TILT)it.push({label:(v?INS.num(v,1).replace(/\.0$/,''):'0')+' dB an octave',check:tilt===v,act:()=>eqsSet(f,'tilt',v)});
  it.push({head:'Range'});for(const v of EQS3.RNG)it.push({label:v+' dB',check:rng===v,act:()=>eqsSet(f,'rng',v)});
  it.push({head:'Peak line'});for(const[k,l]of EQS3.PK)it.push({label:l,check:pk===k,act:()=>eqsSet(f,'pk',k==='off'?undefined:k)});
  if(pk!=='off')it.push({label:'Reset the peak line',act:()=>{const s=EQS2.st.get(String(f.id));if(s){s.post.K.fill(EQS2.FL)}}});
  return it}
function eqsMenu(f,x,y){EQS3.opens++;openMenu(x,y,eqsMenuItems(f))}
/* right-click on the empty graph: the EQ's menu (Add band) gets the analyser's settings below */
addEventListener('contextmenu',e=>{const cv=e.target&&e.target.closest&&e.target.closest('canvas.eqv');EQS3.menu=cv?{id:cv.dataset.id,at:performance.now()}:null},true);
{const _om=openMenu;openMenu=function(cx,cy,items){const M=EQS3.menu;if(M&&Array.isArray(items)&&items[0]&&items[0].head==='Add band'&&performance.now()-M.at<300){EQS3.menu=null;
    try{const f=eqsFxById(M.id);if(f&&f.p.an!=='off'){EQS3.opens++;items=items.concat(['-'],eqsMenuItems(f))}}catch(err){console.error('task EQS S3',err)}}
  return _om.call(this,cx,cy,items)}}
/* the '...' button at the end of the analyser switch */
{const _d=eqDev;eqDev=function(t,f){const h=_d.apply(this,arguments);try{if(typeof h==='string'&&f&&f.type==='eq')
    return h.replace(/(<div class="seg eqan"[^>]*>(?:<button[^>]*>[^<]*<\/button>)*)<\/div>/,'$1<button type="button" class="eqsm" data-eqsm="1" data-al="device.eq.analyserMenu" aria-haspopup="true" title="Analyser display: speed, resolution, tilt, range and the peak line">…</button></div>')}catch(e){}return h}}
addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('[data-eqsm]');if(!b)return;e.preventDefault();e.stopPropagation();
  const dv=b.closest('.dev'),f=dv&&eqsFxById(dv.dataset.id);if(!f)return;const r=b.getBoundingClientRect();eqsMenu(f,r.left,r.bottom+2)},true);
EQS_HOOKS.menu=f=>eqsMenuItems(f);
/* ---- end task EQS S3 ---- */
