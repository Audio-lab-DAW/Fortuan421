# Fortuan in the Microsoft Store: what goes in each field

The package comes from the workflow `store-package.yml` (artifact `fortuan-store-package`). Upload the `.msix` as it is: Microsoft signs it.
Use a version that has PR 1278 (1.839 or later). Before it, Fortuan would try to update itself inside the locked Store folder.

## Identity
The name "Fortuan" is reserved (23 Dec 2026), Store ID 9P05V47HX6KB, https://apps.microsoft.com/detail/9P05V47HX6KB (approved 25 Dec 2026, first version 1.839).
The package's identity is in `tools/store/make_msix.ps1` and must match Partner Center > Product management > Product identity.

## Pricing and availability
Free, all markets, no trial.

## Properties
- Category: Music.
- Privacy policy: https://github.com/Audio-lab-DAW/Fortuan421/blob/main/PRIVACY.md
- Website: https://github.com/Audio-lab-DAW/Fortuan421
- Support: https://github.com/Audio-lab-DAW/Fortuan421/issues
- Product declarations: the app uses generative AI (the optional assistant and the AI tools).
- System needs: Windows 10 version 2004 or later, 64-bit. Microphone and MIDI controller optional.

## Age rating
Answer the questionnaire as it is: no violence, no gambling, no purchases, no chat between users, no location sharing.
Say yes where it asks about AI that writes answers or about access to online services: the assistant can be connected to one.

## Description
As saved in submission 2 (26 Dec 2026). The README carries the same points.
```
( /\/\/\~~~ ) |
F O R T U A N   -   A L P H A
Free, open source music studio (DAW). Record, produce, mix and play live.

.:|||:.  ARRANGE AND RECORD  .:|||:.
> Audio and MIDI tracks
> Marquee: stretch, tilt or bend many tracks at once
> Advanced automation with ready shapes
> Time stretching and pitch editing
> Piano roll with quantize and swing

.:|||:.  SOUND  .:|||:.
> 49 built-in instruments
> 100 built-in effects and MIDI tools
> Modulators that move any dial
> Your own VST3 and CLAP plug-ins, with ARA

.:|||:.  MIX  .:|||:.
> A Mixer you set up your own way
> Mix in 3D: place every sound in a room around you
> Mix check
> Split a song into vocals, drums and more, on your computer

.:|||:.  PLAY LIVE  .:|||:.
> Launch clips live
> Ableton Push 1 with 30 short lessons
> Chord memory
> MIDI and MPE controllers
> Stream Deck and Loupedeck support

.:|||:.  MAKE IT YOURS  .:|||:.
> Shortcuts from nine other DAWs
> A tool on every mouse button
> Themes

.:|||:.  FREE AND PRIVATE  .:|||:.
> No account, no ads, no tracking
> Your songs stay on your computer
> Open source (GNU GPL, version 3 or later)

~~ /\/\/\ ~~
ALPHA: still in development, so expect rough edges.

Optional AI assistant: answers questions and changes your song when you ask. It is off until you connect an AI service with your own key. AI answers can be wrong, and you can undo what an answer changed. To report one, choose "Report an answer" in the assistant's menu. Some AI tools download their model the first time you use them.

( /\/\/\~~~ ) |
```

Short description:
> Fortuan is an open source DAW, now in alpha. Record, make beats and melodies, mix your song and play it live.
> Then as points: 49 instruments and 100 effects and MIDI tools; Mix in 3D; Reshape many tracks at once; Advanced automation; Split songs into vocals and drums; VST3 and CLAP plug-ins; Ableton Push 1 support.

What's new (rewrite for each version):
> A calmer Mixer you set up your own way; Mix in 3D on the new Stage; Stretch, tilt or bend many tracks at once with the Marquee; A new Automation editor; A new Map of your song and a new Browser; Move the buttons of the bottom bar where you want them; Bright dark theme and a flatter look; 80 new drawings for Add effect; Tools on your mouse buttons and short lessons.

Product features (one per box): the points of the description.

Search terms (7 at most): `music maker`, `beat maker`, `recording studio`, `DAW`, `music production`, `audio editor`, `synthesizer`

Copyright and licence: the owner's name, then `GPL-3.0-or-later`, https://github.com/Audio-lab-DAW/Fortuan421/blob/main/LICENSE

## Pictures
The copies in `docs/store/` are the current set (1920 x 1080; the Store has them at 3840 x 2160). Screenshots 1 to 10; `0-logo-wall.jpg` is the "16:9 Super hero art" (no words may be in it); `logo-square.png` is "1:1 Box art" and `logo-poster.png` is "9:16 Poster art". `social-preview.jpg` (1280 x 640) is for GitHub: repository Settings > General > Social preview.
Microsoft's guide asks for no added logos or marketing messages in screenshots: https://learn.microsoft.com/en-us/windows/apps/publish/publish-your-app/msix/screenshots-and-images

## Notes for certification
> Fortuan is a desktop audio workstation. No account or sign-in is needed to test it.
>
> runFullTrust: it is a Win32 desktop program that plays and records sound with low delay, opens project files anywhere the user chooses, and loads the user's own VST3 and CLAP plug-ins.
> microphone: only for recording and the instruments that follow the user's voice.
> internetClient: downloads of AI models on first use, and the optional assistant. It works offline without them.
>
> Downloads on first use: when the user opens stem splitting, voice tools or Cortex, Fortuan downloads the model, and where needed the runtime that runs it (ONNX Runtime, the Cortex training helper), from GitHub and Hugging Face. This is described in the listing and the privacy policy.
> The Store copy does not update itself.
>
> The assistant is off until the user sets up an AI service (their own key, or Ollama on their computer). "Report an answer" in its menu copies the address of our public issue page.

## Each new version
Always submit the newest release (check it right before). Run `store-package.yml` for it, upload the package to a new submission, write what is new.
