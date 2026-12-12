# Task IBX (browser drawer): cheat sheet

Ilja, 12 Dec 2026: one browser for instruments and effects that slides up from behind the devices, live picks, no piano, no preview side, Cards nearly full screen.

## Where
- Block `task IBX` at the end of the app's main block in index.html. Source: tools/edits/ibx/ibx_block.js, put in place by `python3 tools/edits/ibx/apply.py` (re-run on a fresh main, then bump VERSION).
- Everything is a wrapper on lane A's browser (`openBrowser`, `openFxBrowser`, `chgOpen`, `renderIB`, `renderIBTry`, `chgSwap`, `chgEnd`, `dsB1PvSync`, `dsB1Step`, `dsB1PreStep`, `chgNav`, `chooseIB`, `ibSquare`, `ibFitInst`, `ibOriginSet`) plus CSS under `body.ibx`. Off switch: `UI.ibxOn=false`, then reload.

## How it works
- `#ib` is a clip box (CSS vars --ibxL/T/W/H from `ibxPlace`, one box read on open and on window resize). The sheet inside moves with a 200 ms CSS transform; `#ib[hidden]` stays laid out (visibility hidden after the slide). No loop, timer or observer.
- `#ibxBar`: Instruments | Effects (`ibxMode`), List | Cards (`ibxView`), Cancel and Add (the old buttons, moved). The browser always opens as List.
- New instrument: `ibxAddLive` makes the track at the first pick as a task D visit (`CHG.add`, `ib.track` stays null so the Push mirror keeps working); Cancel removes the track in the `chgEnd` wrapper. From the Push's Device list on an instrument track it starts a change of that track instead.
- The devices panel is never emptied during a visit (`CHG.blank=1`); `ibxStrip` redraws it after each pick (List only; Cards covers it).
- Cards: `ibSquare` packs to the window width at half size (`IBXZ`), `ibFitInst(false)` keeps zoom and place between picks.
- Preset wheel (`dsmOpen`, task DS-B2): while it is open the browser's arrow and Enter handlers pass the keys on (`dsmMove`, `dsmClose`).

## Tests
- tools/ui-tests/taskIBX.py (add, swap, Esc, double-click, undo, change, effects, Cards).
- The older browser tests (change_live, taskD3, taskDS_B1a, taskDS_B1b) failed before this task too; they still describe the old window.

## Open
- Wheel: Esc does not put the old preset back when the device was redrawn (preset wheel thread).
- The devices strip does not always scroll to a newly added effect (the strip's scroll is reset elsewhere).
