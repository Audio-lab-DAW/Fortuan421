#!/usr/bin/env python3
# task PQZ 7 (Ilja, 13 Dec 2026, 06:53): the pocket slider starts at 0% and 0% does nothing to the grid; standard names.
# "Pocket to grid" (pk, 100 = plain grid) becomes "Keep feel" (kf, 0 = plain grid, 100 = keeps your whole early/late feel).
# "Leave close notes" becomes "Non-quantize" (Cubase's name for the same thing).
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
rep("ch:true,pk:100,src:'grid'","ch:true,kf:0,src:'grid'")
rep("if(typeof PQZ.o.pk==='boolean')PQZ.o.pk=PQZ.o.pk?0:100;/* task PQZ 4: the pocket is a slider */","delete PQZ.o.pk;/* task PQZ 7: Keep feel (kf) replaced Pocket to grid */")
rep("pk=pqzPocket(G,near)*(1-O.pk/100)","pk=pqzPocket(G,near)*(O.kf/100)")
rep("sl('pk','Pocket to grid',0,100,O.pk,FIC.clk,'How much of your average early or late feel is pulled onto the grid. 0% keeps your pocket and only removes the scatter around it; 100% puts everything on the grid')",
    "sl('kf','Keep feel',0,100,O.kf,FIC.clk,'0% puts the notes on the grid. Higher keeps that much of how early or late you play overall (your pocket) and only takes out the wobble around it; 100% keeps your whole feel')")
rep("sl('rg','Leave close notes',","sl('rg','Non-quantize',")
rep("'Notes that are already this close to the grid stay as played;","'Notes that are already this close to the grid are not moved;")
rep("p1Line(d,0,p1Cell8(['Live','Grid','Strength','Swing','Pocket','OffBeats','To','Record']));","p1Line(d,0,p1Cell8(['Live','Grid','Strength','Swing','KeepFeel','OffBeats','To','Record']));")
rep("O.sw+'%',O.pk+'%',O.ob+'%',T[ti][2]","O.sw+'%',O.kf+'%',O.ob+'%',T[ti][2]")
rep("p1Bar((O.sw-50)/25),p1Bar(O.pk/100)","p1Bar((O.sw-50)/25),p1Bar(O.kf/100)")
rep("else if(i===4)num('pk',0,100);","else if(i===4)num('kf',0,100);")
rep("swing, pocket, off-bea","swing, keep feel, off-bea")
open(p,'w',encoding='utf-8').write(s);print('ok')
