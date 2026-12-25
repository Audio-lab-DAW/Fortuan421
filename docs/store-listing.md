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
Kept short on purpose (Ilja, 25 Dec 2026): what it does in plain words, then the features.
> Fortuan is a free music studio for your computer.
>
> Record your voice or an instrument, make beats and melodies, and mix everything into a finished song. You see your whole song on one screen, and every sound has its own colour, so you always know what you are hearing.
>
> FEATURES
> - Record and arrange audio and MIDI
> - 30+ built-in instruments: synths, basses, drums, piano, samplers
> - Built-in effects: EQ, compressor, reverb, delay, drive and more
> - A Mixer that shows every sound
> - Mix in 3D: place each sound in a room around you
> - Piano roll with quantize and swing
> - Automation: draw how any dial moves over time
> - Time stretching and pitch editing
> - Launch clips live
> - Split a song into vocals, drums and more, on your own computer
> - Use your own VST3 and CLAP plug-ins
> - Works with MIDI keyboards and controllers
>
> FREE AND PRIVATE
> - No account, no ads, no tracking
> - Your songs stay on your computer
> - Open source (GNU GPL, version 3 or later)
>
> OPTIONAL AI ASSISTANT
> It answers questions and changes your song when you ask. It is off until you connect an AI service of your choice with your own key. AI answers can be wrong, and you can undo what an answer changed. To report an answer, choose "Report an answer" in the assistant's menu.
>
> Some AI tools download their model the first time you use them.

Short description:
> A free music studio for your computer. Record, make beats and melodies, and mix your song, with 30+ instruments built in.

Search terms (7 at most): `DAW`, `music production`, `audio recorder`, `MIDI`, `synthesizer`, `mixer`, `VST3 host`

Copyright and licence: `GPL-3.0-or-later`, https://github.com/Audio-lab-DAW/Fortuan421/blob/main/LICENSE

## Pictures
Up to 10 desktop screenshots, PNG, 1366 x 768 or larger; the Store may put text over the bottom third.
Current set: `store/designed/` in the project's files (flat colour, close-ups of the real app, simple labels with arrows).
The hieroglyph wall with the logo goes into "16:9 Super hero art", the large picture at the top of the page. No words may be in it.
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
