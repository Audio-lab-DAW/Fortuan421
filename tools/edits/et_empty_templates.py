#!/usr/bin/env python3
"""Task ET (10 Dec 2026): the genre starters, Beat starter and Audio tracks are gone; a few EMPTY templates
(tracks, names, colours, groups, return tracks, master chain, markers, tempo; no clips, no notes) take their place
on the start screen and in the New project window. Anchored, re-runnable on a fresh checkout.
   python3 tools/edits/et_empty_templates.py [repo root]"""
import os, re, sys
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()

def rep(a, b, n=1):
    global s
    assert s.count(a) == n, ('anchor', a[:80], s.count(a))
    s = s.replace(a, b)

if 'const ETPL=' in s:
    print('already applied'); sys.exit(0)

# 1. the genre starter block (task FT-F34) goes, with its command
i = s.index('/* v0.639 (task FT-F34, lane I2): genre starter projects.')
j = s.index('FT_HOOKS.genres={list:', i); j = s.index('\n', j) + 1
s = s[:i] + s[j:]
i = s.index(" {id:'file.genreStarter',"); j = s.index('\n', i) + 1
s = s[:i] + s[j:]

# 2. the templates themselves (lane Q, start screen data), before wsMakeS
BLOCK = r"""/* task ET (10 Dec 2026, Ilja): empty project templates instead of the genre starters and the Beat starter. Each one is only
   a layout: named and coloured tracks, groups (buses) with their tracks routed in, return tracks with a reverb or delay and the
   sends already set, a master chain where it helps, song-form markers, tempo and metronome. No clips, no notes, no sound files.
   Colours follow one family code in every template: drums red, bass orange, guitars yellow, keys and music green, vocals blue,
   effects and ear candy pink, returns light. Spec: [kind,name,colour,extra]; kind a = audio, i:<preset> = instrument, G = group
   (extra = its tracks), extra.s = sends {return index: level}, extra.fx = effects on the track. */
const ETPL={ORD:['beat','band','song','voice','mix'],
 R:{rev:['Reverb','reverb',{decay:2.2,mix:100}],plate:['Short reverb','reverb',{decay:.9,predelay:10,mix:100}],hall:['Long reverb','reverb',{decay:3.2,predelay:30,mix:100}],dly:['Delay','delay',{sync:'1/8',feedback:35,mix:100,lowcut:250,highcut:6000}]},
 T:{
 beat:{n:'Beatmaking',d:'Drums, bass and music groups, vocal chops, FX, reverb and delay returns.',bpm:128,click:false,loop:true,ret:['rev','dly'],
  tr:[['G','Drums','#ff6b6b',[['i:drums','Drum kit','#ff6b6b'],['a','Drum loops','#ff6b6b'],['a','Percussion','#ff6b6b']]],
   ['i:sub','Bass','#ff9a3c'],
   ['G','Music','#3ecf8e',[['i:pad','Chords','#3ecf8e',{s:{0:.15}}],['i:saw','Lead','#3ecf8e',{s:{0:.15,1:.12}}],['i:pluck','Pluck','#3ecf8e',{s:{1:.12}}]]],
   ['a','Vocal chops','#4c8dff',{s:{0:.15}}],['a','FX and risers','#ff7ac8',{s:{0:.2}}]]},
 band:{n:'Band recording',d:'Drum mics, bass, guitars, keys and vocals in groups, metronome on.',bpm:120,click:true,loop:false,ret:['rev','dly'],
  tr:[['G','Drums','#ff6b6b',[['a','Kick','#ff6b6b'],['a','Snare','#ff6b6b'],['a','Toms','#ff6b6b'],['a','Overheads','#ff6b6b'],['a','Room','#ff6b6b']]],
   ['a','Bass','#ff9a3c'],
   ['G','Guitars','#f5c84c',[['a','Guitar 1','#f5c84c'],['a','Guitar 2','#f5c84c'],['a','Acoustic','#f5c84c']]],
   ['a','Keys','#3ecf8e'],
   ['G','Vocals','#4c8dff',[['a','Lead vocal','#4c8dff',{s:{0:.18,1:.1}}],['a','Backing vocal 1','#4c8dff',{s:{0:.22}}],['a','Backing vocal 2','#4c8dff',{s:{0:.22}}]]]]},
 song:{n:'Songwriter',d:'Vocal, guitar, piano, drums and bass with the song form marked out.',bpm:100,click:true,loop:false,ret:['rev'],
  form:[['Intro',4],['Verse 1',8],['Pre-chorus',4],['Chorus',8],['Verse 2',8],['Pre-chorus',4],['Chorus',8],['Bridge',8],['Chorus',8],['Outro',4]],
  tr:[['a','Lead vocal','#4c8dff',{s:{0:.18}}],['a','Harmony','#4c8dff',{s:{0:.22}}],['a','Guitar','#f5c84c'],['i:keys','Piano','#3ecf8e',{s:{0:.1}}],['i:drums','Drums','#ff6b6b'],['i:bass','Bass','#ff9a3c']]},
 voice:{n:'Podcast and voice',d:'Host and two guests with a voice chain, music and sound effects, a safe master.',bpm:120,click:false,loop:false,ret:[],master:['limit'],
  tr:[['G','Voices','#4c8dff',[['a','Host','#4c8dff',{fx:['vlc','vcomp']}],['a','Guest 1','#4cc9f0',{fx:['vlc','vcomp']}],['a','Guest 2','#4cc9f0',{fx:['vlc','vcomp']}]]],
   ['a','Music','#3ecf8e'],['a','Sound effects','#ff7ac8']]},
 mix:{n:'Mix session',d:'Drum, bass, music and vocal buses for stems, three returns, a master chain.',bpm:120,click:false,loop:false,ret:['plate','hall','dly'],master:['meq','mcomp','limit'],
  tr:[['G','Drum bus','#ff6b6b',[['a','Drums 1','#ff6b6b'],['a','Drums 2','#ff6b6b']],{fx:['bcomp']}],
   ['G','Bass bus','#ff9a3c',[['a','Bass','#ff9a3c']],{fx:['bcomp']}],
   ['G','Music bus','#3ecf8e',[['a','Music 1','#3ecf8e'],['a','Music 2','#3ecf8e'],['a','Music 3','#3ecf8e']],{fx:['bcomp']}],
   ['G','Vocal bus','#4c8dff',[['a','Lead vocal','#4c8dff',{s:{0:.15,2:.08}}],['a','Backing vocals','#4c8dff',{s:{1:.2}}]],{fx:['bcomp']}]]}},
 /* effect setups: vlc = voice low cut at 80 Hz, vcomp = 3:1 voice compressor, bcomp = bus glue compressor (off, ready to switch on),
    meq = flat master EQ, mcomp = gentle master compressor (off), limit = streaming-safe limiter (-1 dB ceiling) */
 FX:{vlc:['eq',p=>{const b=p.bands[0];b.on=true;b.f=80}],vcomp:['comp',p=>Object.assign(p,{threshold:-20,ratio:3,attack:8,release:150,makeup:3})],
  bcomp:['comp',(p,f)=>{Object.assign(p,{threshold:-12,ratio:2,attack:30,release:200,makeup:0});f.on=false}],meq:['eq',()=>{}],
  mcomp:['comp',(p,f)=>{Object.assign(p,{threshold:-10,ratio:1.5,attack:30,release:250,makeup:0});f.on=false}],
  limit:['limit',p=>Object.assign(p,{gain:0,ceil:-1,rel:150,look:3,out:0,style:'transparent',tp:true})]},
 SC:['#4cc9f0','#3ecf8e','#f5c84c','#ff9a3c','#b583ff','#ff7ac8']};
function etFx(k){const d=ETPL.FX[k];if(!d||!FXDEF[d[0]])return null;const f=mkFx(d[0]);try{d[1](f.p,f)}catch(e){}return f}
/* builds one template as a new song (S is left as it was) */
function etMake(k,o){const T=ETPL.T[k];if(!T)throw new Error('no such template: '+k);o=o||{};const keep=S;
  const NS={bpm:o.bpm||T.bpm,loop:T.loop,click:o.click!=null?!!o.click:T.click,master:0,tracks:[],sections:[],mfx:[]};S=NS;
  try{const rets=T.ret.map((r,i)=>{const[n,ty,set]=ETPL.R[r];const t={id:rid(),kind:'return',name:n,color:['#7fd0ff','#c39bff','#ffb36b','#9be38a'][i%4],vol:.8,pan:0,mute:false,solo:false,fx:[],clips:[]};
      if(FXDEF[ty]){const f=mkFx(ty);Object.assign(f.p,set);t.fx.push(f)}return t});
    const add=(e,grp)=>{const[kd,name,col,a,b]=e,x=kd==='G'?(b||{}):(a||{});let t;
      if(kd==='G'){t={id:rid(),kind:'group',name,color:col,vol:.8,pan:0,mute:false,solo:false,fx:[],clips:[],fold:false}}
      else if(kd.startsWith('i:'))t=mkTrack('inst',kd.slice(2),name,col);else t=mkTrack('audio',null,name,col);
      if(grp)t.grp=grp.id;for(const fk of x.fx||[]){const f=etFx(fk);if(f)t.fx.push(f)}
      if(x.s){t.sends={};for(const ri in x.s)if(rets[ri])t.sends[rets[ri].id]=x.s[ri]}
      NS.tracks.push(t);if(kd==='G')for(const m of a||[])add(m,t)};
    for(const e of T.tr)add(e,null);NS.tracks.push(...rets);
    for(const fk of T.master||[]){const f=etFx(fk);if(f)NS.mfx.push(f)}
    let at=0;(T.form||[]).forEach(([name,bars],i)=>{NS.sections.push({id:rid(),name,start:at,len:bars*4,color:ETPL.SC[i%ETPL.SC.length]});at+=bars*4})}
  finally{S=keep}return NS}
function etTiles(){return ETPL.ORD.map(k=>{const T=ETPL.T[k];return`<button class="wsTile" data-a="new" data-k="et:${k}" title="${esc(T.n)}: ${esc(T.d)} Empty: no clips, ${T.bpm} BPM."><b>${esc(T.n)}</b><small>${esc(T.d)}</small></button>`}).join('')}
function etNpBtns(){return ETPL.ORD.map(k=>{const T=ETPL.T[k];return`<button data-t="et:${k}"><b>${esc(T.n)}</b><small>${esc(T.d)}</small></button>`}).join('')}
window.ET_HOOKS={list:()=>ETPL.ORD.map(k=>({id:k,name:ETPL.T[k].n,bpm:ETPL.T[k].bpm})),make:etMake};
"""
rep('function wsMakeS(kind){', BLOCK + 'function wsMakeS(kind){')

