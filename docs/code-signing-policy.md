# Code signing policy

**State:** the copy in the Microsoft Store is signed by Microsoft. The Windows program on the Releases page is not signed yet. Fortuan is preparing an application to the SignPath Foundation, which signs open-source
programs for free. Once it is accepted, this applies to every signed release:

> Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by [SignPath Foundation](https://signpath.org)

## What is signed
- Only `Fortuan Native.exe`, built from this repository by GitHub Actions (`.github/workflows/native-ui.yml`) on a machine hosted by GitHub.
- Never a program or library made by someone else. Never a build made on somebody's own computer.
- The program's product name is `Fortuan`, and its product version is the release's version (`native/app/platform/win/app.rc`).

## Who does what
| Role | Who |
| --- | --- |
| Authors (may change the source) | [Audio-lab-DAW](https://github.com/Audio-lab-DAW) |
| Reviewers (check changes sent in by others) | [Audio-lab-DAW](https://github.com/Audio-lab-DAW) |
| Approvers (approve each release for signing) | [Audio-lab-DAW](https://github.com/Audio-lab-DAW) |

Everyone with one of these roles must use multi-factor authentication for GitHub and for SignPath. Every release is approved by hand before it is signed.

## Privacy
See the [privacy policy](../PRIVACY.md).

## Reporting a problem
If a signed file looks wrong, open an [issue](https://github.com/Audio-lab-DAW/Fortuan421/issues), or write to SignPath at support@signpath.io.
