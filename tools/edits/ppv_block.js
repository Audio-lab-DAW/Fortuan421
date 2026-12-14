
/* task P1P (Ilja, 10 Dec 2026): when a Push 1 is connected, a Push button sits left of the Mixer button. It opens the Push panel.
   task PPV (Ilja, 10 Dec 2026, 04:49): the panel redone as a small Push. No title bar: a tab with the grip and the X at the top right, like
   the Mixer. On top the arpeggiator's screen (one canvas, drawn on change): the 16 steps it plays, each note as a bar (height = pitch, width =
   gate, shifted by swing), the velocity bars below, the step that sounds lit. Below it the 64 pads as the Push shows them, right of them the
   rate buttons (1/4 to 1/32t) where the Push has them, then Scales, Repeat (the arpeggiator), Accent and Octave down/up where they sit on
   the Push. Those buttons look like the Push's and glow in the colour of the Push's own light; one that pulses on the Push pulses here on
   the same clock (performance.now, the clock of the Push wave), so both breathe together. Style is picked by shape, the octaves on a small
   keyboard, the root on a piano octave. Octaves are plain numbered buttons; Velocity sits under the pads. Everything is the same state the Push uses (two-way).
   It opens by itself when Repeat or Scales is turned on at the Push and closes again when that is turned off at the Push.
   Light engine: the panel is a room; the room is now a positioned box, so the lights sit on the buttons (before, the layer hung from the
   window and every highlight was drawn one title bar too high: the streaks across the buttons). */
const P1P={RWS:2,rIv:0,rSent:-1,q:0,sig:{},sc:false,arp:false,hiT:0,lsp:false,ui:0,hist:[],lc:-1,
  AMB:'255 176 64',BI:['255 74 58','255 176 64','255 225 74','100 255 128'],
  ICON:'<svg viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="1.6" aria-hidden="true"><rect x="3" y="2.5" width="18" height="19" rx="2.5"/><path d="M6.5 6h11" stroke-width="2.2" stroke-linecap="round"/><g fill="currentColor" stroke="none">'+
    [0,1,2,3].map(j=>[0,1,2,3].map(i=>'<rect x="'+(6.2+i*3.1)+'" y="'+(9+j*3)+'" width="2.2" height="2" rx=".4"/>').join('')).join('')+'</g></svg>'};
window.P1P=P1P;
const P1PCSS=`#p1pG[hidden]{display:none!important}#p1pB{height:28px;display:flex;gap:5px;align-items:center}#p1pB svg{flex:none}
#p1pWin{grid-template-rows:minmax(0,1fr)!important;overflow:visible!important;border-top-right-radius:0!important;border-color:rgba(255,255,255,.24)!important;min-width:0;min-height:0}
#p1pWin>.fwh{position:absolute;top:-34px;right:-1px;left:auto;z-index:8;height:34px;min-height:0;box-sizing:border-box;padding:4px 4px 4px 12px;gap:6px;display:flex;align-items:center;cursor:grab;border-radius:10px 10px 0 0;background:rgb(var(--gtr2))!important;border:1px solid rgba(255,255,255,.24);border-bottom:0}
#p1pWin>.fwh .fwt,#p1pWin>.fwh .fwx{display:none}#p1pWin>.fwh::before{content:'';width:22px;height:14px;border-radius:4px;background:radial-gradient(circle,rgba(255,255,255,.4) 1.1px,transparent 1.3px) 0 0/6px 5px}
#p1pWin>.fwh .p1pPin{width:26px;height:26px;min-height:26px!important;padding:0!important;display:grid;place-items:center;border-radius:7px}#p1pWin>.fwh .p1pPin svg{width:14px;height:14px}#p1pWin>.fwh .p1pPin.on{color:#ffb054;border-color:rgba(255,176,84,.5)}
#p1pWin.p1pPinned>.fwh .fwc,#p1pWin.p1pPinned .p1p>:not(.p1pScreen){display:none!important}#p1pWin.p1pPinned .p1p{padding:6px}
#p1pWin>.fwh .fwc{width:26px;height:26px;min-height:26px!important;padding:0!important;display:grid;place-items:center;border-radius:7px}
#p1pWin>.fwb{overflow:hidden;border-radius:11px 0 11px 11px;background:linear-gradient(rgba(16,17,22,.96),rgba(10,11,14,.96))}
.p1p{position:relative;width:866px;height:max-content;align-self:start;flex:none;box-sizing:border-box;transform-origin:0 0;display:grid;grid-template-columns:514px 322px;gap:10px;padding:10px;align-items:start}
.p1pTop{grid-column:1/-1;display:flex;gap:10px;align-items:center;height:24px;padding:0 2px;font:500 11.5px/1 Futura,"Futura PT","Avenir Next",Avenir,"Century Gothic",sans-serif;letter-spacing:.01em;color:var(--mut,#8d93a3);min-width:0}
.p1pTop b{color:#ffb054;text-shadow:0 0 4px rgba(255,140,40,.45);font-weight:var(--fw6)}.p1pTop .p1pDot{width:8px;height:8px;border-radius:50%;background:#3ecf8e;box-shadow:0 0 6px #3ecf8e;flex:none}.p1pTop .p1pDot.off{background:#555;box-shadow:none}
.p1pTop span{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.p1pTop label{margin-left:auto;display:flex;gap:5px;align-items:center;white-space:nowrap}
.p1pTop>button{min-height:22px;height:22px;padding:0 8px;white-space:nowrap}
/* task PPV 17: the top row as three small screens, like the Push's own: dark glass, a faint dot grid, glowing coloured text */
.p1pTop{gap:7px}.p1pTop>.p1pHs{position:relative;display:inline-flex;align-items:center;gap:7px;flex:none;max-width:250px;height:22px;box-sizing:border-box;padding:0 9px;border-radius:4px;background:#0a0b0d;box-shadow:inset 0 1px 4px rgba(0,0,0,.95),0 0 0 1px #24262c,0 1px 0 1px rgba(255,255,255,.04);font:700 11px/1 "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace;letter-spacing:.02em;overflow:hidden}
.p1pTop>.p1pHs::after{content:'';position:absolute;inset:0;border-radius:inherit;pointer-events:none;background:radial-gradient(circle,transparent .55px,rgba(10,11,13,.5) .95px) 0 0/2px 2px}
.p1pTop>.p1pHs b{--c:#9aa0ab;color:var(--c);text-shadow:0 0 4px color-mix(in srgb,var(--c) 55%,transparent);font-weight:700;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}
.p1pTop>.p1pHs em{font-style:normal;color:#6f7581;flex:none}.p1pTop>.p1pHs b:empty{display:none}
.p1pTop>.p1pHs[data-h="dev"] b{--c:#5ef08a}.p1pTop>.p1pHs[data-h="dev"].off b{--c:#7d828c;text-shadow:none}
.p1pTop .p1pDot.off{background:#ff4a3d!important;box-shadow:none!important}
.p1pScreen{grid-column:1/-1;position:relative;border-radius:6px;background:#2a1106;box-shadow:inset 0 2px 8px rgba(0,0,0,.85),0 0 0 3px #17181b,0 0 0 4px #2c2d31;transition:box-shadow .25s}
.p1pScreen::after{content:'';position:absolute;inset:0;border-radius:inherit;pointer-events:none;background:radial-gradient(circle,transparent .55px,rgba(42,17,6,.55) .95px) 0 0/2px 2px}
.p1pScreen.hi{box-shadow:inset 0 2px 8px rgba(0,0,0,.85),0 0 0 3px #17181b,0 0 0 4px rgba(var(--bl3,76,141,255),.8)}
.p1pLh{display:flex;align-items:baseline;gap:10px;padding:7px 12px 0;font:500 12px/1 Futura,"Futura PT","Avenir Next",Avenir,"Century Gothic",sans-serif;color:rgba(255,176,84,.6)}.p1pLh b{font-weight:600;font-size:13px;color:#ffb054;text-shadow:0 0 5px rgba(255,140,40,.6)}
.p1pScr{position:relative;height:72px;margin:0 12px 6px;border-top:1px dashed rgba(255,157,58,.22)}
.p1pScr canvas{display:block;width:100%;height:100%}.p1pScr span{position:absolute;right:0;bottom:2px;font:700 12px/1 "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace;color:#ff9d3a;text-shadow:0 0 5px rgba(255,140,40,.75);pointer-events:none;background:#2a1106;padding:0 0 0 6px}
.p1pL,.p1pRt{display:flex;flex-direction:column;gap:10px;min-width:0}
.p1pDeck{flex:none;display:grid;grid-template-columns:470px 38px;gap:6px;align-items:start}
.p1pPads{display:grid;grid-template-columns:repeat(8,52px);grid-template-rows:repeat(8,38px);gap:6px;padding:6px;border-radius:7px;background:#07080b;box-shadow:inset 0 1px 2px rgba(0,0,0,.7)}.p1pPads i{min-height:0;border-radius:3px;background:#23252c}.p1pPads i.pl{box-shadow:0 0 6px rgba(92,255,138,.75),0 0 14px rgba(92,255,138,.35)}
.p1pRates{display:grid;grid-template-rows:repeat(8,38px);gap:6px;padding:6px 0}.p1pRates .p1pk span,.p1pRates .p1pk>i{top:5px;bottom:auto;left:5px;right:1px;font-size:9.5px}
.p1pk{--led:255 176 64;--ink:150 86 34;position:relative;display:block;min-width:0;min-height:0!important;height:40px;padding:0!important;border-radius:4px!important;border:1px solid #050505!important;background:linear-gradient(#1c1c1e,#141415 55%,#101011)!important;box-shadow:inset 0 1px 0 rgba(255,255,255,.07),inset 0 -2px 3px rgba(0,0,0,.45),0 0 0 2px #0a0a0b,0 2px 3px rgba(0,0,0,.55);overflow:hidden;cursor:pointer;text-align:left}
.p1pk[data-led=bi]{--ink:46 104 44}.p1pRates .p1pk{height:auto}
.p1pk span,.p1pk>i{position:absolute;left:7px;right:4px;bottom:5px;display:flex;flex-direction:column;align-items:flex-start;font:500 11.5px/1.05 Futura,"Futura PT","Avenir Next",Avenir,"Century Gothic","Trebuchet MS",sans-serif;letter-spacing:.01em;font-style:normal;white-space:nowrap;pointer-events:none}
.p1pk span{color:rgb(var(--ink))}.p1pk>i{opacity:0;color:rgb(var(--led));text-shadow:0 0 3px rgb(var(--led)/.85),0 0 9px rgb(var(--led)/.45)}
.p1pk.lt span,.p1pk.lt>i{top:6px;bottom:auto}.p1pk.lm span,.p1pk.lm>i{top:50%;bottom:auto;transform:translateY(-50%)}
.p1pk em{position:absolute;bottom:5px;right:6px;font:var(--fw5) 8.5px/1 var(--ffu);font-style:normal;color:rgba(255,255,255,.3);pointer-events:none}
.p1pk small{font:inherit;font-size:.82em}.p1pk.hot{--lspLamp:rgb(var(--led))}
/* task PPV 17 (Ilja, 12 Dec 01:54): Scales, Repeat, Accent and the octave keys are small lights: a softer glow on the label, and in the light
   engine the label alone is the lamp, at 60% (data-lsp-pow), so less light falls on the key drop-down next to them */
.p1pBlk .p1pk>i{text-shadow:0 0 2.5px rgb(var(--led)/.75),0 0 6px rgb(var(--led)/.3)}.p1pk:active{transform:translateY(1px)}
.p1pBlk{display:grid;grid-template-columns:62px 62px minmax(0,1fr);grid-template-rows:repeat(3,45px);gap:6px;padding:2px}.p1pBlk>.p1pKey{grid-area:1/2;align-self:center;padding:0 2px;font-size:10.5px}.p1pKey b{overflow:hidden;text-overflow:ellipsis}
.p1pBlk>.p1pPc{grid-area:1/3/3/4;display:flex;flex-direction:column;justify-content:space-between;gap:3px;padding:5px 7px 6px;margin-left:4px;border-radius:8px}.p1pPc .p1pR{display:grid;grid-template-columns:44px minmax(0,1fr);align-items:center;gap:3px;font-size:9.5px;line-height:1;white-space:nowrap}.p1pPc .p1pR .seg button{font-size:9px!important;white-space:nowrap;padding:0!important}.p1pPc .p1pR .seg button{height:19px;min-height:19px;font-size:9.5px;padding:0 1px}.p1pKey{display:flex;flex-direction:column;justify-content:center;padding:0 6px;font:var(--fw6) var(--fs1)/1.25 var(--ffu);color:#e8ebf2;min-width:0;white-space:nowrap;overflow:hidden}.p1pKey small{font-weight:var(--fw5);color:var(--mut,#8d93a3)}
.p1pc{position:relative;display:flex;flex-direction:column;gap:8px;padding:9px 10px 10px;border-radius:10px;background:linear-gradient(#17181e,#101116);border:1px solid rgba(255,255,255,.075);box-shadow:inset 0 1px 0 rgba(255,255,255,.04),0 1px 0 rgba(0,0,0,.45);min-width:0;transition:border-color .25s,box-shadow .25s}
.p1pc.hi{border-color:rgba(var(--bl3,76,141,255),.7);box-shadow:inset 0 1px 0 rgba(255,255,255,.04),0 0 0 1px rgba(var(--bl3,76,141,255),.35)}
.p1pc h5{margin:0;font:var(--fw6) var(--fs1) var(--ffu);color:#cfd3db}
.p1pT{display:flex;flex-direction:column;gap:8px;min-width:0}.p1pc[data-c="set"]{min-height:261px;box-sizing:border-box}/* both tabs the same height: the window keeps its scale */.p1pT[hidden]{display:none!important}
.p1pLatch{display:flex;align-items:center;gap:6px;min-height:22px;height:22px;padding:0 9px}.p1pLatch::before{content:'';width:7px;height:7px;border-radius:50%;background:rgba(255,255,255,.18)}.p1pLatch.on{background:linear-gradient(var(--blu1),var(--blu2));border-color:#13336e;color:#fff}.p1pLatch.on::before{background:#fff;box-shadow:0 0 5px #fff}
.p1pSty{display:grid;grid-template-columns:repeat(6,1fr);gap:4px}.p1pSty button,.p1pVel button{min-width:0;min-height:0;height:28px;padding:0;display:grid;place-items:center;color:#aab0bf}.p1pSty svg{width:30px;height:18px}
/* task PPV 17: every style's name in small under its shape, so all can be read at once */
.p1pSty button{height:38px;grid-template-rows:20px 11px;align-content:center;row-gap:1px}.p1pSty small{display:block;max-width:100%;padding:0 2px;box-sizing:border-box;font:var(--fw5) 8.5px/11px var(--ffu);letter-spacing:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;opacity:.8}.p1pSty button.on small{opacity:1}.p1pR output{white-space:nowrap}
.p1pSty button.on,.p1pVel button.on{background:linear-gradient(var(--blu1),var(--blu2));border-color:#13336e;color:#fff}
.p1pVel{display:grid;grid-template-columns:repeat(4,1fr);gap:4px}.p1pVel button{height:auto;padding:4px 0 3px;gap:2px;font:var(--fw5) 9.5px/1 var(--ffu)}.p1pVel svg{width:26px;height:14px}
.p1pOc{display:grid;grid-template-columns:repeat(4,1fr);gap:4px}.p1pOc button{min-width:0;min-height:0;height:24px;padding:0;font:var(--fw6) var(--fs1)/1 var(--ffu);font-variant-numeric:tabular-nums;color:#aab0bf}
.p1pOc button.on{background:linear-gradient(var(--blu1),var(--blu2));border-color:#13336e;color:#fff}.p1pVc{flex:none}.p1pVc .p1pVel button{display:flex;align-items:center;justify-content:center;gap:6px;padding:5px 0}
.p1pMir{display:grid;grid-template-rows:repeat(4,18px);padding:8px 12px 7px;font:700 13px/18px "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace;color:#ff9d3a;text-shadow:0 0 5px rgba(255,140,40,.75);user-select:none;cursor:ns-resize;touch-action:none}.p1pMir[hidden],.p1pLcd[hidden]{display:none!important}
.p1pMir>div{display:grid;grid-template-columns:repeat(4,1fr);gap:0 6px}.p1pMir b{white-space:pre;overflow:hidden;font-weight:inherit}
/* task PPV 17 (Ilja, 12 Dec 01:30): the Push's own screen, cell for cell. 4 lines; each line 4 blocks of 17 characters; every character
   sits in its own faint LCD cell (the tall rectangles you see on the real panel), bars and dashes as the Push draws them */
#p1pWin .p1pMir{grid-template-rows:repeat(4,21px);row-gap:3px;padding:9px 11px 8px;font:700 15px/21px "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace;text-shadow:0 0 4px rgba(255,140,40,.7);cursor:ns-resize}
#p1pWin .p1pMir>div{grid-template-columns:repeat(4,minmax(0,1fr));gap:0 9px}
.p1pMir u{display:grid;grid-template-columns:repeat(17,minmax(0,1fr));gap:0 1.5px;text-decoration:none}
.p1pMir s{position:relative;display:block;min-width:0;height:21px;text-align:center;text-decoration:none;white-space:pre;overflow:hidden;border-radius:1px;background:rgba(255,150,64,.085)}
.p1pMir s.f::before,.p1pMir s.h::before{content:'';position:absolute;left:1px;right:1px;top:3px;bottom:3px;background:currentColor}.p1pMir s.h::before{right:50%}
.p1pMir s.e::before{content:'';position:absolute;left:1px;right:1px;top:calc(50% - 1px);height:2px;background:currentColor}
.p1pMir u.k{background:rgba(255,157,58,.06);border-radius:2px}
.p1pLcd{position:relative;display:grid;grid-template-columns:repeat(7,1fr) .35fr;gap:0 6px;padding:8px 12px 7px;font:700 13px/18px "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace;color:#ff9d3a;text-shadow:0 0 5px rgba(255,140,40,.75);user-select:none;cursor:ns-resize;touch-action:none;transition:box-shadow .25s}


.p1pLc{display:flex;flex-direction:column;min-width:0;border-radius:2px}.p1pLc:hover{background:rgba(255,157,58,.07)}.p1pLc.nil{pointer-events:none}
.p1pLc>b,.p1pL4>b{display:block;white-space:pre;overflow:hidden;text-overflow:clip;font-weight:inherit}.p1pLc>b:nth-child(2){cursor:pointer}
.p1pLc .bar{display:flex;align-items:center;gap:1.5px;height:18px}.p1pLc .bar i{flex:1 1 0;height:11px;background:currentColor;box-shadow:0 0 4px rgba(255,140,40,.7)}.p1pLc .bar i.e{height:2px;opacity:.85}
.p1pL4{grid-column:1/-1;display:grid;grid-template-columns:2fr 2fr 2fr 1.35fr;gap:0 6px}
.p1pH{display:flex;align-items:center;gap:6px;font:var(--fw5) var(--fs1) var(--ffu);color:var(--mut,#8d93a3)}.p1pH b{color:#e8ebf2;font-weight:var(--fw6)}.p1pH button{margin-left:auto}
.p1pR{display:grid;grid-template-columns:58px minmax(0,1fr);gap:6px;align-items:center;font:var(--fw5) var(--fs1) var(--ffu);color:var(--mut,#8d93a3)}
.p1pR .seg{min-width:0;flex-wrap:nowrap}.p1pR .seg button,.p1pTabs button{flex:1 1 0;min-width:0;padding:0 3px;min-height:22px;height:22px;font:var(--fw6) var(--fs1) var(--ffu)}
.p1pR select{min-width:0;height:24px}.p1pR .p1pRg{display:grid;grid-template-columns:minmax(0,1fr) 40px;gap:6px;align-items:center}.p1pR output{font-variant-numeric:tabular-nums;color:#e8ebf2;text-align:right}
.p1pKb{position:relative;display:flex;gap:2px;height:52px}.p1pKb>div{box-sizing:border-box;min-width:0;padding:0 0 3px;display:flex;align-items:flex-end;justify-content:center;font:var(--fw6) 10px/1 var(--ffu);border:1px solid #000;cursor:pointer;user-select:none}
.p1pKb .wk{flex:1 1 0;height:100%;background:#c6cad3;color:#23252c;border-radius:0 0 4px 4px}.p1pKb .bk{position:absolute;top:0;width:10.5%;height:31px;background:#16171b;color:#9aa0ae;border-radius:0 0 3px 3px;z-index:1;font-size:8.5px}
.p1pKb>div:not(.in){opacity:.42}.p1pKb>div.on{opacity:1;outline:2px solid #4c8dff;outline-offset:-2px;z-index:2;font-weight:800}.p1pKb .wk.on{color:#0d3a8f}.p1pKb .bk.on{color:#fff}.p1pKb>div:focus-visible{outline:2px solid #fff;outline-offset:-2px}
/* task PPV 9: root drop-downs, on/off marks on the tabs, the pad octave counter */
.p1pRoot{height:22px;min-width:0;padding:0 4px;font:var(--fw6) var(--fs1) var(--ffu);color:#e8ebf2;background:#0d0e12;border:1px solid rgba(255,255,255,.12);border-radius:5px}.p1pKey .p1pRoot{height:20px;max-width:100%;margin-bottom:1px}
.p1pPw{display:inline-block;width:11px;height:11px;margin-right:6px;vertical-align:-1px;border-radius:50%;border:1.6px solid currentColor;border-top-color:transparent;position:relative;opacity:.45;box-sizing:border-box}.p1pPw::before{content:'';position:absolute;left:50%;top:-3px;width:1.6px;height:6px;margin-left:-.8px;background:currentColor;border-radius:1px}
.p1pPw.on{opacity:1;color:#ffb040;filter:drop-shadow(0 0 3px rgba(255,170,60,.9))}
.p1pBlk>.p1pOctC{grid-area:3/3;display:flex;flex-direction:row;align-items:center;gap:8px;margin-left:4px;padding:0 8px;border-radius:8px;font:var(--fw5) var(--fs1) var(--ffu);color:var(--mut,#8d93a3)}.p1pOctC b{font:700 20px/1 "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace;color:#ffb040;text-shadow:0 0 6px rgba(255,150,40,.6);min-width:26px;text-align:center}
.p1pOctC i{display:flex;gap:2px;flex:1;min-width:0}.p1pOctC i u{flex:1;height:9px;border-radius:2px;background:#2a2d35}.p1pOctC i u.on{background:#ffb040;box-shadow:0 0 5px rgba(255,160,50,.7)}`;
function p1pDev(){for(const d of CTL.devs.values())if(d.prof&&d.prof.id==='push1'&&d.p1&&!ctlOff(d))return d;return null}
const p1pSeg=(g,L,lab,cls)=>'<div class="seg'+(cls?' '+cls:'')+'" data-g="'+g+'" role="group" aria-label="'+esc(lab)+'">'+L.map(([v,t,tip])=>'<button type="button" data-v="'+esc(String(v))+'"'+(tip?' title="'+esc(tip)+'"':'')+(/^(vc|at|strip)$/.test(g)?'':' data-lsp-pow=".7"')+'>'+esc(t)+'</button>').join('')+'</div>';/* task CPS dim: a lit choice in the Arpeggiator, Scales and Chords tabs is a softer lamp (Ilja, 14 Dec) */
/* a button that looks like one on the Push: the label twice, dark and (in the glow layer) lit */
const p1pKey=(attr,num,led,lab,cap,tip,pos,lp)=>{const t=String(lab).split('\n').map(x=>'<b style="font-weight:inherit">'+esc(x).replace(/(\d)t$/,'$1<small>t</small>')+'</b>').join('');
  return'<div role="switch" tabindex="0" class="p1pk'+(lp?' '+lp:'')+'" '+attr+' data-n="'+num+'" data-led="'+led+'" title="'+esc(tip)+'" aria-label="'+esc(tip)+'"'+(pos?' style="'+pos+'"':'')+'>'+(cap?'<em>'+esc(cap)+'</em>':'')+'<span>'+t+'</span><i aria-hidden="true"'+(/^data-a="(scales|arp|accent|octdn|octup)"/.test(attr)?' data-lsp-pow=".6"':/^data-v=/.test(attr)?' data-lsp-pow=".7"':'')+'>'+t+'</i></div>'};/* task PPV 5: a rubber key, not a button: the light engine lights the panel around a lit key but draws no coloured rim on the keys */
