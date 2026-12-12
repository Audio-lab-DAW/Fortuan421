/*LGF-D*/ /* task LGF round D (Ilja, 12 Dec 18:50): no Follow button any more. A tiny mark inside the Logic playhead marker shows the follow mode;
   when the playhead is out of view a small arrow at the edge of the time bar shows which way it is. Right-click anywhere on the playhead (or that arrow)
   opens the playhead menu. The Snap menu items get small pictures of their grid. */
function lgfPhGlyph(g,cx,y){if(!UI.follow)return;const m=UI.followMode||'center';g.save();g.fillStyle='rgba(10,12,16,.85)';g.strokeStyle='rgba(10,12,16,.85)';g.lineWidth=1.2;g.lineCap='round';g.beginPath();
  if(m==='center'){g.arc(cx,y+4.2,1.7,0,Math.PI*2);g.fill()}
  else if(m==='stay'){g.fillRect(cx-.6,y+2,1.2,4.6)}
  else if(m==='page'){g.moveTo(cx-2.2,y+2.2);g.lineTo(cx+.4,y+4.3);g.lineTo(cx-2.2,y+6.4);g.stroke();g.fillRect(cx+1.6,y+2,1.1,4.6)}
  else{g.moveTo(cx-1.6,y+2);g.lineTo(cx+1.6,y+4.3);g.lineTo(cx-1.6,y+6.6);g.closePath();g.fill()}g.restore()}
function lgfOnPh(x,y){if(y<TY||x<X0-2)return false;const px=X0+(curDisp()-V.x)*V.ppb;return Math.abs(x-px)<=6}
addEventListener('contextmenu',e=>{if(e.target!==arr)return;const{x,y}=arrPt(e);const onJ=FBJ&&x>=FBJ.x-2&&x<=FBJ.x+FBJ.w+2&&y>=FBJ.y-2&&y<=FBJ.y+FBJ.h+2;if(!onJ&&!lgfOnPh(x,y))return;if(y>=AY&&!onJ){const H=typeof arrHit==='function'?arrHit(x,y):null;if(H&&H.c&&Math.abs(x-(X0+(curDisp()-V.x)*V.ppb))>3)return}
  e.preventDefault();e.stopImmediatePropagation();followMenu(e.clientX,e.clientY)},true);
/* Snap menu pictures: a strip of the ruler with the snap points of each choice */
function lgfSnIc(v){const W=34,H=14,o=[];const tk=(x,h,c)=>o.push('<rect x="'+x.toFixed(1)+'" y="'+(H-h)+'" width="1.3" height="'+h+'" fill="'+c+'"/>');const A='#9cc0ff',D='rgba(156,192,255,.35)';
  const n={bar8:1,bar4:2,bar2:3,bar:4,halfbar:6,beat:8,half:12,quarter:16,eighth:24,tick:40,smp:64}[v];
  if(n){const st=(W-2)/n;for(let i=0;i<=n;i++)tk(1+i*st,i%Math.max(1,Math.round(n/4))===0?H:Math.max(4,H-5),n>24?D:A)}
  else if(v==='t4'||v==='third'||v==='sixth'){const k={t4:3,third:6,sixth:12}[v],st=(W-2)/k;for(let i=0;i<=k;i++)tk(1+i*st,i%3===0?H:H-4,A);o.push('<path d="M2 4q'+(st*1.5)+' -4 '+(st*3)+' 0" fill="none" stroke="'+A+'" stroke-width="1"/>')}
  else if(v==='auto'){for(let i=0;i<=8;i++)tk(1+i*4,i%4===0?H:i%2===0?H-4:H-7,A)}
  else if(v==='off'){for(let i=0;i<=4;i++)tk(1+i*8,H-3,D);o.push('<path d="M3 2l28 10" stroke="#ff7b72" stroke-width="1.6" stroke-linecap="round"/>')}
  return'<svg viewBox="0 0 '+W+' '+H+'" aria-hidden="true">'+o.join('')+'</svg>'}
{const _m=gsnMenu;gsnMenu=function(cx,cy){const r=_m.apply(this,arguments);try{const mn=document.getElementById('ctxm');if(mn&&Array.isArray(MENU)){mn.classList.add('lgfsn');MENU.forEach((it,i)=>{if(!it||!it.label)return;const o=GSN.list.find(q=>q[1]===it.label||(q[0]==='auto'&&/^Adaptive/.test(it.label)));if(!o)return;const b=mn.querySelector('button[data-i="'+i+'"]');if(!b||b.querySelector('.lgfsi'))return;const s=document.createElement('span');s.className='lgfsi';s.innerHTML=lgfSnIc(o[0]);b.appendChild(s)})}}catch(e){}return r};ftSnMenu=gsnMenu;try{FT_HOOKS.snapMenu.open=gsnMenu}catch(e){}}
{const st=document.createElement('style');st.textContent='#ctxm.lgfsn button{position:relative}#ctxm.lgfsn .lgfsi{margin-left:auto;padding-left:14px;display:flex;align-items:center;opacity:.85}#ctxm.lgfsn .lgfsi svg{width:34px;height:14px}#ctxm.lgfsn button:hover .lgfsi{opacity:1}';document.head.appendChild(st)}
/*LGF-D-END*/
