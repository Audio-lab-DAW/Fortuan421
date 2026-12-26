# Installing Fortuan from GitHub

The Windows and Mac downloads on the [Releases page](https://github.com/Fortuan-Audio/Fortuan/releases/latest) are not signed
yet. Signing costs money every year, and Fortuan is free. So Windows and macOS do not know who made the file and ask you
**once**, before the first start. After that Fortuan opens like any other program, and its own updates do not ask again.

The copy in the [Microsoft Store](https://apps.microsoft.com/detail/9P05V47HX6KB) is signed by Microsoft: it installs without
any question. Linux does not ask either.

Only answer these questions for a file you downloaded from this page yourself.

## Windows

1. Download the Windows file from the Releases page. If the browser says the file "isn't commonly downloaded", choose **Keep**.
2. Open it. A blue window says **Windows protected your PC**.
3. Click **More info**, then **Run anyway**.

That was the one time. If there is no "Run anyway" button, your computer is managed by a school or a company that does not
allow it: use the Microsoft Store copy.

## Mac

1. Download the Mac file from the Releases page and open it. Move Fortuan into Applications.
2. Open Fortuan. macOS says it **could not verify** that Fortuan is free of malware. Click **Done** (not "Move to Trash").
3. Open **System Settings > Privacy & Security** and scroll down to **Security**. There is a line about Fortuan with the
   button **Open Anyway**. Click it. The button is there for about an hour after step 2.
4. Click **Open Anyway** once more in the question that comes, and type your password or use Touch ID.

That was the one time. On macOS 12 to 14 there is a shorter way: right-click Fortuan in Applications, choose **Open**, then
**Open** again.

macOS may ask for the microphone the first time you record or use an instrument that listens. That question is macOS's own
and has nothing to do with signing.

## Is the file the right one?

Every release is built by GitHub from the code in this repository; the release's last line names the commit and the run.
The app checks its own updates before using them: size and SHA-256 from `fortuan-native-manifest.json`.