/* the shape of a style, drawn from the arpeggiator's own order of four notes */
function p1pStyIcon(st){const W=30,H=18;if(st==='custom')return'<svg viewBox="0 0 30 18" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" aria-hidden="true"><path d="M4 13l5-6 4 3 5-7 4 8" stroke-opacity=".55"/><path d="M19 15l7-7 2 2-7 7h-2z" fill="currentColor" stroke="none"/></svg>';if(st==='chord')return'<svg viewBox="0 0 30 18" fill="currentColor" aria-hidden="true">'+[0,1,2,3].map(i=>[3,8,13].map(y=>'<rect x="'+(2.5+i*7)+'" y="'+y+'" width="4.5" height="2.4" rx="1"/>').join('')).join('')+'</svg>';
  let q=arSeq(st==='order'?[2,0,3,1]:[0,1,2,3],st,1,seedR(11));if(st==='up'||st==='down'||st==='order'||st==='rand')q=q.concat(q);q=q.slice(0,8);const n=q.length,X=i=>2.5+i*(W-5)/Math.max(1,n-1),Y=v=>H-3-v*(H-6)/3;
  return'<svg viewBox="0 0 30 18" fill="none" stroke="currentColor" aria-hidden="true">'+(st==='rand'?'':'<polyline stroke-width="1.1" stroke-opacity=".55" stroke-linejoin="round" points="'+q.map((v,i)=>X(i).toFixed(1)+','+Y(v).toFixed(1)).join(' ')+'"/>')+
    '<g fill="currentColor" stroke="none">'+q.map((v,i)=>'<circle cx="'+X(i).toFixed(1)+'" cy="'+Y(v).toFixed(1)+'" r="1.7"/>').join('')+'</g></svg>'}
const p1pVelIcon=k=>{const L={hit:[.55,.95,.45,.8],fixed:[.8,.8,.8,.8],beat:[1,.55,.55,.55],ramp:[.35,.55,.78,1]}[k]||[.8,.8,.8,.8];return'<svg viewBox="0 0 26 14" fill="currentColor" aria-hidden="true">'+L.map((v,i)=>'<rect x="'+(2+i*6)+'" y="'+(13-v*12).toFixed(1)+'" width="4" height="'+(v*12).toFixed(1)+'" rx="1"/>').join('')+'</svg>'};
function p1pCss(){if(document.getElementById('p1pCss'))return;const st=document.createElement('style');st.id='p1pCss';st.textContent=P1PCSS;document.head.appendChild(st)}
function p1pHide(){const w=document.getElementById('p1pWin');if(w&&!w.hidden){w.hidden=true;p1pBtn()}}
/* the button left of the Mixer: shown only while a Push 1 is connected, lit while the panel is open */
function p1pBtn(){const tr=document.getElementById('tr'),mg=tr&&tr.querySelector('.mgrp:not(#p1pG)');if(!mg)return;p1pCss();let g=document.getElementById('p1pG');
  if(!g){g=document.createElement('div');g.id='p1pG';g.className='mgrp';g.setAttribute('role','group');g.setAttribute('aria-label','Ableton Push');
    g.innerHTML='<button type="button" id="p1pB" title="Ableton Push: the arpeggiator, scales, accent and pads of your Push, live. Opens by itself when you turn on Repeat or Scales on the Push." aria-label="Ableton Push panel">'+P1P.ICON+'<span>Push</span></button>';
    mg.before(g);g.querySelector('button').addEventListener('click',()=>{const w=document.getElementById('p1pWin');if(w&&!w.hidden){w.hidden=true;p1pBtn()}else p1pOpen()})}
  const on=!!p1pDev();if(g.hidden===on)g.hidden=!on;const w=document.getElementById('p1pWin'),b=g.querySelector('button'),o=!!(w&&!w.hidden);if(b.classList.contains('on')!==o)b.classList.toggle('on',o)}
