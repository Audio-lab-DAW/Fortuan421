/* ===== task UPN2 (Ilja, 13 Dec 2026, 23:51): the Updates window's Installed and Newest tiles show the release NAME next to the number ("1.352 · Axolotl").
   Name = the feed's releaseName when a feed carries one, else this release's RELEASE_NAME. While a full update downloads, unpacks or waits to restart,
   the status line never says "You are up to date". No timer, no loop: it only runs inside updPaint, when the window is open. ===== */
function upn2Name(v,feed){const n=feed&&feed.releaseName;return String(n||RELEASE_NAME||'')}
function upn2Tiles(d){const r=UPD.r||{},nb=typeof NBU!=='undefined'&&NBU.r,o=nb&&nb.offered,ins=nb&&nb.installed,
    g=d.querySelectorAll('.updg>div>b');if(g.length<2)return;
  const put=(b,name)=>{const t=b.textContent.replace(/ · .*$/,'');if(!/^\d+\.\d+/.test(t))return;const w=name?t+' · '+name:t;if(b.textContent!==w)b.textContent=w};
  put(g[0],upn2Name(0,ins&&ins.releaseName?ins:r.installedFeed||r));put(g[1],upn2Name(0,o&&o.releaseName?o:r))}
function upn2Busy(d){const I=typeof NBU!=='undefined'&&NBU.ist;if(!I||!/^(download|unpack|restart)$/.test(I.stage))return;
  const s=d.querySelector('.upds');if(!s)return;const o=NBU.r&&NBU.r.offered,v=o&&o.page?updV(String(o.page)):'',
    t=I.stage==='download'?'Downloading the new version'+(v?' '+esc(v):'')+'. Keep Fortuan open.':I.stage==='unpack'?'Checking the new version…':'Restarting with the new version…';
  s.className='upds busy';s.innerHTML=(typeof mdOrb==='function'?mdOrb(16,null,'Working'):'')+'<span>'+t+'</span>'}
try{const _upN2=updPaint;updPaint=function(){const ret=_upN2.apply(this,arguments);try{const d=document.getElementById('updDlg');if(d){upn2Tiles(d);upn2Busy(d)}}catch(e){console.error('Updates names',e)}return ret}}catch(e){}
window.UPN2_HOOKS={name:upn2Name,set:(st,ist)=>{UPD.r=Object.assign({},UPD.r,{status:st});if(typeof NBU!=='undefined')NBU.ist=ist||null;updPaint()}};   /* test */
/* ===== end of task UPN2 ===== */