# 3. start screen: the template tiles replace Beat starter and Audio tracks
i = s.index('  <div class="wsG wsRise"><button class="wsTile" data-a="new" data-k="beat"'); j = s.index('\n', i) + 1
s = s[:i] + '  <div class="wsT2 wsRise">Templates</div><div class="wsG wsRise etg" id="wsEt">${etTiles()}</div>\n' + s[j:]
rep(".wsG{display:grid;grid-template-columns:1fr 1fr;gap:6px}",
    ".wsG{display:grid;grid-template-columns:1fr 1fr;gap:6px}\n.ws .wsG.etg{grid-template-columns:repeat(3,minmax(0,1fr));flex-shrink:0}.ws .wsG.etg .wsTile{padding:6px 10px;gap:1px}.ws .wsG.etg .wsTile small{display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden}")
a = s.index("function wsMakeS(kind){"); b = s.index('\nfunction wsNewTab', a)
s = s[:a] + """function wsMakeS(kind){if(kind&&kind.startsWith('et:'))return etMake(kind.slice(3));const keep=S;let NS;try{NS={bpm:120,loop:true,click:false,master:0,tracks:[],sections:[]};S=NS;NS.tracks.push(mkTrack('audio',null,'Audio 1',PAL[0]));NS.tracks.push(mkTrack('inst','saw',null,PAL[1%PAL.length]))}finally{S=keep}return NS}""" + s[b:]
i = s.index("  if(a==='new'){const k=b.dataset.k;"); j = s.index('\n', i)
s = s[:i] + """  if(a==='new'){const k=b.dataset.k;if(k==='empty'&&wsIsBlank(curP())){wsClose();return}const NS=wsMakeS(k),T=k.startsWith('et:')&&ETPL.T[k.slice(3)];wsNewTab(T?T.n:'Untitled',NS)&&toast(T?'New project from the '+T.n+' template ('+NS.tracks.length+' tracks, empty).':'New empty project.');return}""" + s[j:]