function p1pOpen(card){p1pCss();const w=fwin('p1pWin','Ableton Push',{x:Math.max(20,innerWidth-900),y:96,w:Math.min(868,innerWidth-40),h:Math.min(700,innerHeight-130)},()=>p1pBtn());
  if(UI.p1pDW!==P1P_DW){UI.p1pDW=P1P_DW;saveUIq();w.style.width=Math.min(P1P_DW+2,innerWidth-40)+'px';w.style.height='2000px';if(w.offsetLeft+P1P_DW>innerWidth)w.style.left=Math.max(10,innerWidth-P1P_DW-30)+'px'}/* the panel's full size changed: open it at the new full size once */
  if(!w.dataset.init){w.dataset.init=1;const K=Object.keys(SCALES),WK=[0,2,4,5,7,9,11],BK=[[1,0],[3,1],[6,3],[8,4],[10,5]];
    const fh=w.querySelector(':scope>.fwh');if(fh){fh.title='Drag to move the Push panel';const pb=document.createElement('button');pb.type='button';pb.className='p1pPin';pb.setAttribute('aria-label','Pin: show only the Push screen');
      pb.innerHTML='<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true"><path d="M9 3h6l-1 6 4 4H6l4-4z"/><path d="M12 13v8"/></svg>';
      fh.querySelector('.fwc').before(pb);pb.addEventListener('click',e=>{e.stopPropagation();UI.p1pPin=!w.classList.contains('p1pPinned');saveUIq();p1pPinSet(w,UI.p1pPin)})}
    w.querySelector('.fwb').innerHTML='<div class="p1p">'+
     '<div class="p1pTop"><span class="p1pHs" data-h="dev" title="Your Push 1"><i class="p1pDot"></i><b data-k="dev">Push 1</b></span><span class="p1pHs" data-h="mode" title="The mode of the Push: pads, then knobs"><b data-k="mode"></b><b data-k="km"></b></span><span class="p1pHs" data-h="trk" title="The track the pads play"><em>Plays</em><b data-k="trk"></b></span><label title="Open this panel by itself when a Push connects"><input type="checkbox" data-a="auto"> Open by itself</label>'+
      '<button type="button" data-a="more" title="Settings, MIDI controllers: the Push mapping, light brightness and the rest">Push settings…</button></div>'+
     '<div class="p1pScreen"><div class="p1pLcd" role="group" aria-label="Arpeggiator, as on the Push screen. Drag a column up or down, or use the mouse wheel, like turning the knob above it. Click a value to step it.">'+
      [0,1,2,3,4,5,6,7].map(i=>'<div class="p1pLc" data-i="'+i+'"><b></b><b></b><b class="bar">'+'<i></i>'.repeat(16)+'</b></div>').join('')+'<div class="p1pL4"><b></b><b></b><b></b><b></b></div></div>'+
      '<div class="p1pMir" hidden role="group" aria-label="The Push screen as it is now. Drag a column up or down, or use the mouse wheel, like turning the knob above it.">'+[0,1,2,3].map(r=>'<div>'+[0,1,2,3].map(k=>'<u data-k="'+k+'">'+[...Array(17).keys()].map(j=>'<s data-c="'+(k*17+j)+'"></s>').join('')+'</u>').join('')+'</div>').join('')+'</div>'+
     '<div class="p1pScr" title="What the arpeggiator plays: one bar per step. Height = the note, width = gate, shifted steps = swing, the bars below = velocity. The lit step is the one sounding now."><canvas></canvas><span data-k="cap"></span></div></div>'+
     '<div class="p1pL"><div class="p1pDeck"><div class="p1pPads" title="The 64 pads as the Push shows them: root in the track colour, in key light, held green, arpeggiator notes yellow">'+'<i></i>'.repeat(64)+'</div>'+
       '<div class="p1pRates" data-g="rate" role="group" aria-label="Arpeggiator rate">'+PRP.RATES.map(([n],i)=>[n,i]).reverse().map(([n,i])=>p1pKey('data-v="'+i+'"',43-i,'bi',n,'','Rate '+n+(n.endsWith('t')?' triplet':'')+' (the same button on the Push)')).join('')+'</div></div>'+
      '<section class="p1pc p1pVc" data-c="vel" title="Arpeggiator velocity: how hard each step plays"><div class="p1pH"><span>Velocity</span><b data-k="veln"></b></div><div class="p1pVel" data-g="vel" role="group" aria-label="Velocity">'+PRP.VEL.map(([v,t])=>'<button type="button" data-v="'+v+'" title="'+esc(t)+'">'+p1pVelIcon(v)+'<span>'+esc(t)+'</span></button>').join('')+'</div></section>'+
      '</div>'+
     '<div class="p1pRt"><div class="p1pBlk">'+
       p1pKey('data-a="scales"',P1.CC.scales,'single','Scales','','Scales on the Push (its knobs change key and layout)','grid-area:1/1','lt')+
       p1pKey('data-a="arp"',PRP.CC,'single','Repeat','Arp','Arpeggiator on or off (Repeat on the Push)','grid-area:2/1','lt')+p1pKey('data-a="accent"',P1.CC.accent,'single','Accent','','Accent: every pad plays at full velocity (127)','grid-area:2/2','lt')+
       p1pKey('data-a="octdn"',P1.CC.oct_dn,'single','Octave\nDown','','Pads one octave down','grid-area:3/1','lm')+p1pKey('data-a="octup"',P1.CC.oct_up,'single','Octave\nUp','','Pads one octave up','grid-area:3/2','lm')+
       '<div class="p1pKey">'+'<select class="p1pRoot" data-s="root" aria-label="Root">'+[0,1,2,3,4,5,6,7,8,9,10,11].map(p=>'<option value="'+p+'">'+P1.NN[p]+'</option>').join('')+'</select>'+'<small data-k="key"></small></div>'+'<div class="p1pc p1pOctC" title="Pad octave: Octave Up and Down on the Push move it"><span>Octave</span><b data-k="octc"></b><i data-k="octd"></i></div>'+
       '<section class="p1pc p1pPc" data-c="acc" title="Pads: velocity curve, pressure and the touch strip">'+
        '<div class="p1pR"><span>Velocity</span>'+p1pSeg('vc',P1.OPT.vc,'Velocity curve')+'</div>'+
        '<div class="p1pR"><span>Pressure</span>'+p1pSeg('at',P1.OPT.at.map(([v,t])=>[v,v==='chan'?'All':/pad/i.test(t)?'Per pad':t]),'Pressure')+'</div>'+
        '<div class="p1pR"><span>Strip</span>'+p1pSeg('strip',P1.OPT.strip.map(([v,t])=>[v,v==='pb'?'Pitch':v==='mod'?'Mod':t]),'Touch strip')+'</div></section></div>'+
      '<section class="p1pc" data-c="set">'+p1pSeg('tab',[['arp','Arpeggiator'],['sc','Scales']],'What to set','p1pTabs').replace('>Arpeggiator<','><i class="p1pPw" data-p="arp" title="Arpeggiator on or off (Repeat)"></i>Arpeggiator<').replace('>Scales<','><i class="p1pPw" data-p="sc" title="Scales on or off"></i>Scales<')+
       '<div class="p1pT" data-t="arp">'+
        '<div class="p1pH"><span>Style</span><b data-k="sty"></b><button type="button" class="p1pLatch" data-lsp-pow=".7" data-a="hold" title="Hold: notes go on after you let go, until new pads are pressed">Hold</button></div>'+
        '<div class="p1pSty" data-g="style" role="group" aria-label="Style">'+PRP.STY.map(([v,t])=>'<button type="button" data-lsp-pow=".7" data-v="'+v+'" title="'+esc(t)+'" aria-label="'+esc(t)+'">'+p1pStyIcon(v)+'<small>'+esc(t)+'</small></button>').join('')+'</div>'+
        '<div class="p1pR"><span>Octaves</span><div class="p1pOc" data-g="oct" role="group" aria-label="Octaves">'+[1,2,3,4].map(n=>'<button type="button" data-lsp-pow=".7" data-v="'+n+'" title="'+n+(n>1?' octaves':' octave')+'">'+n+'</button>').join('')+'</div></div>'+
        '<div class="p1pR"><span>Gate</span><div class="p1pRg"><input type="range" min="5" max="200" step="1" data-r="gate" aria-label="Gate: how long each note sounds"><output data-o="gate"></output></div></div>'+
        '<div class="p1pR"><span>Swing</span><div class="p1pRg"><input type="range" min="0" max="75" step="1" data-r="swing" aria-label="Swing"><output data-o="swing"></output></div></div>'+
        '<div class="p1pR"><span>Mode</span>'+p1pSeg('smode',[['arp','Arp'],['both','Arp + Strum'],['strum','Strum']],'Repeat mode: arpeggiator, arpeggiator strumming, or strum only (the 9th knob on the Push)')+'</div>'+
        '<div class="p1pR"><span>Strum</span><div class="p1pRg"><input type="range" min="0" max="250" step="5" data-r="strum" aria-label="Strum: a chord\'s notes spread in time, lowest first (Chord style and Scales chords)"><output data-o="strum"></output></div></div>'+
        '</div>'+
       '<div class="p1pT" data-t="sc" hidden>'+
        '<div class="p1pH"><span>Root</span>'+'<select class="p1pRoot" data-s="root" aria-label="Root">'+[0,1,2,3,4,5,6,7,8,9,10,11].map(p=>'<option value="'+p+'">'+P1.NN[p]+'</option>').join('')+'</select>'+'<b data-k="root"></b></div>'+
        '<div class="p1pKb" data-g="root" role="group" aria-label="Root">'+WK.map(p=>'<div class="wk" role="radio" tabindex="0" data-v="'+p+'" aria-label="Root '+P1.NN[p]+'">'+P1.NN[p]+'</div>').join('')+BK.map(([p,i])=>'<div class="bk" role="radio" tabindex="0" data-v="'+p+'" aria-label="Root '+P1.NN[p]+'" style="left:calc('+((i+1)*100/7).toFixed(3)+'% - 5.25%)">'+P1.NN[p]+'</div>').join('')+'</div>'+
        '<div class="p1pR"><span>Scale</span><select data-s="scale" aria-label="Scale">'+K.map(k=>'<option value="'+esc(k)+'">'+esc(k)+'</option>').join('')+'</select></div>'+
        '<div class="p1pR"><span>Layout</span>'+p1pSeg('lay',P1.OPT.lay,'Layout')+'</div>'+
        '<div class="p1pR"><span>Rows</span>'+p1pSeg('rows',P1.OPT.rows,'Rows')+'</div>'+
        /* task PCH: chords inside Scales (the Push's 9th knob on the Scales page; Shift + 9th knob = inversion) */
        '<div class="p1pR"><span>Chords</span><select data-s="ch" aria-label="Chords: every pad plays the chord of its note in the scale">'+PCH_T.map(([v,t])=>'<option value="'+v+'">'+esc(t)+'</option>').join('')+'</select></div>'+
        '<div class="p1pR"><span>Inversion</span>'+p1pSeg('pinv',PCH_INV,'Inversion')+'</div>'+
        '<div class="p1pR"><span>Voicing</span>'+p1pSeg('pvo',KBS_VO,'Voicing')+'</div></div></section></div></div>';
    const B=w.querySelector('.p1p');
    B.addEventListener('keydown',e=>{const k=e.target.closest&&e.target.closest('.p1pk,.p1pKb>div');if(k&&(e.key==='Enter'||e.key===' ')){e.preventDefault();k.click()}});
    B.addEventListener('click',e=>{const pw=e.target.closest&&e.target.closest('.p1pPw');if(pw&&B.contains(pw)){e.stopPropagation();P1P.ui=performance.now();try{p1pAct(p1pDev(),pw.dataset.p==='arp'?'arp':'scales')}catch(er){console.error('Fortuan 4:2:1 Push panel',er)}p1pSoon();return}
      const t=e.target.closest('button,.p1pk,.p1pKb>div');if(!t||!B.contains(t))return;const d=p1pDev(),g=t.parentNode.dataset&&t.parentNode.dataset.g,v=t.dataset.v;P1P.ui=performance.now();
      try{if(g)p1pSet(d,g,v);else p1pAct(d,t.dataset.a)}catch(er){console.error('Fortuan 4:2:1 Push panel',er)}p1pSoon()});
    B.addEventListener('input',e=>{const r=e.target.closest('input[data-r]');if(r){prpSet(r.dataset.r,+r.value);p1pSoon()}});
    B.addEventListener('change',e=>{const t=e.target;try{if(t.matches('select[data-s="scale"]')){PR.scale=t.value;changed(false);p1pPush()}
      else if(t.matches('select[data-s="ch"]')){pchSet(p1pDev(),'ch',t.value)}
      else if(t.matches('select[data-s="root"]')){P1P.ui=performance.now();p1pSet(p1pDev(),'root',t.value)}
      else if(t.matches('input[data-a="auto"]')){UI.p1pAuto=t.checked;saveUI()}}catch(er){console.error('Fortuan 4:2:1 Push panel',er)}p1pSoon()});
    p1pLcdWire(B.querySelector('.p1pLcd'));p1pMirWire(B.querySelector('.p1pMir'));p1pStepWire(B.querySelector('.p1pScr'));p1pPadWire(B.querySelector('.p1pPads'));try{new ResizeObserver(()=>{P1P.sig.cv='';p1pSoon()}).observe(B.querySelector('.p1pScr'))}catch(e){}p1pFitWire(w);if(UI.p1pPin)setTimeout(()=>p1pPinSet(w,true),0)}
  if(!P1P.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){P1P.lsp=true;try{LSP_HOOKS.material('#p1pWin .p1pc','matte');LSP_HOOKS.relief('#p1pWin .p1pScr,#p1pWin .p1pPads',-2);LSP_HOOKS.relief('#p1pWin .p1pk',0);/* task PKT (Ilja, 12 Dec 19:05): the light's grain lay over the faces of Scales, Repeat, Accent and the octave keys, with only the label cut out as a square. Height 0 = the whole key is cut out of the light and the grain, and still gets no rim */LSP_HOOKS.room({sel:'#p1pWin .p1p',lit:'button.on,button[aria-pressed="true"],#p1pWin .p1pRates .p1pk.hot,#p1pWin .p1pBlk .p1pk.hot>i'})/* PPV 17: on Scales, Repeat, Accent and the octave keys only the lit label is the lamp (a small light) *//* the Push keys are black rubber: their own light is the label, no bevel light */}catch(e){}}
  P1P.sig={};if(card)p1pHi(card);p1pPaint();p1pBtn();try{window.LSP_HOOKS&&LSP_HOOKS.refresh()}catch(e){}return w}
/* show a part: the arpeggiator's or the scales' settings (the old cards 'arp', 'sc', 'acc') */
function p1pHi(card){const w=document.getElementById('p1pWin');if(!w)return;if(card==='arp'||card==='sc'){UI.p1pTab=card;P1P.sig.tab=''}
  const c=w.querySelector(card==='arp'?'.p1pc[data-c="set"]':'.p1pc[data-c="'+(card==='acc'?'acc':'set')+'"]');if(!c)return;for(const x of w.querySelectorAll('.p1pc.hi'))if(x!==c)x.classList.remove('hi');
  c.classList.add('hi');clearTimeout(P1P.hiT);P1P.hiT=setTimeout(()=>c.classList.remove('hi'),1600);p1pSoon()}
/* the arpeggiator as the Push screen shows it (task PRP's page): name, value and bar over each knob, what it does on the bottom line.
   A column works like the knob above it: drag up or down, or the mouse wheel; a click on the value steps it (lists go round). */
const P1P_LC=['Style','Rate','Octaves','Gate','Swing','Hold','Velocity','Strum'];
function p1pLcdCols(a){const sty=Math.max(0,PRP.STY.findIndex(x=>x[0]===a.style)),vl=Math.max(0,PRP.VEL.findIndex(x=>x[0]===a.vel)),Rn=PRP.RATES.length;
  return[[prpStyle(a)[1],sty/(PRP.STY.length-1)],[PRP.RATES[a.rate|0][0],(a.rate|0)/(Rn-1)],[String(a.oct|0),((a.oct|0)-1)/3],[Math.round(a.gate)+'%',(a.gate-5)/195],
    [Math.round(a.swing)+'%',a.swing/75],[a.hold?'On':'Off',a.hold?1:0],[prpVelN(a)[1],vl/(PRP.VEL.length-1)],[pstLbl(a),pstMode(a)==='arp'?0:(+a.strum||0)/250]]}
function p1pLcdPaint(B,d,a){const L=B.querySelector('.p1pLcd');if(!L)return;const C=p1pLcdCols(a),t=p1Track()[0],nn=PRP.now.length?PRP.now.slice(0,3).map(prpNm).join(' '):'';
  L.querySelectorAll('.p1pLc').forEach((c,i)=>{const b=c.children,[v,n]=C[i];p1pTxt(b[0],P1P_LC[i]);p1pTxt(b[1],p1Short(v,9));if(c.classList.contains('nil')!==(n==null))c.classList.toggle('nil',n==null);
    const h=n==null?-1:Math.round(clamp(n,0,1)*16),k=String(h);if(b[2].dataset.h!==k){b[2].dataset.h=k;b[2].style.visibility=h<0?'hidden':'';[...b[2].children].forEach((x,j)=>{const e=j>=h;if(x.classList.contains('e')!==e)x.classList.toggle('e',e)})}});
  const l4=['Arpeggiator',t?p1Short(t.name,17):'No instrument',PRP.on?(PRP.held.size?(nn?'> '+nn:'...'):'Hold pads to play'):'',PRP.on?'Mode: '+pstMn(a):'Repeat: on'];
  L.querySelectorAll('.p1pL4>b').forEach((x,i)=>p1pTxt(x,l4[i]))}
function p1pLcdTurn(i,n){if(!n||i>6)return;const raw=n>0?n:128+n;try{prpEnc(PRP.d,i,raw)}catch(e){console.error('Fortuan 4:2:1 Push panel',e)}P1P.ui=performance.now();p1pSoon()}
function p1pLcdStep(i){const a=prpS(),nx=(L,k)=>{const j=L.findIndex(x=>x[0]===a[k]);prpSet(k,L[(j+1)%L.length][0])};P1P.ui=performance.now();
  if(i===0)nx(PRP.STY,'style');else if(i===1)prpSet('rate',((a.rate|0)+1)%PRP.RATES.length);else if(i===2)prpSet('oct',(a.oct|0)%4+1);else if(i===5)prpSet('hold',!a.hold);else if(i===6)nx(PRP.VEL,'vel');
  else if(i===3)prpSet('gate',[25,50,60,75,100,120,150,200].find(x=>x>Math.round(a.gate))||25);else if(i===4)prpSet('swing',[0,10,20,33,50,66,75].find(x=>x>Math.round(a.swing))||0);p1pSoon()}
function p1pLcdWire(L){let g=null;
  L.addEventListener('pointerdown',e=>{const c=e.target.closest('.p1pLc');if(!c||e.button)return;g={i:+c.dataset.i,y:e.clientY,acc:0,mv:0,v:!!e.target.closest('.p1pLc>b:nth-child(2)'),id:e.pointerId};try{L.setPointerCapture(e.pointerId)}catch(x){}e.preventDefault()});
  L.addEventListener('pointermove',e=>{if(!g||e.pointerId!==g.id)return;const dy=(g.y-e.clientY)/(typeof ZOOM==='number'&&ZOOM>0?ZOOM:1);g.y=e.clientY;g.mv+=Math.abs(dy);g.acc+=dy;const n=Math.trunc(g.acc/4);if(n){g.acc-=n*4;p1pLcdTurn(g.i,n)}});
  const up=e=>{if(!g||e.pointerId!==g.id)return;const q=g;g=null;try{L.releasePointerCapture(e.pointerId)}catch(x){}if(q.mv<3&&q.v&&e.type==='pointerup')p1pLcdStep(q.i)};
  L.addEventListener('pointerup',up);L.addEventListener('pointercancel',up);
  L.addEventListener('wheel',e=>{const c=e.target.closest('.p1pLc');if(!c)return;e.preventDefault();const n=e.deltaY<0?3:-3;p1pLcdTurn(+c.dataset.i,+c.dataset.i===3||+c.dataset.i===4?n/3*(e.shiftKey?1:5):n)},{passive:false})}
/* the window keeps the panel's shape: at most its full size, smaller makes everything smaller (one scale, no scrolling). The edge that
   moved most sets the scale; the other edge follows. */
const P1P_DW=866;/* task PPV 4: pads at the Push 1's own size ratio (25.6 x 18.7 mm, 3 mm gaps) = 52 x 38 px, rate keys square */
function p1pFit(w){const B=w&&w.querySelector('.p1p');if(!B||w.hidden||!w.isConnected)return;const DH=B.offsetHeight;if(!DH)return;
  const cw=w.clientWidth,ch=w.clientHeight,F=P1P.fit||(P1P.fit={w:0,h:0,s:1}),dw=Math.abs(cw-F.w)/P1P_DW,dh=Math.abs(ch-F.h)/DH;
  let s=F.w?(dw>=dh?cw/P1P_DW:ch/DH):Math.min(cw/P1P_DW,ch/DH);s=clamp(s,.45,P1P_MAX);
  const W=Math.round(P1P_DW*s),H=Math.round(DH*s),bw=w.offsetWidth-cw,bh=w.offsetHeight-ch;
  if(Math.abs(cw-W)>1||Math.abs(ch-H)>1){w.style.width=(W+bw)+'px';w.style.height=(H+bh)+'px'}
  w.style.maxWidth=Math.round(P1P_DW*P1P_MAX+bw)+'px';w.style.maxHeight=Math.round(DH*P1P_MAX+bh)+'px';w.style.minWidth=Math.round(P1P_DW*.45+bw)+'px';w.style.minHeight=Math.round(DH*.45+bh)+'px';
  F.w=W;F.h=H;if(Math.abs(F.s-s)>1e-3){F.s=s;B.style.transform=Math.abs(s-1)>.001?'scale('+s.toFixed(4)+')':'';try{window.LSP_HOOKS&&LSP_HOOKS.refresh()}catch(e){}}}
