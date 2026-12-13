/* task SMH (Ilja, 13 Dec 2026): submenus open on hover as a second menu beside the row (a flyout), everywhere openMenu is used.
   Hover a row with › for ~140 ms: its menu opens to the right (left if no room). A safe triangle from the pointer to the flyout's
   near edge keeps it open while the pointer travels into it. Click or → also open it (→ and Enter focus its first row), ← or Esc close it.
   Rows of a flyout act like the main menu's (act, chips, switches, keep, nested kids). Falls back to the old drill-in (ovMSub) when
   neither side has room. No loop or timer of its own beyond one hover timeout. Off switch: UI.smhX=false (drill-in as before). */
const OVS={lv:[],tm:0,px:null,py:null};
function ovSItems(cont){return cont===ctxm?MENU:(cont&&cont._items)||[]}
function ovSLevel(cont){return cont===ctxm?0:+cont.dataset.lv||0}
function ovSClose(from){clearTimeout(OVS.tm);while(OVS.lv.length>from){const L=OVS.lv.pop();L.row.classList.remove('ovsubon');L.row.setAttribute('aria-expanded','false');L.el.remove()}}
function ovSClear(){clearTimeout(OVS.tm);OVS.lv=[];OVS.px=OVS.py=null}
function ovSOpen(row,kids,focus){if(UI.smhX===false||!row||!kids||!kids.length||ctxm.hidden)return false;
  const cont=row.closest('.ovfly')||ctxm,L=ovSLevel(cont),cur=OVS.lv[L];
  if(cur&&cur.row===row){if(focus)ovMFocus(ovSBtns(cur.el)[0]);return true}ovSClose(L);
  const el=document.createElement('div');el.className='ovfly';el.setAttribute('role','menu');el.dataset.lv=L+1;el._items=kids;el.innerHTML=ovMenuHTML(kids);
  el.style.left='0px';el.style.top='0px';cont.appendChild(el);
  /* screen px to css px (ancestor zoom): measure one known step */
  const a=el.getBoundingClientRect();el.style.left='100px';const zf=(el.getBoundingClientRect().left-a.left)/100||1;
  const cr=cont.getBoundingClientRect(),rr=row.getBoundingClientRect(),fw=a.width/zf,fh=a.height/zf,cw=cr.width/zf;
  let left=cw-4;if(cr.left+(left+fw)*zf>innerWidth-4){left=4-fw;if(cr.left+left*zf<4){el.remove();return false}}
  let top=(rr.top-cr.top)/zf-6;const sb=cr.top+(top+fh)*zf;if(sb>innerHeight-6)top-=(sb-innerHeight+6)/zf;if(cr.top+top*zf<4)top=(4-cr.top)/zf;
  el.style.left=left+'px';el.style.top=top+'px';el.classList.toggle('ovleft',left<0);
  row.classList.add('ovsubon');row.setAttribute('aria-expanded','true');OVS.lv.push({el,row});
  if(focus)ovMFocus(ovSBtns(el)[0]);return true}
function ovSBtns(el){return[...el.querySelectorAll('button')].filter(b=>b.closest('.ovfly')===el&&!b.disabled&&b.getClientRects().length)}
/* is (x,y) inside the triangle from the last pointer point to the flyout's near edge (a little wider than the edge) */
function ovSTri(px,py,x,y,el){const r=el.getBoundingClientRect(),lf=el.classList.contains('ovleft'),ex=lf?r.right:r.left,ax=px,ay=py,bx=ex,by=r.top-8,cx=ex,cy=r.bottom+8;
  if(lf?x>px+1:x<px-1)return false;const s=(p1x,p1y,p2x,p2y,p3x,p3y)=>(p1x-p3x)*(p2y-p3y)-(p2x-p3x)*(p1y-p3y);
  const d1=s(x,y,ax,ay,bx,by),d2=s(x,y,bx,by,cx,cy),d3=s(x,y,cx,cy,ax,ay);return!((d1<0||d2<0||d3<0)&&(d1>0||d2>0||d3>0))}
