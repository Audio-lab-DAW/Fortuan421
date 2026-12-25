# The tempo follows a recording, and two recordings lined up (24 Dec 2026)

Numbers 39 and 40 of the advanced gestures. Both are in the clip's right-click menu, the Clip menu and the command palette
(`clip.tempoFollow`, `clip.lineUp`; no keys).

| File | What is in it |
| --- | --- |
| `timing/beats.*` | the beats in free playing (audio hits or notes). Pure logic |
| `timing/lineup.*` | which moment of a second voice is which moment of the lead. Pure logic |
| `timing/frames.*` | a sound as 5 ms frames of band levels, for both |
| `timing/timing_util.*` | a clip's sound where it plays in the song, the picture view, the choice button |
| `timing/windows.h` | both windows made from an arrangement screen alone, without the app around it (for the Tips) |
| `timing/follow_window.cpp`, `timing/lineup_window.cpp` | the two windows; the second one also adds the commands |
| `song/tempo_follow.cpp` | the edits: `followPlan`, `followClip`, `lineUpClips` |
| `tools/native-app/timing_eval.cpp` | a bench with made-up players and singers |

## Make the tempo follow this clip

- For audio and MIDI clips. The window shows the recording, the beats that were found, the bar numbers and the tempo from beat to
  beat. Nothing is changed before Keep. Click a beat = beat 1 is here. Drag a beat = it belongs here, and the ones around it are
  found again. Half speed, Double speed. Tempo changes on every beat or on every bar. Listen plays it with clicks (a MIDI clip as
  plain tones).
- The clip keeps its seconds: the start, the length, fades, envelopes, notes, controllers, note versions and warp markers are all
  written anew in beats of the new tempo map. So do the clip's repeats, everything else that is selected, and (a switch, on) the
  audio clips without warp that play at the same moment: the other microphones of the same take.
- Beat 1 goes on the bar line closest to where it is. When the beats before it do not fit there, it goes to the next one. All of the
  staying clips move by the same distance; the window says how far.
- Other clips, automation lanes, sections and the loop stay on their beats. So automation on a track's own lane does not follow the
  recording's seconds (a clip envelope does).
- Before the clip the old tempo stays when another clip starts there, else the found tempo counts from the song's start. After the
  last beat the old tempo comes back when something plays there, else the average of the recording.
- Beats in a row that one tempo hits within 3 ms are one change of the tempo.
- Clips without warp keep their place in their recording although it is written in beats of the first tempo (`off`, gain line,
  Spectrum shapes are scaled with it).
- A staying clip is on its own afterwards: no longer a linked copy, warped together or part of a chain of repeats.
- One undo step.
- A recording trimmed to its first hit starts with a beat; a clip cut out of a sound that goes on does not.

## Line up with the lead

- Right-click the second voice. The lead is the track of another selected clip, else the closest track with audio at that moment;
  the window has a list of all others. More selected clips of the second voice's track move too.
- The window draws both with a line from every word to its twin; the line is green where they are together. Line up writes warp markers
  into the second clip only. The lead is never written, also when the two were linked or warped together.
- How tight (0 to 100 %) works before and after Line up; after it, it changes the same undo step as long as nothing else was
  edited. Another lead chosen after Line up starts from the clip as it was.
- The same word is looked for up to half a second away.
- Warp that is off is switched on in Complex; a warp mode that is set stays.

## How well it works (made-up recordings, `timing_eval 40`)

Beats within 40 ms of the played ones, 16 bars at 70 to 150 BPM. "Half / double" is one press of a button away.

| Playing | Tempo wanders 3 % | 10 % | 20 % |
| --- | --- | --- | --- |
| drums | 60 right, 40 half / double | 75, 25 | 87, 10 |
| strummed guitar | 95, 5 | 92, 5 | 90, 2 |
| piano | 82, 17 | 97, 2 | 82, 7 |
| few notes | 62, 32 | 45, 45 | 35, 42 |
| long rests | 85, 5 | 65, 12 | 32, 5 |

Beat 1 was right in all of the right ones; these players always accent it, so expect less from real playing.

Words, start against start: a double 115 ms apart before and 5 after, a third above 143 and 5, an octave 117 and 3, a DI and an amp
90 and 4, sung without gaps 125 and 14. The worst single word was 70 ms off.

Not done: real recordings have not been tried; a recording whose tempo changes by more than 40 % within itself is not followed.