/* task PPV 5 (Ilja, 10 Dec 06:19): the pin left of the X (right of the grab handle) shrinks the panel to the orange Push screen alone,
   with the grab handle and the pin; the X hides. The pin again brings everything back at the same scale. Kept in UI.p1pPin. */
function p1pPinSet(w,on){const was=w.classList.contains('p1pPinned');on=!!on;const b=w.querySelector('.p1pPin');if(b){b.classList.toggle('on',on);b.setAttribute('aria-pressed',String(on));b.title=on?'Show the whole Push panel':'Pin: show only the Push screen'}
  if(was===on)return;const s=P1P.fit?P1P.fit.s:1,bw=w.offsetWidth-w.clientWidth;w.classList.toggle('p1pPinned',on);P1P.fit=null;P1P.sig.cv='';
  w.style.maxHeight='';w.style.minHeight='';w.style.width=Math.round(P1P_DW*s+bw)+'px';w.style.height='3000px';p1pFit(w);p1pSoon()}
/* task PPV 17 (Ilja, 12 Dec 01:30): a resize from a side or the bottom jittered: the shared resize kept the other side at its start size
   on every move and the fit set it back a frame later. Now the resize asks the window first (el._rzFit) and gets a size of the panel's
   own shape, so both agree; past the largest size (10% over the panel's own size, for working far from the screen) it simply stops. */
const P1P_MAX=1.1;
function p1pRzFit(w,W,H,k){const B=w.querySelector('.p1p'),DH=B&&B.offsetHeight;if(!DH)return[W,H];const bw=w.offsetWidth-w.clientWidth,bh=w.offsetHeight-w.clientHeight,
    sw=(W-bw)/P1P_DW,sh=(H-bh)/DH,s0=P1P.fit&&P1P.fit.s||1,hz=/[ew]/.test(k),vt=/[ns]/.test(k);
  let s=hz&&!vt?sw:vt&&!hz?sh:(sw*P1P_DW*P1P_DW+sh*DH*DH)/(P1P_DW*P1P_DW+DH*DH);/* PPV 18: a corner = nearest point of the shape, never flips */s=clamp(s,.45,P1P_MAX);return[P1P_DW*s+bw,DH*s+bh]}
function p1pFitWire(w){w._rzFit=(W,H,k)=>p1pRzFit(w,W,H,k);let q=0;const go=()=>{if(q)return;q=requestAnimationFrame(()=>{q=0;p1pFit(w)})};try{const ro=new ResizeObserver(go);ro.observe(w);ro.observe(w.querySelector('.p1p'))}catch(e){}go()}
/* task PPV 5 (Ilja, 10 Dec 06:14): a custom arpeggiator. Grab a note in the step screen and move it: the arpeggiator switches to Custom, a
   pattern of 16 steps that starts as the one you saw. Each step points at one of the held notes (counted from the lowest, over the octaves),
   so the pattern follows whatever chord you hold. Drag sideways to draw over several steps. Kept in UI.p1arp.cust. */
const p1pCust=()=>{const c=UI.p1arp&&UI.p1arp.cust;return Array.isArray(c)&&c.length===16?c:null};
/* task PPV 5 (Ilja, 10 Dec 06:21): one style for each of the 16 steps of the Push's bar: four more, then Custom as the 16th */
for(const st of[['updownx','Bounce'],['skip','Skip up'],['octs','Octaves'],['walk','Walk'],['custom','Custom']])if(!PRP.STY.some(x=>x[0]===st[0]))PRP.STY.push(st);
{const _a=arSeq;arSeq=function(ns,style,oct,rnd){
  if(style==='skip'){const a=_a(ns,'up',oct,rnd),n=a.length;if(n<3)return a;const r=[];for(let i=0;i+2<n;i++)r.push(a[i],a[i+2]);return r}/* up in thirds: 1 3 2 4 3 5 */
  if(style==='octs'){const b=ns.slice().sort((x,y)=>x-y),r=[];for(let o=0;o<Math.max(1,oct-1)||o<1;o++)for(const n of b){r.push(n+12*o,n+12*(o+1))}return r}/* each note, then an octave up */
  if(style==='walk'){const a=_a(ns,'up',oct,rnd),n=a.length;if(n<2)return a;const r=[];let i=0;for(let k=0;k<16;k++){r.push(a[i]);i+=rnd()<.5?-1:1;if(i<0)i=1;if(i>=n)i=n-2}return r}/* a random walk, one note up or down */
  if(style!=='custom')return _a.apply(this,arguments);const all=_a(ns,'up',oct,rnd);if(!all.length)return all;
  const c=p1pCust()||[...Array(16).keys()];return c.map(i=>all[((i|0)%all.length+all.length)%all.length])}}
{const _s=prpSet;prpSet=function(k,v){const c=p1pCust();const r=_s.apply(this,arguments);if(c&&k!=='cust'&&UI.p1arp&&!UI.p1arp.cust){UI.p1arp.cust=c;saveUIq()}return r}}
function p1pCustSet(i,idx){const g=P1P.geo;if(!g)return;let c=p1pCust();
  if(!c||prpS().style!=='custom'){c=[];for(let k=0;k<16;k++){const j=g.all.indexOf(g.seq[(g.page*16+k)%g.L]);c.push(j<0?0:j)}}
  if(c[i]===idx&&prpS().style==='custom')return;c=c.slice();c[i]=idx;UI.p1arp=Object.assign({},UI.p1arp||{},{cust:c});saveUIq();
  if(prpS().style!=='custom')prpSet('style','custom');else{prpRepaint();prpChg()}P1P.ui=performance.now();p1pSoon()}
function p1pStepWire(sc){const cv=sc.querySelector('canvas');let g=null;
  const at=e=>{const G=P1P.geo,r=cv.getBoundingClientRect();if(!G||!r.width)return null;const k=r.width/cv.clientWidth,x=(e.clientX-r.left)/k,y=(e.clientY-r.top)/k;
    const i=clamp(Math.floor(x/G.sw),0,15);let best=0,bd=1e9;G.all.forEach((p,j)=>{const yy=G.hi===G.lo?(G.yT+G.yB-G.bh)/2:G.yB-G.bh-(p-G.lo)/G.span*(G.yB-G.yT-G.bh),dd=Math.abs(yy+G.bh/2-y);if(dd<bd){bd=dd;best=j}});return{i,j:best}};
  cv.style.cursor='grab';cv.style.touchAction='none';
  cv.addEventListener('pointerdown',e=>{if(e.button)return;const q=at(e);if(!q)return;g={id:e.pointerId};try{cv.setPointerCapture(e.pointerId)}catch(x){}cv.style.cursor='grabbing';p1pCustSet(q.i,q.j);e.preventDefault()});
  cv.addEventListener('pointermove',e=>{if(!g||e.pointerId!==g.id)return;const q=at(e);if(q)p1pCustSet(q.i,q.j)});
  const up=e=>{if(!g||e.pointerId!==g.id)return;g=null;cv.style.cursor='grab';try{cv.releasePointerCapture(e.pointerId)}catch(x){}};cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',up)}
/* the pads in the panel are the Push's pads: pressing one sends the same message the Push sends (note 36 + row*8 + column), so it plays,
   lights and feeds the arpeggiator exactly like the hardware */
function p1pPadWire(P){const down=new Map();
  const send=(n,on)=>{const d=p1pDev();if(!d){toast('Connect your Push 1 to play its pads here.');return false}try{d.prof.msg(d,on?[0x90,n,100]:[0x80,n,0])}catch(e){console.error('Fortuan 4:2:1 Push panel',e)}p1pSoon();return true};
  const note=el=>{const i=[...P.children].indexOf(el);return i<0?-1:36+(7-Math.floor(i/8))*8+i%8};
  P.style.touchAction='none';P.style.cursor='pointer';
  P.addEventListener('pointerdown',e=>{const el=e.target.closest('.p1pPads>i');if(!el||e.button)return;const n=note(el);if(n<0)return;e.preventDefault();try{P.setPointerCapture(e.pointerId)}catch(x){}
    if(send(n,true))down.set(e.pointerId,n)});
  const up=e=>{const n=down.get(e.pointerId);if(n==null)return;down.delete(e.pointerId);send(n,false)};
  P.addEventListener('pointerup',up);P.addEventListener('pointercancel',up)}
/* what the Push shows changes with it: display, lights, pads */
function p1pPush(){try{p1All();ctlPagePaint()}catch(e){}}
function p1pSet(d,g,v){
  if(g==='pinv'||g==='pvo')return pchSet(d,g==='pinv'?'inv':'vo',g==='pinv'?(v==='a'?'a':+v):v);
  if(g==='tab'){UI.p1pTab=v==='sc'?'sc':'arp';saveUIq();
    /* task PPV 11: the tab is also the Push's page: Scales opens its Scales page, Arpeggiator goes back to the arpeggiator (or the page under Scales) */
    if(d&&d.p1&&!ctlOff(d)){if(v==='sc'&&!d.p1.scales){d.p1.scales=true;d.p1.scOn=true;P1M.sent={};p1Paint(d)}else if(v!=='sc'&&d.p1.scales){if(!p1pToArp(d)){P1M.sent={};p1Paint(d)}}}return}
  if(g==='rate'||g==='oct'){prpSet(g,+v);if(d){P1M.sent={};p1Btns(d)}return}
  if(g==='vel'||g==='style')return prpSet(g,v);
  if(g==='smode')return pstSetMode(d,v);
  if(g==='root'){PR.root=+v|0;changed(false);return p1pPush()}
  if(g==='lay'||g==='rows'||g==='vc'||g==='at'||g==='strip'){p1Set(g,v);if(d&&(g==='at'||g==='strip'))p1Modes(d);return p1pPush()}}
function p1pAct(d,a){const o=p1S();
  if(a==='more'){try{ctlPage()}catch(e){}return}
  if(a==='hold')return prpSet('hold',!prpS().hold);
  if(a==='octup'||a==='octdn'){const n=clamp(o.oct+(a==='octup'?1:-1),0,8),o0=o.oct;if(12*(n+1)+(PR.root|0)<=127)p1Set('oct',n);if(d&&p1S().oct!==o0)try{p1wStart(d,a==='octup'?'up':'dn')}catch(e){}return p1pPush()}
  if(!d){toast('Connect your Push 1 to use this.');return}
  if(a==='arp'){if(!(d.p1.scales&&p1pToArp(d)))prpOnOff(d,!(PRP.on&&PRP.d===d));if(PRP.on)p1pHi('arp');return}
  if(a==='scales'){const on=!(d.p1.scales||d.p1.scOn);d.p1.scales=on;d.p1.scOn=on;P1M.sent={};p1Paint(d);if(on)p1pHi('sc');return}
  if(a==='accent'){d.p1.accent=!d.p1.accent;P1M.sent={};return p1Btns(d)}}
function p1pSoon(){if(P1P.q)return;const w=document.getElementById('p1pWin');if(!w||w.hidden)return;P1P.q=requestAnimationFrame(()=>{P1P.q=0;try{p1pPaint()}catch(e){console.error('Fortuan 4:2:1 Push panel',e)}})}
const p1pOn=(el,on)=>{if(el&&el.classList.contains('on')!==!!on)el.classList.toggle('on',!!on)};
const p1pTxt=(el,t)=>{if(el&&el.textContent!==t)el.textContent=t};
/* the light of one Push button as the Push shows it now: [colour 'r g b', level 0..1, seconds of one wave or 0] */
function p1pLed(d,num,kind,on){const bi=v=>[P1P.BI[clamp(Math.floor((v-1)/6),0,3)],((v-1)%6)>=3?1:.4];
  if(!d||!d.p1)return[kind==='bi'?P1P.BI[3]:P1P.AMB,on?1:0,0];
  if(P1M.use()){const w=P1M.wv.find(x=>x.num===num);
    if(w&&!w.sm&&!w.rb&&w.lv){const top=w.lv[w.lv.length-1]|0;return[kind==='bi'?bi(top||19)[0]:P1P.AMB,1,P1M.WSEC[w.ws==null?1:w.ws],(w.lv[0]|0)>0?.4:.08]}
    const v=P1M.sent[num];if(typeof v!=='number'||v<=0)return[kind==='bi'?P1P.BI[3]:P1P.AMB,0,0];
    if(kind==='bi'){const q=bi(v);return[q[0],q[1],0]}return[P1P.AMB,v>=4?1:.4,0]}
  if(kind==='bi'&&PRP.on&&PRP.d===d&&!d.p1.ses&&num===43-(prpS().rate|0))return[P1P.BI[3],1,P1M.WSEC[P1P.RWS],.4];
  if(kind==='bi'){const v=d.p1.btn.get(num)|0;if(v<=0)return[P1P.BI[3],0,0];const q=bi(v);return[q[0],q[1],0]}
  return on?[P1P.AMB,1,P1M.WSEC[4]]:[P1P.AMB,.4,0]}/* without the editor mapping, a button that is on pulses on the quick wave (as the Push driver does) */
function p1pGlow(el,st){if(!el)return;const key=st.join('|');if(el._k===key)return;el._k=key;const g=el.querySelector(':scope>i');el.style.setProperty('--led',st[0]);
  const lit=st[1]>0,hot=st[1]>=1;if(el.classList.contains('lit')!==lit)el.classList.toggle('lit',lit);if(el.classList.contains('hot')!==hot)el.classList.toggle('hot',hot);
  if(el._an){try{el._an.cancel()}catch(e){}el._an=null}g.style.opacity=String(st[1]);
  if(st[2]>0&&g.animate){const ez='cubic-bezier(.37,0,.63,1)';/* (1-cos)/2 of the Push wave: dark at the clock's zero, full half a period later */
    const lo=st[3]||.08;try{const a=g.animate([{opacity:lo,easing:ez},{opacity:1,easing:ez},{opacity:lo}],{duration:st[2]*1000,iterations:Infinity});a.startTime=0;el._an=a}catch(e){}}}
function p1pArpDraw(B){const cv=B.querySelector('.p1pScr canvas');if(!cv)return;const W=cv.clientWidth,Hc=cv.clientHeight;if(W<60||Hc<50)return;
  const o=prpS(),o1=p1S(),H=[...PRP.held.values()].sort((a,c)=>a.n-c.n),live=!!(PRP.on&&H.length),N=16,r=PRP.RATES[o.rate|0][1];let ps,drum=false,hv=.8;
  if(H.length){ps=H.map(h=>h.p);drum=H.every(h=>h.drum);hv=Math.max(...H.map(h=>h.v||.8))}
  else{const sc=SCALES[PR.scale]||[0,2,4,5,7,9,11],b=12*(o1.oct+1)+(PR.root|0)-24;ps=[0,2,4].map(i=>b+sc[i%sc.length]+12*Math.floor(i/sc.length))}/* nothing held: the key's own chord, as a preview */
  const oct=drum?1:clamp(o.oct|0,1,4),chord=o.style==='chord',rand=o.style==='rand',seq=chord?ps:arSeq(ps,o.style,oct,seedR(7)),L=Math.max(1,seq.length);
  const cnt=PRP.cnt,run=live&&cnt>0,page=run?Math.floor((cnt-1)/N):0,cur=run?(cnt-1)%N:-1,k0=run?PRP.k-(cnt-1)+page*N:0;
  const dpr=Math.min(3,(window.devicePixelRatio||1)*(typeof ZOOM==='number'&&ZOOM>0?ZOOM:1));
  const cu=o.style==='custom'?(p1pCust()||[]).join(','):'';const sig=[W,Hc,dpr,o.style,cu,o.rate,oct,o.gate,o.swing,o.vel,ps.join('.'),live?1:0,page,cur,k0&1,Math.round(hv*20)].join('|');if(P1P.sig.cv===sig)return;P1P.sig.cv=sig;
  const pw=Math.round(W*dpr),ph=Math.round(Hc*dpr);if(cv.width!==pw||cv.height!==ph){cv.width=pw;cv.height=ph}
  const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,W,Hc);
  const x0=0,sw=W/N,yT=17,yB=Hc-20,vT=Hc-15,vB=Hc-3,A='255,157,58',C='255,222,170';
  const rr=(x,y,w,h,q)=>{g.beginPath();if(g.roundRect)g.roundRect(x,y,w,h,q);else g.rect(x,y,w,h);g.fill()};
  let lo=Infinity,hi=-Infinity;for(const p of ps){lo=Math.min(lo,p);hi=Math.max(hi,p+12*(oct-1))}const span=Math.max(1,hi-lo),bh=clamp((yB-yT)/(span+1),3.5,11);
  const Y=p=>hi===lo?(yT+yB-bh)/2:yB-bh-(p-lo)/span*(yB-yT-bh);
  P1P.geo={all:arSeq(ps,'up',oct,seedR(7)),seq,L,page,sw,lo,hi,span,bh,yT,yB};
  const beat=i=>{const bt=(k0+i)*r;return Math.abs(bt-Math.round(bt))<1e-6};
  for(let i=0;i<=N;i++){g.fillStyle=beat(i)?'rgba(255,157,58,.22)':'rgba(255,157,58,.08)';g.fillRect(Math.round(x0+i*sw),yT-4,1,vB-yT+4)}
  g.fillStyle='rgba(255,157,58,.16)';g.fillRect(x0,vT-4,W,1);g.shadowColor='rgba(255,140,40,.7)';g.shadowBlur=4;
  if(cur>=0){g.fillStyle='rgba('+A+',.16)';g.fillRect(x0+cur*sw,yT-4,sw,vB-yT+4)}
  const gate=clamp(+o.gate||60,5,200)/100,swg=clamp(+o.swing||0,0,75)/100*.5,dim=live?1:.5;
  g.font='700 10px "SF Mono",Menlo,Consolas,"DejaVu Sans Mono",monospace';g.textAlign='center';g.textBaseline='middle';
  for(let i=0;i<N;i++){const abs=k0+i,x=x0+(i+((abs&1)?swg:0))*sw+1,w=Math.max(3,sw*gate-2),isC=i===cur,a=dim*(isC?1:.74),col=isC?C:A;
    let ns;if(chord)ns=ps;else if(rand)ns=run&&i<=cur&&P1P.hist[i]?P1P.hist[i]:null;else ns=[seq[(page*N+i)%L]];
    const pos=chord?0:((page*N+i)%L)/Math.max(1,L-1);
    let v=hv;if(o.vel==='fixed')v=100/127;else if(o.vel==='beat')v=hv*(beat(i)?1:.68);else if(o.vel==='ramp')v=hv*(.5+.5*pos);v=clamp(v,.05,1);
    if(!ns){g.fillStyle='rgba('+A+','+(.09*dim/.5).toFixed(3)+')';rr(x,yT,Math.min(w,sw-3),yB-yT,3);g.fillStyle='rgba('+A+','+(.6*dim).toFixed(2)+')';g.fillText('?',x+Math.min(w,sw-3)/2,(yT+yB)/2)}
    else{g.fillStyle='rgba('+col+','+(a*(gate>1?.8:1)).toFixed(2)+')';for(const p of ns)rr(x,Y(p),w,bh,Math.min(3,bh/2));
      if(ns.length===1&&sw>=20){g.fillStyle='rgba('+(isC?C:A)+','+((isC?1:.6)*(live?1:.8)).toFixed(2)+')';g.fillText(prpNm(ns[0]),x0+i*sw+sw/2,8)}}
    const vh=Math.max(2,(vB-vT)*v);g.fillStyle='rgba('+col+','+(a*(isC?1:.62)).toFixed(2)+')';rr(x,vB-vh,Math.max(3,sw*.4),vh,1.5)}
  p1pTxt(B.querySelector('[data-k="cap"]'),live?'':PRP.on?'Hold pads on the Push to play':'Preview. Press Repeat to start')}
