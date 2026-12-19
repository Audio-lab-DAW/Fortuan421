"""Task SBD: the Samples tab of the browser drawer (third mode next to Instruments and Effects; the old Sample browser's features moved in).
python3 tools/ui-tests/taskSBD.py [index.html]"""
# for: task SBD
import sys,os,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Lead','preset':'pluck','clips':[{'start':0,'len':8,'notes':[{'p':60,'s':0,'l':1,'v':.8}]}]},{'name':'Other','preset':'sub','clips':[]}]})
R=al.run;W=al.page.wait_for_timeout;M=al.page.mouse;K=al.page.keyboard;bad=[]
def ok(name,cond):
    print(('ok    ' if cond else 'FAIL  ')+name)
    if not cond:bad.append(name)
J=lambda c:json.loads(R("JSON.stringify("+c+")"))
def at(sel):
    return json.loads(R("(()=>{const r=document.querySelector(%s).getBoundingClientRect();return JSON.stringify([r.left+r.width/2,r.top+r.height/2])})()"%json.dumps(sel)))
row=lambda i:at('.sbdR[data-i="%d"]'%i)
# a small library of generated files: kicks, noise hits, loops with the tempo in the name
MK=r"""(async()=>{function wav(f,dur,kind){const sr=22050,n=Math.floor(sr*dur),b=new ArrayBuffer(44+n*2),v=new DataView(b),w=(o,s)=>{for(let i=0;i<s.length;i++)v.setUint8(o+i,s.charCodeAt(i))};
 w(0,'RIFF');v.setUint32(4,36+n*2,true);w(8,'WAVEfmt ');v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);v.setUint32(24,sr,true);v.setUint32(28,sr*2,true);v.setUint16(32,2,true);v.setUint16(34,16,true);w(36,'data');v.setUint32(40,n*2,true);
 for(let i=0;i<n;i++){const t=i/sr,s=kind==='n'?(Math.random()*2-1)*Math.exp(-t*18):kind==='l'?Math.sin(2*Math.PI*f*t)*Math.exp(-((t*2)%1)*6):Math.sin(2*Math.PI*f*t)*Math.exp(-t*4);v.setInt16(44+i*2,s*26000,true)}return b}
 const F=[],add=(n,f,d,k)=>F.push(new File([wav(f,d,k)],n,{type:'audio/wav'}));
 for(let i=1;i<=14;i++)add('Kick '+String(i).padStart(2,'0')+'.wav',50+i*3,.35,'t');for(let i=1;i<=14;i++)add('Snare '+String(i).padStart(2,'0')+'.wav',200,.3,'n');
 for(let i=1;i<=10;i++)add('Drum loop '+(100+i*4)+'bpm '+i+'.wav',110,60/(100+i*4)*8,'l');
 await FT_HOOKS.sampleBrowser.addFiles(F);return FTSB.files.length})()"""
R("selT=S.tracks[0].id;renderFx();1");W(300)
R("FT_HOOKS.sampleBrowser.open();1");W(600)
g=J("{open:SBD.open,old:getComputedStyle(FTSB.el).display,b:SBD.el.getBoundingClientRect().bottom,f:$('#fx').getBoundingClientRect().top,none:!sbdQ('none').hidden}")
ok('the command opens the drawer in Samples mode, not the old window',g['open'] and g['old']=='none')
ok('the drawer ends at the top of the devices panel',abs(g['b']-g['f'])<2)
ok('no folders: the list asks for one',g['none'])
n=al.page.evaluate("async c=>await AudioLab.run(c)",MK);W(5000)
s=J("{n:FTSB.files.length,an:FTSB.files.filter(e=>e.a).length,rows:document.querySelectorAll('.sbdR').length,res:SBD.res.length}")
ok('files are listed and listened to while the drawer is open',n==38 and s['an']==38 and s['res']==38)
ok('only the rows in view exist',0<s['rows']<26)
M.click(*row(3));W(600);s=J("{sel:FTSB.sel&&FTSB.sel.n,src:!!FTP.src,det:!!sbdQ('det').querySelector('.sbdDw'),play:play.on}")
ok('a click chooses, plays and shows the sample',s['sel'] and s['src'] and s['det'] and not s['play'])
K.press('Space');W(300);ok('Space stops the preview, not the song',not R("!!FTP.src") and not R("play.on"))
K.press('ArrowDown');W(300);ok('the arrows walk the list',R("SBD.res.indexOf(FTSB.sel)")==4)
K.press('f');W(300);ok('F marks a favourite',R("ftsbMeta(FTSB.sel.k).f")==1 and R("document.querySelector('.sbdR.on .f').textContent")=='★')
M.click(*at('#sbd [data-kind="one-shot"]'));W(300);ok('One-shots chip',R("SBD.res.length>0&&SBD.res.every(e=>e.a.t==='one-shot')"));M.click(*at('#sbd [data-kind="one-shot"]'));W(200)
M.click(*at('#sbd [data-a=fit]'));W(300);ok('Fits this song keeps what fits (the listening engine, or the tempo alone without it)',R("SBD.res.length>0&&SBD.res.length<38&&SBD.res.every(e=>{const f=sbdFits(e);return f&&f.s>=.6})") and R("SBD.res.some(e=>e.a.b===120)") and not R("SBD.res.some(e=>e.a.b===140)"));M.click(*at('#sbd [data-a=fit]'));W(200)
al.page.fill('#sbd [data-s=q]','snare');W(300);ok('search',R("SBD.res.length")==14);al.page.fill('#sbd [data-s=q]','');W(200)
M.click(*row(2),button='right');W(400);m=R("[...ctxm.querySelectorAll('button')].map(b=>b.textContent.trim()+(b.disabled?' (off)':'')).join('|')")
ok('right-click menu: Find similar, Favourite, Colour, To a track, To Sampler','Find similar' in m and 'Favourite' in m and 'Colour' in m and 'To a track' in m and 'To Sampler' in m)
ok('Find similar is greyed out until the listening engine is there',R("!!FT_HOOKS.sampleBrowser.similar") or 'Find similar' in m and '(off)' in m.split('|')[0])
K.press('Escape');W(300)
# the listening engine's hooks (stand-ins when task SBX is not in the page)
R(r"""(()=>{const H=FT_HOOKS.sampleBrowser;let j=0;if(!H.similar)for(const e of FTSB.files){const a=e.a;j++;a.v=2;a.br=(j*37%100)/100;a.pu=.5;a.nz=.2;a.lo=.4;a.w=[j%2?'warm':'bright'];a.pk='0123456789abcdefghijklmnopqrstuvwxyz0123456789ab'}
 if(!H.similar)H.similar=(e,o)=>FTSB.files.filter(x=>x!==e&&(!o.kind||x.a.t===e.a.t)).map(x=>({e:x,s:1-Math.abs(x.a.br-e.a.br)})).sort((a,b)=>b.s-a.s);
 if(!H.words)H.words=()=>['warm','bright'];dispatchEvent(new Event('sbxchange'));return 1})()""");W(400)
