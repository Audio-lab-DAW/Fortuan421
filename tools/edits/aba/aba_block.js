/* ===== task ABA (Ilja, 16 Dec 2026): the new About window. No orbiting planets any more: the axolotl picture of the splash fills the window
   (axolotl on the right, brightened the same way as the splash card), the Fortuan 4:2:1 title, version and Axolotl Alpha tag sit top left in the
   splash's style, and a short list of the app's big features sits under them in two columns. Window shape: wide card (1.72 : 1), every size in
   container units, so it scales as one picture with the window. Static: no canvas, no loop, no timer, no animation (cpu-rules); the picture
   is the splash picture at 1920 x 1200 (WebP, #abaImgData, made from desktop/spl/splash.jpg by the edit script) with a fixed filter, drawn once. The native app still adds its Page / Engine /
   App shell rows to .abI (nbuVers). UI.abaX=false brings the old About window back. Edit script: tools/edits/aba/aba_insert.py ===== */
const ABA_FEAT=[
 ['ai','Cortex','A neural instrument that learns sounds'],
 ['mic','Sing','Hum a melody and an instrument plays it'],
 ['auto','Automation editor','Draw, bend and simplify every move'],
 ['bounce','Audio warping','Any recording locks to the grid'],
 ['grid','Clip view','Launch clips and scenes live'],
 ['notes','Pitch editor','Reshape sung notes right on the clip'],
 ['block','421Thalamus engine','Its own native engine, steady playback'],
 ['stems','Stem splitter','Vocals, drums and bass from any song'],
 ['lfo','Modulators','LFO, Random and Steps on any knob'],
 ['browse','Push 1','Display, pads, knobs and mixer'],
 ['presets','Chord memory','Chord strips, the pads follow along'],
 ['pulse','Synapse','A second neural instrument','soon']];
const ABA={n:{open:0},img:false};
function abaImg(){if(ABA.img)return;ABA.img=true;try{/* the 1920 x 1200 picture (WebP in #abaImgData), decoded once into a blob URL at the first opening */
  const d=document.getElementById('abaImgData'),b=d&&d.textContent.trim();if(!b)return;const s=atob(b),a=new Uint8Array(s.length);for(let i=0;i<s.length;i++)a[i]=s.charCodeAt(i);
  const u=URL.createObjectURL(new Blob([a],{type:'image/webp'})),st=document.createElement('style');st.id='abaImgCss';st.textContent='#splash.aba .abaP::before{background-image:url('+u+')}';document.head.appendChild(st)}catch(e){}}
/* built-in counts leave out the VST3 slot and the scanned plug-ins (those are counted on their own) */
function abaN(o){let n=0;for(const k in o)if(k!=='vst3'&&!(o[k]&&o[k].nbv))n++;return n}
/* Ilja (16 Dec): how many VST3 plug-ins the desktop app's scan found; hidden where there is no scan (web) */
function abaVst(){try{const L=NBV.list&&NBV.list.plugins;if(!Array.isArray(L))return[];return[['VST3 plug-ins',L.length]]}catch(e){return[]}}
function abaHtml(){const sr=ctx?ctx.sampleRate:0,ua=navigator.userAgent,br=/Chrome\/(\d+)/.exec(ua),sf=/Version\/([\d.]+).*Safari/.exec(ua);
  const info=[['Build',BUILD],['Sound',(window.audiolabDesktop?'421Thalamus':'Web Audio')+(sr?' · '+(sr/1000)+' kHz':'')],['Instruments',abaN(PRESETS)],['Effects',abaN(FXDEF)],...abaVst(),['Platform',(/Mac/.test(ua)?'macOS':/Win/.test(ua)?'Windows':'Desktop')+' · '+(br?'Chrome '+br[1]:sf?'Safari '+sf[1]:'Browser')]];
  const ico=k=>{try{return ahfSvg(k)}catch(e){return''}};
  return'<div class="abaC" role="dialog" aria-label="About Fortuan"><div class="abaP" aria-hidden="true"></div><div class="abaIn">'
   +'<div class="abaT"><h1>Fortuan<span class="abaS">4<span>:</span>2<span>:</span>1</span></h1><div class="abaV">VERSION '+esc(VERSION)+'</div><div class="abaR"><span class="g">'+esc((RELEASE_NAME||'Axolotl').toUpperCase())+'</span><span>·</span><span>ALPHA</span></div></div>'
   +'<div class="abaF">'+ABA_FEAT.map(([k,n,d,s])=>'<div class="abaI'+(s?' soon':'')+'"><span class="ic">'+ico(k)+'</span><span class="tx"><span class="n">'+esc(n)+(s?'<span class="tg">Coming soon</span>':'')+'</span><span class="d">'+esc(d)+'</span></span></div>').join('')+'</div>'
   +'<div class="abI">'+info.map(([a,b])=>'<div><span>'+esc(a)+'</span><span class="v">'+esc(String(b))+'</span></div>').join('')+'</div>'
   +'<div class="abaB"><div class="by">Designed by <span>Ilja V. Jakovliev</span><span class="abaCp">© 2026 Ilja V. Jakovliev. All rights reserved.</span></div>'
   +'<button type="button" id="abUpd" title="'+(window.audiolabDesktop?'Looks for a newer Fortuan, shows what is new and installs it inside the app':'Shows which version this is. The web version is always current.')+'">Check for updates</button></div>'
   +'</div><button type="button" class="abaX" aria-label="Close" title="Close (Esc)">✕</button></div>'}
function abaOpen(){if(SPL)return;abaImg();const el=document.createElement('div');el.id='splash';el.className='aba';el.innerHTML=abaHtml();document.body.appendChild(el);SPL={el,t0:performance.now()};ABA.n.open++;
  el.addEventListener('click',e=>{if(e.target===el||(e.target.closest&&e.target.closest('.abaX')))hideSplash()});return el}
{const _ss=showSplash;showSplash=function(about){if(about===true&&!(typeof UI==='object'&&UI.abaX===false))return abaOpen();return _ss.apply(this,arguments)}}
/* ===== end task ABA ===== */