/* task PPV 17 (Ilja, 12 Dec 01:36): the three small screens on top. Connected: green; not: a red dot and grey text. The mode: what the pads
   do, then what the knobs do, each in its own colour. Plays: the track's name in the track's colour */
const P1P_MC={Note:'#ffb347',Session:'#5fe08a',Scales:'#66c8ff','Drum pads':'#ff7a59',Browse:'#c49bff',Repeat:'#ff6a8a',Device:'#ffd84a',Volume:'#4fd8ff',Pan:'#ff8fd0',Sends:'#a8f07a'};
function p1pHead(B,d,st,t){const hs=B.querySelectorAll('.p1pTop>.p1pHs');if(hs.length<3)return;const set=(el,txt,c)=>{if(!el)return;p1pTxt(el,txt);const v=c||'';if(el._c!==v){el._c=v;if(v)el.style.setProperty('--c',v);else el.style.removeProperty('--c')}};
  if(hs[0].classList.contains('off')!==!d)hs[0].classList.toggle('off',!d);{const dt=hs[0].querySelector('.p1pDot');if(dt&&dt.classList.contains('off')!==!d)dt.classList.toggle('off',!d)}
  set(hs[0].querySelector('[data-k="dev"]'),d?'Push 1 connected':'Push 1 not connected');
  const pm=!st?'':st.br?'Browse':st.ses?'Session':st.scales?'Scales':(d&&prpShown(d))?'Repeat':(typeof p1bDT==='function'&&p1bDT())?'Drum pads':'Note';
  let km='';if(st&&!st.br)try{const e=(typeof p1b==='function'?p1b(d).em:'dev')||'dev';km=e==='vol'?'Volume':e==='pan'?'Pan':e==='snd'?'Sends':'Device'}catch(e){}
  set(hs[1].querySelector('[data-k="mode"]'),pm||'No Push',P1P_MC[pm]||'');set(hs[1].querySelector('[data-k="km"]'),km,P1P_MC[km]||'');
  const tc=t&&/^#?[0-9a-f]{6}$/i.test(String(t.color||'').trim())?String(t.color).trim().replace(/^#?/,'#'):'';
  set(hs[2].querySelector('[data-k="trk"]'),t?t.name:'Select an instrument track',t?tc||'#e8ebf2':'');const em=hs[2].querySelector('em');if(em&&em.hidden!==!t)em.hidden=!t}
function p1pPaint(){const w=document.getElementById('p1pWin');if(!w||w.hidden||!w.dataset.init)return;const B=w.querySelector('.p1p'),d=p1pDev(),o=p1S(),a=prpS(),S0=P1P.sig;
  const segs=(g,v)=>{const el=B.querySelector('[data-g="'+g+'"]');if(!el)return;for(const b of el.children)p1pOn(b,b.dataset.v===String(v))};
  const t=p1Track()[0],st=d&&d.p1;
  p1pHead(B,d,st,t);
  const au=B.querySelector('input[data-a="auto"]');if(au&&au.checked!==(UI.p1pAuto!==false))au.checked=UI.p1pAuto!==false;
  /* the Push's own buttons, lit as on the Push */
  const arpOn=!!(PRP.on&&(!d||PRP.d===d)),ON={arp:arpOn,scales:!!(st&&st.scales),accent:!!(st&&st.accent),octup:false,octdn:false};
  for(const b of B.querySelectorAll('.p1pk')){const num=+b.dataset.n,kind=b.dataset.led,isR=b.dataset.v!=null;let s;
    if(isR){s=p1pLed(st&&!st.ses?d:null,num,'bi',(+b.dataset.v)===(a.rate|0));if(!st||st.ses)s=[P1P.BI[3],(+b.dataset.v)===(a.rate|0)?(arpOn?1:.4):(arpOn?.4:0),0]}
    else{s=p1pLed(d,num,kind,ON[b.dataset.a]);if(!d&&!ON[b.dataset.a])s=[P1P.AMB,.4,0]}
    p1pGlow(b,s);const pr=isR?(+b.dataset.v)===(a.rate|0):!!ON[b.dataset.a];if(b.getAttribute('aria-checked')!==String(pr))b.setAttribute('aria-checked',String(pr))}
  /* arpeggiator */
  const tab=UI.p1pTab==='sc'?'sc':'arp';if(S0.tab!==tab){S0.tab=tab;for(const x of B.querySelectorAll('.p1pT'))x.hidden=x.dataset.t!==tab;try{window.LSP_HOOKS&&LSP_HOOKS.refresh()}catch(e){}}segs('tab',tab);
  segs('style',a.style);segs('smode',pstMode(a));{const el=B.querySelector('[data-g="oct"]');for(const b of el.children)p1pOn(b,(+b.dataset.v)===(a.oct|0))}segs('vel',a.vel);p1pOn(B.querySelector('[data-a="hold"]'),a.hold);
  p1pTxt(B.querySelector('[data-k="sty"]'),prpStyle(a)[1]);p1pTxt(B.querySelector('[data-k="veln"]'),(PRP.VEL.find(x=>x[0]===a.vel)||['',''])[1]);
  for(const k of['gate','swing','strum']){const r=B.querySelector('input[data-r="'+k+'"]');if(r&&+r.value!==Math.round(+a[k]||0)&&document.activeElement!==r)r.value=Math.round(+a[k]||0);p1pTxt(B.querySelector('output[data-o="'+k+'"]'),k==='strum'?pstLbl(a):Math.round(a[k])+'%')}
  {const arpPg=!d||!d.p1||prpShown(d),mir=!!(d&&d.p1),M=B.querySelector('.p1pMir'),L=B.querySelector('.p1pLcd');/* PPV 17 */
   if(L&&L.hidden!==mir)L.hidden=mir;if(M&&M.hidden!==!mir)M.hidden=!mir;if(mir)p1pMirPaint(B,d);else p1pLcdPaint(B,d,a);
   if(arpPg){if(P1P.scv){P1P.scv=0;P1P.sig.cv=''}p1pArpDraw(B)}else p1pScDraw(B)
   const pk=d&&d.p1?(d.p1.scales?'s':'')+(prpShown(d)?'a':''):'';if(pk!==P1P.pk){const was=P1P.pk;P1P.pk=pk;if(was!=null&&d){const tb=d.p1.scales?'sc':prpShown(d)?'arp':null;if(tb&&UI.p1pTab!==tb){UI.p1pTab=tb;P1P.sig.tab=null}}}}
  /* scales */
  const sc=SCALES[PR.scale]||[0,1,2,3,4,5,6,7,8,9,10,11],root=PR.root|0;
  {const el=B.querySelector('[data-g="root"]');for(const b of el.children){const p=+b.dataset.v,inn=sc.includes(((p-root)%12+12)%12);p1pOn(b,p===root);if(b.classList.contains('in')!==inn)b.classList.toggle('in',inn)}}
  segs('lay',o.lay);segs('rows',o.rows);
  {const c=pchCfg();segs('pinv',c.inv==='a'?'a':c.inv|0);segs('pvo',c.vo);const se=B.querySelector('select[data-s="ch"]');if(se&&se.value!==c.ch&&document.activeElement!==se)se.value=c.ch;
   for(const x of B.querySelectorAll('[data-g="pinv"] button,[data-g="pvo"] button'))x.disabled=!c.ch}
  const se=B.querySelector('select[data-s="scale"]');if(se&&se.value!==PR.scale&&document.activeElement!==se)se.value=PR.scale;
  p1pTxt(B.querySelector('[data-k="key"]'),PR.scale);p1pTxt(B.querySelector('[data-k="root"]'),PR.scale);
  for(const x of B.querySelectorAll('select[data-s="root"]'))if(+x.value!==root&&document.activeElement!==x)x.value=String(root);
  {const on={arp:!!(PRP.on&&(!d||PRP.d===d)),sc:!!(d&&d.p1&&(d.p1.scales||d.p1.scOn))};for(const x of B.querySelectorAll('.p1pPw'))p1pOn(x,on[x.dataset.p])}
  {p1pTxt(B.querySelector('[data-k="octc"]'),String(o.oct));const D=B.querySelector('[data-k="octd"]');let lo=o.oct,hi=o.oct;try{while(lo>-10&&p1OctOk(lo-1,o))lo--;while(hi<10&&p1OctOk(hi+1,o))hi++}catch(e){}
   const k=lo+':'+hi+':'+o.oct;if(D&&D.dataset.s!==k){D.dataset.s=k;let h='';for(let n=lo;n<=hi;n++)h+='<u'+(n===o.oct?' class="on"':'')+'></u>';D.innerHTML=h}}
  const tc=(t&&/^#?[0-9a-f]{6}$/i.test(String(t.color||'').trim()))?String(t.color).trim().replace(/^#?/,'#'):'#4c8dff',now=new Set(PRP.now.map(p=>p+24)),hd=st?st.held:new Set(),gpS=(()=>{try{return p1pArpM(d)?p1pHeldPos().gp:new Set()}catch(e){return new Set()}})()/* PPV 15: chord pads green too */,drum=!!(st&&typeof p1bDT==='function'&&p1bDT());
  const pads=B.querySelectorAll('.p1pPads i');for(let y=0;y<8;y++)for(let x=0;x<8;x++){const el=pads[(7-y)*8+x];if(!el)continue;let c;
    const sw=d&&P1W.d===d&&P1W.sh.get(36+y*8+x);if(sw){c=kbpCol(sw)}else if(drum){c=x<4&&y<4?'rgba(255,255,255,.22)':'#1a1c22'}else{const q=p1Pad(x,y,o);c=q.m<0||q.m>127?'#0d0e12':(PRP.on&&P1P.fp.size?P1P.fp.has(x+','+y):now.has(q.m))?'#f5c84c':hd.has(q.m)||gpS.has(x+','+y)?'#5cff8a':q.root?tc:q.in?'#a4a9b3':'#202228'}
    if(el.dataset.c!==c){el.dataset.c=c;el.style.background=c;el.classList.toggle('pl',c==='#5cff8a')}}
  /* pads: velocity curve, pressure, strip */
  segs('vc',o.vc);segs('at',o.at);segs('strip',o.strip);
  p1pBtn()}
/* the Push changes things: follow in the next frame. Turning Repeat or Scales on at the Push opens the panel by itself, turning it off there
   closes it again (not when it was switched in the panel itself: the window would vanish under the mouse) */
/* task PPV 12 (Ilja, 11 Dec 16:53): the panel no longer opens or closes on Push buttons (PPV 7's rules are gone): it opens by itself when a
   Push connects (Open by itself), and closing it folds it into the Push button. The tab follows the Push's page (p1pPaint). */
function p1pWatch(d){try{const st=d&&d.p1;if(st){P1P.sc=!!st.scales;P1P.arp=!!PRP.on}}catch(e){console.error('Fortuan 4:2:1 Push panel',e)}p1pSoon()}
/* task PPV 5 (Ilja, 10 Dec 06:16): the selected rate glows from low to high and back, smooth, on the Push and in the panel on one clock
   (performance.now, the Push wave's clock). Push 1's rate keys are bi-colour: green has two brightness steps (19 dim, 22 bright), so the Push
   steps between them on the wave while the panel fades smoothly between the same two levels. */
function p1pRateWave(d){if(!d||!d.p1||ctlOff(d))return;const on=PRP.on&&PRP.d===d&&!d.p1.ses,n=43-(prpS().rate|0);
  if(P1M.use()){if(P1P.rIv){clearInterval(P1P.rIv);P1P.rIv=0}if(!on)return;let w=P1M.wv.find(x=>x.num===n);
    if(w){if(w.lv&&!w.rb&&!w.sm)w.lv=w.lv.filter(v=>v>0);if(w.lv&&!w.lv.length)w.lv=[19,22]}else{P1M.wv.push({num:n,lv:[19,22],ws:P1P.RWS});P1M.dev=d}
    if(!P1M.iv)P1M.iv=setInterval(P1M.tick,30);return}
  if(!on){if(P1P.rIv){clearInterval(P1P.rIv);P1P.rIv=0}return}
  if(!P1P.rIv){P1P.rSent=-1;P1P.rIv=setInterval(()=>{const D=PRP.d;if(!PRP.on||!D||!D.p1||ctlOff(D)||D.p1.ses||P1M.use()){clearInterval(P1P.rIv);P1P.rIv=0;return}
    const k=43-(prpS().rate|0),ph=(1-Math.cos(2*Math.PI*(performance.now()/1000)/P1M.WSEC[P1P.RWS]))/2,v=ph>=.5?22:19,key=k*100+v;
    if(P1P.rSent!==key){P1P.rSent=key;D.p1.btn.set(k,v);p1Raw(D,[0xB0,k,v])}},30)}}
/* the Push's pad sweeps (Octave up/down diagonals, Accent/Repeat/Scales on and off, ripples: task P1W) play on the panel's pads too, frame by frame */
{const _t=p1wTick;p1wTick=function(){const r=_t.apply(this,arguments);p1pSoon();return r}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{p1pRateWave(d)}catch(e){console.error('Fortuan 4:2:1 Push panel',e)}p1pWatch(d);return r}}
{const _d=p1Disp;p1Disp=function(d){const r=_d.apply(this,arguments);p1pWatch(d);return r}}
{const _p=p1Pads;p1Pads=function(d){const r=_p.apply(this,arguments);p1pSoon();return r}}
PRP.lis.add(()=>{{const rt=prpS().rate|0;if(P1P.lr!==rt){const fst=P1P.lr==null;P1P.lr=rt;const d=PRP.d;if(!fst&&d&&d.p1&&!ctlOff(d)){P1M.sent={};try{p1Btns(d)}catch(e){}}}}if(PRP.cnt!==P1P.lc){P1P.lc=PRP.cnt;const i=(PRP.cnt-1)%16;if(PRP.cnt<=1||i===0)P1P.hist=[];if(PRP.cnt>0)P1P.hist[i]=PRP.now.slice()}/* what a Random arpeggio really played */
  const d=PRP.d;if(d)p1pWatch(d);else p1pSoon()});