ok('rows draw the small waveform from the peaks',R("document.querySelectorAll('.sbdR .sbdW:not(.none) path').length")>5 and R("document.querySelectorAll('#sbd canvas').length")==0)
M.click(*at('#sbd .sbdChips .sbdC.w'));W(300);ok('character word chip',R("SBD.res.length>0&&SBD.res.length<38&&SBD.res.every(e=>e.a.w.includes([...SBD.words][0]))"));M.click(*at('#sbd .sbdChips .sbdC.w'));W(200)
M.click(*row(1),button='right');W(400);R("[...ctxm.querySelectorAll('button')].find(b=>/Find similar/.test(b.textContent)).click();1");W(400)
s=J("{seed:SBD.seed&&SBD.seed.name,pill:!!document.querySelector('#sbd .sbdC.seed'),sorted:SBD.res.every((e,i,A)=>!i||SBD.sc.get(A[i-1].k)>=SBD.sc.get(e.k)),m:document.querySelectorAll('.sbdR .m').length}")
ok('Find similar: the pill and the list in order of likeness',s['seed'] and s['pill'] and s['sorted'] and s['m']>3)
M.click(*at('#sbd [data-a=unseed]'));W(300);ok('the cross on the pill brings the whole list back',R("SBD.res.length")==38 and not R("!!SBD.seed"))
# task BTS (17 Dec): the drawer no longer switches to devices; the Samples button on the top bar opens and closes it
ok('the drawer has no device switch (task BTS)',al.page.evaluate("()=>[...document.querySelectorAll('#sbd .sbdSeg button')].filter(b=>b.offsetWidth).length")==1)
R("openBrowser(null);1");W(500);ok('the device browser closes the Samples drawer',not R("SBD.open") and not R("$('#ib').hidden"));R("BTS_HOOKS.samples();1");W(500);ok('the Samples button brings it back, nothing added',R("SBD.open") and R("$('#ib').hidden") and R("S.tracks.length")==2)
ok('a dragged row is what the arrangement and the Sampler take',al.page.evaluate("""()=>AudioLab.run(`(()=>{const r=document.querySelector('.sbdR');r.dispatchEvent(new DragEvent('dragstart',{bubbles:true,dataTransfer:new DataTransfer()}));const k=FTSB.drag===SBD.res[+r.dataset.i];FTSB.drag=null;return k})()`)"""))
R("sbdQ('list').focus();1");K.press('Escape');W(500);s=J("{open:SBD.open,old:FTSB.el.hidden,vis:getComputedStyle(SBD.el).visibility,src:!!FTP.src}")
ok('Esc closes; nothing left running',not s['open'] and s['old'] and s['vis']=='hidden' and not s['src'])
R("UI.sbdX=false;ftsbOpen();1");W(300);ok('off switch: the old window opens',not R("SBD.open") and R("getComputedStyle(FTSB.el).display")!='none');R("ftsbClose();UI.sbdX=true;1")
ok('no page errors',not al.errors)
if al.errors:print(al.errors)
al.stop();print('task SBD:',len(bad),'failed');sys.exit(1 if bad else 0)
