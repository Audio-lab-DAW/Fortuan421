# Macro devices: Stream Deck, Loupedeck and the like (25 Dec 2026)

Ilja: "if there is a Loupedeck connected, that you can add things on that as well. And any other similar like macro devices." Same way of
working as the mouse page ([arrangement.md](arrangement.md), "More mouse tools"): the device is found by itself, its picture looks like the
real one, you press a key of it (or click it in the picture) and pick what it does there. No drop-down with every device; a list with a
search is behind the "⋯".

**Where.** Settings > Shortcuts > Macro devices, command `deck.page`. A device that is plugged in for the first time works at once with a starter
set and says so in one note.

## The files (`native/app/decks/`)

| File | What |
| --- | --- |
| `models.{h,cpp}` | Every device: parts with place and size, USB number, its maker's program. Nothing else has to know a new device that speaks a known language |
| `proto.{h,cpp}` | The languages, pure: a picture, light or brightness in, packets out; bytes in, events out. No system calls |
| `link.{h,cpp}` | One open device on a thread of its own, asleep until the device or the app has something; only the newest picture of a key is sent |
| `platform/mac/deck_io_mac.cpp`, `platform/win/deck_io_win.cpp` | HID and serial of the two systems, and the notice that something was plugged in. Linux and the web have none (`deck_io_none.cpp`) |
| `actions.{h,cpp}` | What can be on a key or dial, its icon, words, value and light |
| `draw.{h,cpp}` | The device in Settings, and the pictures on its keys: one hand for both |
| `decks.{h,cpp}` | The hub: finds, opens, starter sets, pages of keys, sends what changed |
| `frame/settings_decks.{h,cpp}` | The page |

**What stands on a key** is text: `cmd:<command>`, `tool:<tool>` (tap it to take the tool, hold it to have it only that long), `page:+`, `page:-`,
`page:<n>`, `track:select|mute|solo|arm:<n>`, `turn:<what>` for a dial (one undo step for a whole turn), `reset` for a pressed dial. A device keeps
its own in the pref `deck.map.<model>`; empty means the starter set (`starter`). Up to 8 pages.

**Cost.** Nothing asks around: the system tells of a new device, a thread sleeps until a key is pressed, and a key's picture is drawn only when
its face changed (`Face::key`). While its maker's program has a device, Fortuan looks again after 1, 2, 4 ... 30 seconds through `Host::callLater`
and when the app comes to the front, never with a wake of the view tree: a wake that is pending keeps the frame clock running.

**The maker's program.** Two programs that write on one device fight over its keys, so Fortuan leaves the device alone while that program runs
(`Model::program`, `process`), says which one it is, and takes over when it was quit.

**A pad that types keys** (most cheap macro pads are keyboards to the computer) is found by pressing each key once with the pointer over the picture.
Its keys then are ordinary shortcuts of the commands. A tool given to one here is the command's shortcut too (a tap switches), because
many pads send the release at once. A letter that has a mouse tool while it is held (arrangement.md, "More mouse tools") shows that tool; giving its
key something else takes the tool off it.

## A new device

Same language as one that is there: add it in `models.cpp` (`also(...)` for the same thing under another name). A new language: a class in `proto.cpp` and
a line in `makeProto`. The test walks through every model by itself.

## What was tested, and how

- `fortuan_native_decks_test --out DIR` with pretend devices: every model, what is sent and read in every language, the app and the page, pictures of
  the page. `--dump DIR` writes the packets of every device as text.
- Those packets were compared with the open libraries that drive the real devices (@elgato-stream-deck/core 7.9.0, @loupedeck/core 2.3.0):
  12 Stream Decks and 5 Loupedecks and Razers get the same bytes for pictures, brightness, lights and reset. Two harmless differences: the page keys'
  light of the Stream Deck Neo goes out padded to the length of the report, and the keys of the Razer Stream Controller X are drawn on the whole
  96-pixel cell (as the `loupedeck` library does), not on 78 pixels of it.
- **Not tested on any real device.** None was at hand. Written after the source of open libraries only, without a comparison of bytes: Mirabox, Ajazz and
  their other names, the MX Creative Console, TourBox, Contour Shuttle, X-keys and PowerMate.
- Guessed from pictures: the sizes of the bodies, and where the three dials of the N3 family sit.
- The Mac asks once for Input Monitoring for a device that is also a keyboard to it; the page says where to allow it.
