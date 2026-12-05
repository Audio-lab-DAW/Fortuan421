"""Task XT-EX10: script instruments. Re-runnable: asserted anchors, skips what is already applied.
  python3 tools/edits/taskXT_EX10.py [index.html]"""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '../../index.html')
s = open(P, encoding='utf-8').read()
BLOCK = open(os.path.join(HERE, 'taskXT_EX10_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
MARK = 'SCRIPT INSTRUMENTS (v0.'
def rep(old, new, cnt=1):
    global s
    n = s.count(old)
    assert n == cnt, ('anchor count', n, old[:70])
    s = s.replace(old, new)
if MARK in s:
    # block already there: replace it in place
    a = s.index('/* ===================== ' + MARK)
    b = s.index('/* ===================== ', a + 10)
    s = s[:a] + BLOCK + s[b:]
    print('block replaced'); open(P, 'w', encoding='utf-8').write(s); sys.exit(0)
# 1. constants
rep("const XT_SC={MEM:131072,MAXOPS:2000,MAXPRE:25,MAXSRC:20000,RES:[],comp:new Map(),pre:new Map(),n:0};",
    "const XT_SC={MEM:131072,MEMI:16384,MAXOPS:2000,MAXPRE:25,MAXSRC:20000,RES:[],comp:new Map(),pre:new Map(),n:0};\n/* task XT-EX10: what an instrument script is given: [name in the kernel, only after the note started] */\nconst XT_SIV=Object.assign(Object.create(null),{freq:['fq',0],pitch:['pt',0],vel:['vl',0],gate:['gt',1],age:['ag',1],rel:['rl',1]});")
# 2. header lines kind / voices / tail
rep("if(/^(init|block|sample)\\s*:$/.test(raw))break;let m;\n  if((m=/^name\\s+(.+)$/.exec(raw)))res.name=m[1].slice(0,40);",
    "if(/^(init|block|sample|note)\\s*:$/.test(raw))break;let m;\n  if((m=/^kind\\s+(\\S+)$/i.exec(raw))){const k=m[1].toLowerCase();if(k==='instrument')res.inst=true;else if(k!=='effect')fail(i+1,'\"kind\" is effect or instrument')}\n  else if((m=/^voices\\s+(\\d+)$/.exec(raw))){res.voices=clamp(+m[1],1,16);if(+m[1]<1||+m[1]>16)fail(i+1,'voices goes from 1 to 16')}\n  else if((m=/^tail\\s+(\\d*\\.?\\d+)$/.exec(raw))){res.tail=clamp(+m[1],.01,8);if(+m[1]<.01||+m[1]>8)fail(i+1,'tail goes from 0.01 to 8 seconds')}\n  else if((m=/^name\\s+(.+)$/.exec(raw)))res.name=m[1].slice(0,40);")
# 3. sections
rep("const secs={init:'',block:'',sample:''},start={};let cur=null;\n for(;i<lines.length;i++){const m=/^\\s*(init|block|sample)\\s*:\\s*(\\/\\/.*)?$/.exec(lines[i]);",
    "if(res.inst){res.voices=res.voices||8;res.tail=res.tail==null?.3:res.tail;if(res.params.some(p=>XT_SIV[p.id]))fail(1,'a knob in an instrument cannot be called '+res.params.find(p=>XT_SIV[p.id]).id+' (freq, pitch, vel, gate, age and rel are given to the script)')}\n else if(res.voices!=null||res.tail!=null)fail(1,'\"voices\" and \"tail\" are only for \"kind instrument\"');\n const secs={init:'',block:'',sample:'',note:''},start={};let cur=null;\n for(;i<lines.length;i++){const m=/^\\s*(init|block|sample|note)\\s*:\\s*(\\/\\/.*)?$/.exec(lines[i]);")
rep(" if(!start.sample)errs.push('The script needs a \"sample:\" section.');",
    " if(!start.sample)errs.push('The script needs a \"sample:\" section.');\n if(res.inst&&start.init)fail(start.init-1,'an instrument starts its variables in \"note:\" (when a key goes down), not in \"init:\"');\n if(!res.inst&&start.note)fail(start.note-1,'\"note:\" is for instruments: add the line \"kind instrument\" at the top');")
# 4. ids
rep("case'id':{const n=a.n;if(n in pidx)return`p[${pidx[n]}]`;if(n==='sr')return'sr';",
    "case'id':{const n=a.n;if(n in pidx)return`p[${pidx[n]}]`;if(res.inst&&XT_SIV[n]){if(XT_SIV[n][1]&&sec==='note')throw{line:a.line,msg:`${n} is not known yet in the note: section (the key only just went down)`};return XT_SIV[n][0]}if(n==='sr')return'sr';if(res.inst&&(n==='in0'||n==='in1'))throw{line:a.line,msg:`${n} does not exist in an instrument: it makes sound, it does not take sound in`};")
rep("else if(n in pidx)throw{line:k.line,msg:`\"${n}\" is a knob; a script reads knobs but cannot move them`};",
    "else if(n in pidx)throw{line:k.line,msg:`\"${n}\" is a knob; a script reads knobs but cannot move them`};else if(res.inst&&XT_SIV[n])throw{line:k.line,msg:`\"${n}\" is given to the script by the key that was played; it cannot be changed`};")
# 5. mem mask depends on the kind
rep("&${XT_SC.MEM-1}]", "&${(res.inst?XT_SC.MEMI:XT_SC.MEM)-1}]", 2)
# 6. sections generated
rep("for(const s of['init','block','sample']){try{const r=gen(s);",
    "for(const s of res.inst?['note','block','sample']:['init','block','sample']){try{const r=gen(s);")
# 7. kernel
rep(" const helpers=Object.keys(XT_SCFN)",
    " if(res.inst)res.noteOps=0;\n const helpers=Object.keys(XT_SCFN)")
rep(" res.ok=true;return res}\n/* the processor that hosts a compiled script",
    " if(res.inst){const NV=res.voices,POOL=NV+4,np=Math.max(1,res.params.length),nvv=Math.max(1,nv),mono=!/\\bout1\\s*=/.test(secs.sample);\n  res.kernel=`\"use strict\";${helpers}function makeKernel(sr){const NV=${NV},POOL=${POOL},p=new Float64Array(${np}),V=[],M=[];for(let k=0;k<POOL;k++){V.push(new Float64Array(${nvv}));M.push(new Float32Array(${XT_SC.MEMI}))}return{NV,POOL,p,V,M,tail:${res.tail},note(k,fq,pt,vl){const v=V[k],m=M[k];v.fill(0);m.fill(0);${js.note}},block(k,fq,pt,vl,gt,ag,rl){const v=V[k],m=M[k];${js.block}},run(k,fq,pt,vl,gt,ag,rl,O0,O1,i0,i1,tl){const v=V[k],m=M[k];let nan=0;const dt=1/sr;for(let i=i0;i<i1;i++){let out0=0,out1=0;${js.sample}${mono?'out1=out0;':''}if(out0-out0===0&&out1-out1===0){let g=1;if(gt===0){const r=tl-rl;g=r<=0?0:r<.01?r*100:1}O0[i]+=(out0>8?8:out0<-8?-8:out0)*g;O1[i]+=(out1>8?8:out1<-8?-8:out1)*g}else nan++;ag+=dt;if(gt===0)rl+=dt}return nan}}}`}\n res.ok=true;return res}\n/* the processor that hosts a compiled script")
# the effect kernel must stay as it was: wrap its creation in a condition
rep(" res.kernel=`\"use strict\";${helpers}function makeKernel(sr){const v=new Float64Array(${Math.max(1,nv)}),m=new Float32Array(${XT_SC.MEM})",
    " if(!res.inst)res.kernel=`\"use strict\";${helpers}function makeKernel(sr){const v=new Float64Array(${Math.max(1,nv)}),m=new Float32Array(${XT_SC.MEM})")
# 8. module, bench, part, wrap
rep("function xtScModule(r,name){return r.kernel+';('+xtScHost.toString()+')('+JSON.stringify(name)+','+JSON.stringify(r.params.map(",
    "function xtScModule(r,name){if(r.inst)return r.kernel+';('+xtSiHost.toString()+')('+JSON.stringify(name)+')';return r.kernel+';('+xtScHost.toString()+')('+JSON.stringify(name)+','+JSON.stringify(r.params.map(")
rep("new Blob([r.kernel+';('+xtScBenchBody.toString()+')()']", "new Blob([r.kernel+';('+(r.inst?xtSiBenchBody:xtScBenchBody).toString()+')()']")
rep("if(o.kind&&o.kind!=='effect')W.push('Only \"effect\" devices work in this version; instruments come later.');",
    "if(o.kind&&o.kind!=='effect'&&!(o.kind==='instrument'&&typeof o.script==='string'))W.push('Only \"effect\" devices and script instruments work in this version.');")
rep("  d.script=String(o.script);d.blocks=[];d.wires=[];",
    "  if(r.ok&&r.inst){d.kind='instrument';d.voices=r.voices;d.tail=r.tail;if(o.kind==='effect')E.push('The file says \"effect\" but the script says \"kind instrument\".')}else if(r.ok&&o.kind==='instrument')E.push('The file says \"instrument\": the script needs the line \"kind instrument\" at the top.');\n  d.script=String(o.script);d.blocks=[];d.wires=[];")
rep("kind:'effect',script:text})}", "kind:r.inst?'instrument':'effect',script:text})}")
rep("R.info.push('\"'+r.name+'\": '+r.params.length+' knob'", "R.info.push('\"'+r.name+'\"'+(r.inst?' (instrument, '+r.voices+' voices)':'')+': '+r.params.length+' knob'")
# 9. pvAny parity
rep("||(typeof crkOK==='function'&&crkOK(I));", "||(typeof crkOK==='function'&&crkOK(I))||(typeof xsiOK==='function'&&xsiOK(I));")
# 10. the block, before the library is loaded
rep("xtuLoad();for(const e of XTU.lib){try{", BLOCK + "xtuLoad();for(const e of XTU.lib){try{")
# 11. boot after crkInit
rep("crkInit();/* Fractal, the pulse-pattern synth and effect (defined before askChoice) */\n", "crkInit();/* Fractal, the pulse-pattern synth and effect (defined before askChoice) */\nxtSiInit();/* task XT-EX10: script instruments (defined before askChoice) */\n")
open(P, 'w', encoding='utf-8').write(s)
print('applied')