/* task PPV 8 (Ilja, 10 Dec 06:51): Scales and Repeat switch straight to each other. Repeat while Scales is up goes to the arpeggiator at once
   (it no longer turns the arpeggiator off, or needs Scales turned off first); Scales while the arpeggiator is up already goes straight to
   Scales. Only pressing the same button again turns it off. Same for the panel's Repeat key. */
function p1pToArp(d){d.p1.scales=false;P1M.sent={};if(PRP.on&&PRP.d===d){PRP.pg=true;try{p1Paint(d);p1Btns(d);p1Disp(d)}catch(e){}prpChg();return true}return false}/* arpeggiator off: prpOnOff paints next (painting here would let the panel close as "Scales off" first) */
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){const st=d&&d.p1;if(st&&st.scales&&a&&(a[0]&0xf0)===0xB0&&a[1]===PRP.CC&&!ML.on&&prpMine(d,a[0]&15)){if(a[2]>0&&p1pToArp(d))return;}return _m.apply(this,arguments)}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_a=pf.attach,_dt=pf.detach,_y=pf.bye;
  pf.attach=function(d){const r=_a.apply(this,arguments);setTimeout(()=>{p1pBtn();if(UI.p1pAuto!==false){const W=document.getElementById('p1pWin');if(!W||W.hidden||!W.isConnected)try{p1pOpen(UI.p1pTab==='sc'?'sc':'arp')}catch(e){}}p1pSoon()},0);return r};
  pf.detach=function(d){const r=_dt.apply(this,arguments);setTimeout(()=>{p1pBtn();p1pSoon()},0);return r};
  pf.bye=function(d){const r=_y.apply(this,arguments);setTimeout(()=>{p1pBtn();p1pSoon()},0);return r}}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{p1pBtn();p1pSoon()}catch(e){}return r}}
/* the blue Push focus box (task PFB) is drawn above every window: one that would cross the Push panel is left out, as under the Mixer */
{const _k=pfbKey,_p=pfbPlan;pfbKey=function(d){const w=document.getElementById('p1pWin'),o=!!(w&&!w.hidden);return _k.apply(this,arguments)+(o?'|p1p:'+w.offsetLeft+','+w.offsetTop+','+w.offsetWidth+','+w.offsetHeight:'')};
  pfbPlan=function(d){const T=_p.apply(this,arguments),w=document.getElementById('p1pWin');if(w&&!w.hidden&&Array.isArray(T))for(const x of T)if(x&&!x.under)x.under=w;return T}}
/* task PPV 10 (Ilja, 10 Dec 19:00): while the arpeggiator plays held pads, each held pad flashes bright green exactly when its note sounds
   and sits dim green between, so the Push shows the arpeggio's rhythm. LEDs change only on a step and when its flash ends (Note mode). */
P1P.fl=new Set();P1P.flc=-1;P1P.flT=0;
function p1pArpM(d){if(!(PRP.on&&d&&PRP.d===d&&PRP.held.size&&d.p1&&!ctlOff(d)))return null;const M=new Set();for(const k of PRP.held.keys())if(typeof k==='string'&&k.startsWith('p1:'))M.add(+k.slice(3));return M.size?M:null}
/* PPV 13 (Ilja, 11 Dec 18:09): the flash is a PLACE, not a pitch: each arpeggio note lights the one pad of that pitch nearest the held pad
   (same row first), so a higher note shows to the right, a lower one to the left, an octave up a row or so above: the arpeggio walks across
   the pads instead of every copy of the note (4ths layout repeats notes) flashing together. P1P.fl holds 'x,y'; P1P.fp keeps the last step. */
P1P.fp=new Set();P1P.pp=new Map();/* pitch -> the pad actually pressed for it */
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;pf.msg=function(d,a){try{if(a&&(a[0]&0xf0)===0x90&&a[2]>0&&a[1]>=36&&a[1]<=99&&d&&d.p1&&!(typeof p1bDT==='function'&&p1bDT()&&!d.p1.scales)){const i=a[1]-36,x=i%8,y=i>>3;P1P.pp.set(p1Pad(x,y,p1S()).m,[x,y]);P1P.hk=null}}catch(e){}return _m.apply(this,arguments)}}
/* PPV 14 (Ilja, 18:24): the arpeggio lives inside the lit pads. Lit (green) = the pads you press plus, for a Scales chord, the pad of each chord
   note nearest the pressed one; every arpeggio or strum note flashes its own lit pad (strummed notes one after another, as they sound). */
function p1pNear(G,t,hp){let best=null,bd=1e9;for(const[x,y,m]of G){if(m!==t)continue;if(!hp.length)return x+','+y;for(const[hx,hy]of hp){const dd=Math.abs(y-hy)*3+Math.abs(x-hx);if(dd<bd){bd=dd;best=x+','+y}}}return best}
function p1pHeldPos(){const o=p1S(),key=[...PRP.held.keys()].join('|')+'/'+o.oct+o.lay+o.rows+(PR.root|0)+PR.scale;if(P1P.hk===key&&P1P.hpos)return P1P.hpos;
  const G=[];for(let y=0;y<8;y++)for(let x=0;x<8;x++)G.push([x,y,p1Pad(x,y,o).m]);const hp=[],gp=new Set(),ex=[];
  for(const[k,h]of PRP.held){if(typeof k!=='string'||!k.startsWith('p1:'))continue;if(k.indexOf('#')>=0){ex.push((h.p|0)+24);continue}
    const m=+k.slice(3),q=P1P.pp.get(m);if(q)hp.push(q);else{const g=G.find(z=>z[2]===m);if(g)hp.push([g[0],g[1]])}}
  for(const[x,y]of hp)gp.add(x+','+y);for(const t of ex){const b=p1pNear(G,t,hp);if(b)gp.add(b)}P1P.hk=key;return P1P.hpos={G,hp,gp}}
function p1pNotePos(p){const H=p1pHeldPos(),t=p+24;for(const s of H.gp){const[x,y]=s.split(',').map(Number);if(H.G[y*8+x][2]===t)return s}return p1pNear(H.G,t,H.hp)}
function p1pFlashSet(d,ps,ms){P1P.fl.clear();P1P.fp.clear();for(const p of ps){const b=p1pNotePos(p);if(b){P1P.fl.add(b);P1P.fp.add(b)}}try{p1Pads(d)}catch(e){}clearTimeout(P1P.flT);
  P1P.flT=setTimeout(()=>{P1P.fl.clear();try{if(PRP.d&&PRP.d.p1)p1Pads(PRP.d)}catch(e){}},ms)}
/* a strummed note after the first: called by the arpeggiator (task PST) when it sounds */
function p1pFlashNote(p){const d=PRP.d;if(!p1pArpM(d))return;const o=prpS();p1pFlashSet(d,[p],Math.max(25,(+o.strum||30)*.9))}
{const _c=p1PadCol;p1PadCol=function(x,y,o,held,tc){const c=_c.apply(this,arguments);try{const M=p1pArpM(PRP.d);if(M){const k=x+','+y;if(P1P.fl.has(k))return 21;if(p1pHeldPos().gp.has(k))return 23;if(c===21||c===3&&tc===21){const q=p1Pad(x,y,o);return q.root?tc:q.in?3:0}}}catch(e){}return c}}
PRP.lis.add(()=>{const d=PRP.d,M=p1pArpM(d);
  if(!M){if(P1P.flD){const o=P1P.flD;P1P.flD=null;P1P.fl.clear();clearTimeout(P1P.flT);try{if(o.p1&&!ctlOff(o))p1Pads(o)}catch(e){}}return}
  P1P.flD=d;if(PRP.cnt===P1P.flc){try{p1Pads(d)}catch(e){}return}P1P.flc=PRP.cnt;
  const o=prpS(),stp=PRP.RATES[o.rate|0][1]*60000/(S.bpm||120),sOn=+o.strum>0,ms=sOn?Math.max(25,o.strum*.9):Math.max(25,Math.min(stp*clamp(+o.gate||60,5,200)/100,stp*.55));
  p1pFlashSet(d,sOn?PRP.now.slice(0,1):PRP.now,ms)});
/* task P1O (Ilja, 11 Dec 16:32): after the octave wave, the new octave number flashes on the pads for 0.4 s: the digits at full brightness in a
   colour unlike the track's (yellow, or cyan for yellow/orange/green tracks); PPV 11: shown at once on top of the running wave and the pads'
   own lights (nothing goes dark), the wave never covers the digits.
   It rides on task P1W's cue timer (no timer of its own) and the panel's pads mirror it like every sweep. */
const P1O_F={'0':['111','101','101','101','111'],'1':['010','110','010','010','111'],'2':['111','001','111','100','111'],'3':['111','001','111','001','111'],
  '4':['101','101','111','001','001'],'5':['111','100','111','001','111'],'6':['111','100','111','101','111'],'7':['111','001','010','010','010'],
  '8':['111','101','111','101','111'],'9':['111','101','111','001','111'],'-':['000','000','111','000','000'],
  A:['010','101','111','101','101'],B:['110','101','110','101','110'],C:['011','100','100','100','011'],D:['110','101','101','101','110'],
  E:['111','100','110','100','111'],F:['111','100','110','100','100'],G:['011','100','101','101','011'],'#':['101','111','101','111','101'],'>':['100','010','001','010','100'],S:['011','100','010','001','110'],'+':['000','010','111','010','000']};
P1P.oAT=0;P1P.oMS=350;/* PPV 11: the number shows at once over the running wave, 350 ms (Ilja: 50 ms shorter) */
function p1oMask(str){const ch=String(str).split('').filter(c=>P1O_F[c]).slice(0,2),w=ch.length*3+(ch.length-1),x0=Math.floor((8-w)/2),M=new Set();
  ch.forEach((c,k)=>P1O_F[c].forEach((row,r)=>{for(let i=0;i<3;i++)if(row[i]==='1')M.add((x0+k*4+i)+','+(6-r))}));return M}
/* task P1O 3 (Ilja, 11 Dec 16:49): the opposite colour of the track's hue (red -> cyan, blue -> orange/yellow, green -> magenta), at full
   saturation (the second shade of each Push palette hue group); greys get yellow. P1O_OPP: 360 degrees -> palette index, built once. */
const P1O_HG=[0,30,55,85,120,145,165,185,205,225,250,275,300,330],P1O_OPP=(()=>{const T=new Uint8Array(360);for(let h=0;h<360;h++){const o=(h+180)%360;let b=0,bd=999;
  P1O_HG.forEach((g,i)=>{const dd=Math.min(Math.abs(o-g),360-Math.abs(o-g));if(dd<bd){bd=dd;b=i}});T[h]=4+b*4+1}return T})();
function p1oHue(){const t=p1Track()[0],m=/^#?([0-9a-f]{6})$/i.exec(String(t&&t.color||'').trim());if(!m)return -1;const n=parseInt(m[1],16),r=(n>>16)/255,g=((n>>8)&255)/255,b=(n&255)/255,mx=Math.max(r,g,b),mn=Math.min(r,g,b),dl=mx-mn;
  if(dl<.15)return -1;const h=mx===r?((g-b)/dl)%6:mx===g?(b-r)/dl+2:(r-g)/dl+4;return Math.round((h*60+360)%360)%360}
/* task P1O 4 (Ilja, 11 Dec 16:51): flashes are one step brighter than the Pad brightness setting (Low -> Medium, Medium and Maximum -> Maximum):
   while a flash pad goes out, the pad level P1G reads is raised by one for that one message. */
{const _w=p1wSend;p1wSend=function(d,n,c){const D=P1W.fx&&P1W.fx.dig;if(!D||!(c>0)||(c!==D.c&&c!==D.c2))return _w.apply(this,arguments);
  const u=UI.p1=UI.p1||{},lv=u.lv=u.lv||{},had=Object.prototype.hasOwnProperty.call(lv,'pad'),old=lv.pad;let cur=2;try{cur=p1gLv('pad')}catch(e){}
  if(cur>=2)return _w.apply(this,arguments);lv.pad=cur+1;try{return _w.apply(this,arguments)}finally{if(had)lv.pad=old;else delete lv.pad}}}
function p1oCol(){try{const h=p1oHue();return h<0?13:P1O_OPP[h]}catch(e){return 13}}
function p1oCol2(){try{const h=p1oHue();return h<0?41:P1O_OPP[(h+90)%360]}catch(e){return 41}}
{const _s=p1wStart;p1wStart=function(d,k){const r=_s.apply(this,arguments);try{const fx=P1W.fx;if(fx&&P1W.d===d&&(k==='up'||k==='dn')){fx.dig={m:p1oMask(p1S().oct),c:p1oCol(),at:P1P.oAT};fx.ms=Math.max(fx.ms,P1P.oAT+P1P.oMS)}}catch(e){}return r}}
{const _a=p1wAt;p1wAt=function(fx,x,y,ms){if(fx&&fx.dig&&ms>=(fx.dig.at|0)&&ms<(fx.dig.at|0)+P1P.oMS){const k=x+','+y;if(fx.dig.m.has(k))return 3;if(fx.dig.m2&&fx.dig.m2.has(k))return 4}/* other pads: the wave or their own light */return _a.apply(this,arguments)}}
{const _c=p1wCol;p1wCol=function(d,i){if(i===3&&P1W.fx&&P1W.fx.dig)return P1W.fx.dig.c;if(i===4&&P1W.fx&&P1W.fx.dig)return P1W.fx.dig.c2;if(i===-1)return 0;return _c.apply(this,arguments)}}
/* task PPV 11 (Ilja, 11 Dec 16:37): the amber screen is the Push's screen. While the arpeggiator page is up it shows that page (columns,
   steps); otherwise it mirrors the Push's 4 lines as they are (Scales: Root, Scale, Layout, Rows ...) and draws the scale under them:
   two octaves of keys from the root, the scale's notes lit, the root brightest. Drag or wheel on a mirror column turns that Push knob. */
const P1P_GL={'\x7f':'▶','\x05':'█','\x03':'▌','\x06':'·'};
const p1pGl=t=>String(t||'').replace(/[\x00-\x1f\x7f]/g,c=>P1P_GL[c]||' ');
/* PPV 17: one cell per character; a cell is written only when its character changes */
const P1P_CK={'\x05':'f','\x03':'h','\x06':'e'};
function p1pMirPaint(B,d){const M=B.querySelector('.p1pMir');if(!M||!d||!d.p1)return;const L=d.p1.disp||[],cs=M._cs||(M._cs=[...M.querySelectorAll('s')]);if(cs.length!==272)return;
  for(let i=0;i<4;i++){const t=String(L[i]||'').padEnd(68);for(let c=0;c<68;c++){const ch=t[c],el=cs[i*68+c];if(el._ch===ch)continue;el._ch=ch;const k=P1P_CK[ch]||'';
    if(el.className!==k)el.className=k;el.textContent=k?'':ch<' '||ch==='\x7f'?(P1P_GL[ch]||' '):ch}}}
function p1pMirWire(M){if(!M)return;let g=null;const knob=(e)=>{const s=e.target.closest&&e.target.closest('s[data-c]');if(s&&M.contains(s)){const c=+s.dataset.c;return Math.floor(c/17)*2+(c%17>=9?1:0)}
    const r=M.getBoundingClientRect();return clamp(Math.floor((e.clientX-r.left)/Math.max(1,r.width)*8),0,7)};
  /* PPV 17: the block under the mouse is lit a little (the two knobs under it); a click without a drag on the arpeggiator page steps the value */
  M.addEventListener('pointerover',e=>{const u=e.target.closest&&e.target.closest('u[data-k]');const k=u?u.dataset.k:'';if(M._hk===k)return;M._hk=k;for(const r of M.children)for(const x of r.children)x.classList.toggle('k',x.dataset.k===k)});
  M.addEventListener('pointerleave',()=>{M._hk='';for(const x of M.querySelectorAll('u.k'))x.classList.remove('k')});
  M.addEventListener('click',e=>{const d=p1pDev();if(!d||!d.p1||d.p1.scales||!prpShown(d)||M._mv)return;try{p1pLcdStep(knob(e))}catch(er){}});
  const turn=(i,dl)=>{const d=p1pDev();if(!d||!dl)return;dl=clamp(Math.round(dl),-63,63);try{d.prof.msg(d,[0xB0,71+i,dl>0?dl:128+dl])}catch(e){}p1pSoon()};
  M.addEventListener('pointerdown',e=>{if(e.button)return;g={i:knob(e),y:e.clientY};M._mv=0;try{M.setPointerCapture(e.pointerId)}catch(er){}});
  M.addEventListener('pointermove',e=>{if(!g)return;const dy=g.y-e.clientY;if(Math.abs(dy)>=4){turn(g.i,dy/4);g.y=e.clientY;M._mv=1}});
  const up=()=>{g=null};M.addEventListener('pointerup',up);M.addEventListener('pointercancel',up);
  M.addEventListener('wheel',e=>{e.preventDefault();turn(knob(e),e.deltaY<0?1:-1)},{passive:false})}