/* what the pointer is over decides: a row with kids opens its flyout, any other row of that level closes deeper flyouts */
function ovSDecide(t){if(ctxm.hidden||!t||!ctxm.contains(t))return;const cont=t.closest('.ovfly')||ctxm,L=ovSLevel(cont),b=t.closest('button');
  if(!b||(b.closest('.ovfly')||ctxm)!==cont)return;
  const it=b.dataset.i!=null&&!b.closest('.ovcrow,.mchips,.sws')?ovSItems(cont)[+b.dataset.i]:null;
  if(it&&it.kids&&!b.disabled)ovSOpen(b,it.kids,false);else if(OVS.lv.length>L)ovSClose(L)}
function ovSMove(e){if(e.pointerType==='touch'||UI.smhX===false)return;const x=e.clientX,y=e.clientY,px=OVS.px,py=OVS.py;OVS.px=x;OVS.py=y;
  const t=e.target;if(!t||!t.closest)return;const cont=t.closest('.ovfly')||ctxm,L=ovSLevel(cont),child=OVS.lv[L],b=t.closest('button');
  clearTimeout(OVS.tm);if(child&&b===child.row)return;if(!b&&!child)return;
  const it=b&&b.dataset.i!=null&&!b.closest('.ovcrow,.mchips,.sws')?ovSItems(cont)[+b.dataset.i]:null,opens=!!(it&&it.kids&&!b.disabled);
  if(!opens&&!child)return;
  if(child&&px!=null&&ovSTri(px,py,x,y,child.el)){OVS.tm=setTimeout(()=>ovSDecide(document.elementFromPoint(OVS.px,OVS.py)),260);return}
  OVS.tm=setTimeout(()=>ovSDecide(t),opens?140:110)}
/* a click inside a flyout: the same rules as the main menu's click handler, for that flyout's items */
function ovSClick(e,fl){const items=fl._items||[],own=x=>x&&x.closest('.ovfly')===fl;
  const sw=e.target.closest('[data-sw]');if(own(sw)){const it=items.find(x=>x&&x.swatches);closeMenu();if(it)it.act(sw.dataset.sw);return}
  const ch=e.target.closest('[data-ci]');if(own(ch)){const[i,j]=ch.dataset.ci.split(':').map(Number),c=items[i].chips[j];c.act();if(c.tog){c.on=!c.on;ch.classList.toggle('on',c.on)}else closeMenu();return}
  const b=e.target.closest('button[data-i]');if(!own(b)||b.disabled)return;const it=items[+b.dataset.i];if(!it)return;
  if(it.kids){ovSOpen(b,it.kids,e.detail===0);return}
  if(it.sw||it.check!==undefined&&it.keep){it.act();it.check=!it.check;const i=b.querySelector('i');if(i)i.classList.toggle('on',it.check);return}
  if(it.rename){ovRenameOpen(it.rename);return}
  closeMenu();it.act()}
/* keys while focus is in a flyout: ↑↓ move, → opens a deeper one, ← or Esc go back to the parent row, Enter or Space click */
function ovSKey(e){const a=document.activeElement,fl=a&&a.closest&&a.closest('.ovfly');if(!fl||!ctxm.contains(fl))return false;const k=e.key,L=ovSBtns(fl),i=L.indexOf(a);e.stopPropagation();
  if(k==='ArrowDown'||k==='ArrowUp'){e.preventDefault();if(L.length)ovMFocus(L[i<0?0:(i+(k==='ArrowDown'?1:L.length-1))%L.length]);return true}
  if(k==='Home'||k==='End'){e.preventDefault();ovMFocus(k==='Home'?L[0]:L[L.length-1]);return true}
  if(k==='ArrowRight'){e.preventDefault();const it=a.dataset.i!=null&&fl._items[+a.dataset.i];if(it&&it.kids)ovSOpen(a,it.kids,true);return true}
  if(k==='ArrowLeft'||k==='Escape'){e.preventDefault();const lv=+fl.dataset.lv,P=OVS.lv[lv-1];ovSClose(lv-1);if(P)ovMFocus(P.row);return true}
  if(k==='Enter'||k===' '){e.preventDefault();OVM.ret=true;a.click();if(!ctxm.hidden)OVM.ret=false;return true}
  if(k==='Tab'){e.preventDefault();OVM.ret=true;closeMenu();return true}
  e.preventDefault();return true}
ctxm.addEventListener('pointermove',ovSMove,{passive:true});
/* ===== end of task SMH ===== */
