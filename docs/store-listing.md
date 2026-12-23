# Fortuan in the Microsoft Store: what goes in each field

The package comes from the workflow `store-package.yml` (artifact `fortuan-store-package`). Upload the `.msix` as it is: Microsoft signs it.
Use a version that has PR 1278 (1.839 or later). Before it, Fortuan would try to update itself inside the locked Store folder.

## Before the first upload
1. In Partner Center: Apps and games > New product > MSIX app, reserve the name **Fortuan** (if taken: "Fortuan 421").
2. Product management > View app identity details. Put three values into the repository's variables (Settings > Secrets and variables > Actions > Variables). They are not secret:
   `STORE_NAME` = Package/Identity/Name, `STORE_PUBLISHER` = Package/Identity/Publisher (starts with `CN=`), `STORE_PUBLISHER_NAME` = Package/Properties/PublisherDisplayName.
   If the reserved name isn't "Fortuan", also set `STORE_DISPLAY_NAME`.
3. Run the workflow again and upload its package.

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
> Fortuan is a free, open-source music studio for Windows. Record, arrange and mix audio and MIDI in one window.
>
> MAKE MUSIC
> - Arrange tracks on a timeline or start clips from the clip launcher
> - Piano roll, automation for every parameter, time stretching and pitch editing
> - More than 30 built-in instruments, from a physically modelled piano to wavetable, FM and modular synths and drum designers
> - Built-in effects such as compressor, reverb, delay, filter and drive
> - Use your own VST3 and CLAP plug-ins
> - Works with MIDI controllers, among them the Ableton Push 1
>
> AI TOOLS, IF YOU WANT THEM
> - Split a song into stems on your own computer
> - An optional AI assistant answers questions and can change your song when you ask. It uses the AI service you choose, with your own key. AI answers can be wrong, and you can undo what an answer changed. To report an answer, choose "Report an answer" in the assistant's menu.
>
> PRIVATE
> - No account, no ads, no tracking. Your songs stay on your computer.
>
> Some AI tools download their model the first time you use them.
> Fortuan is free software under the GNU GPL, version 3 or later. The source code is on GitHub.

Short description:
> A free, open-source music studio: record, arrange and mix, with more than 30 built-in instruments.

Search terms (7 at most): `DAW`, `music production`, `audio recorder`, `MIDI`, `synthesizer`, `mixer`, `VST3 host`

Copyright and licence: `GPL-3.0-or-later`, https://github.com/Audio-lab-DAW/Fortuan421/blob/main/LICENSE

## Pictures
At least one, better four, PNG, 1366 x 768 or larger, showing the current app: the arrangement, the Mixer, the piano roll, an instrument.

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
Run `store-package.yml` for the new release, upload the package to a new submission, write what is new.
