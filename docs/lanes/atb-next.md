# ATB cheat sheet (assistant transitions, bass lock, variation, spaces)
- Source: tools/edits/atb/atb_block.js, edit script atb_edit.py (idempotent, refreshes the block after `end task ASG`). Doc: docs/assistant/transitions-bass-variation-spaces.md. Test: tools/ui-tests/taskATB.py.
- Variants are reversible ops (ATBO.*); add a new skill by building `vars:[{n,note,ops}]` and calling `atbFinish(kind,title,vars)`.
- Order in AIS.list: asg first, then ours (atbset, asp, avm, abl, atr), then APX/ACM.
- Off: UI.atbX=false.
