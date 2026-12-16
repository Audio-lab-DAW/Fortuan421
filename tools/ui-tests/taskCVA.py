#!/usr/bin/env python3
# for: task CVA
"""Task CVA (Ilja 16 Dec 2026): everything added in the clip view stays in the clip view, nothing lands in the arrangement.
Real mouse where it matters: double-click and right-click on an empty dock row, the track header menu, file drop on the dock, the sample
browser (To a track and drag), paste, Delete, the transport Record button, Capture, the far-start sweep, a loop's Duplicate, and the
arrangement itself still adding song clips. python3 tools/ui-tests/taskCVA.py [index.html]"""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import taskODK as O
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if 'function cvaSweep(' not in SRC:
    print('task CVA is not in this index.html yet: nothing to test'); sys.exit(0)
O.SRC = SRC
ok, J = O.ok, O.J
SONG = {'bpm': 120, 'tracks': [
    {'name': 'Lead', 'kind': 'inst', 'preset': 'acid', 'clips': [{'name': 'Song lead', 'start': 0, 'len': 16, 'notes': [{'p': 60, 's': k, 'l': 1, 'v': 100} for k in range(8)]}]},
    {'name': 'Bass', 'kind': 'inst', 'preset': 'acid', 'clips': []},
    {'name': 'Audio 1', 'kind': 'audio', 'clips': []}]}
WAV = r"""(name)=>{const sr=8000,n=8000,b=new ArrayBuffer(44+n*2),v=new DataView(b),w=(o,s)=>{for(let i=0;i<s.length;i++)v.setUint8(o+i,s.charCodeAt(i))};
  w(0,'RIFF');v.setUint32(4,36+n*2,true);w(8,'WAVE');w(12,'fmt ');v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);v.setUint32(24,sr,true);v.setUint32(28,sr*2,true);v.setUint16(32,2,true);v.setUint16(34,16,true);
  w(36,'data');v.setUint32(40,n*2,true);for(let i=0;i<n;i++)v.setInt16(44+i*2,Math.round(Math.sin(i/8000*2*Math.PI*220)*12000),true);return new File([b],name,{type:'audio/wav'})}"""
