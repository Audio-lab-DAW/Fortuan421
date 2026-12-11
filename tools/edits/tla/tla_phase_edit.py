import sys
p=sys.argv[1]+'/index.html';s=open(p).read()
def rep(a,b):
    global s
    if b in s:return
    assert s.count(a)==1,(s.count(a),a[:70]);s=s.replace(a,b)
rep("${sl('t_phase','Phase',0,360,tl.phase||0,'°')}","${sl('t_phase','Phase',-180,180,tl.phase||0,'°')}")
rep("asmGenPts({...W.o,phase:W.tl.phase||0},len,W.seed)","asmGenPts({...W.o,phase:(((W.tl.phase||0)%360)+360)%360},len,W.seed)")
open(p,'w').write(s)
# centred sliders (Ilja, 11 Dec): a slider that runs both ways from a middle shows a centre tick and its fill grows from the middle
s=open(p).read()
rep('<input type="range" data-ag="${key}" min="${mn}" max="${mx}" step="1" value="${v}"><output>${v}${u}</output></label>`;',
    '<input type="range" data-ag="${key}" min="${mn}" max="${mx}" step="1" value="${v}"${mn<0&&mx>0?` class="asmbi" style="--a:${Math.min((v-mn)/(mx-mn),.5)};--b:${Math.max((v-mn)/(mx-mn),.5)}"`:\'\'}><output>${v}${u}</output></label>`;')
rep("#asmWin .asmc input{min-width:0;width:100%}","#asmWin .asmc input{min-width:0;width:100%}#asmWin .asmbi{-webkit-appearance:none;appearance:none;height:14px;margin:0;background:transparent}#asmWin .asmbi::-webkit-slider-runnable-track{height:10px;border-radius:5px;background:linear-gradient(rgba(255,255,255,.75),rgba(255,255,255,.75)) 50% 50%/2px 10px no-repeat,linear-gradient(90deg,transparent calc(var(--a)*(100% - 12px) + 6px),#8ab4ff calc(var(--a)*(100% - 12px) + 6px),#8ab4ff calc(var(--b)*(100% - 12px) + 6px),transparent calc(var(--b)*(100% - 12px) + 6px)) 0 50%/100% 4px no-repeat,linear-gradient(rgba(255,255,255,.16),rgba(255,255,255,.16)) 0 50%/100% 4px no-repeat}#asmWin .asmbi::-webkit-slider-thumb{-webkit-appearance:none;width:12px;height:12px;margin-top:-1px;border-radius:50%;background:#8ab4ff;border:0}")
rep("document.addEventListener('dblclick',e=>{const p=e.target.closest&&e.target.closest('#asmWin .asmpad');","/* centred sliders: the fill follows the thumb from the middle; double-click puts them back in the middle */document.addEventListener('input',e=>{const i=e.target;if(i.classList&&i.classList.contains('asmbi')){const f=(+i.value-i.min)/(i.max-i.min);i.style.setProperty('--a',Math.min(f,.5));i.style.setProperty('--b',Math.max(f,.5))}},true);document.addEventListener('dblclick',e=>{const i=e.target;if(i.classList&&i.classList.contains('asmbi')&&i.closest('#asmWin')){i.value=(+i.min+ +i.max)/2;i.dispatchEvent(new Event('input',{bubbles:true}))}});\ndocument.addEventListener('dblclick',e=>{const p=e.target.closest&&e.target.closest('#asmWin .asmpad');")
open(p,'w').write(s)
# Reset button next to Apply to range (Ilja, 11 Dec)
s=open(p).read()
rep('<button class="pri" data-aa="apply">Apply to range</button></div></div>`;','<button class="asmrs" data-aa="reset" title="Put the lane and every control back to how it was when you opened the editor"><svg viewBox="0 0 16 16" width="13" height="13"><path d="M3 8a5 5 0 1 0 1.6-3.7M3 2.5v3h3" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg>Reset</button><button class="pri" data-aa="apply">Apply to range</button></div></div>`;')
rep("#asmWin .asmft .pri{margin-left:auto}","#asmWin .asmft .pri{margin-left:0}#asmWin .asmft .asmrs{margin-left:auto;display:flex;align-items:center;gap:5px;background:transparent;border:1px solid rgba(255,176,79,.55);color:#ffb04f}#asmWin .asmft .asmrs:hover{background:rgba(255,176,79,.14)}")
rep("  if(d.aa==='apply'){asmApply();return}","  if(d.aa==='apply'){asmApply();return}\n  if(d.aa==='reset'){asmReset();return}")
rep("function asmApply(){","/* Reset: the lane goes back to what it was when the editor opened and every control to its default */\nfunction asmReset(){const W=ASM.w;if(!W)return;asmRevert();asmFree();W.tl={scale:0,off:0,tilt:0,bend:0,phase:0,bendc:0,bendw:100,warp:0};W.t0={...W.tl};W.o={shape:'sine',depth:60,center:.5,rate:1,phase:0,curve:0};W.ga=false;W.ov=[];W.simp=false;W.dirty=false;W.hs=[asmSnap(W)];W.hi=0;asmHBtn();asmRender();asmPreview()}\nfunction asmApply(){")
open(p,'w').write(s)
# no Undo badge on the shape chip: the editor's back button covers it (Ilja, 11 Dec)
s=open(p).read()
rep("""${on&&W.gundo?'<b class="asmun" data-aa="gundo" title="Go back to what you had before this shape">Undo</b>':''}""","")
open(p,'w').write(s)
