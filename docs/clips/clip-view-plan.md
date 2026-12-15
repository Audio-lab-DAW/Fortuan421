# Clip view and arrangement-only view (task CLV, Ilja 15 Dec 2026)

Ilja, 15 Dec 20:08 Brussels: "do some research how Bitwig and Ableton do clips. Because I want a full clip view as well and an
arrangement only view. So we can play live with clips and not have any problems. So have everything work correctly."
Related the same evening (thread "Play only the clip in clip view", task CVP): playing in the loop dock must not play the whole
song, and switching docked loops must keep the playhead/phase. CVP owns those two fixes; CLV builds on its rule (`CVP_HOOKS`).

## 1. How Ableton Live 12 does it

| Topic | Ableton |
|---|---|
| Two views | Session view (grid: tracks are columns, scenes are rows) and Arrangement view (timeline). Tab switches. Both share the same tracks and devices; the device/clip detail stays at the bottom in both. |
| Who plays | Per track, Session clip and Arrangement clips are mutually exclusive. Launching a Session clip silences that track's arrangement until **Back to Arrangement** (the button lights up while what you hear differs from the arrangement). Tracks with no launched clip keep playing the arrangement, which surprises people who expect the Session to play alone. |
| Launch | Click the clip's ▶. Launch quantisation: Global (control bar: None, 8 bars ... 1/32) or per clip. Launch modes: Trigger, Gate (release stops), Toggle, Repeat. |
| Legato | A clip with Legato on takes over the play position of the clip that was playing on that track, so the phase is kept (works even with quantise None). Default is off = the new clip starts from its start at the quantise point. |
| Stop | Square stop buttons in empty slots and under each track; Stop All Clips in the Main track. Stop waits for the quantise point. Transport Stop stops everything; press twice = back to 1.1.1. |
| Scenes | Row ▶ launches every clip in the row. Tracks with an empty slot in that row keep playing unless the slot has a stop button. After a scene launch the next scene is selected (Select Next Scene on Launch). Scene names can set tempo and time signature. Scene follow actions (Live 12). |
| Follow actions | Per clip: two actions with chances A/B (Stop, Play Again, Previous, Next, First, Last, Any, Other, Jump), after N loops (linked) or a fixed time; global on/off switch. |
| Recording | Arm a track, click an empty slot's record button: recording starts at the quantise point; length fixed or open. Session Record with Overdub. Arrangement Record logs every launch into the arrangement (clips, automation, tempo). |
| Status | Each track shows a pie (looping clip, loop length in beats) or bar (one shot) for the playing clip; a mini timeline when it plays the arrangement. |