function p1pScDraw(B){const cv=B.querySelector('.p1pScr canvas');if(!cv)return;const W=cv.clientWidth,Hc=cv.clientHeight;if(W<60||Hc<40)return;
  const sc=SCALES[PR.scale]||[0,1,2,3,4,5,6,7,8,9,10,11],root=PR.root|0,dpr=Math.min(3,window.devicePixelRatio||1);
  /* task P1S (Ilja, 11 Dec 17:20): the notes being played right now light up on this piano, live: held pads green, arpeggiator notes yellow.
     Placed from the octave of the lowest one (the root at or below it), so a chord shows as played; anything past two octaves folds back. */
  const hs=[];for(const[k,L]of LIVE)if(typeof k==='string'&&k.startsWith('p1:')&&L&&L.p!=null)hs.push((L.p|0)+24);/* PCH 4: every note the pads sound, chord notes too */const ar=PRP.on?PRP.now.map(q=>q+24):[],all=hs.concat(ar);
  let base=root;if(all.length){const lo=Math.min(...all);base=lo-(((lo-root)%12)+12)%12}
  const pos=m=>root+((m-base)%24+24)%24,PH=new Set(hs.map(pos)),PA=new Set(ar.map(pos));
  /* PCH 7: Shift + 9th knob held on the Push: the root chord in the chosen inversion, in blue, so the shapes can be stepped through */
  let PV=new Set(),ivn='';{const dv=p1pDev();if(dv&&dv.p1&&dv.p1.pchV&&pchCfg().ch){const c=pchCfg(),iv=c.inv==='a'?0:c.inv|0,ns=pchChord(72+root,iv),lo=Math.min(...ns),b0=lo-(((lo-root)%12)+12)%12;
    PV=new Set(ns.map(m=>root+((m-b0)%24+24)%24));ivn=pchNm()+' · inversion: '+pchInvNm(c.inv)}}
  const sig=['sc',root,PR.scale,W,Hc,dpr,[...PH].join('.'),[...PA].join('.'),[...PV].join('.'),ivn].join();
  {const cap=B.querySelector('.p1pScr [data-k="cap"]');if(cap)p1pTxt(cap,'')}if(P1P.sig.cv===sig)return;P1P.sig.cv=sig;P1P.scv=1;P1P.geo=null;
  cv.width=Math.round(W*dpr);cv.height=Math.round(Hc*dpr);const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,W,Hc);
  const isB=n=>[1,3,6,8,10].includes(((n%12)+12)%12),inS=n=>sc.includes((((n-root)%12)+12)%12);
  const whites=[];for(let n=root;n<root+25;n++)if(!isB(n))whites.push(n);const kw=(W-8)/whites.length,x0=4,yT=6,yB=Hc-16,bh=(yB-yT)*.6;
  const am=(a)=>'rgba(255,157,58,'+a+')';g.font='700 10px "SF Mono",Menlo,Consolas,monospace';g.textAlign='center';
  whites.forEach((n,i)=>{const x=x0+i*kw,on=inS(n),rt=((n-root)%12)===0;g.fillStyle=rt?am(.95):on?am(.55):am(.08);g.fillRect(x+1,yT,kw-2,yB-yT);
    if(on){g.fillStyle=rt?'#2a1106':am(.9);g.fillText(P1.NN[((n%12)+12)%12],x+kw/2,yB-5)}});
  whites.forEach((n,i)=>{const b=n+1;if(!isB(b)||b>=root+25)return;const x=x0+(i+1)*kw-kw*.32,on=inS(b),rt=((b-root)%12)===0;
    g.fillStyle='#2a1106';g.fillRect(x-1,yT,kw*.64+2,bh+1);g.fillStyle=rt?am(.95):on?am(.6):am(.14);g.fillRect(x,yT,kw*.64,bh)});
  if(PH.size||PA.size||PV.size){const col=n=>PA.has(n)?'#f5c84c':PH.has(n)?'#5cff8a':PV.has(n)?'#4cc9f0':null;
    whites.forEach((n,i)=>{const c=col(n);if(!c)return;const x=x0+i*kw;g.fillStyle=c;g.fillRect(x+1,yB-(yB-yT)*.3,kw-2,(yB-yT)*.3);g.fillStyle='#07140b';g.fillText(P1.NN[((n%12)+12)%12],x+kw/2,yB-5)});
    whites.forEach((n,i)=>{const b=n+1,c=col(b);if(!c||!isB(b))return;const x=x0+(i+1)*kw-kw*.32;g.fillStyle=c;g.fillRect(x,yT+bh*.55,kw*.64,bh*.45)})}
  g.textAlign='left';g.fillStyle=am(.9);g.fillText(ivn||P1.NN[root]+' '+PR.scale+'  ·  '+sc.length+' notes',x0,Hc-2)}
/* task PPV 11b (Ilja, 11 Dec 16:38): Scales is a view. With its page up, Note, Session or any other mode button leaves it for that mode
   (the scale and layout stay as they are); Repeat already goes straight to the arpeggiator (PPV 8) and Note leaves the arpeggiator page (PRP). */
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){const st=d&&d.p1;if(st&&st.scales&&!ML.on&&a&&(a[0]&0xf0)===0xB0&&a[2]>0&&PRP.MODE.includes(a[1])&&!ctlOff(d)&&!(typeof p1fMapped==='function'&&p1fMapped(d,'cc',a[0]&15,a[1],true))){
    st.scales=false;P1M.sent={};try{p1Paint(d)}catch(e){}}return _m.apply(this,arguments)}}
/* task P1O 2 (Ilja, 11 Dec 16:39): changing Root, Scale or Rows (Push knobs on the Scales page, the panel, the app) flashes it on the pads
   at full brightness for 0.35 s over the pads' own lights: Root = its name (C, F#); Scale = one octave as a piano from C (white keys on the two
   lower rows, black keys above), the scale's notes lit and the root in a second colour; Rows = 4 (fourths), 3 (thirds) or -> (in a row). */
function p1oShow(d,m,m2){if(!d||!d.p1||ctlOff(d)||(UI.p1&&UI.p1.nowave))return;p1wStart(d,'gly');const fx=P1W.fx;if(!fx||P1W.d!==d)return;
  const c=p1oCol();fx.dig={m,m2:m2||null,c,c2:p1oCol2(),at:0};fx.ms=P1P.oMS}
function p1oKeys(){const sc=SCALES[PR.scale]||[0,1,2,3,4,5,6,7,8,9,10,11],root=PR.root|0,M=new Set(),R=new Set(),W=[0,2,4,5,7,9,11],K=[[1,1],[3,2],[6,4],[8,5],[10,6]];
  const put=(p,x,ys)=>{const set=((p-root)%12+12)%12===0?R:sc.includes(((p-root)%12+12)%12)?M:null;if(set)for(const y of ys)set.add(x+','+y)};
  W.forEach((p,x)=>put(p,x,[2,3]));K.forEach(([p,x])=>put(p,x,[4,5]));return[M,R]}