# 4. New project window: Empty plus the templates
i = s.index('<div class="tplg" id="npTpl">'); j = s.index('</div>', i) + 6
s = s[:i] + '<div class="tplg" id="npTpl"><button data-t="empty" class="on"><b>Empty</b><small>Just the tracks you ask for below.</small></button></div>' + s[j:]
rep("let npT='empty';", "let npT='empty';\n{const b=document.getElementById('npTpl');if(b&&!b.querySelector('[data-t^=\"et:\"]'))b.insertAdjacentHTML('beforeend',etNpBtns())}")
rep('#np #npTpl [data-t="demo"],#np #npDemo', '#np #npDemo')
i = s.index("  if(npT==='demo'||npT==='beat'){demo();"); j = s.index('\n', i) + 1
s = s[:i] + "  if(npT.startsWith('et:')&&ETPL.T[npT.slice(3)])NS=etMake(npT.slice(3),{bpm,click:$('#npClick').checked});\n" + s[j:]
i = s.index("    if(npT==='audio')['Vocals','Guitar','Bass','Drums']"); j = s.index('\n', i) + 1
s = s[:i] + s[j:]
rep("    else{for(let i=0;i<clamp(+$('#npA').value||0,0,16);i++)", "    {for(let i=0;i<clamp(+$('#npA').value||0,0,16);i++)")
# a template sets its own tempo and metronome in the form when picked
rep("$('#npTpl').onclick=e=>{const b=e.target.closest('[data-t]');if(!b)return;npT=b.dataset.t;",
    "$('#npTpl').onclick=e=>{const b=e.target.closest('[data-t]');if(!b)return;npT=b.dataset.t;{const T=npT.startsWith('et:')&&ETPL.T[npT.slice(3)];if(T){$('#npBpm').value=T.bpm;$('#npClick').checked=T.click;const nm=$('#npName');if(/^Project \\d+$/.test(nm.value)||ETPL.ORD.some(q=>ETPL.T[q].n===nm.value))nm.value=T.n}}")
s = s.replace("sub:'Start from empty, a beat or a template'", "sub:'Start from empty or a template'")
open(P, 'w', encoding='utf-8').write(s)
print('ok')