Sources: [Ableton manual 12, Launching Clips](https://www.ableton.com/en/live-manual/12/launching-clips), [Session View](https://www.ableton.com/en/live-manual/12/session-view/), [Live Concepts](https://www.ableton.com/en/live-manual/12/live-concepts/).

## 2. How Bitwig Studio does it

| Topic | Bitwig |
|---|---|
| Views | The Clip Launcher sits **beside** the arranger in Arrange view (toggle each panel on/off), or alone in Mix view. Scenes are columns in Arrange view, rows in Mix view. |
| Who plays | "On each individual track, either the Launcher or Arranger will be active at any given time." Launching or pressing a track's Stop switches that track to the Launcher. **Switch Playback to Arranger** per track or globally, immediate (no quantise). |
| Scenes | A scene launch triggers its clips **and stops tracks that have no clip in that scene** (the opposite of Ableton). |
| Launch options per clip | Launch quantisation (default from the transport), Launch mode: Default, From Start, **Continue Immediately**, **Continue with Quantisation** (= Ableton Legato: keeps the play position of the clip it replaces), Synced (starts at the position it would be at if it had been playing since the song start). |
| Release actions | What happens when you let go of the pad/key: Continue, Stop, Return (to the clip that played before), Return to Arrangement, Next action. ALT launch/release actions on a modifier. |
| Next actions | Like follow actions (Next, Previous, First, Last, Other, Round-robin, Return to Arrangement ...) after N bars. |
| Recording | Record into empty slots of armed tracks (also "Record on scene launch"), comping takes, overdub. Global Record writes the launcher into the arranger. |

Sources: [Bitwig: The Clip Launcher](https://bitwig.com/userguide/latest/the_clip_launcher), [Triggering Launcher Clips](https://bitwig.com/userguide/latest/triggering_launcher_clips_0), [Recording Launcher Clips](https://www.bitwig.com/userguide/latest/recording_launcher_clips).

## 3. What Fortuan already has

- Clip launcher engine (tasks FT-F8a/b/c, v0.583-0.591): `S.ses = {sc:[scenes], sl:{track:{scene:clip}}, q}`; `ftF8bLaunch`, `ftF8bScene`, `ftF8bStopT`, `ftF8bStopAll`, `ftF8bBack` (Back to arrangement), launch quantise None / 1 beat / 1, 2, 4 bars, follow actions `c.fa`, record the launcher into the arrangement (`ftF8cArm`). Per-track override like Ableton/Bitwig. A small floating panel (`ftF8Open`), mostly unused.
- 421Thalamus: the `clips` command swaps a launched track's clips on the frame (no reload).
- Loop dock (task ODK, v1.298-1.321): docked loops left of the song start are launcher slots (scenes "Dock N"), with press modes `c.pm`, follow actions, looping envelopes, record dot.
- Push 1 / Launchpad session mode reads the same slots (`FT_HOOKS.clipSlots`).
- Task CVP (other thread, 15 Dec): "Clip only" play (tracks not launched are silent, the song playhead hidden), legato anchor when switching loops on a track.

## 4. Decisions (my picks, Ilja can change them)

1. **Three views** on a small switch at the right of the transport bar: **Arrangement** (song only: no loop dock, no clip dock, the view starts at bar 1), **Both** (today's arrangement with the loop dock; default, nothing changes), **Clips** (the full clip grid in place of the arrangement; devices / piano roll stay at the bottom). Tab toggles Clips and the last arrangement view (like Ableton).
2. **The clip grid is Ableton's layout** (tracks as columns, scenes as rows, scene ▶ on the right, stop row at the bottom) because Push 1 and Launchpads use the same orientation. One data model: the grid shows `S.ses`, so docked loops appear in their "Dock N" rows and every clip launched from the grid, the dock, Push or a Launchpad is the same clip.
3. **Clips view plays only clips** (Ilja's ask): starting playback from the Clips view goes into CVP's clip-only play, so tracks without a launched clip are silent. In the arrangement views the Ableton/Bitwig rule stays: a launched track overrides its song clips, the rest of the song plays, Back to arrangement hands back.
4. **Phase is kept by default** when switching clips on a track (Bitwig "Continue with quantisation" / Ableton Legato), because that was Ilja's complaint. Per clip: "From start" restores the old behaviour.
5. **Scene launch** keeps the launcher's existing rule (Bitwig: tracks playing a clip with no clip in the scene stop); a per-scene switch "Other tracks keep playing" gives Ableton's behaviour (`sc.keep`, stage 2).
6. **Nothing blinks.** Queued clips get a static outlined ▶; playing clips a progress ring. The ring is drawn in one canvas at 30/s, only while playing and only while the Clips view is open (CPU rules).

## 5. Stages (each its own PR, tested headless, merged at once)

1. **Views + grid (this PR).** View switch (Arrangement / Both / Clips, Tab), the full grid on one canvas (launch, scene launch, stop per track, Stop all, Back to arrangement lit while anything overrides, launch quantise, new scene, scenes from sections, capture, double-click = new clip / edit, right-click menus, drag to move/copy, wheel scroll, keyboard arrows + Enter), Clips view plays only clips (CVP), the arrangement is not redrawn while the grid is open. Switch `UI.clvX=false`.
2. **Launch options per clip (done, v1.582).** Built: Trigger / Toggle / Gate (`c.pm`), Continue / From start / Synced (`c.lg`), own quantise (`c.q`), follow action with a second action and chance (`c.fa.b`, `c.fa.p`), scene "Other tracks keep playing", clip box under the bar. Not built yet: Repeat mode, scene tempo, gate on Push pads. Planned: Launch mode Trigger / Gate / Toggle / Repeat (one set with the dock's `c.pm`), start From start / Continue (legato, default) / Synced, own quantise, follow actions with two choices and chances, select next scene on launch, scene "stop tracks without a clip", scene tempo. A small clip box under the grid (like Ableton's clip view).
3. **Recording into slots (done, v1.583).** Built: MIDI takes into empty slots of armed instrument tracks (red dot), fixed 1/2/4/8 bars or Open, the take plays on in time, Overdub into the playing clip. Not built yet: audio takes, record on scene launch. Planned: Armed track + empty slot = record a new clip at the quantise point (fixed length 1/2/4/8 bars or open, MIDI and audio), overdub on a playing MIDI clip, record on scene launch.
4. **Between the views (done, v1.584).** Built: faded song clips on overridden tracks (`clvFaded`, UI.clvFade=false = off), Record to song button in the Clips bar. Already there: Place scene / clip in the song, Capture, copy the selected arrangement clip into a slot (menus). Not built: drag between the views (they share one screen area). Planned: Drag clips from the arrangement into the grid and back; a scene into the song at a bar; Arrangement Record of the grid (exists, `ftF8cArm`) shown with a lit button; the arrangement greys the song clips of overridden tracks.
5. **Controllers and live test (box done, v1.584).** Built: the Push 1 session window drawn as an orange box on the grid, follows its arrows. Not done: Launchpad box, the Mac app end to end, Live mode check with the grid open. Planned: Push 1 session mode and Launchpads follow the grid's scroll window (8x8 box drawn on the grid), the Mac app with 421Thalamus checked end to end (every launch on the frame), Live mode at Strong with the Clips view open.
