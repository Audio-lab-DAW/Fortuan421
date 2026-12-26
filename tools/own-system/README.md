# Fortuan as its own system

A small Linux that starts straight into Fortuan: no desktop, no sleep, sound straight to the card. Ilja's pick of 26 December
2026: his 2017 15-inch MacBook Pro (MacBookPro14,3), Fortuan in its own part of the inside disk beside macOS, the Touch Bar
showing the song. Set-up it is made for: Ableton Push 1 and a Zoom AMS-24 over USB.

**State:** starts in a virtual machine, with Fortuan's Linux package in it; the installer was run there on a disk laid out
as a Mac's. **Never started on a real MacBook.** Nothing here writes to a disk by itself: the installer is started by the
person in front of the computer, from the stick, after two questions.

```
sudo tools/own-system/drivers/make.sh out                                    # the MacBook's sound and Touch Bar (2 min)
sudo DRIVERS=out/drivers.tar.zst tools/own-system/build.sh out [fortuan.deb] # out/fortuan-system.img (3 min)
tools/own-system/test/start_test.py out/fortuan-system.img shots --drivers   # starts it in QEMU, pictures in shots/
```

The workflow "Own system" does the same at GitHub and keeps the image with Fortuan in it as `Fortuan-OS-MacBook`
(`Fortuan-OS-MacBook.img.xz`). It takes the driver pack from the branch `own-system-drivers` (checksum in `versions.env`)
and compiles no outside code.

## Onto the MacBook

1. Back up the Mac (Time Machine).
2. In macOS: Disk Utility, View > Show All Devices, the inside disk, Partition, +, Add Partition. Name `FORTUAN`, format
   MS-DOS (FAT), 40 GB or more. macOS shrinks itself for it; nothing of Fortuan runs yet.
3. Write `Fortuan-OS-MacBook.img.xz` to a USB stick of 4 GB or more (balenaEtcher takes the file as it is).
4. Start from the stick: hold Option while switching on, choose "EFI Boot". Everything runs from the stick now and nothing
   on the Mac is changed. Try it: sound, Push, Zoom, Touch Bar. Songs made now are kept on the stick.
5. Power button > More > Install on this MacBook.

`fortuan-system/install` only writes to the part named FORTUAN, and only while it is empty. It makes two parts of it (a
start part and Fortuan's own) by changing two lines of the disk's list of parts: FORTUAN's and one empty line. It refuses
when there is no such part, more than one, files in it, a Boot Camp disk, or a low battery. It never writes the Mac's own
start part (the Touch Bar chip's software lives in `EFI/APPLE/EMBEDDEDOS`), macOS, or the Mac's start settings: the system
mounts those settings read-only. It saves the list of parts first, compares all of it afterwards and puts the saved one
back if anything else came out different. It marks every part that stays before and after.

After that the Mac starts macOS as before. Fortuan starts with Option held, "EFI Boot"; with Control held while choosing,
it becomes the one that starts by itself. A stick with a newer system offers "Update" there (songs stay).
To take Fortuan away again: in macOS's Disk Utility remove its two parts with the minus button.

## What is in it

| Part | What |
|---|---|
| Base | Ubuntu 26.04 packages as they were at one fixed moment (`versions.env`), Ubuntu's own real-time kernel |
| Start | systemd-boot, the cartouche on a dark ground, then X with one window. Hold the space bar while starting for the start menu: Fortuan with the text of what happens while it starts, Fortuan with a simple picture (no graphics driver, for a screen that stays dark), and "Repair", a terminal |
| Disk | a start part (FAT) and one more part: `system/a.squashfs` (locked, never changed while running; `b` is the place for the next version) and `data/` (songs, settings, Wi-Fi, logs). Everything else a program writes is gone after switching off |
| Sound | the USB card is the default while it is plugged in, otherwise the computer's own; again whenever a card comes or goes (`sound`). USB and sound interrupts at real-time priority 80, Fortuan's sound thread at 60 |
| No sleep | every way to sleep is masked, `nohibernate`, lid and power key do nothing by themselves |
| Forgotten | after 30 minutes without use the screen goes dark (`DARK_AFTER` in `data/settings.env`); sound and controllers go on. Playing or recording holds that back (Fortuan's `keepAwake`), a note or a knob brings the picture back. Dark and the battery at 4 %: it switches off cleanly. In use: never |
| Power button | asks: Switch off, Restart, Restart Fortuan (it saves, ends and starts again; ended hard after 10 s if it hangs), More, Go on. More: Wi-Fi, Install on this MacBook (from a stick), Stage check, About this system. The same menu stands there when Fortuan was closed |
| Wi-Fi | off at every start until it is asked for in the menu (`WIFI=on` in `data/settings.env` keeps it on) |
| Stage check | two minutes beside the running Fortuan: how late a real-time thread wakes that wants to wake every millisecond, the hottest part, how often heat slowed the processor. In plain words, kept in `~/stage-check.txt` |
| Session log | `~/session.log`: when the system started, with which sound card, and whenever Fortuan ended |
| MacBook | sound (CS8409, davidjo), Touch Bar (T1Bridge, standardagents), Wi-Fi (`wifi-file.sh`) |

`fortuan-system/report` writes what works on a computer to `data/report.json` 20 s after every start; nothing leaves the computer.

## What Fortuan has to do itself (not there yet)

- Go back to the default card when it changes. The system writes a new `/run/fortuan/asound.conf`; an open stream stays where it is. Until then: plug the sound card in before switching on, choose the card itself in Fortuan's sound settings, or use Restart Fortuan.
- `FORTUAN_SYSTEM=1` in the environment says that it runs here: offer Switch off, Restart and Wi-Fi (`/usr/lib/fortuan-system/menu`), leave out sleep.
- Show a quiet warning when the battery gets low while it is in use.
- The Touch Bar pages: draw into T1Bridge's socket (`/run/t1bridge/touchbar.sock`, its docs/interfaces.md). Until then its own keys stand there: Esc, brightness, volume, F1 to F12 with Fn.

## Not known until it runs on the MacBook

Speakers, Touch Bar, Wi-Fi, trackpad and keyboard, the lid, battery level, the picture on the Radeon, heat, and how small the
sound buffer can go. The drivers load on this kernel in the virtual machine, which has none of those parts. T1Bridge calls
the MacBookPro14,3 only partly confirmed. The camera and Touch ID are left out on purpose.

The Mac's start part holds the T1 chip's own software (`EFI/APPLE/EMBEDDEDOS`). Nothing may ever format it or write to it:
without it the Touch Bar stays dark in macOS too. The check of the installer compares it byte for byte.

Also not known: whether the Mac's own start chooser shows the stick and the installed start part (a virtual machine has
other firmware), and whether Disk Utility names and formats the new part exactly as the installer expects. If it does
not, the installer says so and changes nothing.
