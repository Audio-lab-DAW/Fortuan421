# Fortuan as its own system

A small Linux that starts straight into Fortuan: no desktop, no sleep, sound straight to the card. Ilja's pick of 26 December
2026: his 2017 15-inch MacBook Pro (MacBookPro14,3), Fortuan in its own part of the inside disk beside macOS, the Touch Bar
showing the song. Set-up it is made for: Ableton Push 1 and a Zoom AMS-24 over USB.

**State:** starts in a virtual machine with a stand-in program where Fortuan will be. **Never started on a real MacBook.**
No thread and no script here writes to a computer's disk; there is no installer yet.

```
sudo tools/own-system/drivers/make.sh out                                    # the MacBook's sound and Touch Bar (2 min)
sudo DRIVERS=out/drivers.tar.zst tools/own-system/build.sh out [fortuan.deb] # out/fortuan-system.img (3 min)
tools/own-system/test/start_test.py out/fortuan-system.img shots --drivers   # starts it in QEMU, pictures in shots/
```

## What is in it

| Part | What |
|---|---|
| Base | Ubuntu 26.04 packages as they were at one fixed moment (`versions.env`), Ubuntu's own real-time kernel |
| Start | systemd-boot, the cartouche on a dark ground, then X with one window. Hold the space bar while starting: "Repair", a terminal |
| Disk | a start part (FAT) and one more part: `system/a.squashfs` (locked, never changed while running; `b` is the place for the next version) and `data/` (songs, settings, Wi-Fi, logs). Everything else a program writes is gone after switching off |
| Sound | the USB card is the default while it is plugged in, otherwise the computer's own; again whenever a card comes or goes (`sound`). USB and sound interrupts at real-time priority 80, Fortuan's sound thread at 60 |
| No sleep | every way to sleep is masked, `nohibernate`, lid and power key do nothing by themselves |
| Forgotten | after 30 minutes without use the screen goes dark (`DARK_AFTER` in `data/settings.env`); sound and controllers go on. Playing or recording holds that back (Fortuan's `keepAwake`), a note or a knob brings the picture back. Dark and the battery at 4 %: it switches off cleanly. In use: never |
| Power button | asks: Switch off, Restart, Wi-Fi, Go on. The same menu stands there when Fortuan was closed |
| MacBook | sound (CS8409, davidjo), Touch Bar (T1Bridge, standardagents), Wi-Fi (`wifi-file.sh`) |

`fortuan-system/report` writes what works on a computer to `data/report.json` 20 s after every start; nothing leaves the computer.

## What Fortuan has to do itself (not there yet)

- Go back to the default card when it changes. The system writes a new `/run/fortuan/asound.conf`; an open stream stays where it is.
- `FORTUAN_SYSTEM=1` in the environment says that it runs here: offer Switch off, Restart and Wi-Fi (`/usr/lib/fortuan-system/menu`), leave out sleep.
- Show a quiet warning when the battery gets low while it is in use.
- The Touch Bar pages: draw into T1Bridge's socket (`/run/t1bridge/touchbar.sock`, its docs/interfaces.md). Until then its own keys stand there: Esc, brightness, volume, F1 to F12 with Fn.

## Not known until it runs on the MacBook

Speakers, Touch Bar, Wi-Fi, trackpad and keyboard, the lid, battery level, the picture on the Radeon, heat, and how small the
sound buffer can go. The drivers load on this kernel in the virtual machine, which has none of those parts. T1Bridge calls
the MacBookPro14,3 only partly confirmed. The camera and Touch ID are left out on purpose.

The Mac's start part holds the T1 chip's own software (`EFI/APPLE/EMBEDDEDOS`). An installer must never format it or write to it:
without it the Touch Bar stays dark in macOS too.
