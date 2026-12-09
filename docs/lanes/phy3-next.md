# PHY3 cheat sheet (panel lane, prefix phy; limited: 5 working runs; Lattice is NOT built)
Contract docs/physical-devices.md (1-3, 5); exact DSP docs/physical-dsp.md; presets docs/physical-presets.json. Never edit native/ or tools/phy-lab/.
Order: Prism -> Resonant Matter (rmat) -> Filament (fila). Per device: release on its own, log 'task PHY3 <what>' in docs/backlog-log.md (append only).
## Done
- Run 1: Prism ('prism'), block 'task PHY3 P1' in index.html after 'end task BH4 P5'. Shared kit: PHY registry, phyReg(r) (ND entry, category, icon,
- Run 1 (cont.): Resonant Matter (v0.941): block "task PHY3 P2" holds the instrument kit phi* (phiReg(r) registers an instrument half, phiPanel, phiTick display, phiRender, Preview) and PHYMR; filament copies PHYMR (kit ids from PHYK, add fila-only ids).

  command fx.<type>.add, presets from PHYPRESETS), phyArrange (sections panel from r.sec/r.glob/r.tip/r.short, folds in UI.phyFold), phyDraw (cached canvas,
  'plays in 421Thalamus only' note), report feed (PHY.reg[type].rep floats via nbMIn e.dr), PX busy hook. Test tools/ui-tests/taskPHY3_1.py (copy for the next).
## Next (all three done; task complete, lane off)
- rmat: add 'rmat' with phyReg (instrument AND effect: check how Quasar ('acen' / AS4) registers an instrument with an effect mode; kit ids in contract section 0;
  Render button like Quasar), add to PHYPRESETS (tools/edits/taskPHY3_1.py shows how to embed JSON), ids in docs/ids-devices.txt, display = Chladni figure.
- fila after that. PHY2 needs lines go in the log.
## Notes
- Prism's curve is computed on the page from the engine formulas; the engine report (34 floats: 32 delays ms, in dB, out dB) overrides it when it arrives.
- VERSION on main = highest + 0.001 (Prism = 0.940).
