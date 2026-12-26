# The Mac installer (Fortuan-Mac.pkg)

Apple's own installer, made by `make_pkg.sh` from the Mac update zip. The app inside is the same as in the zip, seal
included. `test_pkg.sh` installs it, looks at the Mac, runs the installed app's own check and removes it.

- **Why an installer and not only a disk image:** macOS marks a download, and asks about a marked app when it is opened.
  What an installer puts in place carries no mark, so macOS asks once, about the installer, and never about the app.
- **The app belongs to the person who installed it** (`pkg/scripts/postinstall`). Apple's installer writes as root, and
  an app owned by root could not be replaced by its own updater.
- **It is not moved to another copy** (`pkg/component.plist`, not relocatable): it always lands in Applications, where
  the app looks for older copies. An older version may be installed over a newer one.
- Three pages: Introduction, Installation, Summary (`pkg/distribution.xml`, texts in `pkg/resources`). Opened by a
  person, it opens Fortuan at the end; `installer -pkg` on a command line does not.
- The package is not signed. With an Apple Developer ID, `productsign` and notarizing are two more lines in `make_pkg.sh`.
