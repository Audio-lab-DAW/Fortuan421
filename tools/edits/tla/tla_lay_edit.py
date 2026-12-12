#!/usr/bin/env python3
"""task TLA, envelope layers (12 Dec 2026): the places in the main code that move, scale, split, copy or play clip envelopes go through the layer engine
(tla_early.js). Idempotent. Run after tla_edit.py. Usage: python3 tla_lay_edit.py <repo>"""
import sys
p=sys.argv[1]+'/index.html';s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    if b in s:return
    assert s.count(a)==1,(s.count(a),a[:80])
    s=s.replace(a,b)
# playback: a clip plays what its lane shows over it (its own blocks and any block of a neighbour clip that lies over it)
rep("for(const k in c.env||{})if(!(c.envOff&&c.envOff[k]))E[k]=tlPlay(c,k);\n  if(E.vol&&E.vol.length)schedEnv","for(const k of tlKeys(c))if(!(c.envOff&&c.envOff[k]))E[k]=tlPlay(c,k);\n  if(E.vol&&E.vol.length)schedEnv")
# split: each half keeps the layers (all dots; the half's own length hides the rest)
rep("delete c.envCov;delete c.envBox;delete c2.envCov;delete c2.envBox;/* task TLA: blocks and cover ranges belong to the unsplit clip */","tlSplit(c,c2,loc);/* task TLA: the layers are split with the clip */")
# dragging a clip's left edge: the layers shift with the content, nothing is cut away (and bends are kept)
rep("for(const k in ad.env0){c.env[k]=ad.env0[k].map(q=>({b:q.b-sh,v:q.v})).filter(q=>q.b>=0&&q.b<=c.len)}","tlTrimL(c,ad,sh);")
# stretching a clip and changing the tempo scale the layers too
rep("if(o.env){c.env={};for(const k in o.env)c.env[k]=o.env[k].map(q=>({...q,b:q.b*f}))}","if(o.env){c.env={};for(const k in o.env)c.env[k]=o.env[k].map(q=>({...q,b:q.b*f}));tlScale(c,o,f)}")
rep("for(const k in c.env||{})c.env[k].forEach(q=>q.b*=r)}S.bpm=v;","for(const k in c.env||{})c.env[k].forEach(q=>q.b*=r);tlBpm(c,r)}S.bpm=v;")
# linked clips and repeats compare their layers, not the visible dots (those differ with what lies over each copy)
rep("for(const k in c.env||{}){const p=c.env[k];o[k]=Array.isArray(p)&&p.length?lkJ(","for(const k in c.env||{}){const p=tlLinkPts(c,k);o[k]=Array.isArray(p)&&p.length?lkJ(")
rep("for(const k in c.env||{}){const p=c.env[k];if(Array.isArray(p)&&p.length)e[k]=p.map(q=>Object.assign({},q,{b:Math.round((q.b+o)*1e6)/1e6}))}return lkJ(e)}","for(const k in c.env||{}){const p=tlLinkPts(c,k);if(Array.isArray(p)&&p.length)e[k]=p.map(q=>Object.assign({},q,{b:Math.round((q.b+o)*1e6)/1e6}))}return lkJ(e)}")
open(p,'w',encoding='utf-8').write(s);print('ok')