function p1oCheck(d){d=d||p1pDev();const o=p1S(),A=prpS(),k=[PR.root|0,PR.scale,o.rows,A.oct|0,A.rate|0,Math.round(+A.gate||0),Math.round(+A.swing||0),Math.round(+A.strum||0),pstMode(A)],was=P1P.ok;P1P.ok=k;if(!was||!d||!d.p1)return;
  try{if(k[0]!==was[0])p1oShow(d,p1oMask(P1.NN[k[0]].replace('♯','#')));
    else if(k[1]!==was[1]){const[M,R]=p1oKeys();p1oShow(d,M,R)}
    else if(k[2]!==was[2])p1oShow(d,p1oMask(k[2]==='4th'?'4':k[2]==='3rd'?'3':'->'));
    else if(k[3]!==was[3])p1oShow(d,p1oMask(String(k[3])));/* arpeggiator octaves */
    else if(k[4]!==was[4])p1oShow(d,p1oMask(String(PRP.RATES[k[4]][0]).replace(/^1\//,'').replace(/t$/,'')));/* rate: 4, 8, 16, 32 */
    else if(k[5]!==was[5])p1oShow(d,p1oMask(String(Math.min(99,k[5]))));/* gate % */
    else if(k[6]!==was[6])p1oShow(d,p1oMask(String(Math.min(99,k[6]))));
    else if(k[8]!==was[8])p1oShow(d,p1oMask(k[8]==='arp'?'A':k[8]==='both'?'AS':'S'))/* PST 4: mode A, AS, S */
    else if(k[7]!==was[7])p1oShow(d,p1oMask(String(Math.min(99,Math.round(k[7]/(k[7]>=100?100:1))))))/* strum: ms under 100, else tenths of a second */}/* swing % */catch(e){console.error('Fortuan 4:2:1 Push 1 flash',e)}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;pf.msg=function(d,a){const r=_m.apply(this,arguments);if(a&&(a[0]&0xf0)===0xB0&&d&&d.p1)p1oCheck(d);return r}}
{const _p=p1pPush;p1pPush=function(){const r=_p.apply(this,arguments);p1oCheck();return r}}
PRP.lis.add(()=>{try{p1oCheck()}catch(e){}});
setTimeout(()=>{try{p1oCheck()}catch(e){}},0);
/* task PPV 12 (Ilja, 11 Dec 16:53): Scales is a setting that stays on (d.p1.scOn) apart from its view (d.p1.scales, the page). Scales from
   another view opens the view (and turns Scales on); Scales in its view turns it off. Note, Repeat or another mode leaves the view and
   Scales stays on, its button keeps pulsing. It never turns itself off. */
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){const st=d&&d.p1;if(!st||ML.on||!a||(a[0]&0xf0)!==0xB0||a[1]!==P1.CC.scales||!(a[2]>0))return _m.apply(this,arguments);
    const r=_m.apply(this,arguments);st.scOn=!!st.scales;try{P1M.sent={};p1Btns(d)}catch(e){}return r}}
{const _l=p1wScLight;p1wScLight=function(d){const st=d&&d.p1;if(st&&st.scOn&&!st.scales){st.scales=true;try{return _l.apply(this,arguments)}finally{st.scales=false}}return _l.apply(this,arguments)}}/* the pulse timer is P1W's own */
p1wScTick=function(){const S0=P1W.sc,d=S0.d;if(!d||!d.p1||!(d.p1.scales||d.p1.scOn)||ctlOff(d)||P1M.use()||CTL.devs.get(d.id)!==d){clearInterval(S0.iv);S0.iv=0;return}
  const per=P1M.WSEC[4],ph=(1-Math.cos(2*Math.PI*(performance.now()/1000)/per))/2,L=[0,1,127],v=L[Math.min(2,Math.floor(ph*3))];
  if(S0.sent!==v){S0.sent=v;p1Raw(d,[0xB0,P1.CC.scales,v])}};
{const _on=P1M.on;if(typeof _on==='function')P1M.on=function(d,c,a){if(a==='m_scales')return!!(d&&d.p1&&(d.p1.scales||d.p1.scOn));return _on.apply(this,arguments)}}
/* ===== task PCH (Ilja, 11 Dec 17:37): chords inside Scales. On the Push's Scales page the 9th knob (top right, over the scene buttons) is
   the Chords switch: turn right through Triad, 7th, 9th ... , all the way left = Off. Shift + that knob = inversion. Every pad then plays the
   chord of its own note in the scale (diatonic, like the keyboard piano's chords, KBS_CH), the pad's note always the one you hit: an
   inversion or voicing moves the other notes around it. Each chord note is its own live note (keys p1:<m>#i) so it records and shows on
   the piano roll. Chords rest while Repeat (the arpeggiator) plays the held pads. Changing a chord setting flashes it on the pads (P1O). */
const PCH_T=[['','Off'],['triad','Triad'],['seventh','7th'],['ninth','9th'],['sixth','6th'],['add9','Add 9'],['sus2','Sus 2'],['sus4','Sus 4'],['power','Power'],['octave','Octave']],
  PCH_INV=[[0,'Root'],[1,'1st'],[2,'2nd'],[3,'3rd'],['a','Auto','Auto voice leading: each chord takes the inversion closest to the one before']],PCH={last:null};
const pchInvNm=v=>v==='a'?'Auto':(PCH_INV.find(x=>x[0]===(v|0))||PCH_INV[0])[1];
function pchCfg(){const c=UI.p1ch=Object.assign({ch:'',inv:0,vo:'close'},UI.p1ch||{});return c}
const pchOn=()=>!!pchCfg().ch&&!PRP.on;
const pchNm=()=>(PCH_T.find(x=>x[0]===pchCfg().ch)||PCH_T[0])[1];
/* the chord a pad plays (Push pad numbers: MIDI + 24), the pad's own note first */
function pchChord(m,iv,ty){const c=pchCfg(),C=KBS_CH.find(x=>x[0]===(ty||c.ch));if(!C)return[m];const sc=SCALES[PR.scale]||[0,1,2,3,4,5,6,7,8,9,10,11],root=PR.root|0,inS=q=>sc.includes(((q-root)%12+12)%12);
  let a;if(C[2]&&inS(m)){const A=[];for(let q=m-24;q<=m+48;q++)if(inS(q))A.push(q);const i=A.indexOf(m);a=C[2].map(k=>A[i+k]).filter(x=>x!=null)}else a=C[3].map(k=>m+k);
  a.sort((x,y)=>x-y);const n=a.length,inv=Math.min((iv!=null?iv:c.inv)|0,n-1);/* the top notes come down an octave: the pad's note stays */
  if(inv>0)for(let k=inv;k<n;k++)a[k]-=12;a.sort((x,y)=>x-y);
  const o=a.filter(x=>x!==m);if(c.vo==='drop2'&&a.length>=3){const hi=o.filter(x=>x>m).sort((x,y)=>y-x);if(hi[1]!=null)a[a.indexOf(hi[1])]-=12}
  else if(c.vo==='open'&&a.length>=3){const up=o.filter(x=>x>m).sort((x,y)=>x-y)[0];if(up!=null)a[a.indexOf(up)]+=12}else if(c.vo==='bass')a.push(m-12);
  return[m,...new Set(a.filter(x=>x!==m&&x>=24&&x<=151))]}
/* task PCH 2 (Ilja, 11 Dec 17:43): auto voice leading: of every inversion, the one whose notes sit closest to the chord played before */
function pchAuto(m,ty){const c=pchCfg();if(c.inv!=='a'){const ns=pchChord(m,null,ty);PCH.last=ns;return ns}
  const L=PCH.last;let best=pchChord(m,0,ty),bc=1e9;if(L&&L.length)for(let i=0;i<4;i++){const ns=pchChord(m,i,ty),cost=ns.reduce((t,x)=>t+Math.min(...L.map(y=>Math.abs(x-y))),0);if(cost<bc){bc=cost;best=ns}}PCH.last=best;return best}
function pchNote(key,m,v){if(LIVE.has(key))return;const ts=p1Track();if(!ts.length)return;const hs=ts.map(t=>({t,h:voiceOn(t,m-24,v)})),b=play.on&&!play.counting?curDisp():null;LIVE.set(key,{p:m-24,v,hs,b});try{p1pSoon()}catch(e){}}
{const _o=p1On;p1On=function(m,v){const r=_o.apply(this,arguments);try{if(pchOn()&&LIVE.has('p1:'+m)){const ns=pchAuto(m),sm=0/* PST 3: Strum belongs to Repeat; without Repeat chords sound together */,up=ns.map((n,i)=>[n,i]).sort((x,y)=>x[0]-y[0]);let j=0;
    /* task PST: with Strum, the chord's notes follow lowest first, strum ms apart (the pad's own note sounds at once) */
    for(const[n,i]of up){if(!i)continue;j++;const k='p1:'+m+'#'+i;if(sm)setTimeout(()=>{if(LIVE.has('p1:'+m))pchNote(k,n,v)},j*sm);else pchNote(k,n,v)}}}catch(e){console.error('Fortuan 4:2:1 Push chord',e)}return r}}
/* PST 3 (Ilja, 18:22-18:23): with Repeat on, Scales chords feed the arpeggiator: the pad's chord notes are held with it (keys p1:<m>#i), so
   holding one pad arpeggiates, or with Strum strums, its chord; letting go releases them. */
{const _o2=p1On;p1On=function(m,v){const r=_o2.apply(this,arguments);try{const k='p1:'+m;if(PRP.on&&pchCfg().ch&&PRP.held.has(k)){const ns=pchAuto(m),ts=p1Track();for(let i=1;i<ns.length;i++)prpHold(k+'#'+i,ns[i]-24,v,ts,false)}}catch(e){console.error('Fortuan 4:2:1 Push chord arp',e)}return r}}
{const _r=prpRel;prpRel=function(key){const r=_r.apply(this,arguments);try{if(typeof key==='string'&&key.startsWith('p1:')&&key.indexOf('#')<0)for(let i=1;i<8;i++){const k=key+'#'+i;if(PRP.held.has(k)||PRP.down.has(k))_r(k)}}catch(e){}return r}}
{const _f=noteOff;noteOff=function(key){const r=_f.apply(this,arguments);if(typeof key==='string'&&key.charCodeAt(0)===112&&key.startsWith('p1:')&&key.indexOf('#')<0)for(let i=1;i<8;i++){const k=key+'#'+i;if(LIVE.has(k))_f(k)}return r}}
/* the flash: the chord on C..B as a little piano (like a scale change), the pad's note in the second colour; Off = a dash, inversion = its number */
function pchKeys(){const ns=pchChord(72+(PR.root|0)),R=new Set(),M=new Set(),W=[0,2,4,5,7,9,11],K=[[1,1],[3,2],[6,4],[8,5],[10,6]],pc=new Set(ns.map(n=>n%12)),r=(PR.root|0)%12;
  const put=(p,x,ys)=>{const set=p===r?R:pc.has(p)?M:null;if(set)for(const y of ys)set.add(x+','+y)};W.forEach((p,x)=>put(p,x,[2,3]));K.forEach(([p,x])=>put(p,x,[4,5]));return[M,R]}
function pchFlash(d,k){d=d||p1pDev();if(!d||!d.p1)return;const c=pchCfg();try{if(k==='inv')p1oShow(d,p1oMask(c.inv==='a'?'A':String(c.inv|0)));else if(!c.ch)p1oShow(d,p1oMask('-'));else{const[M,R]=pchKeys();p1oShow(d,M,R)}}catch(e){}}
function pchSet(d,k,v){const c=pchCfg();if(c[k]===v)return;c[k]=v;saveUIq();P1P.sig.cv='';pchFlash(d,k);p1pPush()}
function pchEnc(d,raw){const st=d.p1,dl=raw<64?raw:raw-128;st.pchA=(st.pchA||0)+dl;if(Math.abs(st.pchA)<3)return;const dir=Math.sign(st.pchA);st.pchA=0;const c=pchCfg();
  if(p1b(d).shift){if(c.ch){const j=PCH_INV.findIndex(x=>x[0]===(c.inv==='a'?'a':c.inv|0));pchSet(d,'inv',PCH_INV[Math.max(0,Math.min(PCH_INV.length-1,j+dir))][0])}}else{const j=Math.max(0,PCH_T.findIndex(x=>x[0]===c.ch));pchSet(d,'ch',PCH_T[Math.max(0,Math.min(PCH_T.length-1,j+dir))][0])}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;pf.msg=function(d,a){const st=d&&d.p1;
  if(st&&st.scales&&!ML.on&&a&&(a[0]&0xf0)===0xB0&&a[1]===P1B.MASTER&&!ctlOff(d)&&!(typeof p1fMapped==='function'&&p1fMapped(d,'cc',a[0]&15,a[1],true))){pchEnc(d,a[2]);return}
  return _m.apply(this,arguments)}}
/* touching it on the Scales page names it (it showed the device's 9th knob, like a drum's Crash) */
{const _k=p1vKnob;p1vKnob=function(d){if(d&&d.p1&&d.p1.scales){const c=pchCfg();return{name:'Chords',val:c.ch?pchNm():'Off',n:null}}return _k.apply(this,arguments)}}
/* the Scales page: the 9th knob's place on the right of lines 3 and 4 says what it does */
{const _d=p1Disp;p1Disp=function(d){const st=d&&d.p1;if(st)st.pchL=1;try{return _d.apply(this,arguments)}finally{if(st)st.pchL=0}}}
/* PCH 3 (Ilja, 11 Dec 17:48): the chord words in capitals on the right of the bottom lines, with a line running right and up the display's
   edge to an arrow under the 9th knob; touching the knob no longer adds its own CHORDS read-out (it said it twice) */
{const _l=p1Line;p1Line=function(d,i,txt){const st=d&&d.p1;if(st&&st.pchL&&st.scales){const c=pchCfg(),row=x=>String(x||'').padEnd(68).slice(0,68);
  if(i<2)txt=row(txt).slice(0,67)+(i===0?'^':'|');
  /* PCH 5 (Ilja, 17:58): the chord setting on the bottom row, the row above empty while off and the inversion there once on; capitals only
     while the 9th knob is touched */
  else{let tc=false;try{tc=!!(d.p1g&&p1gAct(d)==='master')}catch(e){}const U=x=>tc?x.toUpperCase():x;
   /* PCH 6 (Ilja, 18:03): holding Shift swaps the knob to the inversion: the bottom row then names it in capitals, the row above says how */
   /* PCH 7 (Ilja, 18:06): touching the knob = the chord text in capitals; Shift + touching = the inversion text too, and the panel's
      screen shows the chord in that inversion while it is stepped */
   let sh=false;try{sh=!!(c.ch&&p1b(d).shift)}catch(e){}const iv=tc&&sh;if(st.pchV!==iv){st.pchV=iv;try{p1pSoon()}catch(e){}}
   /* PCH 8 (Ilja, 18:12): rows never move; only the label word goes into capitals: CHORDS while the knob is touched, INVERSION (and not
      CHORDS) while Shift is held with it; the values (Triad, Root) stay normal case */
   if(i===2)txt=''.padEnd(51)+(!c.ch?'':(iv?'INVERSION':'Inversion')+': '+pchInvNm(c.inv)).padEnd(16).slice(0,16)+'|';
   else txt=row(p1Cell(['Turn to change','','Scales: back',''])).slice(0,51)+((tc&&!iv?'CHORDS':'Chords')+': '+pchNm()+' ').padEnd(15,'-').slice(0,15)+'-+'}}return _l.call(this,d,i,txt)}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;pf.msg=function(d,a){const r=_m.apply(this,arguments);try{if(d&&d.p1&&d.p1.scales&&a&&(a[0]&0xf0)===0xB0&&a[1]===P1.CC.shift&&pchCfg().ch)p1Disp(d)}catch(e){}return r}}
{const _g=p1gTxt;p1gTxt=function(d,k,i,txt){if(k==='master'&&d&&d.p1&&d.p1.scales)return String(txt||'').padEnd(68).slice(0,68);return _g.apply(this,arguments)}}
/* ===== task PST 4 (Ilja, 11 Dec 18:40): Repeat has three modes on its 9th knob (top right, like Chords on the Scales page): Arp, Arp + Strum,
   Strum. Strum = hold a pad and its chord (the Scales chord, else a triad of the scale) strums once, lowest note first (Down style: highest
   first), Strum ms apart; letting go cuts it. Strum goes up to 250 ms (PST 5, Ilja 18:49; was 1000); off shows "Off" (PST 6). Turning the Strum knob
   while it is off switches it back on in its last mode (Arp + Strum by default); the panel's Strum slider with Repeat off starts Repeat
   in Strum mode. UI.p1arp.smode: 'arp'|'both'|'strum' ('' = older settings), slast = the last strum mode. ===== */
const PST={sh:new Map()},PST_MN={arp:'Arp',both:'Arp+Strum',strum:'Strum'};
function pstMode(o){o=o||prpS();return o.smode||(+o.strum>0?'both':'arp')}
const pstMn=o=>PST_MN[pstMode(o)],pstMs=o=>Math.round(+o.strum||0)||100;
function pstLbl(o){return pstMode(o)==='arp'?'Off':pstMs(o)+' ms'}/* PST 6 (Ilja 18:53): off just says Off */
function pstSetMode(d,v){const o=prpS();if(pstMode(o)===v)return;const _q=PST.q;PST.q=1;try{prpSet('smode',v);if(v!=='arp'){prpSet('slast',v);if(!(+o.strum>0))prpSet('strum',100)}}finally{PST.q=_q}
  d=d||PRP.d||p1pDev();if(d&&!PRP.on&&v!=='arp')prpOnOff(d,true);if(v!=='both')for(const k of[...PRP.held.keys()])if(v==='strum')PRP.held.delete(k);try{p1oCheck(d)}catch(e){}p1pPush()}
/* a change of Strum time: from Off it comes back on in its last mode; with Repeat off it starts Repeat in Strum mode */
{const _s=prpSet;prpSet=function(k,v){const o=prpS(),r=_s.apply(this,arguments);try{if(k==='strum'&&!PST.q&&pstMode(o)==='arp'){const d=PRP.d||p1pDev();if(!PRP.on&&d){PST.q=1;try{_s('smode','strum')}finally{PST.q=0}prpOnOff(d,true)}else _s('smode',o.slast||'both')}else if(k==='strum'&&!PST.q&&!(+v>0)&&pstMode(o)!=='arp')_s('smode','arp')/* PST 6: Strum to 0 = off */}catch(e){}return r}}
/* the Strum knob: finer steps low down, up to a second */
function pstKnob(dl){const o=prpS();if(pstMode(o)==='arp'){if(dl>0)prpSet('strum',5);return}/* PST 6: the knob runs Off, 5 ... 250 ms */const v=+o.strum||0,st=v<100?5:10;if(dl<0&&v<=5){prpSet('strum',0);return}prpSet('strum',clamp(Math.round(v/st)*st+Math.sign(dl)*st,5,250))}
/* Strum mode: the pad's chord, once, as it is held */
function pstPlay(d,m,v){const c=pchCfg(),ns=pchAuto(m,c.ch||'triad'),o=prpS(),ms=pstMs(o),ord=ns.map((n,i)=>[n,i]).sort((x,y)=>o.style==='down'?y[0]-x[0]:x[0]-y[0]),k0='p1:'+m;
  PST.sh.set(k0,ns.map(n=>n));P1P.hk=null;
  ord.forEach(([n,i],j)=>{const go=()=>{if(j&&!PST.sh.has(k0))return;pchNote(i?k0+'#'+i:k0,n,v);try{if(d)p1pFlashSet(d,[n-24],Math.max(40,Math.min(ms*.9,400)))}catch(e){}};if(j)setTimeout(go,j*ms);else go()});try{p1Pads(d)}catch(e){}}
{const _o=p1On;p1On=function(m,v){try{const d=PRP.d;if(PRP.on&&d&&d.p1&&!ctlOff(d)&&pstMode()==='strum'){pstPlay(d,m,v);return}}catch(e){console.error('Fortuan 4:2:1 Push strum',e)}return _o.apply(this,arguments)}}
{const _f=noteOff;noteOff=function(key){const r=_f.apply(this,arguments);try{if(typeof key==='string'&&PST.sh.has(key)){PST.sh.delete(key);P1P.hk=null;for(let i=1;i<8;i++){const k=key+'#'+i;if(LIVE.has(k))_f(k)}if(PRP.d)p1Pads(PRP.d)}}catch(e){}return r}}
/* strum-held pads count as lit pads for the flashes (p1pArpM / p1pHeldPos read PRP.held; strum notes are added here) */
{const _a=p1pArpM;p1pArpM=function(d){const r=_a.apply(this,arguments);if(r)return r;if(PST.sh.size&&PRP.on&&d&&PRP.d===d){const M=new Set();for(const k of PST.sh.keys())M.add(+k.slice(3));return M}return null}}
{const _h=p1pHeldPos;p1pHeldPos=function(){if(!PST.sh.size)return _h.apply(this,arguments);const o=p1S(),key='S'+[...PST.sh.keys()].join('|')+'/'+o.oct+o.lay+o.rows+(PR.root|0)+PR.scale;if(P1P.hk===key&&P1P.hpos)return P1P.hpos;
  const G=[];for(let y=0;y<8;y++)for(let x=0;x<8;x++)G.push([x,y,p1Pad(x,y,o).m]);const hp=[],gp=new Set();
  for(const[k,ns]of PST.sh){const m=+k.slice(3),q=P1P.pp.get(m),h=q||(G.find(z=>z[2]===m)||[]).slice(0,2);if(h.length){hp.push(h);gp.add(h[0]+','+h[1])}for(const n of ns.slice(1)){const b=p1pNear(G,n,[h]);if(b)gp.add(b)}}
  P1P.hk=key;return P1P.hpos={G,hp,gp}}}
/* the 9th knob on the Repeat page = the mode; the Push screen: bottom right "Mode: ..." with a line up to the knob, MODE in capitals while it
   is touched; the Strum column shows "Off" when off (PST 6) */
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;pf.msg=function(d,a){const st=d&&d.p1;
  if(st&&!st.scales&&!ML.on&&a&&(a[0]&0xf0)===0xB0&&a[1]===P1B.MASTER&&prpShown(d)&&!ctlOff(d)&&!(typeof p1fMapped==='function'&&p1fMapped(d,'cc',a[0]&15,a[1],true))){
    const dl=a[2]<64?a[2]:a[2]-128;st.pstA=(st.pstA||0)+dl;if(Math.abs(st.pstA)>=3){const dir=Math.sign(st.pstA);st.pstA=0;const L=['arp','both','strum'],j=L.indexOf(pstMode());pstSetMode(d,L[clamp(j+dir,0,2)])}return}
  if(st&&!st.scales&&!ML.on&&a&&(a[0]&0xf0)===0xB0&&a[1]===78&&prpShown(d)&&!ctlOff(d)){const dl=a[2]<64?a[2]:a[2]-128;if(dl){st.pstK=(st.pstK||0)+dl;if(Math.abs(st.pstK)>=2){const s2=Math.sign(st.pstK);st.pstK=0;pstKnob(s2)}}return}
  return _m.apply(this,arguments)}}
{const _l=p1Line;p1Line=function(d,i,txt){const st=d&&d.p1;try{if(st&&!st.scales&&PRP.on&&PRP.d===d&&prpShown(d)){const row=x=>String(x||'').padEnd(68).slice(0,68);let tc=false;try{tc=!!(d.p1g&&p1gAct(d)==='master')}catch(e){}
  if(i<3)txt=row(txt).slice(0,67)+(i===0?'^':'|');else txt=row(txt).slice(0,51)+((tc?'MODE':'Mode')+': '+pstMn()+' ').padEnd(15,'-').slice(0,15)+'-+'}}catch(e){}return _l.call(this,d,i,txt)}}
{const _g=p1gTxt;p1gTxt=function(d,k,i,txt){if(k==='master'&&d&&d.p1&&!d.p1.scales&&prpShown(d))return String(txt||'').padEnd(68).slice(0,68);return _g.apply(this,arguments)}}
{const _k=p1vKnob;p1vKnob=function(d){if(d&&d.p1&&!d.p1.scales&&prpShown(d))return{name:'Mode',val:pstMn(),n:null};return _k.apply(this,arguments)}}
/* ===== PPV 15 (Ilja, 11 Dec 18:57): with the pad brightness on Low or Medium the flashes vanished on every green pad but the pressed one:
   the dimming (p1gPadC) turns the flash green 21 into the same shade as the lit green 23, and only pressed pads escape it (task PHB's full
   shade). Now a flashing arpeggio/strum pad gets the full shade too, so the arpeggio or strum walks visibly through all the green pads.
   And a pad's full-shade state is part of what was sent: when it changes (two pads pressed and let go together) the pad is sent again,
   so no pad stays stuck brighter than it should. ===== */
{const _h=phbHot;phbHot=function(d,n){if(_h.apply(this,arguments))return true;try{if(P1P.fl.size&&d&&d.p1&&p1pArpM(d))/* PPV 16: in Scales too */{const i=n-36;return P1P.fl.has((i%8)+','+(i>>3))}}catch(e){}return false}}
/* every pad let go (or the arpeggiator stopped): strum notes still waiting from that hold are dropped (PST.gen, read in prpStep) */
{const _r=prpRel;prpRel=function(){const r=_r.apply(this,arguments);try{if(!PRP.held.size)PST.gen=(PST.gen|0)+1}catch(e){}return r}}
{const _s=prpStop;prpStop=function(){try{PST.gen=(PST.gen|0)+1}catch(e){}return _s.apply(this,arguments)}}
{const _p=p1Pads;p1Pads=function(d){try{const st=d&&d.p1;if(st&&st.led){const lo=p1gLv('pad')<2,H=st.phbH||(st.phbH=new Map());for(let n=36;n<100;n++){let h=false;if(lo)try{h=!!phbHot(d,n)}catch(e){}if((H.get(n)||false)!==h){H.set(n,h);st.led.delete(n)}}}}catch(e){}return _p.apply(this,arguments)}}
/* ===== PPV 17 (Ilja, 12 Dec 01:54): on the Push pads, the waves, octave numbers, Scales/Repeat cues (task P1W, P1O) and the green
   played pads (with the chord pads the arpeggiator lights) always get the full shade, whatever the pad brightness, so they stand out ===== */
{const _h=phbHot;phbHot=function(d,n){if(P1W.own&&P1W.d===d&&P1W.sh.has(n))return true;if(_h.apply(this,arguments))return true;
  try{const st=d&&d.p1;if(st&&!st.ses&&!st.br&&!st.pmxA&&p1pArpM(d)&&PRP.held.size){const i=n-36;return p1pHeldPos().gp.has((i%8)+','+(i>>3))}}catch(e){}return false}}
setTimeout(()=>{try{p1pBtn()}catch(e){}},0);