COUNT = "(()=>({arr:S.tracks.reduce((a,t)=>a+t.clips.length,0),slots:(()=>{const s=S.ses;let n=0;if(s&&s.sl)for(const k in s.sl)n+=Object.keys(s.sl[k]).length;return n})(),far:S.tracks.reduce((a,t)=>a+t.clips.filter(c=>c.start<=-5e5).length,0),tracks:S.tracks.length}))()"


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = O.boot(p)
        R("UI.lvbX=false")  # task LVB: Clips only is the Live page now; this tests the loop-dock mode behind the switch
        pg.evaluate('r => AudioLab.build(r)', SONG); pg.wait_for_timeout(600)
        R("(()=>{delete S.ses;ftF8Done();UI.clvV='both';clvApply();pos=0;dirty=true})()")
        cnt = lambda: J(R, COUNT)

        def tg(k):
            bb = pg.locator(f'#clvTg [data-t="{k}"]').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2)
            pg.evaluate(O.WAIT_FRAME); pg.evaluate(O.WAIT_FRAME)

        def row_pt(i, side='right'):
            O.redraw(pg, R)
            return J(R, f"""(()=>{{const t=S.tracks[{i}],y=AY+TRY[{i}]-V.y+lgzTh(t)/2,xs=X0+(0-V.x)*V.ppb,x={'xs-30' if side == 'right' else 'X0+(odkStart()-V.x)*V.ppb+(ftF8Bar()*V.ppb)*3.2'};
              const r=arr.getBoundingClientRect(),z=ZOOM;return{{x:r.left+x*z,y:r.top+y*z,ax:x,ay:y}}}})()""")

        def imp_ok():
            pg.wait_for_selector('#impOK', timeout=8000); pg.click('#impOK'); pg.wait_for_timeout(700)

        tg('arr')  # Clips only
        ok(J(R, "CVA_HOOKS.clips()") is True, 'Clips only is on')
        c0 = cnt()
        # 1. double-click an empty instrument row
        q = row_pt(1); pg.mouse.dblclick(q['x'], q['y']); pg.wait_for_timeout(400)
        c1 = cnt(); s = J(R, "(()=>{const L=odkSlots(S.tracks[1]);return{n:L.length,midi:L.length?!!L[0][1].notes:false,pr:PR.open}})()")
        ok(c1['arr'] == c0['arr'] and c1['slots'] == c0['slots'] + 1 and s['n'] == 1 and s['midi'], 'double-click an empty MIDI row: a new MIDI clip in the clip view, none in the song', {'before': c0, 'after': c1, 's': s})
        ok(s['pr'], 'its piano roll opens')
        R("closePR()"); pg.wait_for_timeout(500)
        # 2. double-click an empty audio row: a sample from the file picker
        q = row_pt(2)
        pg.mouse.dblclick(q['x'], q['y']); pg.wait_for_timeout(300)
        ft = J(R, "fileTarget")
        ok(bool(ft) and ft.get('at', 0) <= -5e5, 'double-click an empty audio row asks for a sample aimed at the clip view', ft)
        wb = bytes(pg.evaluate("async n=>{const f=(" + WAV + ")(n);return [...new Uint8Array(await f.arrayBuffer())]}", 'kick.wav'))
        pg.set_input_files('#file', files=[{'name': 'kick.wav', 'mimeType': 'audio/wav', 'buffer': wb}])
        imp_ok()
        c2 = cnt(); s = J(R, "(()=>{const L=odkSlots(S.tracks[2]);return{n:L.length,buf:L.length?!!L[0][1].buf:false,name:L.length?L[0][1].name:''}})()")
        ok(c2['arr'] == c0['arr'] and s['n'] == 1 and s['buf'] and c2['far'] == 0, 'double-click an empty audio row, pick a sample: it lands in the clip view, not the song', {'after': c2, 's': s})
        # 3. right-click an empty row: the dock menu offers New MIDI clip
        q = row_pt(1); pg.mouse.click(q['x'], q['y'], button='right'); pg.wait_for_timeout(200)
        mi = O.menu_info(R); labels = [i['label'] for i in mi['items']]
        ok(any('New MIDI clip' in l for l in labels), 'right-click an empty MIDI row: New MIDI clip is in the menu', labels[:6])
        O.click_menu_item(pg, R, 'New MIDI clip'); pg.wait_for_timeout(300); R("closePR()")
        c3 = cnt()
        ok(c3['arr'] == c0['arr'] and J(R, "odkSlots(S.tracks[1]).length") == 2, 'New MIDI clip from the menu goes into the clip view', c3)
        q = row_pt(2); pg.mouse.click(q['x'], q['y'], button='right'); pg.wait_for_timeout(200)
        labels = [i['label'] for i in O.menu_info(R)['items']]
        ok(any('Add a sample' in l for l in labels), 'right-click an empty audio row: Add a sample… is in the menu', labels[:6])
        pg.keyboard.press('Escape')
        # 4. track header menu while Clips only: Add MIDI clip here
        R("(()=>{const h=document.querySelector('#hdrin .hdr[data-id=\"'+S.tracks[1].id+'\"]');const r=h.getBoundingClientRect();window.__hp={x:r.left+r.width/2,y:r.top+8}})()")
        hp = J(R, "window.__hp"); pg.mouse.click(hp['x'], hp['y'], button='right'); pg.wait_for_timeout(200)
        r = O.click_menu_item(pg, R, 'Add MIDI clip here'); pg.wait_for_timeout(300); R("closePR()")
        c4 = cnt()
        ok(r.get('found') and c4['arr'] == c0['arr'] and J(R, "odkSlots(S.tracks[1]).length") == 3, 'track header menu, Add MIDI clip here: into the clip view', {'r': r, 'c': c4})
        # 5. files dropped on the dock
        q = row_pt(2)
        R("(async()=>{const f=(" + WAV + ")('drop.wav'),dt=new DataTransfer();dt.items.add(f);const r=arr.getBoundingClientRect();arr.dispatchEvent(new DragEvent('drop',{bubbles:true,cancelable:true,clientX:" + str(q['x']) + ",clientY:" + str(q['y']) + ",dataTransfer:dt}))})()")
        imp_ok()
        c5 = cnt()
        ok(c5['arr'] == c0['arr'] and J(R, "odkSlots(S.tracks[2]).length") == 2, 'a file dropped on the dock goes into the clip view', c5)
        # 6. sample browser: To a track while Clips only, and a drag onto the dock
        R("(async()=>{await FT_HOOKS.sampleBrowser.addFiles([(" + WAV + ")('snare.wav')]);})()"); pg.wait_for_timeout(1200)
        has = J(R, "(FTSB.files||[]).length")
        if has:
            R("(()=>{selectTrack(S.tracks[2].id);ftsbUse(FTSB.files[0],'track')})()"); imp_ok()
            c6 = cnt()
            ok(c6['arr'] == c0['arr'] and J(R, "odkSlots(S.tracks[2]).length") == 3, 'sample browser To a track while Clips only: into the clip view', c6)
            R("(()=>{FTSB.drag=FTSB.files[0];arr.dispatchEvent(new DragEvent('drop',{bubbles:true,cancelable:true,clientX:" + str(q['x']) + ",clientY:" + str(q['y']) + ",dataTransfer:new DataTransfer()}))})()"); imp_ok()
            c6b = cnt()
            ok(c6b['arr'] == c0['arr'] and J(R, "odkSlots(S.tracks[2]).length") == 4, 'a sample dragged from the browser onto the dock: into the clip view', c6b)
        else:
            ok(False, 'the sample browser took the test file', has)
        # 7. paste while Clips only
        R("(()=>{CLIPB={v:1,kind:'clips',len:16,rows:[{ri:0,tk:'inst',src:{id:S.tracks[0].id,kind:'inst',name:'Lead',color:'#f00',inst:null,fx:[]},c:JSON.parse(JSON.stringify(S.tracks[0].clips[0]))}]};selectTrack(S.tracks[0].id);clipPaste(null)})()")
        c7 = cnt()
        ok(c7['arr'] == c0['arr'] and J(R, "odkSlots(S.tracks[0]).length") == 1, 'paste while Clips only: into the clip view', c7)
        # 8. Delete with a hidden song clip selected does nothing to the song
        R("(()=>{selC=S.tracks[0].clips[0].id;selT=S.tracks[0].id;focusArea='arr'})()")
        pg.mouse.click(5, 5); pg.keyboard.press('Delete'); pg.wait_for_timeout(200)
        c8 = cnt()
        ok(c8['arr'] == c0['arr'] and c8['tracks'] == c0['tracks'], 'Delete in Clips only does not remove a hidden song clip', c8)
        # 9. Capture (MIDI) while Clips only
        R("(()=>{capInsert({len:4,notes:[{p:64,s:0,l:1,v:90}],G:[]},S.tracks[1],8)})()"); pg.wait_for_timeout(200)
        c9 = cnt()
        ok(c9['arr'] == c0['arr'] and J(R, "odkSlots(S.tracks[1]).length") == 4, 'Capture while Clips only: into the clip view', c9)
        # 10. far-start sweep (Convert to MIDI and stems write their clips at the source clip's start) and a bounce still rendering waits
        R("(()=>{S.tracks[1].clips.push(mkClip({start:CVA.AT,len:4,name:'A2M',notes:[{p:60,s:0,l:1,v:90}]}));S.tracks[2].clips.push(mkClip({start:CVA.AT,len:4,name:'pending',buf:null,akj:'x1'}));changed(true)})()")
        c10 = cnt()
        ok(J(R, "odkSlots(S.tracks[1]).length") == 5 and c10['far'] == 1, 'a clip made at the far start is moved into the clip view; a bounce still rendering waits', c10)
        R("(()=>{const c=S.tracks[2].clips.find(c=>c.akj==='x1');c.buf=S.tracks[2].clips.length?'b':'b';delete c.akj;changed(true)})()")
        c10b = cnt()
        ok(c10b['far'] == 0 and c10b['arr'] == c0['arr'], 'once the bounce has its audio it moves too', c10b)
        # 11. Record while Clips only: a MIDI take into a new slot
        R("(()=>{S.tracks[1].arm=true;selectTrack(S.tracks[1].id);changed(true)})()")
        n11 = J(R, "odkSlots(S.tracks[1]).length")
        R("document.getElementById('bRec').click()"); pg.wait_for_timeout(500)
        s11 = J(R, "({rec:!!CLV.rec,REC:REC.on,n:odkSlots(S.tracks[1]).length})")
        ok(s11['rec'] and not s11['REC'] and s11['n'] == n11 + 1, 'Record while Clips only records into a new clip slot, not the song', s11)
        R("document.getElementById('bRec').click()"); pg.wait_for_timeout(300); R("stop()"); pg.wait_for_timeout(200)
        c11 = cnt()
        ok(c11['arr'] == c0['arr'] and J(R, "!!CLV.rec") is False, 'Record again ends the take; the song is unchanged', c11)
        R("(()=>{S.tracks[1].arm=false;changed(true)})()")
        # 12. a loop's menu: Duplicate
        O.redraw(pg, R)
        L = J(R, "ODK.LR.filter(r=>r.t===S.tracks[0]).map(r=>({x:r.x+r.w/2,y:r.y+r.h/2}))")
        if L:
            cp = O.pt_client(R, L[0]['x'], L[0]['y']); pg.mouse.click(cp['x'], cp['y'], button='right'); pg.wait_for_timeout(200)
            r = O.click_menu_item(pg, R, 'Duplicate')
            ok(r.get('found') and J(R, "odkSlots(S.tracks[0]).length") == 2, "a loop's menu has Duplicate (a copy in the next free slot)", r)
        tg('arr')  # both again
        # 13. Both view: double-click left of the song start = clip view; in the song = song clip
        q = row_pt(1, 'left'); n13 = J(R, "odkSlots(S.tracks[1]).length"); c13 = cnt()
        ok(J(R, f"CVA_HOOKS.inDock({{x:{q['ax']},y:{q['ay']}}})") is True, 'the point left of the song start is the dock', q)
        pg.mouse.dblclick(q['x'], q['y']); pg.wait_for_timeout(300); R("closePR()")
        ok(J(R, "odkSlots(S.tracks[1]).length") == n13 + 1 and cnt()['arr'] == c13['arr'], 'Both view: double-click in the dock area makes a clip-view clip, not a song clip at bar 1')
        sp = J(R, "(()=>{V.x=0;clampV();dirty=true;drawArr();const t=S.tracks[1],y=AY+TRY[1]-V.y+lgzTh(t)/2,x=X0+(20-V.x)*V.ppb,r=arr.getBoundingClientRect(),z=ZOOM;return{x:r.left+x*z,y:r.top+y*z}})()")
        pg.evaluate(O.WAIT_FRAME); pg.mouse.dblclick(sp['x'], sp['y']); pg.wait_for_timeout(300); R("closePR()")
        ok(cnt()['arr'] == c13['arr'] + 1, 'the arrangement still adds a song clip on double-click in the song', cnt())
        ok(not [l for l in logs if 'clip view' in l.lower() or 'PAGEERROR' in l], 'no errors', logs)
    print(f'{O.N[0] - len(O.FAIL)}/{O.N[0]} passed')
    sys.exit(1 if O.FAIL else 0)


main()
